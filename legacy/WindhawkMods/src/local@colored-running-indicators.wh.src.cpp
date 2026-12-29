// ==WindhawkMod==
// @id              colored-running-indicators
// @name            Classic taskbar colored running indicators
// @description     Restores and customizes per-app colored running indicators on ExplorerPatcher and classic taskbars
// @version         0.17
// @author          Antonomasia
// @github          https://github.com/Antonomasia3rd
// @include         explorer.exe
// @architecture    x86-64
// @compilerOptions -luser32 -lgdi32 -ladvapi32
// ==/WindhawkMod==

// ==WindhawkModReadme==
/*
# Classic taskbar colored running indicators

Restores and customizes per-app colored running indicators on ExplorerPatcher
and native Windows 10/11 classic taskbars.

- Derives indicator colors from each application's taskbar icon, or applies a
  fixed custom color with configurable blend strength.
- Includes color profiles (Faithful, Subtle, Vivid, Pastel, Neon, Dark,
  Grayscale, and Custom) plus per-state brightness, saturation, hue, and
  opacity controls.
- Automatically detects ExplorerPatcher taskbar modules or falls back to the
  supported native classic taskbar backend.
*/
// ==/WindhawkModReadme==

// ==WindhawkModSettings==
/*
- behavior:
  - source: icon
    $name: Color source
    $description: Select where the replacement color comes from.
    $options:
    - icon: App icon (taskbar-derived)
    - fixed: Fixed custom color
    - native: Native taskbar source
  - strength: 100
    $name: Replacement strength (%)
    $description: Mix the selected color with the taskbar's native source color. 0 = native, 100 = full selected color.
  - fallback: native
    $name: If icon color is unavailable/rejected
    $description: Used only when the App icon source can't provide an acceptable color.
    $options:
    - native: Keep the native taskbar color
    - fixed: Use the fixed custom color
  - fixedColor: "#4CC2FF"
    $name: Fixed/fallback color
    $description: RGB hex color, for example #4CC2FF or 4CC2FF.

- iconProcessing:
  - profile: faithful
    $name: Color profile
    $description: Presets adjust the icon color before the taskbar performs its own native theme transform. Choose Custom to use the controls below.
    $options:
    - faithful: Faithful (unchanged; recommended/default)
    - subtle: Subtle
    - vivid: Vivid
    - pastel: Pastel
    - neon: Neon
    - dark: Dark
    - grayscale: Grayscale
    - custom: Custom
  - hueShift: 0
    $name: Hue shift (degrees)
    $description: Custom profile only. Range -180 to 180.
  - saturation: 100
    $name: Saturation (%)
    $description: Custom profile only. 100 = unchanged, 0 = grayscale, up to 300 = very saturated.
  - brightness: 100
    $name: Brightness (%)
    $description: Custom profile only. 100 = unchanged.
  - contrast: 100
    $name: Contrast (%)
    $description: Custom profile only. 100 = unchanged.
  - minSaturation: 0
    $name: Minimum saturation (%)
    $description: After profile processing, raise saturation to at least this amount.
  - maxSaturation: 100
    $name: Maximum saturation (%)
    $description: After profile processing, cap saturation at this amount.
  - minBrightness: 0
    $name: Minimum brightness (%)
    $description: After profile processing, lift colors darker than this value.
  - maxBrightness: 100
    $name: Maximum brightness (%)
    $description: After profile processing, cap colors brighter than this value.
  - invert: false
    $name: Invert RGB
    $description: Invert the selected color before tint/palette processing.

- filter:
  - minRawSaturation: 0
    $name: Reject icon colors below saturation (%)
    $description: Icon source only. If the original icon-derived color is less saturated than this, use the configured fallback.
  - minRawBrightness: 0
    $name: Reject icon colors below brightness (%)
    $description: Icon source only. Reject very dark icon colors below this threshold.
  - maxRawBrightness: 100
    $name: Reject icon colors above brightness (%)
    $description: Icon source only. Reject very bright icon colors above this threshold.

- tint:
  - amount: 0
    $name: Tint amount (%)
    $description: Mix the processed color toward the tint color. 0 = off, 100 = tint color.
  - color: "#FFFFFF"
    $name: Tint color
    $description: RGB hex color used by Tint amount.

- palette:
  - enabled: false
    $name: Snap toward a custom palette
    $description: Finds the nearest palette color and blends toward it.
  - colors: "#E74856,#FF8C00,#FFB900,#7FBA00,#00B7C3,#0078D7,#8764B8,#E3008C"
    $name: Palette colors
    $description: Up to 32 RGB hex colors separated by commas, semicolons, or spaces.
  - strength: 100
    $name: Palette strength (%)
    $description: 0 = no palette effect, 100 = exact nearest palette color.

- finalOutput:
  - enabled: false
    $name: Advanced post-transform adjustments
    $description: Adjust the final indicator color after the taskbar's native theme transform.
  - hueShift: 0
    $name: Final hue shift (degrees)
    $description: Advanced. Range -180 to 180.
  - saturation: 100
    $name: Final saturation (%)
    $description: Advanced. 100 = unchanged.
  - brightness: 100
    $name: Final brightness (%)
    $description: Advanced. 100 = unchanged.
  - contrast: 100
    $name: Final contrast (%)
    $description: Advanced. 100 = unchanged.
  - opacity: 100
    $name: Final alpha multiplier (%)
    $description: Multiplies the final indicator alpha. 100 = unchanged.

- rhythmDoctorSync:
  - enabled: false
    $name: Sync with Rhythm Doctor desktop color
    $description: Opt-in. Reacts globally to Rhythm Doctor's DesktopColor events when the "Rhythm Doctor Desktop Enhancements" mod is active.
  - mode: transform
    $name: Reaction mode
    $description: Transform shifts/tints each indicator's existing color to match the wallpaper mode; Direct blends all indicators toward DesktopColor RGB.
    $options:
    - transform: Transform existing indicator color
    - direct: Direct DesktopColor blend
  - strength: 100
    $name: Sync strength (%)
    $description: How strongly Rhythm Doctor's DesktopColor affects taskbar indicators. 0 = off, 100 = full effect.
  - perIndicatorHueSpread: 0
    $name: Per-indicator hue spread (degrees)
    $description: Opt-in. Adds a unique deterministic hue offset to each taskbar button (including separate windows of the same app) while Rhythm Doctor DesktopColor is active. 0 = off, 180 = wide contrast, 360 = full rainbow spread.

- usability:
  - refreshOnSettingsChange: true
    $name: Refresh taskbar after changing settings
    $description: Invalidates Explorer taskbar windows so new settings appear without waiting for a hover/repaint.
  - logEverySubstitution: false
    $name: Verbose color logging
    $description: Log every substituted color. Keep off for normal use.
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

//
// Hardened / compatibility-oriented build.
//
// Design change from v0.6:
// ------------------------
// v0.6 successfully restored the colors, but it still rediscovered and called
// ExplorerPatcher's private indicator renderer itself. That meant knowing
// BUTTONRENDERINFO geometry, task-list mode fields, renderer resources, and the
// private renderer's ABI.
//
// v0.7/v0.8 remove all of those dependencies.
//
// Instead, v0.7 lets CTaskBtnGroup::_DrawBar run its complete native code. The
// one thing it hooks is the small color-transform helper that _DrawBar itself
// calls in the ordinary running-indicator path. When that exact call site is
// reached, the hook substitutes ExplorerPatcher's icon-derived hot-track color
// for the default source color. ExplorerPatcher then performs its own theme
// transformation and its own indicator rendering exactly as normal.
//
// Benefits:
//   * no BUTTONRENDERINFO field offsets
//   * no BUTTONRENDERINFOSTATES field offsets
//   * no task-list mode/flag offsets
//   * no private renderer signature
//   * no private drawing-resource offset
//   * progress/attention/special states remain native automatically because
//     those branches don't make the ordinary color-transform call
//   * horizontal/vertical geometry stays entirely inside ExplorerPatcher
//
// The transform hook is restricted by the exact return address of the direct
// call inside _DrawBar, so other users of the same helper are left untouched.
//
// ABI support:
//   Legacy:
//     CTaskBtnGroup::_DrawBar(HDC, BUTTONRENDERINFO const&,
//                             BUTTONRENDERINFOSTATES const&, ITaskItem*)
//
//   Modern (confirmed in ep_taskbar.ge.dll):
//     CTaskBtnGroup::_DrawBar(HDC, BUTTONRENDERINFO const&,
//                             BUTTONRENDERINFOSTATES const&)
//
// For the modern ABI, _GetStatesFromRenderInfo is used only to associate the
// ITaskItem* with its renderInfo pointer. A small per-thread ring avoids relying
// on "the last item" if several buttons are prepared before drawing.
//
// Safety / future compatibility:
//   * any x64 module named ep_taskbar.*.dll is considered
//   * exact ABI profiles for the packaged rs2/fe/ni/co/ge modules are keyed
//     by CodeView GUID, PDB age, PE timestamp, and image size
//   * an unknown module falls back to export and instruction discovery
//   * required exported C++ methods/vtables must exist
//   * private member offsets are discovered from the exported constructor
//   * the transform call site is discovered from _DrawBar and must be unique
//   * CTaskBtnGroup and CTaskListWnd objects are checked against exported
//     vtables before private EP methods are called
//   * ITaskGroup/ITaskItem virtual slots are discovered from EP's own exported
//     implementations and checked before the lazy color getter is entered
//   * an unknown layout fails closed: native monochrome indicators remain
//
// This source intentionally targets x86-64 only. ExplorerPatcher also supports
// ARM64, but its machine-code patterns are different and require a separate
// backend.
//
// Backends:
//   * ExplorerPatcher ep_taskbar.*.dll: hardened v0.8 transform-call backend.
//   * Native x64 classic taskbar: Windows 10 10240-17763, 18362-19045,
//     Server 2022/20348, and Windows 11 22000-22631 (UndockingDisabled).
//     Symbols are resolved offline from the loaded explorer.exe PE image
//     first, falling back to public PDB symbols only if needed, with guarded
//     ABI and call-site checks.
// ExplorerPatcher takes priority if present. Unknown native builds fail closed.

#ifndef NOMINMAX
#define NOMINMAX
#endif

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

#include <commctrl.h>
#include <tlhelp32.h>
#include <algorithm>
#include <cstdlib>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <cwchar>
#include <cwctype>
#include <string>
#include <windhawk_api.h>

wh_common::HookDrainState g_hookDrain;

namespace {

using DrawBarOld_t = void(__fastcall*)(
    void* pThis,
    HDC hdc,
    const void* renderInfo,
    const void* renderInfoStates,
    void* taskItem);

using DrawBarNew_t = void(__fastcall*)(
    void* pThis,
    HDC hdc,
    const void* renderInfo,
    const void* renderInfoStates);

using GetStatesFromRenderInfo_t = void(__fastcall*)(
    void* pThis,
    const void* renderInfo,
    bool unknownBool,
    void* taskItem,
    void* renderInfoStates);

using GetGroup_t = void* (__fastcall*)(
    void* taskBtnGroupInterfaceThis);

using GetHotTrackColor_t = HRESULT(__fastcall*)(
    void* taskListWnd,
    void* taskGroup,
    void* taskItem,
    DWORD* color);

// _DrawBar's ordinary running-indicator path calls this helper with:
//
//   ECX = source color (EP uses 0x00RRGGBB for icon-derived colors)
//   EDX = theme-dependent parameter
//   R8D = theme-dependent parameter
//   EAX = transformed ARGB
//
// v0.8 changes only ECX at the exact _DrawBar call site.
using TransformIndicatorColor_t = DWORD(__fastcall*)(
    DWORD sourceColor,
    DWORD parameter1,
    DWORD parameter2);

using LoadLibraryExW_t = HMODULE(WINAPI*)(
    LPCWSTR lpLibFileName,
    HANDLE hFile,
    DWORD dwFlags);

enum class ColorSource {
    Icon,
    Fixed,
    Native,
};

enum class FallbackMode {
    Native,
    Fixed,
};

enum class ColorProfile {
    Faithful,
    Subtle,
    Vivid,
    Pastel,
    Neon,
    Dark,
    Grayscale,
    Custom,
};

enum class RhythmDoctorSyncMode {
    Transform,
    Direct,
};

struct Settings {
    ColorSource source = ColorSource::Icon;
    int strength = 100;
    FallbackMode fallback = FallbackMode::Native;
    DWORD fixedColor = 0x004CC2FF;

    ColorProfile profile = ColorProfile::Faithful;
    int hueShift = 0;
    int saturation = 100;
    int brightness = 100;
    int contrast = 100;
    int minSaturation = 0;
    int maxSaturation = 100;
    int minBrightness = 0;
    int maxBrightness = 100;
    bool invert = false;

    int filterMinRawSaturation = 0;
    int filterMinRawBrightness = 0;
    int filterMaxRawBrightness = 100;

    int tintAmount = 0;
    DWORD tintColor = 0x00FFFFFF;

    bool paletteEnabled = false;
    DWORD palette[32] = {};
    int paletteCount = 0;
    int paletteStrength = 100;

    bool finalOutputEnabled = false;
    int finalHueShift = 0;
    int finalSaturation = 100;
    int finalBrightness = 100;
    int finalContrast = 100;
    int finalOpacity = 100;

    bool rhythmDoctorSyncEnabled = false;
    RhythmDoctorSyncMode rhythmDoctorSyncMode = RhythmDoctorSyncMode::Transform;
    int rhythmDoctorSyncStrength = 100;
    int rhythmDoctorSyncHueSpread = 0;

    bool refreshOnSettingsChange = true;
    bool logEverySubstitution = false;
};

SRWLOCK g_settingsLock = SRWLOCK_INIT;
Settings g_settings;

struct RgbColor {
    double r;
    double g;
    double b;
};

struct HslColor {
    double h;
    double s;
    double l;
};

double Clamp01(double value) {
    return std::clamp(value, 0.0, 1.0);
}

int ClampSetting(
    int value,
    int minimum,
    int maximum) {

    return std::clamp(value, minimum, maximum);
}

RgbColor SourceColorToRgb(DWORD color) {
    return {
        ((color >> 16) & 0xFF) / 255.0,
        ((color >> 8) & 0xFF) / 255.0,
        (color & 0xFF) / 255.0,
    };
}

DWORD RgbToSourceColor(
    const RgbColor& color) {

    const BYTE r = static_cast<BYTE>(
        std::lround(Clamp01(color.r) * 255.0));
    const BYTE g = static_cast<BYTE>(
        std::lround(Clamp01(color.g) * 255.0));
    const BYTE b = static_cast<BYTE>(
        std::lround(Clamp01(color.b) * 255.0));

    return (static_cast<DWORD>(r) << 16) |
           (static_cast<DWORD>(g) << 8) |
           static_cast<DWORD>(b);
}

RgbColor ArgbToRgb(DWORD color) {
    return {
        ((color >> 16) & 0xFF) / 255.0,
        ((color >> 8) & 0xFF) / 255.0,
        (color & 0xFF) / 255.0,
    };
}

DWORD RgbToArgb(
    const RgbColor& color,
    BYTE alpha) {

    const DWORD r = static_cast<DWORD>(
        std::lround(Clamp01(color.r) * 255.0));
    const DWORD g = static_cast<DWORD>(
        std::lround(Clamp01(color.g) * 255.0));
    const DWORD b = static_cast<DWORD>(
        std::lround(Clamp01(color.b) * 255.0));

    return (static_cast<DWORD>(alpha) << 24) |
           (r << 16) |
           (g << 8) |
           b;
}

HslColor RgbToHsl(
    const RgbColor& color) {

    const double maximum =
        std::max({color.r, color.g, color.b});
    const double minimum =
        std::min({color.r, color.g, color.b});
    const double delta = maximum - minimum;

    HslColor result = {};
    result.l = (maximum + minimum) / 2.0;

    if (delta <= 1e-9) {
        result.h = 0.0;
        result.s = 0.0;
        return result;
    }

    result.s =
        result.l > 0.5
            ? delta / (2.0 - maximum - minimum)
            : delta / (maximum + minimum);

    if (maximum == color.r) {
        result.h =
            (color.g - color.b) / delta +
            (color.g < color.b ? 6.0 : 0.0);
    } else if (maximum == color.g) {
        result.h =
            (color.b - color.r) / delta + 2.0;
    } else {
        result.h =
            (color.r - color.g) / delta + 4.0;
    }

    result.h /= 6.0;
    return result;
}

double HueToRgb(
    double p,
    double q,
    double t) {

    if (t < 0.0) {
        t += 1.0;
    }

    if (t > 1.0) {
        t -= 1.0;
    }

    if (t < 1.0 / 6.0) {
        return p + (q - p) * 6.0 * t;
    }

    if (t < 1.0 / 2.0) {
        return q;
    }

    if (t < 2.0 / 3.0) {
        return p +
            (q - p) *
                (2.0 / 3.0 - t) *
                6.0;
    }

    return p;
}

RgbColor HslToRgb(
    const HslColor& color) {

    if (color.s <= 1e-9) {
        return {
            color.l,
            color.l,
            color.l,
        };
    }

    const double q =
        color.l < 0.5
            ? color.l * (1.0 + color.s)
            : color.l +
                  color.s -
                  color.l * color.s;
    const double p =
        2.0 * color.l - q;

    return {
        HueToRgb(p, q, color.h + 1.0 / 3.0),
        HueToRgb(p, q, color.h),
        HueToRgb(p, q, color.h - 1.0 / 3.0),
    };
}

RgbColor BlendRgb(
    const RgbColor& first,
    const RgbColor& second,
    double secondAmount) {

    const double t = Clamp01(secondAmount);
    const double a = 1.0 - t;

    return {
        first.r * a + second.r * t,
        first.g * a + second.g * t,
        first.b * a + second.b * t,
    };
}

double HsvSaturation(
    const RgbColor& color) {

    const double maximum =
        std::max({color.r, color.g, color.b});
    const double minimum =
        std::min({color.r, color.g, color.b});

    if (maximum <= 1e-9) {
        return 0.0;
    }

    return (maximum - minimum) / maximum;
}

double HsvBrightness(
    const RgbColor& color) {

    return std::max({
        color.r,
        color.g,
        color.b,
    });
}

RgbColor ApplyHueSaturation(
    RgbColor color,
    int hueShiftDegrees,
    int saturationPercent) {

    HslColor hsl = RgbToHsl(color);

    hsl.h = std::fmod(
        hsl.h +
            hueShiftDegrees / 360.0,
        1.0);

    if (hsl.h < 0.0) {
        hsl.h += 1.0;
    }

    hsl.s = Clamp01(
        hsl.s *
        (saturationPercent / 100.0));

    return HslToRgb(hsl);
}

RgbColor ApplyBrightnessContrast(
    RgbColor color,
    int brightnessPercent,
    int contrastPercent) {

    const double brightness =
        brightnessPercent / 100.0;
    const double contrast =
        contrastPercent / 100.0;

    auto adjust = [&](double channel) {
        channel =
            (channel - 0.5) *
                contrast +
            0.5;
        channel *= brightness;
        return Clamp01(channel);
    };

    color.r = adjust(color.r);
    color.g = adjust(color.g);
    color.b = adjust(color.b);

    return color;
}

RgbColor ClampSaturation(
    RgbColor color,
    int minimumPercent,
    int maximumPercent) {

    HslColor hsl = RgbToHsl(color);

    const double minimum =
        minimumPercent / 100.0;
    const double maximum =
        maximumPercent / 100.0;

    hsl.s = std::clamp(
        hsl.s,
        minimum,
        maximum);

    return HslToRgb(hsl);
}

RgbColor ClampBrightness(
    RgbColor color,
    int minimumPercent,
    int maximumPercent) {

    const double current =
        HsvBrightness(color);
    const double minimum =
        minimumPercent / 100.0;
    const double maximum =
        maximumPercent / 100.0;
    const double target =
        std::clamp(
            current,
            minimum,
            maximum);

    if (current <= 1e-9) {
        if (target > 0.0) {
            return {
                target,
                target,
                target,
            };
        }

        return color;
    }

    const double scale = target / current;

    color.r = Clamp01(color.r * scale);
    color.g = Clamp01(color.g * scale);
    color.b = Clamp01(color.b * scale);

    return color;
}

void GetProfileAdjustments(
    const Settings& settings,
    int* hue,
    int* saturation,
    int* brightness,
    int* contrast) {

    *hue = 0;
    *saturation = 100;
    *brightness = 100;
    *contrast = 100;

    switch (settings.profile) {
        case ColorProfile::Faithful:
            break;

        case ColorProfile::Subtle:
            *saturation = 80;
            *contrast = 90;
            break;

        case ColorProfile::Vivid:
            *saturation = 135;
            *brightness = 105;
            *contrast = 110;
            break;

        case ColorProfile::Pastel:
            *saturation = 70;
            *brightness = 120;
            *contrast = 80;
            break;

        case ColorProfile::Neon:
            *saturation = 175;
            *brightness = 115;
            *contrast = 125;
            break;

        case ColorProfile::Dark:
            *saturation = 110;
            *brightness = 75;
            *contrast = 110;
            break;

        case ColorProfile::Grayscale:
            *saturation = 0;
            break;

        case ColorProfile::Custom:
            *hue = settings.hueShift;
            *saturation = settings.saturation;
            *brightness = settings.brightness;
            *contrast = settings.contrast;
            break;
    }
}

RgbColor ProcessIconColor(
    RgbColor color,
    const Settings& settings) {

    int hue = 0;
    int saturation = 100;
    int brightness = 100;
    int contrast = 100;

    GetProfileAdjustments(
        settings,
        &hue,
        &saturation,
        &brightness,
        &contrast);

    color = ApplyHueSaturation(
        color,
        hue,
        saturation);

    color = ApplyBrightnessContrast(
        color,
        brightness,
        contrast);

    color = ClampSaturation(
        color,
        settings.minSaturation,
        settings.maxSaturation);

    color = ClampBrightness(
        color,
        settings.minBrightness,
        settings.maxBrightness);

    if (settings.invert) {
        color.r = 1.0 - color.r;
        color.g = 1.0 - color.g;
        color.b = 1.0 - color.b;
    }

    return color;
}

RgbColor ApplyTintAndPalette(
    RgbColor color,
    const Settings& settings) {

    if (settings.tintAmount > 0) {
        color = BlendRgb(
            color,
            SourceColorToRgb(
                settings.tintColor),
            settings.tintAmount / 100.0);
    }

    if (settings.paletteEnabled &&
        settings.paletteCount > 0 &&
        settings.paletteStrength > 0) {

        int nearestIndex = 0;
        double nearestDistance =
            1.0e100;

        for (int i = 0;
             i < settings.paletteCount;
             ++i) {

            const RgbColor candidate =
                SourceColorToRgb(
                    settings.palette[i]);

            const double dr =
                color.r - candidate.r;
            const double dg =
                color.g - candidate.g;
            const double db =
                color.b - candidate.b;

            // Cheap perceptual weighting. The palette operation is optional
            // and happens only on taskbar repaints, so this is plenty precise.
            const double distance =
                dr * dr * 0.299 +
                dg * dg * 0.587 +
                db * db * 0.114;

            if (distance < nearestDistance) {
                nearestDistance = distance;
                nearestIndex = i;
            }
        }

        color = BlendRgb(
            color,
            SourceColorToRgb(
                settings.palette[
                    nearestIndex]),
            settings.paletteStrength /
                100.0);
    }

    return color;
}

DWORD ApplyFinalOutputAdjustments(
    DWORD transformed,
    const Settings& settings) {

    if (!settings.finalOutputEnabled) {
        return transformed;
    }

    RgbColor color =
        ArgbToRgb(transformed);

    color = ApplyHueSaturation(
        color,
        settings.finalHueShift,
        settings.finalSaturation);

    color = ApplyBrightnessContrast(
        color,
        settings.finalBrightness,
        settings.finalContrast);

    const BYTE originalAlpha =
        static_cast<BYTE>(
            (transformed >> 24) & 0xFF);

    const BYTE adjustedAlpha =
        static_cast<BYTE>(
            std::lround(
                originalAlpha *
                (settings.finalOpacity /
                 100.0)));

    return RgbToArgb(
        color,
        adjustedAlpha);
}

std::wstring GetStringSettingCopy(
    PCWSTR name) {

    PCWSTR value =
        Wh_GetStringSetting(name);

    std::wstring result =
        value ? value : L"";

    if (value) {
        Wh_FreeStringSetting(value);
    }

    return result;
}

bool EqualsI(
    const std::wstring& value,
    PCWSTR expected) {

    return _wcsicmp(
               value.c_str(),
               expected) == 0;
}

bool ParseHexColor(
    std::wstring text,
    DWORD* colorOut) {

    if (!colorOut) {
        return false;
    }

    text.erase(
        std::remove_if(
            text.begin(),
            text.end(),
            [](wchar_t ch) {
                return !!iswspace(ch);
            }),
        text.end());

    if (!text.empty() &&
        text.front() == L'#') {
        text.erase(text.begin());
    } else if (text.size() >= 2 &&
               text[0] == L'0' &&
               (text[1] == L'x' ||
                text[1] == L'X')) {
        text.erase(0, 2);
    }

    if (text.size() != 6) {
        return false;
    }

    wchar_t* end = nullptr;
    const unsigned long value =
        wcstoul(
            text.c_str(),
            &end,
            16);

    if (!end ||
        *end != L'\0') {
        return false;
    }

    const BYTE r =
        static_cast<BYTE>(
            (value >> 16) & 0xFF);
    const BYTE g =
        static_cast<BYTE>(
            (value >> 8) & 0xFF);
    const BYTE b =
        static_cast<BYTE>(
            value & 0xFF);

    *colorOut =
        (static_cast<DWORD>(r) << 16) |
        (static_cast<DWORD>(g) << 8) |
        static_cast<DWORD>(b);
    return true;
}

void ParsePalette(
    const std::wstring& text,
    Settings* settings) {

    settings->paletteCount = 0;

    std::wstring token;

    auto flushToken = [&]() {
        if (token.empty() ||
            settings->paletteCount >= 32) {
            token.clear();
            return;
        }

        DWORD color = 0;

        if (ParseHexColor(
                token,
                &color)) {
            settings->palette[
                settings->paletteCount++] =
                    color;
        }

        token.clear();
    };

    for (wchar_t ch : text) {
        if (ch == L',' ||
            ch == L';' ||
            iswspace(ch)) {
            flushToken();
        } else {
            token.push_back(ch);
        }
    }

    flushToken();
}

Settings LoadSettingsSnapshot() {
    Settings settings;

    const std::wstring source =
        GetStringSettingCopy(
            L"behavior.source");

    const std::wstring profile =
        GetStringSettingCopy(
            L"iconProcessing.profile");

    // When replacing an older local-mod source, Windhawk can briefly expose
    // no values for settings that didn't exist in the previous schema.
    // Treat missing primary comboboxes as "use all built-in defaults" rather
    // than turning numeric defaults into zeroes.
    if (source.empty() ||
        profile.empty()) {
        return settings;
    }

    if (EqualsI(source, L"fixed")) {
        settings.source =
            ColorSource::Fixed;
    } else if (EqualsI(
                   source,
                   L"native")) {
        settings.source =
            ColorSource::Native;
    } else {
        settings.source =
            ColorSource::Icon;
    }

    settings.strength =
        ClampSetting(
            Wh_GetIntSetting(
                L"behavior.strength"),
            0,
            100);

    const std::wstring fallback =
        GetStringSettingCopy(
            L"behavior.fallback");

    settings.fallback =
        EqualsI(fallback, L"fixed")
            ? FallbackMode::Fixed
            : FallbackMode::Native;

    DWORD parsedColor = 0;

    if (ParseHexColor(
            GetStringSettingCopy(
                L"behavior.fixedColor"),
            &parsedColor)) {
        settings.fixedColor =
            parsedColor;
    }

    if (EqualsI(profile, L"subtle")) {
        settings.profile =
            ColorProfile::Subtle;
    } else if (EqualsI(
                   profile,
                   L"vivid")) {
        settings.profile =
            ColorProfile::Vivid;
    } else if (EqualsI(
                   profile,
                   L"pastel")) {
        settings.profile =
            ColorProfile::Pastel;
    } else if (EqualsI(
                   profile,
                   L"neon")) {
        settings.profile =
            ColorProfile::Neon;
    } else if (EqualsI(
                   profile,
                   L"dark")) {
        settings.profile =
            ColorProfile::Dark;
    } else if (EqualsI(
                   profile,
                   L"grayscale")) {
        settings.profile =
            ColorProfile::Grayscale;
    } else if (EqualsI(
                   profile,
                   L"custom")) {
        settings.profile =
            ColorProfile::Custom;
    } else {
        settings.profile =
            ColorProfile::Faithful;
    }

    settings.hueShift =
        ClampSetting(
            Wh_GetIntSetting(
                L"iconProcessing.hueShift"),
            -180,
            180);

    settings.saturation =
        ClampSetting(
            Wh_GetIntSetting(
                L"iconProcessing.saturation"),
            0,
            300);

    settings.brightness =
        ClampSetting(
            Wh_GetIntSetting(
                L"iconProcessing.brightness"),
            0,
            300);

    settings.contrast =
        ClampSetting(
            Wh_GetIntSetting(
                L"iconProcessing.contrast"),
            0,
            300);

    settings.minSaturation =
        ClampSetting(
            Wh_GetIntSetting(
                L"iconProcessing.minSaturation"),
            0,
            100);

    settings.maxSaturation =
        ClampSetting(
            Wh_GetIntSetting(
                L"iconProcessing.maxSaturation"),
            0,
            100);

    if (settings.minSaturation >
        settings.maxSaturation) {
        std::swap(
            settings.minSaturation,
            settings.maxSaturation);
    }

    settings.minBrightness =
        ClampSetting(
            Wh_GetIntSetting(
                L"iconProcessing.minBrightness"),
            0,
            100);

    settings.maxBrightness =
        ClampSetting(
            Wh_GetIntSetting(
                L"iconProcessing.maxBrightness"),
            0,
            100);

    if (settings.minBrightness >
        settings.maxBrightness) {
        std::swap(
            settings.minBrightness,
            settings.maxBrightness);
    }

    settings.invert =
        Wh_GetIntSetting(
            L"iconProcessing.invert") != 0;

    settings.filterMinRawSaturation =
        ClampSetting(
            Wh_GetIntSetting(
                L"filter.minRawSaturation"),
            0,
            100);

    settings.filterMinRawBrightness =
        ClampSetting(
            Wh_GetIntSetting(
                L"filter.minRawBrightness"),
            0,
            100);

    settings.filterMaxRawBrightness =
        ClampSetting(
            Wh_GetIntSetting(
                L"filter.maxRawBrightness"),
            0,
            100);

    if (settings.filterMinRawBrightness >
        settings.filterMaxRawBrightness) {
        std::swap(
            settings.filterMinRawBrightness,
            settings.filterMaxRawBrightness);
    }

    settings.tintAmount =
        ClampSetting(
            Wh_GetIntSetting(
                L"tint.amount"),
            0,
            100);

    if (ParseHexColor(
            GetStringSettingCopy(
                L"tint.color"),
            &parsedColor)) {
        settings.tintColor =
            parsedColor;
    }

    settings.paletteEnabled =
        Wh_GetIntSetting(
            L"palette.enabled") != 0;

    settings.paletteStrength =
        ClampSetting(
            Wh_GetIntSetting(
                L"palette.strength"),
            0,
            100);

    ParsePalette(
        GetStringSettingCopy(
            L"palette.colors"),
        &settings);

    settings.finalOutputEnabled =
        Wh_GetIntSetting(
            L"finalOutput.enabled") != 0;

    settings.finalHueShift =
        ClampSetting(
            Wh_GetIntSetting(
                L"finalOutput.hueShift"),
            -180,
            180);

    settings.finalSaturation =
        ClampSetting(
            Wh_GetIntSetting(
                L"finalOutput.saturation"),
            0,
            300);

    settings.finalBrightness =
        ClampSetting(
            Wh_GetIntSetting(
                L"finalOutput.brightness"),
            0,
            300);

    settings.finalContrast =
        ClampSetting(
            Wh_GetIntSetting(
                L"finalOutput.contrast"),
            0,
            300);

    settings.finalOpacity =
        ClampSetting(
            Wh_GetIntSetting(
                L"finalOutput.opacity"),
            0,
            100);

    settings.rhythmDoctorSyncEnabled =
        Wh_GetIntSetting(
            L"rhythmDoctorSync.enabled") != 0;

    {
        const std::wstring rdMode =
            GetStringSettingCopy(
                L"rhythmDoctorSync.mode");
        if (_wcsicmp(rdMode.c_str(), L"direct") == 0) {
            settings.rhythmDoctorSyncMode =
                RhythmDoctorSyncMode::Direct;
        } else {
            settings.rhythmDoctorSyncMode =
                RhythmDoctorSyncMode::Transform;
        }
    }

    settings.rhythmDoctorSyncStrength =
        ClampSetting(
            Wh_GetIntSetting(
                L"rhythmDoctorSync.strength"),
            0,
            100);

    settings.rhythmDoctorSyncHueSpread =
        ClampSetting(
            Wh_GetIntSetting(
                L"rhythmDoctorSync.perIndicatorHueSpread"),
            0,
            360);

    settings.refreshOnSettingsChange =
        Wh_GetIntSetting(
            L"usability.refreshOnSettingsChange") != 0;

    settings.logEverySubstitution =
        Wh_GetIntSetting(
            L"usability.logEverySubstitution") != 0;

    return settings;
}

void LoadSettings() {
    Settings settings =
        LoadSettingsSnapshot();

    AcquireSRWLockExclusive(
        &g_settingsLock);
    g_settings = settings;
    ReleaseSRWLockExclusive(
        &g_settingsLock);

    ModLog(
        L"Settings loaded: source=%d strength=%d "
        L"profile=%d palette=%d/%d final=%d rdSync=%d/%d/%d/%d.",
        static_cast<int>(settings.source),
        settings.strength,
        static_cast<int>(settings.profile),
        settings.paletteEnabled,
        settings.paletteCount,
        settings.finalOutputEnabled,
        settings.rhythmDoctorSyncEnabled,
        static_cast<int>(settings.rhythmDoctorSyncMode),
        settings.rhythmDoctorSyncStrength,
        settings.rhythmDoctorSyncHueSpread);
}

Settings GetSettingsCopy() {
    Settings settings;

    AcquireSRWLockShared(
        &g_settingsLock);
    settings = g_settings;
    ReleaseSRWLockShared(
        &g_settingsLock);

    return settings;
}

BOOL CALLBACK RefreshTaskbarWindowProc(
    HWND hwnd,
    LPARAM) {

    wchar_t className[128] = {};

    if (!GetClassNameW(
            hwnd,
            className,
            ARRAYSIZE(className))) {
        return TRUE;
    }

    if (_wcsicmp(
            className,
            L"Shell_TrayWnd") == 0 ||
        _wcsicmp(
            className,
            L"Shell_SecondaryTrayWnd") == 0) {

        RedrawWindow(
            hwnd,
            nullptr,
            nullptr,
            RDW_INVALIDATE |
                RDW_ALLCHILDREN);
    }

    return TRUE;
}

void RefreshTaskbars() {
    EnumWindows(
        RefreshTaskbarWindowProc,
        0);
}

namespace RhythmDoctorSync {

constexpr uint32_t kIpcMagic = 0x52445750u;  // 'RDWP'
constexpr uint32_t kIpcVersion = 1u;
constexpr wchar_t kIpcMappingName[] =
    L"Local\\RhythmDoctorDesktopEnhancements_WallpaperIPC_v1";
constexpr wchar_t kTaskbarSyncEventName[] =
    L"Local\\RhythmDoctorDesktopEnhancements_TaskbarSync_v1";
constexpr ULONGLONG kStaleTimeoutMs = 4000;
constexpr DWORD kMinRefreshIntervalMs = 33;  // ~30 FPS cap for smooth taskbar repaints

struct WallpaperIpcState {
    uint32_t magic;
    uint32_t version;
    volatile LONG explorerReady;
    DWORD explorerPid;
    uint64_t explorerWorkerHwnd;

    // Seqlock: odd = writer in progress, even = stable snapshot
    volatile LONG seq;
    DWORD ownerPid;
    ULONGLONG lastTickMs;
    int32_t active;
    int32_t mode;          // 0 = hue, 1 = tint, 2 = overlay
    int32_t intensityPct;  // 0..100
    float r;
    float g;
    float b;
    float baseR;
    float baseG;
    float baseB;
};

struct ActiveColorState {
    bool active = false;
    int mode = 0;  // 0 = hue, 1 = tint, 2 = overlay
    RgbColor target = {0.0, 0.0, 0.0};
    RgbColor base = {0.514, 0.306, 0.592};
};

SRWLOCK g_lifecycleLock = SRWLOCK_INIT;
SRWLOCK g_stateLock = SRWLOCK_INIT;
std::atomic<bool> g_isActive{false};
ActiveColorState g_cachedState;
HANDLE g_stopEvent = nullptr;
HANDLE g_syncEvent = nullptr;
HANDLE g_thread = nullptr;

bool IsProcessAlive(DWORD pid) {
    if (pid == 0) {
        return false;
    }
    HANDLE hProc = OpenProcess(
        PROCESS_QUERY_LIMITED_INFORMATION,
        FALSE,
        pid);
    if (!hProc) {
        // ERROR_ACCESS_DENIED means the process exists with higher privilege.
        return GetLastError() == ERROR_ACCESS_DENIED;
    }
    DWORD exitCode = 0;
    const bool alive =
        GetExitCodeProcess(hProc, &exitCode) &&
        exitCode == STILL_ACTIVE;
    CloseHandle(hProc);
    return alive;
}

bool ReadIpcSnapshot(
    const WallpaperIpcState* view,
    WallpaperIpcState* out) {
    if (!view || !out) {
        return false;
    }
    for (int attempt = 0; attempt < 8; ++attempt) {
        // Pure read-only acquire load: never use InterlockedCompareExchange
        // (lock cmpxchg writes to memory and faults 0xC0000005 on FILE_MAP_READ).
        const LONG s1 = __atomic_load_n(&view->seq, __ATOMIC_ACQUIRE);
        if ((s1 & 1) != 0) {
            YieldProcessor();
            continue;
        }
        std::atomic_thread_fence(std::memory_order_acquire);
        *out = *view;
        std::atomic_thread_fence(std::memory_order_acquire);
        const LONG s2 = __atomic_load_n(&view->seq, __ATOMIC_ACQUIRE);
        if (s1 == s2) {
            return true;
        }
    }
    return false;
}

void PublishCachedState(const ActiveColorState& next) {
    AcquireSRWLockExclusive(&g_stateLock);
    g_cachedState = next;
    ReleaseSRWLockExclusive(&g_stateLock);
    g_isActive.store(next.active, std::memory_order_release);
}

bool GetActiveColorState(ActiveColorState* out) {
    if (!out || !g_isActive.load(std::memory_order_acquire)) {
        return false;
    }
    AcquireSRWLockShared(&g_stateLock);
    *out = g_cachedState;
    ReleaseSRWLockShared(&g_stateLock);
    return out->active;
}

DWORD WINAPI SyncThreadProc(LPVOID) {
    HANDLE mapping = nullptr;
    const WallpaperIpcState* view = nullptr;

    auto closeMapping = [&]() {
        if (view) {
            UnmapViewOfFile(view);
            view = nullptr;
        }
        if (mapping) {
            CloseHandle(mapping);
            mapping = nullptr;
        }
    };

    auto ensureMapping = [&]() -> bool {
        if (view) {
            return true;
        }
        mapping = OpenFileMappingW(
            FILE_MAP_READ,
            FALSE,
            kIpcMappingName);
        if (!mapping) {
            return false;
        }
        view = static_cast<const WallpaperIpcState*>(
            MapViewOfFile(
                mapping,
                FILE_MAP_READ,
                0,
                0,
                sizeof(WallpaperIpcState)));
        if (!view) {
            CloseHandle(mapping);
            mapping = nullptr;
            return false;
        }
        return true;
    };

    bool wasActive = false;
    bool pendingRefresh = false;
    ULONGLONG lastRefreshMs = 0;
    DWORD lastCheckedPid = 0;
    ULONGLONG lastPidCheckMs = 0;
    bool lastPidAlive = false;
    RgbColor lastTarget = {0.0, 0.0, 0.0};
    int lastMode = -1;

    HANDLE waitHandles[2] = {g_stopEvent, g_syncEvent};

    for (;;) {
        DWORD timeoutMs = INFINITE;
        if (pendingRefresh) {
            const ULONGLONG nowMs = GetTickCount64();
            const ULONGLONG elapsed = nowMs - lastRefreshMs;
            timeoutMs = elapsed >= kMinRefreshIntervalMs
                            ? 0
                            : static_cast<DWORD>(kMinRefreshIntervalMs - elapsed);
        } else if (wasActive) {
            timeoutMs = 500;
        }

        const DWORD waitRes = WaitForMultipleObjects(
            2,
            waitHandles,
            FALSE,
            timeoutMs);
        if (waitRes == WAIT_OBJECT_0) {
            break;
        }

        ActiveColorState next{};
        bool validActive = false;

        if (ensureMapping()) {
            WallpaperIpcState st{};
            if (ReadIpcSnapshot(view, &st) &&
                st.magic == kIpcMagic &&
                st.version == kIpcVersion &&
                st.active != 0 &&
                st.ownerPid != 0) {
                const ULONGLONG nowMs = GetTickCount64();
                const bool fresh =
                    nowMs >= st.lastTickMs &&
                    (nowMs - st.lastTickMs) <= kStaleTimeoutMs;
                if (fresh) {
                    if (st.ownerPid != lastCheckedPid ||
                        (nowMs - lastPidCheckMs) >= 500) {
                        lastCheckedPid = st.ownerPid;
                        lastPidCheckMs = nowMs;
                        lastPidAlive = IsProcessAlive(st.ownerPid);
                    }
                    if (lastPidAlive) {
                        validActive = true;
                        next.active = true;
                        next.mode = st.mode;
                        next.target = {
                            Clamp01(static_cast<double>(st.r)),
                            Clamp01(static_cast<double>(st.g)),
                            Clamp01(static_cast<double>(st.b)),
                        };
                        next.base = {
                            Clamp01(static_cast<double>(st.baseR)),
                            Clamp01(static_cast<double>(st.baseG)),
                            Clamp01(static_cast<double>(st.baseB)),
                        };
                    }
                }
            }
        }

        if (!validActive) {
            if (wasActive) {
                wasActive = false;
                pendingRefresh = false;
                lastCheckedPid = 0;
                lastPidAlive = false;
                lastMode = -1;
                PublishCachedState(ActiveColorState{});
                closeMapping();
                RefreshTaskbars();
                lastRefreshMs = GetTickCount64();
            } else {
                closeMapping();
            }
            continue;
        }

        const double dr = next.target.r - lastTarget.r;
        const double dg = next.target.g - lastTarget.g;
        const double db = next.target.b - lastTarget.b;
        const bool colorChanged =
            !wasActive ||
            next.mode != lastMode ||
            (dr * dr + dg * dg + db * db) > (0.002 * 0.002);

        PublishCachedState(next);

        const bool risingEdge = !wasActive;
        wasActive = true;
        lastTarget = next.target;
        lastMode = next.mode;

        const ULONGLONG nowMs = GetTickCount64();
        if (risingEdge ||
            ((colorChanged || pendingRefresh) &&
             (nowMs - lastRefreshMs) >= kMinRefreshIntervalMs)) {
            RefreshTaskbars();
            lastRefreshMs = nowMs;
            pendingRefresh = false;
        } else if (colorChanged) {
            pendingRefresh = true;
        }
    }

    const bool needRestore = wasActive;
    PublishCachedState(ActiveColorState{});
    closeMapping();
    if (needRestore) {
        RefreshTaskbars();
    }
    return 0;
}

void StartLocked() {
    if (g_thread) {
        return;
    }
    g_stopEvent = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    g_syncEvent = CreateEventW(nullptr, FALSE, FALSE, kTaskbarSyncEventName);
    if (!g_stopEvent || !g_syncEvent) {
        if (g_stopEvent) {
            CloseHandle(g_stopEvent);
            g_stopEvent = nullptr;
        }
        if (g_syncEvent) {
            CloseHandle(g_syncEvent);
            g_syncEvent = nullptr;
        }
        ModLog(L"RhythmDoctorSync: failed to create sync events.");
        return;
    }

    g_thread = CreateThread(
        nullptr,
        0,
        SyncThreadProc,
        nullptr,
        0,
        nullptr);
    if (!g_thread) {
        CloseHandle(g_stopEvent);
        CloseHandle(g_syncEvent);
        g_stopEvent = nullptr;
        g_syncEvent = nullptr;
        ModLog(L"RhythmDoctorSync: failed to create listener thread.");
        return;
    }

    // Poke once in case Rhythm Doctor is already active when enabled.
    SetEvent(g_syncEvent);
    ModLog(L"RhythmDoctorSync: listener started.");
}

void StopLocked(const wchar_t* phase, bool allowRefresh) {
    HANDLE thread = g_thread;
    HANDLE stopEvent = g_stopEvent;
    HANDLE syncEvent = g_syncEvent;

    const bool wasActive = g_isActive.load(std::memory_order_acquire);
    PublishCachedState(ActiveColorState{});

    if (stopEvent) {
        SetEvent(stopEvent);
    }
    bool threadExited = true;
    if (thread) {
        if (!g_hookDrain.WaitWorkerOrPin(
                thread, 2000, L"RhythmDoctorSync listener",
                reinterpret_cast<const void*>(&SyncThreadProc))) {
            threadExited = false;
            ModLog(L"RhythmDoctorSync (%ls): listener stop timed out; module pinned.",
                   phase ? phase : L"uninit");
        }
        CloseHandle(thread);
    }
    g_thread = nullptr;
    g_stopEvent = nullptr;
    g_syncEvent = nullptr;
    if (threadExited) {
        if (syncEvent) {
            CloseHandle(syncEvent);
        }
        if (stopEvent) {
            CloseHandle(stopEvent);
        }
    }
    if (allowRefresh && wasActive) {
        RefreshTaskbars();
    }
}

void SyncWithSettings(bool enabled) {
    AcquireSRWLockExclusive(&g_lifecycleLock);
    if (enabled) {
        StartLocked();
    } else {
        StopLocked(L"SettingsChanged", true);
    }
    ReleaseSRWLockExclusive(&g_lifecycleLock);
}

void Shutdown(const wchar_t* phase) {
    AcquireSRWLockExclusive(&g_lifecycleLock);
    StopLocked(phase, false);
    ReleaseSRWLockExclusive(&g_lifecycleLock);
}

RgbColor ApplyColorSync(
    const RgbColor& input,
    const Settings& settings,
    uintptr_t indicatorKey,
    bool* appliedOut) {
    if (appliedOut) {
        *appliedOut = false;
    }
    if (!settings.rhythmDoctorSyncEnabled ||
        settings.rhythmDoctorSyncStrength <= 0) {
        return input;
    }

    ActiveColorState st{};
    if (!GetActiveColorState(&st)) {
        return input;
    }

    const double strength =
        Clamp01(settings.rhythmDoctorSyncStrength / 100.0);

    const double dr = st.target.r - st.base.r;
    const double dg = st.target.g - st.base.g;
    const double db = st.target.b - st.base.b;
    const double distFromBase =
        std::sqrt(dr * dr + dg * dg + db * db);
    const double t = Clamp01(distFromBase / 0.15);
    const double ramp = t * t * (3.0 - 2.0 * t);

    RgbColor result = input;
    if (settings.rhythmDoctorSyncMode ==
        RhythmDoctorSyncMode::Direct) {
        result = BlendRgb(
            input,
            st.target,
            strength * ramp);
    } else if (st.mode == 1) {
        // Tint normalized relative to defaultDesktopColor so base == identity.
        const double relR = std::clamp(
            st.target.r / std::max(0.08, st.base.r),
            0.0,
            2.0);
        const double relG = std::clamp(
            st.target.g / std::max(0.08, st.base.g),
            0.0,
            2.0);
        const double relB = std::clamp(
            st.target.b / std::max(0.08, st.base.b),
            0.0,
            2.0);
        const RgbColor tinted = {
            Clamp01(input.r * relR),
            Clamp01(input.g * relG),
            Clamp01(input.b * relB),
        };
        result = BlendRgb(input, tinted, strength);
    } else if (st.mode == 2) {
        // Overlay wash ramped smoothly from defaultDesktopColor.
        result = BlendRgb(
            input,
            st.target,
            0.60 * strength * ramp);
    } else {
        // Hue rotation + relative brightness shift (matches wallpaper hue mode).
        const HslColor targetHsl = RgbToHsl(st.target);
        const HslColor baseHsl = RgbToHsl(st.base);
        double deltaH = targetHsl.h - baseHsl.h;
        while (deltaH > 0.5) deltaH -= 1.0;
        while (deltaH < -0.5) deltaH += 1.0;

        const double satWeight =
            std::min(1.0, HsvSaturation(st.target) * 2.5);
        HslColor inHsl = RgbToHsl(input);
        inHsl.h += deltaH * satWeight * strength;
        while (inHsl.h < 0.0) inHsl.h += 1.0;
        while (inHsl.h >= 1.0) inHsl.h -= 1.0;

        auto lum = [](const RgbColor& c) {
            return 0.2126 * c.r + 0.7152 * c.g + 0.0722 * c.b;
        };
        const double baseLum = std::max(0.08, lum(st.base));
        const double targetLum = lum(st.target);
        const double lumRatio = std::clamp(
            targetLum / baseLum,
            0.35,
            1.8);
        inHsl.l = Clamp01(
            inHsl.l * (1.0 + (lumRatio - 1.0) * strength));
        result = HslToRgb(inHsl);
    }

    if (indicatorKey != 0 && settings.rhythmDoctorSyncHueSpread > 0) {
        // SplitMix64 hash of the taskbar button/item pointer (ignoring low
        // alignment bits) for a stable, evenly distributed per-button offset.
        uint64_t x = static_cast<uint64_t>(indicatorKey >> 4) +
                     0x9E3779B97F4A7C15ULL;
        x = (x ^ (x >> 30)) * 0xBF58476D1CE4E5B9ULL;
        x = (x ^ (x >> 27)) * 0x94D049BB133111EBULL;
        x = x ^ (x >> 31);
        const double centered =
            (static_cast<double>(x & 0xFFFFFFULL) /
             static_cast<double>(0x1000000ULL)) -
            0.5;
        const double spreadTurns =
            (static_cast<double>(settings.rhythmDoctorSyncHueSpread) / 360.0) *
            centered * strength * ramp;

        HslColor outHsl = RgbToHsl(result);
        outHsl.h += spreadTurns;
        while (outHsl.h < 0.0) outHsl.h += 1.0;
        while (outHsl.h >= 1.0) outHsl.h -= 1.0;

        // Gently lift near-neutral icons (e.g. terminal/monochrome apps) so
        // their per-indicator hue offset is visibly distinct, smoothly ramped.
        const double minSat = 0.55 * strength * ramp;
        if (outHsl.s < minSat) {
            outHsl.s = minSat;
        }
        result = HslToRgb(outHsl);
    }

    if (appliedOut) {
        *appliedOut = true;
    }
    return result;
}

}  // namespace RhythmDoctorSync

DrawBarOld_t g_DrawBarOld_Original = nullptr;
DrawBarNew_t g_DrawBarNew_Original = nullptr;
GetStatesFromRenderInfo_t g_GetStatesFromRenderInfo_Original = nullptr;
GetGroup_t g_GetGroup = nullptr;
GetHotTrackColor_t g_GetHotTrackColor = nullptr;
TransformIndicatorColor_t g_TransformIndicatorColor_Original = nullptr;
LoadLibraryExW_t g_LoadLibraryExW_Original = nullptr;
SIZE_T g_taskListWndOffset = 0;
SIZE_T g_taskBtnGroupInterfaceOffset = 0;
SIZE_T g_taskGroupHotTrackSlot = 0;
SIZE_T g_taskItemHotTrackSlot = 0;

void* g_expectedTaskBtnGroupInterfaceVtable = nullptr;
void* g_expectedTaskListWndPrimaryVtable = nullptr;
void* g_expectedTaskGroupInterfaceVtable = nullptr;
void* g_expectedTaskGroupHotTrackMethod = nullptr;

// Only a transform invocation returning to this instruction is eligible for
// substitution. It is discovered from the selected _DrawBar implementation.
const void* g_transformReturnAddress = nullptr;

std::atomic<bool> g_epHooked = false;
std::atomic<bool> g_epHooksApplied = false;
std::atomic<bool> g_epHooksQueuedDuringModInit = false;
std::atomic<bool> g_epApplyDeferredUntilAfterInit = false;
std::atomic<bool> g_epHookApplyAttempted = false;
std::atomic<bool> g_epHookApplyQueued = false;
std::atomic<LONG> g_epApplyWorkInFlight = 0;
std::atomic<bool> g_epModulePresent = false;
std::atomic<bool> g_epHookAttempted = false;
std::atomic<bool> g_modAfterInitReached = false;
std::atomic<bool> g_validationWarningLogged = false;
std::atomic<bool> g_firstSubstitutionLogged = false;
SRWLOCK g_epHookInitLock = SRWLOCK_INIT;
SRWLOCK g_epHookApplyLock = SRWLOCK_INIT;

struct ScopedSrwExclusiveLock {
    SRWLOCK* lock;

    explicit ScopedSrwExclusiveLock(SRWLOCK* value)
        : lock(value) {
        AcquireSRWLockExclusive(lock);
    }

    ~ScopedSrwExclusiveLock() {
        ReleaseSRWLockExclusive(lock);
    }

    ScopedSrwExclusiveLock(const ScopedSrwExclusiveLock&) = delete;
    ScopedSrwExclusiveLock& operator=(const ScopedSrwExclusiveLock&) = delete;
};


// New _DrawBar ABI does not receive ITaskItem*. _GetStatesFromRenderInfo does.
// Keep recent (CTaskBtnGroup, renderInfo) -> taskItem associations per UI
// thread instead of assuming the last prepared item is the next one painted.
struct PendingTaskItem {
    void* taskBtnGroup;
    const void* renderInfo;
    void* taskItem;
};

constexpr unsigned kPendingTaskItemCount = 8;
thread_local PendingTaskItem
    g_pendingTaskItems[kPendingTaskItemCount] = {};
thread_local unsigned g_pendingTaskItemWriteIndex = 0;

// Nested painting is unlikely, but a stack makes the transform hook correct if
// one _DrawBar invocation causes another one synchronously.
struct DrawBarContext {
    void* taskBtnGroup;
    void* taskItem;
    bool hasTaskItemMapping;
    bool consumed;
    bool inColorLookup;
};

constexpr unsigned kDrawBarContextCount = 16;
thread_local DrawBarContext
    g_drawBarContexts[kDrawBarContextCount] = {};
thread_local unsigned g_drawBarContextDepth = 0;

// If nesting exceeds the fixed stack, suppress substitution until the overflow
// frame(s) unwind. This prevents an outer context from leaking into an inner
// draw.
thread_local unsigned g_drawBarContextOverflowDepth = 0;

// Exported member names observed in the packaged x64 EP taskbar variants.
constexpr char kDrawBarOldExport[] =
    "?_DrawBar@CTaskBtnGroup@@AEAAXPEAUHDC__@@AEBUBUTTONRENDERINFO@@"
    "AEBUBUTTONRENDERINFOSTATES@@PEAUITaskItem@@@Z";

constexpr char kDrawBarNewExport[] =
    "?_DrawBar@CTaskBtnGroup@@AEAAXPEAUHDC__@@AEBUBUTTONRENDERINFO@@"
    "AEBUBUTTONRENDERINFOSTATES@@@Z";

constexpr char kGetStatesFromRenderInfoExport[] =
    "?_GetStatesFromRenderInfo@CTaskBtnGroup@@AEAAXAEBUBUTTONRENDERINFO@@"
    "_NPEAUITaskItem@@PEAUBUTTONRENDERINFOSTATES@@@Z";

constexpr char kGetGroupExport[] =
    "?GetGroup@CTaskBtnGroup@@UEAAPEAUITaskGroup@@XZ";

constexpr char kGetHotTrackColorExport[] =
    "?GetHotTrackColor_7@CTaskListWnd@@IEAAJPEAUITaskGroup@@"
    "PEAUITaskItem@@PEAK@Z";

constexpr char kTaskGroupGetHotTrackColorExport[] =
    "?GetHotTrackColor_7@CTaskGroup@@UEAAJPEAUITaskItem@@PEAK@Z";

constexpr char kTaskBtnGroupConstructorExport[] =
    "??0CTaskBtnGroup@@AEAA@PEAVCTaskListWnd@@PEAUITaskGroup@@@Z";

constexpr char kTaskBtnGroupITaskBtnGroupVtableExport[] =
    "??_7CTaskBtnGroup@@6BITaskBtnGroup@@@";

constexpr char kTaskListWndPrimaryVtableExport[] =
    "??_7CTaskListWnd@@6BCImpWndProc@@@";

constexpr char kTaskGroupITaskGroupVtableExport[] =
    "??_7CTaskGroup@@6BITaskGroup@@@";

// Exact x64 ExplorerPatcher builds extracted from the installed ep_setup.exe.
// These profiles make the ABI-critical offsets explicit in the mod source;
// CodeView identity, PE timestamp, and image size must all match before one is
// used. Unknown builds still go through the dynamic signature discovery below.
struct EpBuildProfile {
    const char* name;
    GUID pdbGuid;
    DWORD pdbAge;
    DWORD timeDateStamp;
    DWORD sizeOfImage;
    SIZE_T taskListWndOffset;
    SIZE_T taskBtnGroupInterfaceOffset;
    SIZE_T taskGroupHotTrackSlot;
    SIZE_T taskItemHotTrackSlot;
    SIZE_T transformCallOffset;
    DWORD transformTargetRva;
};

constexpr EpBuildProfile kEpBuildProfiles[] = {
    {
        "rs2",
        {0xFC46A7ED, 0xCB7E, 0x4A95,
         {0xA6, 0x3A, 0x56, 0x1F, 0xB6, 0xCD, 0xBD, 0xD2}},
        6, 0x6A4A871E, 0x00934000,
        0x28, 0x10, 0x178, 0x208, 0xD6, 0x00172488,
    },
    {
        "fe",
        {0xDC0FB68B, 0xFF03, 0x4270,
         {0xA8, 0x98, 0x47, 0x13, 0xB8, 0x6D, 0xCC, 0x09}},
        6, 0x6A4A871C, 0x00932000,
        0x28, 0x10, 0x178, 0x208, 0x11A, 0x00172E38,
    },
    {
        "ni",
        {0x6D076DAF, 0x0D7C, 0x4E8A,
         {0xAA, 0x9C, 0x88, 0xE8, 0x1A, 0xBC, 0xD0, 0xAB}},
        6, 0x6A4A871F, 0x00957000,
        0x28, 0x10, 0x178, 0x208, 0x11A, 0x00175248,
    },
    {
        "co",
        {0x212FE047, 0x891A, 0x475F,
         {0x9E, 0x4B, 0xB1, 0x57, 0xFB, 0x4C, 0x38, 0x2C}},
        6, 0x6A4A870D, 0x00934000,
        0x28, 0x10, 0x178, 0x208, 0x11A, 0x00172F98,
    },
    {
        "ge",
        {0xADADA389, 0xD8C9, 0x4DAB,
         {0xB6, 0xBA, 0xA0, 0xB2, 0xF5, 0x2D, 0x92, 0x2E}},
        6, 0x6A4A8711, 0x00958000,
        0x28, 0x10, 0x178, 0x208, 0x11A, 0x001749A0,
    },
};

bool StartsWithI(const wchar_t* str, const wchar_t* prefix) {
    if (!str || !prefix) {
        return false;
    }

    while (*prefix) {
        if (!*str || towlower(*str) != towlower(*prefix)) {
            return false;
        }

        ++str;
        ++prefix;
    }

    return true;
}

bool EndsWithI(const wchar_t* str, const wchar_t* suffix) {
    if (!str || !suffix) {
        return false;
    }

    SIZE_T strLength = 0;
    SIZE_T suffixLength = 0;

    while (str[strLength]) {
        ++strLength;
    }

    while (suffix[suffixLength]) {
        ++suffixLength;
    }

    if (suffixLength > strLength) {
        return false;
    }

    const wchar_t* tail =
        str + strLength - suffixLength;

    for (SIZE_T i = 0; i < suffixLength; ++i) {
        if (towlower(tail[i]) !=
            towlower(suffix[i])) {
            return false;
        }
    }

    return true;
}

const wchar_t* BaseNameFromPath(const wchar_t* path) {
    if (!path) {
        return L"";
    }

    const wchar_t* base = path;

    for (const wchar_t* p = path; *p; ++p) {
        if (*p == L'\\' || *p == L'/') {
            base = p + 1;
        }
    }

    return base;
}

bool IsExplorerPatcherTaskbarModule(HMODULE module) {
    if (!module || (reinterpret_cast<ULONG_PTR>(module) & 3) != 0) {
        return false;
    }

    wchar_t path[MAX_PATH];
    const DWORD len =
        GetModuleFileNameW(module, path, ARRAYSIZE(path));

    if (!len || len >= ARRAYSIZE(path)) {
        return false;
    }

    const wchar_t* base = BaseNameFromPath(path);

    return StartsWithI(base, L"ep_taskbar.") &&
           EndsWithI(base, L".dll");
}

HMODULE FindLoadedExplorerPatcherTaskbarModule() {
    const DWORD pid = GetCurrentProcessId();

    HANDLE snapshot = CreateToolhelp32Snapshot(
        TH32CS_SNAPMODULE | TH32CS_SNAPMODULE32,
        pid);

    if (snapshot == INVALID_HANDLE_VALUE) {
        return nullptr;
    }

    MODULEENTRY32W entry = {};
    entry.dwSize = sizeof(entry);

    HMODULE result = nullptr;

    if (Module32FirstW(snapshot, &entry)) {
        do {
            if (IsExplorerPatcherTaskbarModule(
                    entry.hModule)) {
                result = entry.hModule;
                break;
            }
        } while (Module32NextW(snapshot, &entry));
    }

    CloseHandle(snapshot);
    return result;
}

bool IsReadableMemory(const void* address, SIZE_T bytes) {
    if (!address || bytes == 0) {
        return false;
    }

    const BYTE* current =
        reinterpret_cast<const BYTE*>(address);
    SIZE_T remaining = bytes;

    while (remaining > 0) {
        MEMORY_BASIC_INFORMATION mbi = {};
        if (!VirtualQuery(current, &mbi, sizeof(mbi))) {
            return false;
        }

        if (mbi.State != MEM_COMMIT ||
            (mbi.Protect & PAGE_GUARD)) {
            return false;
        }

        const DWORD protection = mbi.Protect & 0xFF;
        if (protection == PAGE_NOACCESS ||
            protection == PAGE_EXECUTE) {
            return false;
        }

        const BYTE* regionEnd =
            reinterpret_cast<const BYTE*>(mbi.BaseAddress) +
            mbi.RegionSize;
        if (regionEnd <= current) {
            return false;
        }

        const SIZE_T available =
            static_cast<SIZE_T>(regionEnd - current);
        const SIZE_T step =
            remaining < available ? remaining : available;
        current += step;
        remaining -= step;
    }

    return true;
}

bool IsExecutableAddress(const void* address) {
    if (!address) {
        return false;
    }

    MEMORY_BASIC_INFORMATION mbi = {};

    if (!VirtualQuery(address, &mbi, sizeof(mbi))) {
        return false;
    }

    if (mbi.State != MEM_COMMIT ||
        (mbi.Protect & PAGE_GUARD) ||
        (mbi.Protect & PAGE_NOACCESS)) {
        return false;
    }

    const DWORD protection = mbi.Protect & 0xFF;

    return protection == PAGE_EXECUTE ||
           protection == PAGE_EXECUTE_READ ||
           protection == PAGE_EXECUTE_READWRITE ||
           protection == PAGE_EXECUTE_WRITECOPY;
}

bool IsAddressInModule(
    HMODULE module,
    const void* address,
    SIZE_T bytes) {

    if (!module || !address || !bytes) {
        return false;
    }

    MEMORY_BASIC_INFORMATION mbi = {};
    if (!VirtualQuery(address, &mbi, sizeof(mbi)) ||
        mbi.AllocationBase != module ||
        !IsReadableMemory(address, bytes)) {
        return false;
    }

    return true;
}

bool IsExecutableAddressInModule(
    HMODULE module,
    const void* address) {

    return
        IsAddressInModule(
            module,
            address,
            1) &&
        IsExecutableAddress(address);
}

const EpBuildProfile* FindEpBuildProfile(
    HMODULE module) {

    if (!module ||
        !IsReadableMemory(
            module,
            sizeof(IMAGE_DOS_HEADER))) {
        return nullptr;
    }

    auto* dosHeader =
        reinterpret_cast<const IMAGE_DOS_HEADER*>(
            module);

    if (dosHeader->e_magic != IMAGE_DOS_SIGNATURE ||
        dosHeader->e_lfanew <= 0) {
        return nullptr;
    }

    const SIZE_T ntOffset =
        static_cast<SIZE_T>(
            dosHeader->e_lfanew);

    if (ntOffset > 0x1000000 ||
        !IsReadableMemory(
            reinterpret_cast<const BYTE*>(module) + ntOffset,
            sizeof(IMAGE_NT_HEADERS64))) {
        return nullptr;
    }

    auto* ntHeaders =
        reinterpret_cast<const IMAGE_NT_HEADERS64*>(
            reinterpret_cast<const BYTE*>(module) +
            ntOffset);

    if (ntHeaders->Signature != IMAGE_NT_SIGNATURE ||
        ntHeaders->FileHeader.Machine !=
            IMAGE_FILE_MACHINE_AMD64 ||
        ntHeaders->OptionalHeader.Magic !=
            IMAGE_NT_OPTIONAL_HDR64_MAGIC ||
        ntHeaders->OptionalHeader.NumberOfRvaAndSizes <=
            IMAGE_DIRECTORY_ENTRY_DEBUG) {
        return nullptr;
    }

    const DWORD timeDateStamp =
        ntHeaders->FileHeader.TimeDateStamp;
    const DWORD sizeOfImage =
        ntHeaders->OptionalHeader.SizeOfImage;
    const IMAGE_DATA_DIRECTORY& debugDirectory =
        ntHeaders->OptionalHeader.DataDirectory[
            IMAGE_DIRECTORY_ENTRY_DEBUG];

    if (!debugDirectory.VirtualAddress ||
        debugDirectory.Size <
            sizeof(IMAGE_DEBUG_DIRECTORY) ||
        static_cast<uint64_t>(
            debugDirectory.VirtualAddress) +
                debugDirectory.Size >
            sizeOfImage ||
        !IsReadableMemory(
            reinterpret_cast<const BYTE*>(module) +
                debugDirectory.VirtualAddress,
            debugDirectory.Size)) {
        return nullptr;
    }

    const auto* debugEntries =
        reinterpret_cast<const IMAGE_DEBUG_DIRECTORY*>(
            reinterpret_cast<const BYTE*>(module) +
            debugDirectory.VirtualAddress);

    const SIZE_T debugEntryCount =
        debugDirectory.Size /
        sizeof(IMAGE_DEBUG_DIRECTORY);

    for (SIZE_T i = 0;
         i < debugEntryCount;
         ++i) {
        const IMAGE_DEBUG_DIRECTORY& entry =
            debugEntries[i];

        if (entry.Type != IMAGE_DEBUG_TYPE_CODEVIEW ||
            entry.SizeOfData <
                sizeof(DWORD) +
                    sizeof(GUID) +
                    sizeof(DWORD) ||
            !entry.AddressOfRawData ||
            static_cast<uint64_t>(
                entry.AddressOfRawData) +
                    entry.SizeOfData >
                sizeOfImage) {
            continue;
        }

        const auto* codeView =
            reinterpret_cast<const BYTE*>(module) +
            entry.AddressOfRawData;

        if (!IsReadableMemory(
                codeView,
                entry.SizeOfData)) {
            continue;
        }

        DWORD signature = 0;
        memcpy(
            &signature,
            codeView,
            sizeof(signature));

        if (signature != 0x53445352) { // "RSDS"
            continue;
        }

        GUID pdbGuid = {};
        DWORD pdbAge = 0;
        memcpy(
            &pdbGuid,
            codeView + sizeof(signature),
            sizeof(pdbGuid));
        memcpy(
            &pdbAge,
            codeView + sizeof(signature) + sizeof(pdbGuid),
            sizeof(pdbAge));

        for (const EpBuildProfile& profile :
             kEpBuildProfiles) {
            if (profile.pdbAge == pdbAge &&
                profile.timeDateStamp == timeDateStamp &&
                profile.sizeOfImage == sizeOfImage &&
                IsEqualGUID(profile.pdbGuid, pdbGuid)) {
                return &profile;
            }
        }
    }

    return nullptr;
}

bool ReadInterfaceSlot(
    void* object,
    SIZE_T slotOffset,
    void** vtableOut,
    void** targetOut) {

    if (!object ||
        !IsReadableMemory(object, sizeof(void*))) {
        return false;
    }

    void* vtable =
        *reinterpret_cast<void**>(object);

    if (!vtable ||
        !IsReadableMemory(
            static_cast<unsigned char*>(vtable) +
                slotOffset,
            sizeof(void*))) {
        return false;
    }

    void* target =
        *reinterpret_cast<void**>(
            static_cast<unsigned char*>(vtable) +
            slotOffset);

    if (!target || !IsExecutableAddress(target)) {
        return false;
    }

    if (vtableOut) {
        *vtableOut = vtable;
    }

    if (targetOut) {
        *targetOut = target;
    }

    return true;
}

bool IsFunctionInVtable(
    void* vtable,
    const void* function,
    SIZE_T maxSlots = 128) {

    if (!vtable || !function) {
        return false;
    }

    for (SIZE_T slot = 0; slot < maxSlots; ++slot) {
        auto* entryAddress =
            static_cast<unsigned char*>(vtable) +
            slot * sizeof(void*);

        if (!IsReadableMemory(
                entryAddress,
                sizeof(void*))) {
            return false;
        }

        void* entry =
            *reinterpret_cast<void**>(entryAddress);

        if (entry == function) {
            return true;
        }

        // Don't scan indefinitely into unrelated data.
        if (slot > 8 &&
            entry &&
            !IsExecutableAddress(entry)) {
            break;
        }
    }

    return false;
}

bool DiscoverTaskListWndOffset(
    const unsigned char* constructor,
    SIZE_T* offset) {

    if (!constructor || !offset) {
        return false;
    }

    // x64 constructor argument #2 is CTaskListWnd* in RDX.
    // The packaged rs2/fe/ni/co/ge variants use:
    //     48 89 51 28       mov [rcx+28h], rdx

    for (SIZE_T i = 0; i + 4 <= 128; ++i) {
        if (constructor[i] == 0x48 &&
            constructor[i + 1] == 0x89 &&
            constructor[i + 2] == 0x51) {

            const SIZE_T candidate =
                constructor[i + 3];

            if (candidate >= 0x20 &&
                candidate <= 0x200 &&
                (candidate % sizeof(void*)) == 0) {
                *offset = candidate;
                return true;
            }
        }
    }

    // Alternate disp32 encoding:
    //     48 89 91 xx xx xx xx
    for (SIZE_T i = 0; i + 7 <= 128; ++i) {
        if (constructor[i] == 0x48 &&
            constructor[i + 1] == 0x89 &&
            constructor[i + 2] == 0x91) {

            const LONG candidateSigned =
                *reinterpret_cast<const LONG*>(
                    constructor + i + 3);

            if (candidateSigned >= 0x20 &&
                candidateSigned <= 0x200 &&
                (candidateSigned %
                 static_cast<LONG>(
                     sizeof(void*))) == 0) {
                *offset =
                    static_cast<SIZE_T>(
                        candidateSigned);
                return true;
            }
        }
    }

    return false;
}

bool DiscoverTaskBtnGroupInterfaceOffset(
    const unsigned char* constructor,
    const void* expectedVtable,
    SIZE_T* offset) {

    if (!constructor ||
        !expectedVtable ||
        !offset) {
        return false;
    }

    // Find a RIP-relative LEA of the exported ITaskBtnGroup vtable followed
    // shortly by storing that pointer into the CTaskBtnGroup object.
    //
    // The packaged rs2/fe/ni/co/ge variants resolve this to +0x10.

    for (SIZE_T i = 0; i + 7 <= 128; ++i) {
        if (constructor[i] != 0x48 ||
            constructor[i + 1] != 0x8D ||
            constructor[i + 2] != 0x05) {
            continue;
        }

        const LONG rel =
            *reinterpret_cast<const LONG*>(
                constructor + i + 3);

        const auto* target =
            constructor + i + 7 + rel;

        if (target != expectedVtable) {
            continue;
        }

        const SIZE_T searchEnd =
            (i + 24 < 128)
                ? i + 24
                : 128;

        for (SIZE_T j = i + 7;
             j + 4 <= searchEnd;
             ++j) {

            // mov [rcx+disp8], rax
            if (constructor[j] == 0x48 &&
                constructor[j + 1] == 0x89 &&
                constructor[j + 2] == 0x41) {

                const SIZE_T candidate =
                    constructor[j + 3];

                if (candidate <= 0x200 &&
                    (candidate %
                     sizeof(void*)) == 0) {
                    *offset = candidate;
                    return true;
                }
            }

            // mov [rbx+disp8], rax
            if (constructor[j] == 0x48 &&
                constructor[j + 1] == 0x89 &&
                constructor[j + 2] == 0x43) {

                const SIZE_T candidate =
                    constructor[j + 3];

                if (candidate <= 0x200 &&
                    (candidate %
                     sizeof(void*)) == 0) {
                    *offset = candidate;
                    return true;
                }
            }

            // mov [rcx+disp32], rax
            if (j + 7 <= searchEnd &&
                constructor[j] == 0x48 &&
                constructor[j + 1] == 0x89 &&
                constructor[j + 2] == 0x81) {

                const LONG candidateSigned =
                    *reinterpret_cast<const LONG*>(
                        constructor + j + 3);

                if (candidateSigned >= 0 &&
                    candidateSigned <= 0x200 &&
                    (candidateSigned %
                     static_cast<LONG>(
                         sizeof(void*))) == 0) {
                    *offset =
                        static_cast<SIZE_T>(
                            candidateSigned);
                    return true;
                }
            }

            // mov [rbx+disp32], rax
            if (j + 7 <= searchEnd &&
                constructor[j] == 0x48 &&
                constructor[j + 1] == 0x89 &&
                constructor[j + 2] == 0x83) {

                const LONG candidateSigned =
                    *reinterpret_cast<const LONG*>(
                        constructor + j + 3);

                if (candidateSigned >= 0 &&
                    candidateSigned <= 0x200 &&
                    (candidateSigned %
                     static_cast<LONG>(
                         sizeof(void*))) == 0) {
                    *offset =
                        static_cast<SIZE_T>(
                            candidateSigned);
                    return true;
                }
            }
        }
    }

    return false;
}

bool DiscoverTaskGroupHotTrackSlot(
    const unsigned char* lazyGetter,
    SIZE_T* slotOffset) {

    if (!lazyGetter || !slotOffset) {
        return false;
    }

    // CTaskListWnd::GetHotTrackColor_7 makes an indirect virtual call through
    // ITaskGroup. The packaged variants use slot +0x178.
    for (SIZE_T i = 0; i + 6 <= 128; ++i) {
        if (lazyGetter[i] == 0xFF &&
            lazyGetter[i + 1] == 0x90) {

            const LONG candidateSigned =
                *reinterpret_cast<const LONG*>(
                    lazyGetter + i + 2);

            if (candidateSigned >= 0 &&
                candidateSigned <= 0x800 &&
                (candidateSigned %
                 static_cast<LONG>(
                     sizeof(void*))) == 0) {
                *slotOffset =
                    static_cast<SIZE_T>(
                        candidateSigned);
                return true;
            }
        }
    }

    return false;
}

bool DiscoverTaskItemHotTrackSlot(
    const unsigned char* taskGroupGetter,
    SIZE_T* slotOffset) {

    if (!taskGroupGetter || !slotOffset) {
        return false;
    }

    // CTaskGroup::GetHotTrackColor_7 dispatches through ITaskItem when an item
    // is supplied. The packaged variants use slot +0x208.
    for (SIZE_T i = 0; i + 7 <= 96; ++i) {
        if (taskGroupGetter[i] == 0x48 &&
            taskGroupGetter[i + 1] == 0xFF &&
            taskGroupGetter[i + 2] == 0xA0) {

            const LONG candidateSigned =
                *reinterpret_cast<const LONG*>(
                    taskGroupGetter + i + 3);

            if (candidateSigned >= 0 &&
                candidateSigned <= 0x800 &&
                (candidateSigned %
                 static_cast<LONG>(
                     sizeof(void*))) == 0) {
                *slotOffset =
                    static_cast<SIZE_T>(
                        candidateSigned);
                return true;
            }
        }
    }

    for (SIZE_T i = 0; i + 6 <= 96; ++i) {
        if (taskGroupGetter[i] == 0xFF &&
            taskGroupGetter[i + 1] == 0xA0) {

            const LONG candidateSigned =
                *reinterpret_cast<const LONG*>(
                    taskGroupGetter + i + 2);

            if (candidateSigned >= 0 &&
                candidateSigned <= 0x800 &&
                (candidateSigned %
                 static_cast<LONG>(
                     sizeof(void*))) == 0) {
                *slotOffset =
                    static_cast<SIZE_T>(
                        candidateSigned);
                return true;
            }
        }
    }

    return false;
}

const unsigned char* ResolveRelativeCallTarget(
    const unsigned char* callInstruction) {

    if (!callInstruction ||
        callInstruction[0] != 0xE8) {
        return nullptr;
    }

    const int32_t rel =
        *reinterpret_cast<const int32_t*>(
            callInstruction + 1);

    return callInstruction + 5 + rel;
}

bool DiscoverTransformCallSite(
    HMODULE module,
    const unsigned char* drawBar,
    const EpBuildProfile* profile,
    TransformIndicatorColor_t* transformOut,
    const void** returnAddressOut) {

    if (!module ||
        !drawBar ||
        !transformOut ||
        !returnAddressOut) {
        return false;
    }

    const unsigned char* selectedCall = nullptr;
    const unsigned char* selectedTarget = nullptr;
    unsigned candidateCount = 0;

    // Each packaged modern _DrawBar implementation contains exactly one:
    //
    //     E8 xx xx xx xx       call TransformIndicatorColor
    //     44 8B C8             mov r9d, eax
    //
    // in the normal running-indicator color path.
    //
    // Requiring uniqueness is intentional: a future build with an ambiguous
    // layout is safer left untouched.
    for (SIZE_T i = 0; i + 8 <= 0x240; ++i) {
        if (drawBar[i] != 0xE8 ||
            drawBar[i + 5] != 0x44 ||
            drawBar[i + 6] != 0x8B ||
            drawBar[i + 7] != 0xC8) {
            continue;
        }

        const unsigned char* target =
            ResolveRelativeCallTarget(
                drawBar + i);

        if (!target ||
            !IsExecutableAddressInModule(
                module,
                target)) {
            continue;
        }

        ++candidateCount;
        selectedCall = drawBar + i;
        selectedTarget = target;
    }

    if (candidateCount != 1 ||
        !selectedCall ||
        !selectedTarget) {
        return false;
    }

    if (profile) {
        const uintptr_t moduleBase =
            reinterpret_cast<uintptr_t>(module);
        const uintptr_t selectedTargetAddress =
            reinterpret_cast<uintptr_t>(selectedTarget);

        if (selectedTargetAddress < moduleBase ||
            static_cast<SIZE_T>(
                selectedCall - drawBar) !=
                profile->transformCallOffset ||
            selectedTargetAddress - moduleBase !=
                profile->transformTargetRva) {
            return false;
        }
    }

    *transformOut =
        reinterpret_cast<
            TransformIndicatorColor_t>(
                const_cast<unsigned char*>(
                    selectedTarget));

    *returnAddressOut = selectedCall + 5;

    return true;
}

void RecordPendingTaskItem(
    void* taskBtnGroup,
    const void* renderInfo,
    void* taskItem) {

    if (!taskBtnGroup || !renderInfo) {
        return;
    }

    // renderInfo is commonly stack-backed and can be reused. Replace any
    // pending association for this button group and address so an older
    // association cannot win merely because it occupies a later ring slot.
    for (PendingTaskItem& entry : g_pendingTaskItems) {
        if (entry.taskBtnGroup == taskBtnGroup &&
            entry.renderInfo == renderInfo) {
            entry = {};
        }
    }

    PendingTaskItem& slot =
        g_pendingTaskItems[
            g_pendingTaskItemWriteIndex %
            kPendingTaskItemCount];

    slot.taskBtnGroup = taskBtnGroup;
    slot.renderInfo = renderInfo;
    slot.taskItem = taskItem;

    ++g_pendingTaskItemWriteIndex;
}

bool ConsumePendingTaskItem(
    void* taskBtnGroup,
    const void* renderInfo,
    void** taskItemOut) {

    if (!taskBtnGroup || !renderInfo || !taskItemOut) {
        return false;
    }

    for (unsigned distance = 0;
         distance < kPendingTaskItemCount;
         ++distance) {

        const unsigned index =
            (g_pendingTaskItemWriteIndex +
             kPendingTaskItemCount - 1 -
             distance) %
            kPendingTaskItemCount;

        PendingTaskItem& slot =
            g_pendingTaskItems[index];

        if (slot.taskBtnGroup == taskBtnGroup &&
            slot.renderInfo == renderInfo) {
            *taskItemOut = slot.taskItem;
            slot.taskBtnGroup = nullptr;
            slot.renderInfo = nullptr;
            slot.taskItem = nullptr;
            return true;
        }
    }

    // A renderInfo pointer can be reused by the caller with another button
    // group. Once an unmatched draw proves that the old association cannot
    // belong to this draw, discard same-address entries so a later stack
    // reuse cannot inherit an unrelated task item.
    for (PendingTaskItem& entry : g_pendingTaskItems) {
        if (entry.renderInfo == renderInfo) {
            entry = {};
        }
    }

    return false;
}

void EnterDrawBarContext(
    void* taskBtnGroup,
    void* taskItem,
    bool hasTaskItemMapping) {

    if (g_drawBarContextDepth >=
        kDrawBarContextCount) {
        ++g_drawBarContextOverflowDepth;
        return;
    }

    DrawBarContext& context =
        g_drawBarContexts[
            g_drawBarContextDepth++];

    context.taskBtnGroup = taskBtnGroup;
    context.taskItem = taskItem;
    context.hasTaskItemMapping = hasTaskItemMapping;
    context.consumed = false;
    context.inColorLookup = false;
}

void LeaveDrawBarContext() {
    if (g_drawBarContextOverflowDepth) {
        --g_drawBarContextOverflowDepth;
        return;
    }

    if (!g_drawBarContextDepth) {
        return;
    }

    DrawBarContext& context =
        g_drawBarContexts[
            --g_drawBarContextDepth];

    context = {};
}

DrawBarContext* CurrentDrawBarContext() {
    if (g_drawBarContextOverflowDepth ||
        !g_drawBarContextDepth) {
        return nullptr;
    }

    return &g_drawBarContexts[
        g_drawBarContextDepth - 1];
}

bool ValidateTaskBtnGroupRawObject(
    void* pThis) {

    if (!pThis ||
        !g_taskBtnGroupInterfaceOffset ||
        !g_expectedTaskBtnGroupInterfaceVtable) {
        return false;
    }

    auto* interfaceAddress =
        static_cast<unsigned char*>(pThis) +
        g_taskBtnGroupInterfaceOffset;

    if (!IsReadableMemory(
            interfaceAddress,
            sizeof(void*))) {
        return false;
    }

    void* actualVtable =
        *reinterpret_cast<void**>(
            interfaceAddress);

    return actualVtable ==
        g_expectedTaskBtnGroupInterfaceVtable;
}

bool ValidateTaskListWndRawObject(
    void* taskListWnd) {

    if (!taskListWnd ||
        !g_expectedTaskListWndPrimaryVtable ||
        !IsReadableMemory(
            taskListWnd,
            sizeof(void*))) {
        return false;
    }

    void* actualVtable =
        *reinterpret_cast<void**>(
            taskListWnd);

    return actualVtable ==
        g_expectedTaskListWndPrimaryVtable;
}

void LogValidationFailureOnce() {
    bool expected = false;

    if (g_validationWarningLogged
            .compare_exchange_strong(
                expected,
                true)) {
        ModLog(
            L"Pointer/interface validation failed; "
            L"leaving this indicator unchanged.");
    }
}

bool TryGetIconHotTrackColor(
    void* pThis,
    void* taskItem,
    DWORD* colorOut) {

    if (!pThis ||
        !colorOut ||
        !g_GetGroup ||
        !g_GetHotTrackColor ||
        !g_taskListWndOffset ||
        !g_taskBtnGroupInterfaceOffset ||
        !g_taskGroupHotTrackSlot ||
        !g_taskItemHotTrackSlot) {
        return false;
    }

    if (!ValidateTaskBtnGroupRawObject(
            pThis)) {
        LogValidationFailureOnce();
        return false;
    }

    auto* raw =
        static_cast<unsigned char*>(pThis);

    auto* taskListWndField =
        raw + g_taskListWndOffset;

    if (!IsReadableMemory(
            taskListWndField,
            sizeof(void*))) {
        LogValidationFailureOnce();
        return false;
    }

    void* taskListWnd =
        *reinterpret_cast<void**>(
            taskListWndField);

    if (!ValidateTaskListWndRawObject(
            taskListWnd)) {
        LogValidationFailureOnce();
        return false;
    }

    void* taskBtnGroupInterface =
        raw + g_taskBtnGroupInterfaceOffset;

    // GetGroup is an ITaskBtnGroup virtual implementation. The adjusted
    // subobject pointer is the ABI-correct `this`.
    void* taskGroup =
        g_GetGroup(
            taskBtnGroupInterface);

    if (!taskGroup) {
        return false;
    }

    void* taskGroupVtable = nullptr;
    void* taskGroupSlotTarget = nullptr;

    if (!ReadInterfaceSlot(
            taskGroup,
            g_taskGroupHotTrackSlot,
            &taskGroupVtable,
            &taskGroupSlotTarget)) {
        LogValidationFailureOnce();
        return false;
    }

    // For the ordinary concrete CTaskGroup object, require the exact exported
    // hot-track method at the slot discovered from CTaskListWnd.
    if (g_expectedTaskGroupInterfaceVtable &&
        g_expectedTaskGroupHotTrackMethod &&
        taskGroupVtable ==
            g_expectedTaskGroupInterfaceVtable &&
        taskGroupSlotTarget !=
            g_expectedTaskGroupHotTrackMethod) {
        LogValidationFailureOnce();
        return false;
    }

    // nullptr is a legitimate grouped/glommed request. Validate the
    // ITaskItem virtual slot only when an item is supplied.
    if (taskItem &&
        !ReadInterfaceSlot(
            taskItem,
            g_taskItemHotTrackSlot,
            nullptr,
            nullptr)) {
        LogValidationFailureOnce();
        return false;
    }

    DWORD color = 0;

    const HRESULT hr =
        g_GetHotTrackColor(
            taskListWnd,
            taskGroup,
            taskItem,
            &color);

    if (hr != S_OK) {
        return false;
    }

    *colorOut = color & 0x00FFFFFF;
    return true;
}

DWORD __fastcall TransformIndicatorColor_Hook(
    DWORD sourceColor,
    DWORD parameter1,
    DWORD parameter2) {
    wh_common::ActiveHookGuard activeGuard(g_hookDrain);
    if (g_hookDrain.IsUnloading()) {
        return g_TransformIndicatorColor_Original(
            sourceColor, parameter1, parameter2);
    }

    const DWORD nativeSourceColor =
        sourceColor;

    DrawBarContext* context =
        CurrentDrawBarContext();

    const void* returnAddress =
        __builtin_return_address(0);

    const bool targetCall =
        context &&
        returnAddress ==
            g_transformReturnAddress &&
        !context->consumed &&
        !context->inColorLookup;

    Settings settings =
        GetSettingsCopy();

    bool substituted = false;
    bool usedIconColor = false;
    bool usedFallbackColor = false;
    DWORD rawIconColor = 0;
    DWORD selectedSourceColor = 0;

    if (targetCall) {
        // Exactly one ordinary indicator transform is expected per _DrawBar.
        // Consume before any call back into ExplorerPatcher so recursion can't
        // accidentally re-enter the customization path.
        context->consumed = true;

        if (settings.source !=
                ColorSource::Native &&
            settings.strength > 0) {

            bool haveSelectedColor = false;

            if (settings.source ==
                ColorSource::Fixed) {

                selectedSourceColor =
                    settings.fixedColor;
                haveSelectedColor = true;
            } else {
                context->inColorLookup = true;

                const bool gotIconColor =
                    context->hasTaskItemMapping &&
                    TryGetIconHotTrackColor(
                        context->taskBtnGroup,
                        context->taskItem,
                        &rawIconColor);

                context->inColorLookup = false;

                if (gotIconColor) {
                    const RgbColor rawRgb =
                        SourceColorToRgb(
                            rawIconColor);

                    const int rawSaturation =
                        static_cast<int>(
                            std::lround(
                                HsvSaturation(
                                    rawRgb) *
                                100.0));

                    const int rawBrightness =
                        static_cast<int>(
                            std::lround(
                                HsvBrightness(
                                    rawRgb) *
                                100.0));

                    if (rawSaturation >=
                            settings
                                .filterMinRawSaturation &&
                        rawBrightness >=
                            settings
                                .filterMinRawBrightness &&
                        rawBrightness <=
                            settings
                                .filterMaxRawBrightness) {

                        RgbColor processed =
                            ProcessIconColor(
                                rawRgb,
                                settings);

                        selectedSourceColor =
                            RgbToSourceColor(
                                processed);

                        haveSelectedColor = true;
                        usedIconColor = true;
                    }
                }

                if (!haveSelectedColor &&
                    settings.fallback ==
                        FallbackMode::Fixed) {

                    selectedSourceColor =
                        settings.fixedColor;
                    haveSelectedColor = true;
                    usedFallbackColor = true;
                }
            }

            if (haveSelectedColor) {
                RgbColor selected =
                    SourceColorToRgb(
                        selectedSourceColor);

                selected =
                    ApplyTintAndPalette(
                        selected,
                        settings);

                const RgbColor nativeRgb =
                    SourceColorToRgb(
                        nativeSourceColor &
                        0x00FFFFFF);

                const RgbColor blended =
                    BlendRgb(
                        nativeRgb,
                        selected,
                        settings.strength /
                            100.0);

                // ExplorerPatcher's historic icon-color path supplies a
                // 0x00RRGGBB value here. Keep the high byte clear for custom
                // colors too, and let EP construct the final ARGB itself.
                sourceColor =
                    RgbToSourceColor(
                        blended);

                substituted = true;
            }
        }

        if (settings.rhythmDoctorSyncEnabled &&
            settings.rhythmDoctorSyncStrength > 0) {
            bool rdApplied = false;
            const uintptr_t indicatorKey =
                reinterpret_cast<uintptr_t>(
                    context->taskItem
                        ? context->taskItem
                        : context->taskBtnGroup);
            const RgbColor synced =
                RhythmDoctorSync::ApplyColorSync(
                    SourceColorToRgb(
                        sourceColor & 0x00FFFFFF),
                    settings,
                    indicatorKey,
                    &rdApplied);
            if (rdApplied) {
                sourceColor =
                    RgbToSourceColor(synced);
                substituted = true;
            }
        }
    }

    DWORD transformed =
        g_TransformIndicatorColor_Original(
            sourceColor,
            parameter1,
            parameter2);

    if (targetCall &&
        settings.finalOutputEnabled) {

        transformed =
            ApplyFinalOutputAdjustments(
                transformed,
                settings);
    }

    if (targetCall &&
        (substituted ||
         settings.finalOutputEnabled)) {

        bool shouldLog =
            settings.logEverySubstitution;

        if (!shouldLog) {
            bool expected = false;

            shouldLog =
                g_firstSubstitutionLogged
                    .compare_exchange_strong(
                        expected,
                        true);
        }

        if (shouldLog) {
            ModLog(
                L"Indicator color: native=0x%08X rawIcon=0x%08X "
                L"selected=0x%08X source=0x%08X final=0x%08X "
                L"icon=%d fallback=%d strength=%d.",
                nativeSourceColor,
                rawIconColor,
                selectedSourceColor,
                sourceColor,
                transformed,
                usedIconColor,
                usedFallbackColor,
                settings.strength);
        }
    }

    return transformed;
}

void __fastcall DrawBarOld_Hook(
    void* pThis,
    HDC hdc,
    const void* renderInfo,
    const void* renderInfoStates,
    void* taskItem) {
    wh_common::ActiveHookGuard activeGuard(g_hookDrain);
    if (g_hookDrain.IsUnloading()) {
        g_DrawBarOld_Original(
            pThis, hdc, renderInfo, renderInfoStates, taskItem);
        return;
    }

    EnterDrawBarContext(
        pThis,
        taskItem,
        true);

    g_DrawBarOld_Original(
        pThis,
        hdc,
        renderInfo,
        renderInfoStates,
        taskItem);

    LeaveDrawBarContext();
}

void __fastcall GetStatesFromRenderInfo_Hook(
    void* pThis,
    const void* renderInfo,
    bool unknownBool,
    void* taskItem,
    void* renderInfoStates) {
    wh_common::ActiveHookGuard activeGuard(g_hookDrain);

    g_GetStatesFromRenderInfo_Original(
        pThis,
        renderInfo,
        unknownBool,
        taskItem,
        renderInfoStates);

    if (g_hookDrain.IsUnloading()) {
        return;
    }

    RecordPendingTaskItem(
        pThis,
        renderInfo,
        taskItem);
}

void __fastcall DrawBarNew_Hook(
    void* pThis,
    HDC hdc,
    const void* renderInfo,
    const void* renderInfoStates) {
    wh_common::ActiveHookGuard activeGuard(g_hookDrain);
    if (g_hookDrain.IsUnloading()) {
        g_DrawBarNew_Original(pThis, hdc, renderInfo, renderInfoStates);
        return;
    }

    void* taskItem = nullptr;

    const bool hasTaskItemMapping =
        ConsumePendingTaskItem(
            pThis,
            renderInfo,
            &taskItem);

    EnterDrawBarContext(
        pThis,
        taskItem,
        hasTaskItemMapping);

    g_DrawBarNew_Original(
        pThis,
        hdc,
        renderInfo,
        renderInfoStates);

    LeaveDrawBarContext();
}

bool HookExplorerPatcherTaskbar(
    HMODULE module,
    bool* hooksQueuedOut = nullptr) {

    if (hooksQueuedOut) {
        *hooksQueuedOut = false;
    }

    if (!module) {
        return false;
    }

    ScopedSrwExclusiveLock initLock(
        &g_epHookInitLock);

    if (g_hookDrain.IsUnloading()) {
        return false;
    }

    if (g_epHooked.load()) {
        return true;
    }

    if (g_epHookAttempted.load(
            std::memory_order_acquire)) {
        ModLog(
            L"ExplorerPatcher hook initialization already failed; "
            L"not retrying a possibly partial hook registration.");
        return false;
    }

    wchar_t modulePath[MAX_PATH] = {};
    GetModuleFileNameW(
        module,
        modulePath,
        ARRAYSIZE(modulePath));

    ModLog(
        L"Inspecting ExplorerPatcher taskbar module: %s",
        modulePath[0]
            ? modulePath
            : L"(unknown path)");

    const EpBuildProfile* profile =
        FindEpBuildProfile(module);

    if (profile) {
        ModLog(
            L"Matched embedded ExplorerPatcher ABI profile: %hs",
            profile->name);
    } else {
        ModLog(
            L"No embedded ExplorerPatcher ABI profile matched; "
            L"using validated dynamic discovery.");
    }

    auto* constructor =
        reinterpret_cast<
            const unsigned char*>(
                GetProcAddress(
                    module,
                    kTaskBtnGroupConstructorExport));

    auto getGroup =
        reinterpret_cast<GetGroup_t>(
            GetProcAddress(
                module,
                kGetGroupExport));

    auto getHotTrackColor =
        reinterpret_cast<
            GetHotTrackColor_t>(
                GetProcAddress(
                    module,
                    kGetHotTrackColorExport));

    auto* taskGroupGetHotTrackColor =
        reinterpret_cast<
            const unsigned char*>(
                GetProcAddress(
                    module,
                    kTaskGroupGetHotTrackColorExport));

    auto* taskBtnGroupInterfaceVtable =
        reinterpret_cast<void*>(
            GetProcAddress(
                module,
                kTaskBtnGroupITaskBtnGroupVtableExport));

    auto* taskListWndPrimaryVtable =
        reinterpret_cast<void*>(
            GetProcAddress(
                module,
                kTaskListWndPrimaryVtableExport));

    auto* taskGroupInterfaceVtable =
        reinterpret_cast<void*>(
            GetProcAddress(
                module,
                kTaskGroupITaskGroupVtableExport));

    if (!constructor ||
        !getGroup ||
        !getHotTrackColor ||
        !taskGroupGetHotTrackColor ||
        !taskBtnGroupInterfaceVtable ||
        !taskListWndPrimaryVtable ||
        !taskGroupInterfaceVtable) {
        ModLog(
            L"Required EP exports aren't present; "
            L"leaving this build untouched.");
        return false;
    }

    if (!IsAddressInModule(
            module,
            constructor,
            128) ||
        !IsExecutableAddressInModule(
            module,
            const_cast<unsigned char*>(constructor)) ||
        !IsExecutableAddressInModule(
            module,
            reinterpret_cast<void*>(getGroup)) ||
        !IsAddressInModule(
            module,
            reinterpret_cast<void*>(getHotTrackColor),
            128) ||
        !IsExecutableAddressInModule(
            module,
            reinterpret_cast<void*>(getHotTrackColor)) ||
        !IsAddressInModule(
            module,
            taskGroupGetHotTrackColor,
            96) ||
        !IsExecutableAddressInModule(
            module,
            const_cast<unsigned char*>(
                taskGroupGetHotTrackColor)) ||
        !IsAddressInModule(
            module,
            taskBtnGroupInterfaceVtable,
            sizeof(void*)) ||
        !IsAddressInModule(
            module,
            taskListWndPrimaryVtable,
            sizeof(void*)) ||
        !IsAddressInModule(
            module,
            taskGroupInterfaceVtable,
            sizeof(void*))) {
        ModLog(
            L"An EP export points outside its module image or an "
            L"expected code/data range is unreadable.");
        return false;
    }

    SIZE_T taskListWndOffset = 0;

    if (profile) {
        taskListWndOffset =
            profile->taskListWndOffset;
    } else if (!DiscoverTaskListWndOffset(
                   constructor,
                   &taskListWndOffset)) {
        ModLog(
            L"Couldn't safely discover the "
            L"CTaskListWnd member offset.");
        return false;
    }

    SIZE_T taskBtnGroupInterfaceOffset = 0;

    if (profile) {
        taskBtnGroupInterfaceOffset =
            profile->taskBtnGroupInterfaceOffset;
    } else if (!DiscoverTaskBtnGroupInterfaceOffset(
                   constructor,
                   taskBtnGroupInterfaceVtable,
                   &taskBtnGroupInterfaceOffset)) {
        ModLog(
            L"Couldn't safely discover the "
            L"ITaskBtnGroup subobject offset.");
        return false;
    }

    if (!IsFunctionInVtable(
            taskBtnGroupInterfaceVtable,
            reinterpret_cast<void*>(
                getGroup))) {
        ModLog(
            L"Exported GetGroup isn't present in the "
            L"exported ITaskBtnGroup vtable.");
        return false;
    }

    SIZE_T taskGroupHotTrackSlot = 0;

    if (profile) {
        taskGroupHotTrackSlot =
            profile->taskGroupHotTrackSlot;
    } else if (!DiscoverTaskGroupHotTrackSlot(
                   reinterpret_cast<
                       const unsigned char*>(
                           getHotTrackColor),
                   &taskGroupHotTrackSlot)) {
        ModLog(
            L"Couldn't safely discover the "
            L"ITaskGroup hot-track virtual slot.");
        return false;
    }

    SIZE_T taskItemHotTrackSlot = 0;

    if (profile) {
        taskItemHotTrackSlot =
            profile->taskItemHotTrackSlot;
    } else if (!DiscoverTaskItemHotTrackSlot(
                   taskGroupGetHotTrackColor,
                   &taskItemHotTrackSlot)) {
        ModLog(
            L"Couldn't safely discover the "
            L"ITaskItem hot-track virtual slot.");
        return false;
    }

    void* expectedTaskGroupHotTrackMethod =
        reinterpret_cast<void*>(
            const_cast<unsigned char*>(
                taskGroupGetHotTrackColor));

    if (taskGroupInterfaceVtable) {
        auto* slotAddress =
            static_cast<unsigned char*>(
                taskGroupInterfaceVtable) +
            taskGroupHotTrackSlot;

        if (!IsReadableMemory(
                slotAddress,
                sizeof(void*)) ||
            *reinterpret_cast<void**>(
                slotAddress) !=
                expectedTaskGroupHotTrackMethod) {
            ModLog(
                L"Concrete CTaskGroup vtable doesn't "
                L"match the discovered hot-track slot.");
            return false;
        }
    }

    auto drawBarOld =
        reinterpret_cast<DrawBarOld_t>(
            GetProcAddress(
                module,
                kDrawBarOldExport));

    auto drawBarNew =
        reinterpret_cast<DrawBarNew_t>(
            GetProcAddress(
                module,
                kDrawBarNewExport));

    if (!drawBarOld && !drawBarNew) {
        ModLog(
            L"Neither recognized _DrawBar ABI is exported.");
        return false;
    }

    if (profile && !drawBarNew) {
        ModLog(
            L"Known EP profile does not expose its expected modern "
            L"_DrawBar ABI.");
        return false;
    }

    // Prefer modern if a transitional build ever exposes both.
    const unsigned char* drawBarForDiscovery =
        reinterpret_cast<
            const unsigned char*>(
                drawBarNew
                    ? reinterpret_cast<void*>(
                          drawBarNew)
                    : reinterpret_cast<void*>(
                          drawBarOld));

    if (!IsAddressInModule(
            module,
            drawBarForDiscovery,
            0x240) ||
        !IsExecutableAddressInModule(
            module,
            drawBarForDiscovery)) {
        ModLog(
            L"_DrawBar isn't a readable executable range within the "
            L"ExplorerPatcher module.");
        return false;
    }

    TransformIndicatorColor_t
        transformIndicatorColor = nullptr;
    const void* transformReturnAddress = nullptr;

    if (!DiscoverTransformCallSite(
            module,
            drawBarForDiscovery,
            profile,
            &transformIndicatorColor,
            &transformReturnAddress)) {
        ModLog(
            L"Couldn't uniquely identify EP's native "
            L"running-indicator color-transform call.");
        return false;
    }

    GetStatesFromRenderInfo_t
        getStatesFromRenderInfo = nullptr;

    if (drawBarNew) {
        getStatesFromRenderInfo =
            reinterpret_cast<
                GetStatesFromRenderInfo_t>(
                    GetProcAddress(
                        module,
                        kGetStatesFromRenderInfoExport));

        if (!getStatesFromRenderInfo) {
            ModLog(
                L"Modern _DrawBar ABI found, but "
                L"_GetStatesFromRenderInfo is missing.");
            return false;
        }
    }

    // Publish only after all static/runtime checks have succeeded.
    g_GetGroup = getGroup;
    g_GetHotTrackColor = getHotTrackColor;

    g_taskListWndOffset =
        taskListWndOffset;
    g_taskBtnGroupInterfaceOffset =
        taskBtnGroupInterfaceOffset;
    g_taskGroupHotTrackSlot =
        taskGroupHotTrackSlot;
    g_taskItemHotTrackSlot =
        taskItemHotTrackSlot;

    g_expectedTaskBtnGroupInterfaceVtable =
        taskBtnGroupInterfaceVtable;
    g_expectedTaskListWndPrimaryVtable =
        taskListWndPrimaryVtable;
    g_expectedTaskGroupInterfaceVtable =
        taskGroupInterfaceVtable;
    g_expectedTaskGroupHotTrackMethod =
        expectedTaskGroupHotTrackMethod;

    g_transformReturnAddress =
        transformReturnAddress;

    ModLog(
        L"Discovered CTaskListWnd member offset: 0x%Ix",
        g_taskListWndOffset);
    ModLog(
        L"Discovered ITaskBtnGroup subobject offset: 0x%Ix",
        g_taskBtnGroupInterfaceOffset);
    ModLog(
        L"Discovered ITaskGroup hot-track slot: 0x%Ix",
        g_taskGroupHotTrackSlot);
    ModLog(
        L"Discovered ITaskItem hot-track slot: 0x%Ix",
        g_taskItemHotTrackSlot);
    ModLog(
        L"Discovered native transform=%p exact call-return=%p",
        reinterpret_cast<void*>(
            transformIndicatorColor),
        g_transformReturnAddress);

    // From this point, some hook operations might be queued even if a later
    // registration fails. Do not retry and accidentally queue duplicates.
    g_epHookAttempted.store(
        true,
        std::memory_order_release);

    bool ok = true;

    // Hook the transform before _DrawBar. Hook application is batched until
    // Wh_ModInit returns (or Wh_ApplyHookOperations is called for late loads).
    ok &= !!Wh_SetFunctionHook(
        reinterpret_cast<void*>(
            transformIndicatorColor),
        reinterpret_cast<void*>(
            TransformIndicatorColor_Hook),
        reinterpret_cast<void**>(
            &g_TransformIndicatorColor_Original));

    if (drawBarNew) {
        ok &= !!Wh_SetFunctionHook(
            reinterpret_cast<void*>(
                getStatesFromRenderInfo),
            reinterpret_cast<void*>(
                GetStatesFromRenderInfo_Hook),
            reinterpret_cast<void**>(
                &g_GetStatesFromRenderInfo_Original));

        ok &= !!Wh_SetFunctionHook(
            reinterpret_cast<void*>(
                drawBarNew),
            reinterpret_cast<void*>(
                DrawBarNew_Hook),
            reinterpret_cast<void**>(
                &g_DrawBarNew_Original));

        if (ok) {
            ModLog(
                L"ExplorerPatcher colored indicators: "
                L"hooked hardened modern ABI.");
        }
    } else {
        ok &= !!Wh_SetFunctionHook(
            reinterpret_cast<void*>(
                drawBarOld),
            reinterpret_cast<void*>(
                DrawBarOld_Hook),
            reinterpret_cast<void**>(
                &g_DrawBarOld_Original));

        if (ok) {
            ModLog(
                L"ExplorerPatcher colored indicators: "
                L"hooked hardened legacy ABI.");
        }
    }

    if (!ok) {
        ModLog(
            L"Failed to install one or more EP hooks.");
        return false;
    }

    // Pin ep_taskbar.*.dll now that exports, offsets, and hooks are validated
    // so it cannot be unloaded while our hooks or return-address checks
    // reference its code pages.
    HMODULE pinnedEp = nullptr;
    if (!GetModuleHandleExW(
            GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS |
                GET_MODULE_HANDLE_EX_FLAG_PIN,
            reinterpret_cast<LPCWSTR>(module),
            &pinnedEp)) {
        ModLog(L"Warning: could not pin ExplorerPatcher taskbar module (err=%lu).",
               GetLastError());
    }

    // A new queued hook batch needs its own ApplyHookOperations call if it was
    // registered after Windhawk's automatic ModInit batch.
    g_epHookApplyAttempted.store(
        false,
        std::memory_order_release);
    g_epHooked.store(true, std::memory_order_release);
    if (hooksQueuedOut) {
        *hooksQueuedOut = true;
    }
    return true;
}

bool ApplyQueuedEpHookOperationsOnce() {
    if (!g_modAfterInitReached.load(std::memory_order_acquire) ||
        g_hookDrain.IsUnloading()) {
        return false;
    }

    {
        ScopedSrwExclusiveLock applyLock(
            &g_epHookApplyLock);

        if (g_hookDrain.IsUnloading()) {
            return false;
        }

        if (g_epHookApplyAttempted.exchange(
                true,
                std::memory_order_acq_rel)) {
            return false;
        }
    }

    // Release g_epHookApplyLock before Wh_ApplyHookOperations to avoid
    // lock-order inversion deadlocks with Wh_ModBeforeUninit.
    if (g_hookDrain.IsUnloading()) {
        return false;
    }

    if (!Wh_ApplyHookOperations()) {
        ModLog(
            L"ExplorerPatcher hook operations could not be applied; "
            L"the module remains unmodified.");
        return false;
    }

    g_epHooksApplied.store(
        true,
        std::memory_order_release);
    return true;
}

DWORD WINAPI DeferredEpHookApplyWorkItem(LPVOID /*param*/) {
    struct Guard {
        ~Guard() {
            g_epHookApplyQueued.store(false, std::memory_order_release);
            g_epApplyWorkInFlight.fetch_sub(1, std::memory_order_acq_rel);
        }
    } guard;
    if (!g_hookDrain.IsUnloading()) {
        ApplyQueuedEpHookOperationsOnce();
    }
    return 0;
}

void QueueDeferredEpHookApply() {
    if (g_epHooksApplied.load(std::memory_order_acquire) ||
        g_epHookApplyAttempted.load(std::memory_order_acquire) ||
        g_hookDrain.IsUnloading()) {
        return;
    }
    if (g_epHookApplyQueued.exchange(true, std::memory_order_acq_rel)) {
        return;
    }
    g_epApplyWorkInFlight.fetch_add(1, std::memory_order_acq_rel);
    if (g_hookDrain.IsUnloading()) {
        g_epHookApplyQueued.store(false, std::memory_order_release);
        g_epApplyWorkInFlight.fetch_sub(1, std::memory_order_acq_rel);
        return;
    }
    if (!QueueUserWorkItem(DeferredEpHookApplyWorkItem, nullptr, WT_EXECUTEDEFAULT)) {
        g_epHookApplyQueued.store(false, std::memory_order_release);
        g_epApplyWorkInFlight.fetch_sub(1, std::memory_order_acq_rel);
        ModLog(L"QueueUserWorkItem failed for deferred ExplorerPatcher hook apply (%lu).",
               GetLastError());
    }
}


namespace NativeWin10 {

std::atomic<bool> g_hooked = false;

enum class BuildFamily {
    None,
    Win10_UxThemeOrdinal,
    Win10_18362,
    Win10_19041,
    Server_20348,
    Win11_Classic,
};

enum class ColorSourceHookKind {
    None,
    ImmersiveImpl,
    UxThemeOrdinal121,
    ApplyColorHSBThreshold,
};

BuildFamily g_buildFamily = BuildFamily::None;
ColorSourceHookKind g_colorSourceHookKind = ColorSourceHookKind::None;
DWORD g_nativeBuild = 0;
void* g_colorSourceTarget = nullptr;



// ---------------------------------------------------------------------------
// Resolved native signatures.
// ---------------------------------------------------------------------------

using GetStatesFromRenderInfo_t = void(__fastcall*)(
    void* pThis,
    const void* renderInfo,
    bool unknownBool,
    void* taskItem,
    void* renderInfoStates);

using DrawBar_t = void(__fastcall*)(
    void* pThis,
    HDC hdc,
    const void* renderInfo,
    const void* renderInfoStates);

using TaskBandGetIconId_t = HRESULT(__fastcall*)(
    void* taskBandInterfaceThis,
    void* taskGroup,
    void* taskItem,
    int flags,
    int* iconId);

using TaskBandGetImageList_t = HRESULT(__fastcall*)(
    void* taskBandInterfaceThis,
    UINT dpi,
    HIMAGELIST* imageList);

using TaskBtnGroupGetGroup_t = void*(__fastcall*)(
    void* iTaskBtnGroupThis);

using TaskGroupSetIconId_t = HRESULT(__fastcall*)(
    void* taskGroup,
    void* taskItem,
    int iconId);

using TaskListTaskDestroyed_t = HRESULT(__fastcall*)(
    void* pThis,
    void* taskGroup,
    void* taskItem,
    int flags);

using TaskListTaskDestroyedLegacy_t = HRESULT(__fastcall*)(
    void* pThis,
    void* taskGroup,
    void* taskItem);

using GetColorFromPreferenceImpl_t = DWORD(__fastcall*)(
    const void* preference,
    int colorType,
    bool unknownBool,
    int highContrastCacheMode);

using ApplyColorHSBThreshold_t = DWORD(__fastcall*)(
    DWORD sourceColor,
    DWORD parameter1,
    DWORD parameter2);

using StretchDIBits_t = int(WINAPI*)(
    HDC hdc,
    int xDest,
    int yDest,
    int destWidth,
    int destHeight,
    int xSrc,
    int ySrc,
    int srcWidth,
    int srcHeight,
    const void* lpBits,
    const BITMAPINFO* lpbmi,
    UINT iUsage,
    DWORD rop);

using ImageListGetIcon_t = HICON(WINAPI*)(
    HIMAGELIST imageList,
    int index,
    UINT flags);

using ImageListGetIconSize_t = BOOL(WINAPI*)(
    HIMAGELIST imageList,
    int* width,
    int* height);

GetStatesFromRenderInfo_t
    g_GetStatesFromRenderInfo_Original = nullptr;
DrawBar_t
    g_DrawBar_Original = nullptr;
TaskGroupSetIconId_t
    g_TaskGroupSetIconId_Original = nullptr;
TaskListTaskDestroyed_t
    g_TaskListTaskDestroyed_Original = nullptr;
TaskListTaskDestroyedLegacy_t
    g_TaskListTaskDestroyedLegacy_Original = nullptr;
GetColorFromPreferenceImpl_t
    g_ColorSource_Original = nullptr;
ApplyColorHSBThreshold_t
    g_ApplyColorHSBThreshold_Original = nullptr;
StretchDIBits_t
    g_StretchDIBits_Original = nullptr;

TaskBandGetIconId_t
    g_TaskBandGetIconId = nullptr;
TaskBandGetImageList_t
    g_TaskBandGetImageList = nullptr;
TaskBtnGroupGetGroup_t
    g_TaskBtnGroupGetGroup = nullptr;

ImageListGetIcon_t
    g_ImageListGetIcon = nullptr;

ImageListGetIconSize_t
    g_ImageListGetIconSize = nullptr;

struct Symbols {
    void* getStatesFromRenderInfo = nullptr;
    void* drawBar = nullptr;
    void* taskBandGetIconId = nullptr;
    void* taskBandGetImageList = nullptr;
    void* taskBtnGroupGetGroup = nullptr;
    void* taskBtnGroupITaskBtnGroupVtable = nullptr;
    void* taskListGetIconId = nullptr;
    void* taskGroupSetIconId = nullptr;
    void* taskListTaskDestroyed = nullptr;
    void* taskListGetHWND = nullptr;
    void* getColorFromPreferenceImpl = nullptr;
} g_symbols;

void* g_exactColorCallReturn = nullptr;

int g_taskListMemberOffset = -1;

// CTaskListWnd is a multiple-inheritance object. The pointer stored by
// CTaskBtnGroup is the complete/native object view, while public virtual
// implementations such as GetIconId/GetHWND are reached through embedded
// interface subobjects. The offsets below are discovered from the live object
// using exact vtable/member invariants before any call is made.
std::atomic<long> g_taskListIconSubobjectOffset{-1};
std::atomic<long> g_taskListHwndSubobjectOffset{-1};
std::atomic<long> g_taskBandMemberOffset{-1};

// -1 = not discovered yet, -2 = discovery failed.
std::atomic<long>
    g_iTaskBtnGroupSubobjectOffset{-1};

std::atomic<bool> g_loggedFirstResolve{false};
std::atomic<bool> g_loggedFirstThemeFallback{false};
std::atomic<bool> g_loggedFirstReset{false};

// ---------------------------------------------------------------------------
// Basic safety.
// ---------------------------------------------------------------------------

bool Contains(
    PCWSTR text,
    PCWSTR needle) {

    return text &&
           needle &&
           wcsstr(text, needle);
}

bool IsReadableMemory(
    const void* address,
    SIZE_T bytes) {

    if (!address || !bytes) {
        return false;
    }

    const BYTE* current =
        reinterpret_cast<const BYTE*>(
            address);
    SIZE_T remaining = bytes;

    while (remaining > 0) {
        MEMORY_BASIC_INFORMATION mbi = {};

        if (!VirtualQuery(
                current,
                &mbi,
                sizeof(mbi))) {
            return false;
        }

        if (mbi.State != MEM_COMMIT ||
            (mbi.Protect & PAGE_GUARD)) {
            return false;
        }

        const DWORD protection =
            mbi.Protect & 0xFF;
        if (protection == PAGE_NOACCESS ||
            protection == PAGE_EXECUTE) {
            return false;
        }

        const BYTE* regionEnd =
            reinterpret_cast<const BYTE*>(
                mbi.BaseAddress) +
            mbi.RegionSize;
        if (regionEnd <= current) {
            return false;
        }

        const SIZE_T available =
            static_cast<SIZE_T>(
                regionEnd - current);
        const SIZE_T step =
            remaining < available
                ? remaining
                : available;
        current += step;
        remaining -= step;
    }

    return true;
}

bool IsExecutableAddress(
    const void* address) {

    if (!address) {
        return false;
    }

    MEMORY_BASIC_INFORMATION mbi = {};

    if (!VirtualQuery(
            address,
            &mbi,
            sizeof(mbi))) {
        return false;
    }

    if (mbi.State != MEM_COMMIT ||
        (mbi.Protect & PAGE_GUARD) ||
        (mbi.Protect & PAGE_NOACCESS)) {
        return false;
    }

    DWORD p = mbi.Protect & 0xFF;

    return p == PAGE_EXECUTE ||
           p == PAGE_EXECUTE_READ ||
           p == PAGE_EXECUTE_READWRITE ||
           p == PAGE_EXECUTE_WRITECOPY;
}

bool IsUndockingDisabledInHive(HKEY rootKey) {
    DWORD value = 0;
    DWORD size = sizeof(value);
    LONG status = RegGetValueW(
        rootKey,
        L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Shell\\Update\\Packages",
        L"UndockingDisabled",
        RRF_RT_REG_DWORD,
        nullptr,
        &value,
        &size);
    return status == ERROR_SUCCESS && value == 1;
}

bool IsWin11ClassicTaskbarEnabled() {
    return IsUndockingDisabledInHive(HKEY_LOCAL_MACHINE) ||
           IsUndockingDisabledInHive(HKEY_CURRENT_USER);
}

bool IsApplicableBuild() {
    using RtlGetVersion_t =
        LONG(WINAPI*)(OSVERSIONINFOW*);

    HMODULE ntdll =
        GetModuleHandleW(L"ntdll.dll");

    if (!ntdll) {
        return false;
    }

    auto rtlGetVersion =
        reinterpret_cast<
            RtlGetVersion_t>(
                GetProcAddress(
                    ntdll,
                    "RtlGetVersion"));

    if (!rtlGetVersion) {
        return false;
    }

    OSVERSIONINFOW version = {};
    version.dwOSVersionInfoSize =
        sizeof(version);

    if (rtlGetVersion(&version) != 0) {
        return false;
    }

    g_nativeBuild =
        version.dwBuildNumber;
    g_buildFamily =
        BuildFamily::None;

    if (version.dwMajorVersion == 10) {
        if (version.dwBuildNumber >= 10240 &&
            version.dwBuildNumber <= 17763) {
            g_buildFamily =
                BuildFamily::Win10_UxThemeOrdinal;
        } else if (version.dwBuildNumber == 18362 ||
                   version.dwBuildNumber == 18363) {
            g_buildFamily =
                BuildFamily::Win10_18362;
        } else if (version.dwBuildNumber >= 19041 &&
                   version.dwBuildNumber <= 19045) {
            g_buildFamily =
                BuildFamily::Win10_19041;
        } else if (version.dwBuildNumber == 20348) {
            g_buildFamily =
                BuildFamily::Server_20348;
        } else if (version.dwBuildNumber == 22000 ||
                   version.dwBuildNumber == 22621 ||
                   version.dwBuildNumber == 22631) {
            if (IsWin11ClassicTaskbarEnabled()) {
                g_buildFamily =
                    BuildFamily::Win11_Classic;
            }
        }
    }

    const wchar_t* familyName = L"unsupported";

    switch (g_buildFamily) {
        case BuildFamily::Win10_UxThemeOrdinal:
            familyName = L"10240-17763 (UxTheme ordinal 121)";
            break;
        case BuildFamily::Win10_18362:
            familyName = L"18362-18363";
            break;
        case BuildFamily::Win10_19041:
            familyName = L"19041-19045";
            break;
        case BuildFamily::Server_20348:
            familyName = L"20348";
            break;
        case BuildFamily::Win11_Classic:
            familyName = L"22000-22631 (UndockingDisabled)";
            break;
        default:
            break;
    }

    ModLog(
        L"Windows version: %u.%u build %u; native family=%s",
        version.dwMajorVersion,
        version.dwMinorVersion,
        version.dwBuildNumber,
        familyName);

    return
        g_buildFamily !=
            BuildFamily::None;
}

// ---------------------------------------------------------------------------
// Symbols and ABI validation.
// ---------------------------------------------------------------------------

bool FindExplorerSymbols(
    HMODULE explorer) {

    WH_FIND_SYMBOL_OPTIONS options = {};
    options.optionsSize = sizeof(options);
    options.symbolServer = nullptr;
    options.noUndecoratedSymbols = FALSE;

    WH_FIND_SYMBOL data = {};

    HANDLE search =
        Wh_FindFirstSymbol(
            explorer,
            &options,
            &data);

    if (!search) {
        ModLog(
            L"Wh_FindFirstSymbol failed.");
        return false;
    }

    bool ambiguousStates = false;
    bool ambiguousDrawBar = false;
    bool ambiguousBandGetIconId = false;
    bool ambiguousBandGetImageList = false;
    bool ambiguousGetGroup = false;
    bool ambiguousBtnGroupVtable = false;
    bool ambiguousListGetIconId = false;
    bool ambiguousGroupSetIconId = false;
    bool ambiguousTaskDestroyed = false;
    bool ambiguousGetHWND = false;
    bool ambiguousColor = false;

    auto assignUnique = [](
        void*& target,
        void* candidate,
        bool& ambiguous) {

        if (!target) {
            target = candidate;
        } else if (target != candidate) {
            ambiguous = true;
        }
    };

    do {
        PCWSTR symbol = data.symbol;

        if (!symbol || !*symbol) {
            symbol =
                data.symbolDecorated;
        }

        if (!symbol || !*symbol ||
            Contains(symbol, L"[thunk]")) {
            continue;
        }

        if (Contains(
                symbol,
                L"CTaskBtnGroup::_GetStatesFromRenderInfo(")) {
            assignUnique(
                g_symbols.getStatesFromRenderInfo,
                data.address,
                ambiguousStates);
        } else if (Contains(
                       symbol,
                       L"CTaskBtnGroup::_DrawBar(")) {
            assignUnique(
                g_symbols.drawBar,
                data.address,
                ambiguousDrawBar);
        } else if (Contains(
                       symbol,
                       L"CTaskBand::GetIconId(")) {
            assignUnique(
                g_symbols.taskBandGetIconId,
                data.address,
                ambiguousBandGetIconId);
        } else if (Contains(
                       symbol,
                       L"CTaskBand::GetImageList(")) {
            assignUnique(
                g_symbols.taskBandGetImageList,
                data.address,
                ambiguousBandGetImageList);
        } else if (Contains(
                       symbol,
                       L"CTaskBtnGroup::GetGroup(void)")) {
            assignUnique(
                g_symbols.taskBtnGroupGetGroup,
                data.address,
                ambiguousGetGroup);
        } else if (Contains(
                       symbol,
                       L"CTaskBtnGroup::") &&
                   Contains(
                       symbol,
                       L"vftable") &&
                   Contains(
                       symbol,
                       L"ITaskBtnGroup")) {
            assignUnique(
                g_symbols.taskBtnGroupITaskBtnGroupVtable,
                data.address,
                ambiguousBtnGroupVtable);
        } else if (Contains(
                       symbol,
                       L"CTaskListWnd::GetIconId(")) {
            assignUnique(
                g_symbols.taskListGetIconId,
                data.address,
                ambiguousListGetIconId);
        } else if (Contains(
                       symbol,
                       L"CTaskGroup::SetIconId(")) {
            assignUnique(
                g_symbols.taskGroupSetIconId,
                data.address,
                ambiguousGroupSetIconId);
        } else if (Contains(
                       symbol,
                       L"CTaskListWnd::TaskDestroyed(")) {
            assignUnique(
                g_symbols.taskListTaskDestroyed,
                data.address,
                ambiguousTaskDestroyed);
        } else if (Contains(
                       symbol,
                       L"CTaskListWnd::GetHWND(void)")) {
            assignUnique(
                g_symbols.taskListGetHWND,
                data.address,
                ambiguousGetHWND);
        } else if (Contains(
                       symbol,
                       L"CImmersiveColorImpl::GetColorFromPreferenceImpl(")) {
            assignUnique(
                g_symbols.getColorFromPreferenceImpl,
                data.address,
                ambiguousColor);
        }
    } while (
        Wh_FindNextSymbol(
            search,
            &data));

    Wh_FindCloseSymbol(search);

    if (ambiguousStates ||
        ambiguousDrawBar ||
        ambiguousBandGetIconId ||
        ambiguousBandGetImageList ||
        ambiguousGetGroup ||
        ambiguousBtnGroupVtable ||
        ambiguousListGetIconId ||
        ambiguousGroupSetIconId ||
        ambiguousTaskDestroyed ||
        ambiguousGetHWND ||
        ambiguousColor) {

        ModLog(
            L"One or more required Explorer symbols "
            L"were ambiguous.");
        return false;
    }

    ModLog(
        L"Resolved parity symbols: states=%p drawBar=%p "
        L"bandGetIconId=%p bandGetImageList=%p "
        L"getGroup=%p btnGroupVtable=%p "
        L"listGetIconId=%p groupSetIconId=%p "
        L"taskDestroyed=%p getHWND=%p immersiveColor=%p",
        g_symbols.getStatesFromRenderInfo,
        g_symbols.drawBar,
        g_symbols.taskBandGetIconId,
        g_symbols.taskBandGetImageList,
        g_symbols.taskBtnGroupGetGroup,
        g_symbols.taskBtnGroupITaskBtnGroupVtable,
        g_symbols.taskListGetIconId,
        g_symbols.taskGroupSetIconId,
        g_symbols.taskListTaskDestroyed,
        g_symbols.taskListGetHWND,
        g_symbols.getColorFromPreferenceImpl);

    return
        g_symbols.getStatesFromRenderInfo &&
        g_symbols.drawBar &&
        g_symbols.taskBandGetIconId &&
        g_symbols.taskBandGetImageList &&
        g_symbols.taskBtnGroupGetGroup &&
        g_symbols.taskBtnGroupITaskBtnGroupVtable &&
        g_symbols.taskListGetIconId &&
        g_symbols.taskGroupSetIconId &&
        g_symbols.taskListTaskDestroyed &&
        g_symbols.taskListGetHWND;
}

bool ValidateGetGroupAbi() {
    auto* p =
        static_cast<const BYTE*>(
            g_symbols.taskBtnGroupGetGroup);

    if (!IsReadableMemory(p, 5)) {
        return false;
    }

    // 48 8B 41 xx    mov rax,[rcx+xx]
    // C3             ret
    return p[0] == 0x48 &&
           p[1] == 0x8B &&
           p[2] == 0x41 &&
           p[4] == 0xC3;
}

bool ValidateTaskBandGetImageListAbi() {
    auto* p =
        static_cast<const BYTE*>(
            g_symbols.taskBandGetImageList);

    if (!IsReadableMemory(p, 24)) {
        return false;
    }

    // 19041/20348:
    //   49 83 20 00          and qword ptr [r8],0
    //   48 8B 89 xx...       mov rcx,[rcx+...]
    const bool modern =
        p[0] == 0x49 &&
        p[1] == 0x83 &&
        p[2] == 0x20 &&
        p[3] == 0x00 &&
        p[4] == 0x48 &&
        p[5] == 0x8B &&
        p[6] == 0x89;

    // 17763 / 18362:
    //   49 C7 00 00 00 00 00 mov qword ptr [r8],0
    //   48 8B 89 xx...        mov rcx,[rcx+...]
    const bool legacyOutClear =
        p[0] == 0x49 &&
        p[1] == 0xC7 &&
        p[2] == 0x00 &&
        p[3] == 0x00 &&
        p[4] == 0x00 &&
        p[5] == 0x00 &&
        p[6] == 0x00 &&
        p[7] == 0x48 &&
        p[8] == 0x8B &&
        p[9] == 0x89;

    // 10240 / 10586 save nonvolatile registers before clearing the out
    // parameter through the zeroed r9d value.
    static constexpr BYTE kSavedRegistersOutClear[] = {
        0x48, 0x89, 0x5C, 0x24, 0x10,
        0x48, 0x89, 0x6C, 0x24, 0x18,
        0x57, 0x48, 0x83, 0xEC, 0x20,
        0x45, 0x33, 0xC9, 0x49, 0x8B,
        0xF8, 0x4D, 0x89, 0x08,
    };
    const bool savedRegistersOutClear =
        memcmp(
            p,
            kSavedRegistersOutClear,
            sizeof(kSavedRegistersOutClear)) == 0;

    // 14393 / 15063 / 16299 clear the out parameter in a shorter prologue.
    static constexpr BYTE kShortPrologueOutClear[] = {
        0x48, 0x83, 0xEC, 0x28,
        0x45, 0x33, 0xC9,
        0x44, 0x8B, 0xDA,
        0x4D, 0x89, 0x08,
    };
    const bool shortPrologueOutClear =
        memcmp(
            p,
            kShortPrologueOutClear,
            sizeof(kShortPrologueOutClear)) == 0;

    return modern ||
           legacyOutClear ||
           savedRegistersOutClear ||
           shortPrologueOutClear;
}

bool DiscoverTaskListMemberOffset() {
    auto* start =
        static_cast<const BYTE*>(
            g_symbols.drawBar);

    if (!IsReadableMemory(
            start,
            0xB0)) {
        return false;
    }

    int foundOffset = -1;
    unsigned count = 0;

    // 17134 / 17763 / 19041 / 20348-family:
    //   mov rcx,[rcx+disp8]
    //   mov edx,[rcx+1C4h]
    for (SIZE_T i = 0;
         i + 16 <= 0xB0;
         ++i) {

        if (start[i + 0] == 0x48 &&
            start[i + 1] == 0x8B &&
            start[i + 2] == 0x49) {

            for (SIZE_T j = i + 4;
                 j + 6 <= i + 18 &&
                 j + 6 <= 0xB0;
                 ++j) {

                if (start[j + 0] == 0x8B &&
                    start[j + 1] == 0x91 &&
                    start[j + 2] == 0xC4 &&
                    start[j + 3] == 0x01 &&
                    start[j + 4] == 0x00 &&
                    start[j + 5] == 0x00) {

                    foundOffset =
                        static_cast<int>(
                            start[i + 3]);
                    ++count;
                    break;
                }
            }
        }

        // 20348:
        //   mov r10,[rcx+disp8]
        //   mov edx,[r10+1C4h]
        if (start[i + 0] == 0x4C &&
            start[i + 1] == 0x8B &&
            start[i + 2] == 0x51) {

            for (SIZE_T j = i + 4;
                 j + 7 <= i + 18 &&
                 j + 7 <= 0xB0;
                 ++j) {

                if (start[j + 0] == 0x41 &&
                    start[j + 1] == 0x8B &&
                    start[j + 2] == 0x92 &&
                    start[j + 3] == 0xC4 &&
                    start[j + 4] == 0x01 &&
                    start[j + 5] == 0x00 &&
                    start[j + 6] == 0x00) {

                    foundOffset =
                        static_cast<int>(
                            start[i + 3]);
                    ++count;
                    break;
                }
            }
        }
    }

    // Earlier Windows 10 classic taskbars kept the task-list pointer at
    // CTaskBtnGroup+0x28 but used different CTaskListWnd mode fields. Match
    // the build-family register/load pair, rather than assuming the later
    // 1C4h field exists on these builds.
    if (g_buildFamily == BuildFamily::Win10_UxThemeOrdinal &&
        g_nativeBuild <= 16299) {
        unsigned legacyMatches = 0;
        int legacyOffset = -1;

        for (SIZE_T i = 0;
             i + 4 <= 0xB0;
             ++i) {
            const bool oldR15Load =
                g_nativeBuild <= 10586 &&
                start[i + 0] == 0x4C &&
                start[i + 1] == 0x8B &&
                start[i + 2] == 0x79;

            const bool rs1R13Load =
                g_nativeBuild == 14393 &&
                start[i + 0] == 0x4C &&
                start[i + 1] == 0x8B &&
                start[i + 2] == 0x69;

            const bool rs2R12Load =
                g_nativeBuild >= 15063 &&
                start[i + 0] == 0x4C &&
                start[i + 1] == 0x8B &&
                start[i + 2] == 0x61;

            if (!oldR15Load &&
                !rs1R13Load &&
                !rs2R12Load) {
                continue;
            }

            bool hasMatchingStateRead = false;
            const SIZE_T end =
                (i + 0x30 < 0xB0)
                    ? i + 0x30
                    : 0xB0;

            for (SIZE_T j = i + 4;
                 j + 7 <= end;
                 ++j) {
                if (oldR15Load &&
                    start[j + 0] == 0x41 &&
                    start[j + 1] == 0x8B &&
                    start[j + 2] == 0x8F &&
                    start[j + 3] == 0xE0 &&
                    start[j + 4] == 0x01 &&
                    start[j + 5] == 0x00 &&
                    start[j + 6] == 0x00) {
                    hasMatchingStateRead = true;
                    break;
                }

                if (rs1R13Load &&
                    start[j + 0] == 0x41 &&
                    start[j + 1] == 0x8B &&
                    start[j + 2] == 0x8D &&
                    start[j + 3] == 0xA8 &&
                    start[j + 4] == 0x01 &&
                    start[j + 5] == 0x00 &&
                    start[j + 6] == 0x00) {
                    hasMatchingStateRead = true;
                    break;
                }

                const bool rs2R12StateRead =
                    start[j + 0] == 0x41 &&
                    start[j + 1] == 0x8B &&
                    (start[j + 2] == 0x84 ||
                     start[j + 2] == 0x8C) &&
                    start[j + 3] == 0x24 &&
                    start[j + 4] == 0xB0 &&
                    start[j + 5] == 0x01 &&
                    start[j + 6] == 0x00 &&
                    j + 8 <= end &&
                    start[j + 7] == 0x00;

                if (rs2R12Load &&
                    rs2R12StateRead) {
                    hasMatchingStateRead = true;
                    break;
                }
            }

            if (hasMatchingStateRead) {
                const int candidateOffset =
                    static_cast<int>(
                        start[i + 3]);

                if (candidateOffset == 0x28) {
                    legacyOffset = candidateOffset;
                    ++legacyMatches;
                }
            }
        }

        if (legacyMatches == 1 &&
            legacyOffset >= 0) {
            foundOffset = legacyOffset;
            count = 1;
        }
    }

    if (count != 1 ||
        foundOffset < 0) {
        ModLog(
            L"Couldn't uniquely discover native CTaskListWnd member "
            L"offset (matches=%u).",
            count);
        return false;
    }

    g_taskListMemberOffset =
        foundOffset;

    ModLog(
        L"Discovered native CTaskListWnd member offset: 0x%X",
        g_taskListMemberOffset);

    return true;
}

bool DiscoverTaskBandMemberOffset() {
    auto* getIconId =
        static_cast<const BYTE*>(
            g_symbols.taskListGetIconId);

    if (!getIconId ||
        !IsReadableMemory(
            getIconId,
            0x20)) {
        return false;
    }

    SIZE_T expectedOffset = 0x30;
    BYTE expectedLoad[] = {
        0x48, 0x8B, 0x49, 0x30,
    };

    if (g_buildFamily == BuildFamily::Win10_UxThemeOrdinal) {
        if (g_nativeBuild <= 10586) {
            expectedOffset = 0x40;
            expectedLoad[0] = 0x48;
            expectedLoad[1] = 0x8B;
            expectedLoad[2] = 0x79;
            expectedLoad[3] = 0x40;
        } else if (g_nativeBuild == 14393) {
            expectedOffset = 0x28;
            expectedLoad[0] = 0x48;
            expectedLoad[1] = 0x8B;
            expectedLoad[2] = 0x49;
            expectedLoad[3] = 0x28;
        }
    } else if (g_buildFamily == BuildFamily::Server_20348) {
        // Server 2022 loads the member through R10.
        expectedOffset = 0x30;
        expectedLoad[0] = 0x4C;
        expectedLoad[1] = 0x8B;
        expectedLoad[2] = 0x51;
        expectedLoad[3] = 0x30;
    }

    static constexpr BYTE kWin11AltLoad[] = {
        0x4C, 0x8B, 0x51, 0x30,
    };

    unsigned matches = 0;
    for (SIZE_T i = 0;
         i + sizeof(expectedLoad) <= 0x20;
         ++i) {
        if (memcmp(
                getIconId + i,
                expectedLoad,
                sizeof(expectedLoad)) == 0 ||
            (g_buildFamily == BuildFamily::Win11_Classic &&
             memcmp(
                 getIconId + i,
                 kWin11AltLoad,
                 sizeof(kWin11AltLoad)) == 0)) {
            ++matches;
        }
    }

    if (matches != 1) {
        ModLog(
            L"Couldn't validate the task-band member in "
            L"CTaskListWnd::GetIconId (family=%u matches=%u).",
            static_cast<unsigned>(g_buildFamily),
            matches);
        return false;
    }

    g_taskBandMemberOffset.store(
        static_cast<long>(expectedOffset),
        std::memory_order_release);
    ModLog(
        L"Validated native task-band member offset: 0x%Ix",
        expectedOffset);
    return true;
}

// ---------------------------------------------------------------------------
// Symbol-free offline PE/.pdata/COM-vtable resolution.
// ---------------------------------------------------------------------------

#if defined(_M_AMD64) || defined(__x86_64__)
struct PeSection {
    const BYTE* start = nullptr;
    SIZE_T size = 0;
    DWORD virtualAddress = 0;
};

struct ExplorerPeInfo {
    const BYTE* base = nullptr;
    SIZE_T imageSize = 0;
    const RUNTIME_FUNCTION* pdata = nullptr;
    SIZE_T pdataCount = 0;
    PeSection textSections[8] = {};
    SIZE_T textCount = 0;
    PeSection rdataSections[8] = {};
    SIZE_T rdataCount = 0;
};

bool ParseExplorerPe(
    HMODULE explorer,
    ExplorerPeInfo* out) {

    if (!explorer || !out) {
        return false;
    }

    *out = {};

    const BYTE* base =
        reinterpret_cast<const BYTE*>(explorer);

    if (!IsReadableMemory(
            base,
            sizeof(IMAGE_DOS_HEADER))) {
        return false;
    }

    const auto* dos =
        reinterpret_cast<const IMAGE_DOS_HEADER*>(base);

    if (dos->e_magic != IMAGE_DOS_SIGNATURE ||
        dos->e_lfanew <= 0 ||
        static_cast<SIZE_T>(dos->e_lfanew) > 0x1000000) {
        return false;
    }

    const auto* nt =
        reinterpret_cast<const IMAGE_NT_HEADERS64*>(
            base + dos->e_lfanew);

    if (!IsReadableMemory(
            nt,
            sizeof(IMAGE_NT_HEADERS64)) ||
        nt->Signature != IMAGE_NT_SIGNATURE ||
        nt->FileHeader.Machine != IMAGE_FILE_MACHINE_AMD64 ||
        nt->OptionalHeader.Magic != IMAGE_NT_OPTIONAL_HDR64_MAGIC ||
        nt->OptionalHeader.NumberOfRvaAndSizes <=
            IMAGE_DIRECTORY_ENTRY_EXCEPTION) {
        return false;
    }

    const SIZE_T imageSize =
        nt->OptionalHeader.SizeOfImage;
    if (imageSize < sizeof(IMAGE_NT_HEADERS64)) {
        return false;
    }

    const WORD numSections =
        nt->FileHeader.NumberOfSections;
    const IMAGE_SECTION_HEADER* sections =
        IMAGE_FIRST_SECTION(nt);

    if (!numSections ||
        !IsReadableMemory(
            sections,
            static_cast<SIZE_T>(numSections) *
                sizeof(IMAGE_SECTION_HEADER))) {
        return false;
    }

    out->base = base;
    out->imageSize = imageSize;

    for (WORD i = 0; i < numSections; ++i) {
        const IMAGE_SECTION_HEADER& sec = sections[i];
        DWORD rva = sec.VirtualAddress;
        SIZE_T sz =
            sec.Misc.VirtualSize
                ? sec.Misc.VirtualSize
                : sec.SizeOfRawData;

        if (!rva || !sz || rva >= imageSize) {
            continue;
        }

        if (sz > imageSize - rva) {
            sz = imageSize - rva;
        }

        const BYTE* secStart = base + rva;
        if (!IsReadableMemory(secStart, sz)) {
            continue;
        }

        const DWORD ch = sec.Characteristics;
        if ((ch & IMAGE_SCN_MEM_EXECUTE) != 0) {
            if (out->textCount < 8) {
                out->textSections[out->textCount++] = {
                    secStart,
                    sz,
                    rva,
                };
            }
        } else if ((ch & IMAGE_SCN_MEM_READ) != 0 &&
                   (ch & IMAGE_SCN_MEM_WRITE) == 0) {
            if (out->rdataCount < 8) {
                out->rdataSections[out->rdataCount++] = {
                    secStart,
                    sz,
                    rva,
                };
            }
        }
    }

    const IMAGE_DATA_DIRECTORY& excDir =
        nt->OptionalHeader.DataDirectory[
            IMAGE_DIRECTORY_ENTRY_EXCEPTION];

    if (!excDir.VirtualAddress ||
        excDir.Size < sizeof(RUNTIME_FUNCTION) ||
        static_cast<uint64_t>(excDir.VirtualAddress) +
            excDir.Size > imageSize ||
        !IsReadableMemory(
            base + excDir.VirtualAddress,
            excDir.Size)) {
        return false;
    }

    out->pdata =
        reinterpret_cast<const RUNTIME_FUNCTION*>(
            base + excDir.VirtualAddress);
    out->pdataCount =
        excDir.Size / sizeof(RUNTIME_FUNCTION);

    return out->textCount > 0 &&
           out->rdataCount > 0 &&
           out->pdataCount > 0;
}

bool IsInPeSections(
    const PeSection* sections,
    SIZE_T count,
    const void* ptr,
    SIZE_T bytes) {

    if (!ptr || !bytes) {
        return false;
    }

    const uintptr_t addr =
        reinterpret_cast<uintptr_t>(ptr);
    const uintptr_t end = addr + bytes;
    if (end < addr) {
        return false;
    }

    for (SIZE_T i = 0; i < count; ++i) {
        const uintptr_t sBegin =
            reinterpret_cast<uintptr_t>(sections[i].start);
        const uintptr_t sEnd = sBegin + sections[i].size;
        if (addr >= sBegin && end <= sEnd) {
            return true;
        }
    }

    return false;
}

bool IsInText(
    const ExplorerPeInfo& pe,
    const void* ptr,
    SIZE_T bytes = 1) {

    return IsInPeSections(
        pe.textSections,
        pe.textCount,
        ptr,
        bytes);
}

bool IsInRdata(
    const ExplorerPeInfo& pe,
    const void* ptr,
    SIZE_T bytes = sizeof(void*)) {

    return IsInPeSections(
        pe.rdataSections,
        pe.rdataCount,
        ptr,
        bytes);
}

const RUNTIME_FUNCTION* FindPdataEntryForRva(
    const ExplorerPeInfo& pe,
    DWORD rva) {

    SIZE_T lo = 0;
    SIZE_T hi = pe.pdataCount;

    while (lo < hi) {
        const SIZE_T mid = lo + (hi - lo) / 2;
        const RUNTIME_FUNCTION& rf = pe.pdata[mid];

        if (rva < rf.BeginAddress) {
            hi = mid;
        } else if (rva >= rf.EndAddress) {
            lo = mid + 1;
        } else {
            return &rf;
        }
    }

    return nullptr;
}

DWORD ResolveRootFunctionRva(
    const ExplorerPeInfo& pe,
    const RUNTIME_FUNCTION* rf) {

    static constexpr BYTE kUnwFlagChainInfo = 0x4;

    if (!rf) {
        return 0;
    }

    const RUNTIME_FUNCTION* cur = rf;

    for (unsigned depth = 0; depth < 16; ++depth) {
        DWORD unwindRva = cur->UnwindData;
        if (!unwindRva) {
            break;
        }

        if ((unwindRva & 1u) != 0) {
            const DWORD indirectRva = unwindRva & ~1u;
            if (static_cast<uint64_t>(indirectRva) +
                    sizeof(RUNTIME_FUNCTION) > pe.imageSize) {
                break;
            }
            const auto* next =
                reinterpret_cast<const RUNTIME_FUNCTION*>(
                    pe.base + indirectRva);
            if (!IsReadableMemory(next, sizeof(RUNTIME_FUNCTION))) {
                break;
            }
            cur = next;
            continue;
        }

        if (static_cast<uint64_t>(unwindRva) + 4 > pe.imageSize) {
            break;
        }

        const BYTE* unwind = pe.base + unwindRva;
        if (!IsReadableMemory(unwind, 4)) {
            break;
        }

        const BYTE flags = static_cast<BYTE>(unwind[0] >> 3);
        if ((flags & kUnwFlagChainInfo) == 0) {
            break;
        }

        const SIZE_T countOfCodes = unwind[2];
        const SIZE_T alignedCodes = (countOfCodes + 1) & ~static_cast<SIZE_T>(1);
        const SIZE_T chainOffset = 4 + alignedCodes * 2;

        if (static_cast<uint64_t>(unwindRva) +
                chainOffset + sizeof(RUNTIME_FUNCTION) >
            pe.imageSize) {
            break;
        }

        const auto* chained =
            reinterpret_cast<const RUNTIME_FUNCTION*>(
                unwind + chainOffset);
        if (!IsReadableMemory(chained, sizeof(RUNTIME_FUNCTION))) {
            break;
        }

        cur = chained;
    }

    return cur->BeginAddress;
}

const BYTE* FindUniqueRdataPattern(
    const ExplorerPeInfo& pe,
    const void* pattern,
    SIZE_T patternSize,
    SIZE_T alignment) {

    const BYTE* match = nullptr;
    unsigned count = 0;

    for (SIZE_T s = 0; s < pe.rdataCount; ++s) {
        const PeSection& sec = pe.rdataSections[s];
        for (SIZE_T off = 0;
             off + patternSize <= sec.size;
             off += alignment) {
            if (memcmp(sec.start + off, pattern, patternSize) == 0) {
                match = sec.start + off;
                ++count;
                if (count > 1) {
                    return nullptr;
                }
            }
        }
    }

    return count == 1 ? match : nullptr;
}

const BYTE* FindUniqueRdataPointer(
    const ExplorerPeInfo& pe,
    const void* target) {

    return FindUniqueRdataPattern(
        pe,
        &target,
        sizeof(target),
        sizeof(void*));
}

bool FindUniqueDirectCaller(
    const ExplorerPeInfo& pe,
    const BYTE* callee,
    DWORD* callerRootRvaOut,
    const BYTE** callSiteOut,
    const RUNTIME_FUNCTION** callRfOut) {

    DWORD foundRootRva = 0;
    const BYTE* foundCallSite = nullptr;
    const RUNTIME_FUNCTION* foundCallRf = nullptr;
    unsigned callCount = 0;

    for (SIZE_T s = 0; s < pe.textCount; ++s) {
        const PeSection& sec = pe.textSections[s];
        for (SIZE_T i = 0; i + 5 <= sec.size; ++i) {
            if (sec.start[i] != 0xE8) {
                continue;
            }

            int32_t rel = 0;
            memcpy(&rel, sec.start + i + 1, sizeof(rel));
            const BYTE* dest = sec.start + i + 5 + rel;
            if (dest != callee) {
                continue;
            }

            const DWORD callRva =
                static_cast<DWORD>(sec.virtualAddress + i);
            const RUNTIME_FUNCTION* rf =
                FindPdataEntryForRva(pe, callRva);
            if (!rf) {
                continue;
            }

            const DWORD rootRva =
                ResolveRootFunctionRva(pe, rf);
            if (!rootRva) {
                continue;
            }

            if (callCount == 0) {
                foundRootRva = rootRva;
                foundCallSite = sec.start + i;
                foundCallRf = rf;
                ++callCount;
            } else if (rootRva != foundRootRva) {
                return false;
            } else {
                ++callCount;
            }
        }
    }

    if (callCount == 0 ||
        (callSiteOut && callCount != 1) ||
        !foundRootRva ||
        !foundCallSite ||
        !foundCallRf) {
        return false;
    }

    *callerRootRvaOut = foundRootRva;
    if (callSiteOut) {
        *callSiteOut = foundCallSite;
    }
    if (callRfOut) {
        *callRfOut = foundCallRf;
    }
    return true;
}

const BYTE* FindFirstDirectCallToPdataFunction(
    const ExplorerPeInfo& pe,
    const BYTE* scanStart,
    const BYTE* scanEnd,
    const BYTE* excludeTarget) {

    if (!scanStart || !scanEnd || scanEnd <= scanStart) {
        return nullptr;
    }

    const SIZE_T len = static_cast<SIZE_T>(scanEnd - scanStart);
    for (SIZE_T i = 0; i + 5 <= len; ++i) {
        if (scanStart[i] != 0xE8) {
            continue;
        }

        int32_t rel = 0;
        memcpy(&rel, scanStart + i + 1, sizeof(rel));
        const BYTE* target = scanStart + i + 5 + rel;

        if (target == excludeTarget || !IsInText(pe, target)) {
            continue;
        }

        const DWORD targetRva =
            static_cast<DWORD>(target - pe.base);
        const RUNTIME_FUNCTION* rf =
            FindPdataEntryForRva(pe, targetRva);
        if (rf && rf->BeginAddress == targetRva) {
            return target;
        }
    }

    return nullptr;
}

bool IsValidQitabEntry(
    const ExplorerPeInfo& pe,
    const BYTE* entry) {

    if (!IsInRdata(pe, entry, 16)) {
        return false;
    }

    const void* piid = nullptr;
    DWORD dwOffset = 0;
    DWORD padding = 0;
    memcpy(&piid, entry, sizeof(piid));
    memcpy(&dwOffset, entry + 8, sizeof(dwOffset));
    memcpy(&padding, entry + 12, sizeof(padding));

    return piid != nullptr &&
           IsInRdata(pe, piid, sizeof(GUID)) &&
           dwOffset <= 0x400 &&
           (dwOffset & 7u) == 0 &&
           padding == 0;
}

SIZE_T FindQueryInterfaceCandidatesForGuid(
    const ExplorerPeInfo& pe,
    const GUID& guid,
    const BYTE** outCandidates,
    SIZE_T maxCandidates) {

    const BYTE* iidAddr = FindUniqueRdataPattern(
        pe,
        &guid,
        sizeof(guid),
        4);
    if (!iidAddr) {
        return 0;
    }

    const BYTE* qitabStarts[64] = {};
    SIZE_T qitabStartCount = 0;

    auto addUnique = [](
        const BYTE** arr,
        SIZE_T& count,
        SIZE_T capacity,
        const BYTE* val) {
        for (SIZE_T k = 0; k < count; ++k) {
            if (arr[k] == val) {
                return;
            }
        }
        if (count < capacity) {
            arr[count++] = val;
        }
    };

    for (SIZE_T s = 0; s < pe.rdataCount; ++s) {
        const PeSection& sec = pe.rdataSections[s];
        for (SIZE_T off = 0;
             off + 16 <= sec.size;
             off += sizeof(void*)) {
            const void* ptr = nullptr;
            memcpy(&ptr, sec.start + off, sizeof(ptr));
            if (ptr != iidAddr) {
                continue;
            }

            const BYTE* entry = sec.start + off;
            if (!IsValidQitabEntry(pe, entry)) {
                continue;
            }

            addUnique(qitabStarts, qitabStartCount, 64, entry);

            const BYTE* cur = entry;
            for (unsigned back = 0; back < 32; ++back) {
                if (cur < sec.start + 16) {
                    break;
                }
                const BYTE* prev = cur - 16;
                if (!IsValidQitabEntry(pe, prev)) {
                    break;
                }
                addUnique(qitabStarts, qitabStartCount, 64, prev);
                cur = prev;
            }
        }
    }

    if (qitabStartCount == 0) {
        return 0;
    }

    SIZE_T qiCount = 0;

    for (SIZE_T s = 0; s < pe.textCount; ++s) {
        const PeSection& sec = pe.textSections[s];
        for (SIZE_T i = 0; i + 7 <= sec.size; ++i) {
            // 48 8D 15 xx xx xx xx : lea rdx, [rip+disp32]
            if (sec.start[i + 0] != 0x48 ||
                sec.start[i + 1] != 0x8D ||
                sec.start[i + 2] != 0x15) {
                continue;
            }

            int32_t disp = 0;
            memcpy(&disp, sec.start + i + 3, sizeof(disp));
            const BYTE* target = sec.start + i + 7 + disp;

            bool matchesQitab = false;
            for (SIZE_T q = 0; q < qitabStartCount; ++q) {
                if (qitabStarts[q] == target) {
                    matchesQitab = true;
                    break;
                }
            }
            if (!matchesQitab) {
                continue;
            }

            const BYTE* leaAddr = sec.start + i;
            const DWORD leaRva =
                static_cast<DWORD>(sec.virtualAddress + i);
            const BYTE* qiAddr = nullptr;

            const RUNTIME_FUNCTION* rf =
                FindPdataEntryForRva(pe, leaRva);
            if (rf) {
                const DWORD rootRva =
                    ResolveRootFunctionRva(pe, rf);
                if (rootRva) {
                    qiAddr = pe.base + rootRva;
                }
            } else {
                // Leaf QueryInterface: step back 6..16 bytes from 48 8D 15
                // to 4D 8B C8 (mov r9, r8).
                for (SIZE_T delta = 6; delta <= 16; ++delta) {
                    if (i < delta) {
                        break;
                    }
                    const BYTE* cand = leaAddr - delta;
                    if (cand[0] == 0x4D &&
                        cand[1] == 0x8B &&
                        cand[2] == 0xC8) {
                        qiAddr = cand;
                        break;
                    }
                }
            }

            if (qiAddr && IsInText(pe, qiAddr)) {
                addUnique(outCandidates, qiCount, maxCandidates, qiAddr);
            }
        }
    }

    return qiCount;
}

const BYTE* FindUniqueAdjustorThunk(
    const ExplorerPeInfo& pe,
    const BYTE* targetFunc,
    BYTE subOffset) {

    const BYTE negOffset =
        static_cast<BYTE>(-static_cast<int8_t>(subOffset));

    const BYTE* match = nullptr;
    unsigned count = 0;

    for (SIZE_T s = 0; s < pe.textCount; ++s) {
        const PeSection& sec = pe.textSections[s];
        for (SIZE_T i = 0; i + 6 <= sec.size; ++i) {
            const BYTE* p = sec.start + i;
            if (p[0] != 0x48 || p[1] != 0x83) {
                continue;
            }

            const bool isSub =
                (p[2] == 0xE9 && p[3] == subOffset) ||
                (p[2] == 0xC1 && p[3] == negOffset);
            if (!isSub) {
                continue;
            }

            const BYTE* dest = nullptr;
            if (p[4] == 0xE9 && i + 9 <= sec.size) {
                int32_t rel = 0;
                memcpy(&rel, p + 5, sizeof(rel));
                dest = p + 9 + rel;
            } else if (p[4] == 0xEB) {
                int8_t rel = static_cast<int8_t>(p[5]);
                dest = p + 6 + rel;
            } else {
                continue;
            }

            if (dest != targetFunc) {
                continue;
            }

            match = p;
            ++count;
            if (count > 1) {
                return nullptr;
            }
        }
    }

    return count == 1 ? match : nullptr;
}

bool ResolveExplorerSymbolsOffline(
    HMODULE explorer) {

    ExplorerPeInfo pe = {};
    if (!ParseExplorerPe(explorer, &pe)) {
        ModLog(L"Offline resolution: failed to parse explorer.exe PE/.pdata.");
        return false;
    }

    // 1. CTaskBtnGroup::_DrawBar via 0xFF39E64D (4D E6 39 FF) occurring
    //    exactly twice in one .pdata entry -> root BeginAddress.
    static constexpr BYTE kDrawBarSentinel[4] = { 0x4D, 0xE6, 0x39, 0xFF };
    DWORD drawBarRootRva = 0;
    bool drawBarAmbiguous = false;

    for (SIZE_T i = 0; i < pe.pdataCount; ++i) {
        const RUNTIME_FUNCTION& rf = pe.pdata[i];
        if (rf.BeginAddress >= rf.EndAddress ||
            rf.EndAddress > pe.imageSize) {
            continue;
        }

        const BYTE* fnStart = pe.base + rf.BeginAddress;
        const SIZE_T fnLen = rf.EndAddress - rf.BeginAddress;
        if (fnLen < sizeof(kDrawBarSentinel) ||
            !IsReadableMemory(fnStart, fnLen)) {
            continue;
        }

        unsigned hits = 0;
        for (SIZE_T off = 0;
             off + sizeof(kDrawBarSentinel) <= fnLen;
             ++off) {
            if (memcmp(
                    fnStart + off,
                    kDrawBarSentinel,
                    sizeof(kDrawBarSentinel)) == 0) {
                ++hits;
                if (hits > 2) {
                    break;
                }
            }
        }

        if (hits == 2) {
            const DWORD rootRva = ResolveRootFunctionRva(pe, &rf);
            if (!rootRva) {
                continue;
            }
            if (!drawBarRootRva) {
                drawBarRootRva = rootRva;
            } else if (drawBarRootRva != rootRva) {
                drawBarAmbiguous = true;
                break;
            }
        }
    }

    if (drawBarAmbiguous || !drawBarRootRva) {
        ModLog(L"Offline resolution: failed to uniquely resolve _DrawBar.");
        return false;
    }

    const BYTE* drawBar = pe.base + drawBarRootRva;
    if (!IsInText(pe, drawBar) || !IsExecutableAddress(drawBar)) {
        return false;
    }

    // 2. CTaskBtnGroup::_GetStatesFromRenderInfo via unique caller of
    //    _DrawBar (_DrawRegularButton) -> first direct E8 call preceding _DrawBar.
    DWORD drawRegularRootRva = 0;
    const BYTE* drawBarCallSite = nullptr;
    const RUNTIME_FUNCTION* drawBarCallRf = nullptr;
    if (!FindUniqueDirectCaller(
            pe,
            drawBar,
            &drawRegularRootRva,
            &drawBarCallSite,
            &drawBarCallRf)) {
        ModLog(L"Offline resolution: failed to uniquely resolve _DrawRegularButton.");
        return false;
    }

    const BYTE* drawRegularButton = pe.base + drawRegularRootRva;
    const BYTE* getStates = nullptr;

    if (drawBarCallRf->BeginAddress == drawRegularRootRva) {
        getStates = FindFirstDirectCallToPdataFunction(
            pe,
            drawRegularButton,
            drawBarCallSite,
            drawBar);
    } else {
        const RUNTIME_FUNCTION* rootRf =
            FindPdataEntryForRva(pe, drawRegularRootRva);
        if (rootRf) {
            getStates = FindFirstDirectCallToPdataFunction(
                pe,
                pe.base + rootRf->BeginAddress,
                pe.base + rootRf->EndAddress,
                drawBar);
        }
        if (!getStates) {
            getStates = FindFirstDirectCallToPdataFunction(
                pe,
                pe.base + drawBarCallRf->BeginAddress,
                drawBarCallSite,
                drawBar);
        }
    }

    if (!getStates || !IsExecutableAddress(getStates)) {
        ModLog(L"Offline resolution: failed to resolve _GetStatesFromRenderInfo.");
        return false;
    }

    // 3. CTaskBtnGroup::'vftable'{for 'ITaskBtnGroup'} via unique caller of
    //    _DrawRegularButton (Render) -> unique .rdata pointer - 0xA8 (slot 21),
    //    and CTaskBtnGroup::GetGroup at slot 6 (+0x30).
    DWORD renderRootRva = 0;
    if (!FindUniqueDirectCaller(
            pe,
            drawRegularButton,
            &renderRootRva,
            nullptr,
            nullptr)) {
        ModLog(L"Offline resolution: failed to uniquely resolve CTaskBtnGroup::Render.");
        return false;
    }

    const BYTE* renderAddr = pe.base + renderRootRva;
    const BYTE* renderSlot = FindUniqueRdataPointer(pe, renderAddr);
    if (!renderSlot ||
        !IsInRdata(pe, renderSlot - 0xA8, 0xB0)) {
        ModLog(L"Offline resolution: failed to resolve ITaskBtnGroup vtable.");
        return false;
    }

    const BYTE* btnGroupVtable = renderSlot - 0xA8;
    void* getGroup = nullptr;
    memcpy(&getGroup, btnGroupVtable + 0x30, sizeof(getGroup));
    if (!IsInText(pe, getGroup) || !IsExecutableAddress(getGroup)) {
        return false;
    }

    g_symbols.drawBar = const_cast<BYTE*>(drawBar);
    g_symbols.getStatesFromRenderInfo = const_cast<BYTE*>(getStates);
    g_symbols.taskBtnGroupITaskBtnGroupVtable = const_cast<BYTE*>(btnGroupVtable);
    g_symbols.taskBtnGroupGetGroup = getGroup;

    if (!ValidateGetGroupAbi()) {
        ModLog(L"Offline resolution: ValidateGetGroupAbi failed.");
        return false;
    }

    // 4. CTaskGroup::SetIconId via IID_ITaskGroup -> QITAB -> QueryInterface
    //    -> -0x10 adjustor thunk -> vtable slot 15 (+0x78).
    static constexpr GUID kIidITaskGroup = {
        0x3AF85589, 0x678F, 0x4FB5,
        { 0x89, 0x25, 0x5A, 0x13, 0x4E, 0xBF, 0x57, 0x2C },
    };

    const BYTE* groupQiCands[16] = {};
    const SIZE_T groupQiCount = FindQueryInterfaceCandidatesForGuid(
        pe,
        kIidITaskGroup,
        groupQiCands,
        16);

    void* taskGroupSetIconId = nullptr;
    unsigned groupMatches = 0;
    for (SIZE_T i = 0; i < groupQiCount; ++i) {
        const BYTE* thunk10 =
            FindUniqueAdjustorThunk(pe, groupQiCands[i], 0x10);
        if (!thunk10) {
            continue;
        }
        const BYTE* vtable = FindUniqueRdataPointer(pe, thunk10);
        if (!vtable || !IsInRdata(pe, vtable, 0x80)) {
            continue;
        }
        void* fn = nullptr;
        memcpy(&fn, vtable + 0x78, sizeof(fn));
        if (IsInText(pe, fn) && IsExecutableAddress(fn)) {
            taskGroupSetIconId = fn;
            ++groupMatches;
        }
    }

    if (groupMatches != 1 || !taskGroupSetIconId) {
        ModLog(L"Offline resolution: failed to resolve CTaskGroup::SetIconId.");
        return false;
    }
    g_symbols.taskGroupSetIconId = taskGroupSetIconId;

    // 5. CTaskBand::GetIconId & GetImageList via IID -> QITAB -> QueryInterface
    //    -> -0x38 adjustor thunk -> vtable slots 4 (+0x20) & 5 (+0x28).
    static constexpr GUID kIidTaskBand = {
        0x79D16DE4, 0xABEE, 0x4021,
        { 0x8D, 0x9D, 0x91, 0x69, 0xB2, 0x61, 0xD6, 0x57 },
    };

    const BYTE* bandQiCands[16] = {};
    const SIZE_T bandQiCount = FindQueryInterfaceCandidatesForGuid(
        pe,
        kIidTaskBand,
        bandQiCands,
        16);

    void* taskBandGetIconId = nullptr;
    void* taskBandGetImageList = nullptr;
    unsigned bandMatches = 0;
    for (SIZE_T i = 0; i < bandQiCount; ++i) {
        const BYTE* thunk38 =
            FindUniqueAdjustorThunk(pe, bandQiCands[i], 0x38);
        if (!thunk38) {
            continue;
        }
        const BYTE* vtable = FindUniqueRdataPointer(pe, thunk38);
        if (!vtable || !IsInRdata(pe, vtable, 0x30)) {
            continue;
        }
        void* iconFn = nullptr;
        void* imgFn = nullptr;
        memcpy(&iconFn, vtable + 0x20, sizeof(iconFn));
        memcpy(&imgFn, vtable + 0x28, sizeof(imgFn));
        if (IsInText(pe, iconFn) &&
            IsExecutableAddress(iconFn) &&
            IsInText(pe, imgFn) &&
            IsExecutableAddress(imgFn)) {
            taskBandGetIconId = iconFn;
            taskBandGetImageList = imgFn;
            ++bandMatches;
        }
    }

    if (bandMatches != 1 || !taskBandGetIconId || !taskBandGetImageList) {
        ModLog(L"Offline resolution: failed to resolve CTaskBand methods.");
        return false;
    }
    g_symbols.taskBandGetIconId = taskBandGetIconId;
    g_symbols.taskBandGetImageList = taskBandGetImageList;

    if (!ValidateTaskBandGetImageListAbi()) {
        ModLog(L"Offline resolution: ValidateTaskBandGetImageListAbi failed.");
        return false;
    }

    // 6. CTaskListWnd::GetIconId, GetHWND & TaskDestroyed via IID_ITaskListUI
    //    -> QITAB -> QueryInterface (distinguished by -0x18 adjustor)
    //    -> -0x20 adjustor vtable slot 13 (+0x68) for GetIconId,
    //    -> -0x18 adjustor vtable (+0x80..+0xB0 matching 48 8B 41 E0 C3) for
    //       GetHWND and (GetHWND_slot - 0x48) for TaskDestroyed.
    static constexpr GUID kIidITaskListUI = {
        0x461E9D87, 0x724A, 0x4BE1,
        { 0x94, 0xFC, 0x7E, 0x2F, 0xFC, 0x64, 0x6B, 0xB2 },
    };

    const BYTE* listQiCands[16] = {};
    const SIZE_T listQiCount = FindQueryInterfaceCandidatesForGuid(
        pe,
        kIidITaskListUI,
        listQiCands,
        16);

    const BYTE* listThunk18 = nullptr;
    const BYTE* listThunk20 = nullptr;
    unsigned listMatches = 0;

    for (SIZE_T i = 0; i < listQiCount; ++i) {
        const BYTE* t18 =
            FindUniqueAdjustorThunk(pe, listQiCands[i], 0x18);
        const BYTE* t20 =
            FindUniqueAdjustorThunk(pe, listQiCands[i], 0x20);
        if (t18 && t20) {
            listThunk18 = t18;
            listThunk20 = t20;
            ++listMatches;
        }
    }

    if (listMatches != 1 || !listThunk18 || !listThunk20) {
        ModLog(L"Offline resolution: failed to distinguish CTaskListWnd::QueryInterface.");
        return false;
    }

    const BYTE* vtable20 = FindUniqueRdataPointer(pe, listThunk20);
    const BYTE* vtable18 = FindUniqueRdataPointer(pe, listThunk18);
    if (!vtable20 ||
        !vtable18 ||
        !IsInRdata(pe, vtable20, 0x70) ||
        !IsInRdata(pe, vtable18, 0xB8)) {
        ModLog(L"Offline resolution: failed to resolve CTaskListWnd vtables.");
        return false;
    }

    void* taskListGetIconId = nullptr;
    memcpy(&taskListGetIconId, vtable20 + 0x68, sizeof(taskListGetIconId));
    if (!IsInText(pe, taskListGetIconId) ||
        !IsExecutableAddress(taskListGetIconId)) {
        return false;
    }
    g_symbols.taskListGetIconId = taskListGetIconId;

    if (!DiscoverTaskBandMemberOffset()) {
        ModLog(L"Offline resolution: DiscoverTaskBandMemberOffset failed.");
        return false;
    }

    static constexpr BYTE kGetHwndBytes[5] = {
        0x48, 0x8B, 0x41, 0xE0, 0xC3,
    };

    void* taskListGetHWND = nullptr;
    SIZE_T getHwndSlotOffset = 0;
    unsigned getHwndMatches = 0;

    for (SIZE_T slotOff = 0x80; slotOff <= 0xB0; slotOff += sizeof(void*)) {
        void* fn = nullptr;
        memcpy(&fn, vtable18 + slotOff, sizeof(fn));
        if (IsInText(pe, fn, sizeof(kGetHwndBytes)) &&
            memcmp(fn, kGetHwndBytes, sizeof(kGetHwndBytes)) == 0) {
            taskListGetHWND = fn;
            getHwndSlotOffset = slotOff;
            ++getHwndMatches;
        }
    }

    if (getHwndMatches != 1 || !taskListGetHWND || getHwndSlotOffset < 0x48) {
        ModLog(L"Offline resolution: failed to resolve CTaskListWnd::GetHWND.");
        return false;
    }

    void* taskListTaskDestroyed = nullptr;
    memcpy(
        &taskListTaskDestroyed,
        vtable18 + getHwndSlotOffset - 0x48,
        sizeof(taskListTaskDestroyed));

    if (!IsInText(pe, taskListTaskDestroyed) ||
        !IsExecutableAddress(taskListTaskDestroyed)) {
        ModLog(L"Offline resolution: failed to resolve CTaskListWnd::TaskDestroyed.");
        return false;
    }

    g_symbols.taskListGetHWND = taskListGetHWND;
    g_symbols.taskListTaskDestroyed = taskListTaskDestroyed;

    ModLog(
        L"Resolved Explorer symbols offline: states=%p drawBar=%p "
        L"bandGetIconId=%p bandGetImageList=%p "
        L"getGroup=%p btnGroupVtable=%p "
        L"listGetIconId=%p groupSetIconId=%p "
        L"taskDestroyed=%p getHWND=%p",
        g_symbols.getStatesFromRenderInfo,
        g_symbols.drawBar,
        g_symbols.taskBandGetIconId,
        g_symbols.taskBandGetImageList,
        g_symbols.taskBtnGroupGetGroup,
        g_symbols.taskBtnGroupITaskBtnGroupVtable,
        g_symbols.taskListGetIconId,
        g_symbols.taskGroupSetIconId,
        g_symbols.taskListTaskDestroyed,
        g_symbols.taskListGetHWND);

    return true;
}
#else
bool ResolveExplorerSymbolsOffline(HMODULE) {
    return false;
}
#endif

bool VtableContainsExact(
    void* vtable,
    void* target,
    SIZE_T maxBytes = 0x300) {

    if (!vtable ||
        !target ||
        !IsReadableMemory(
            vtable,
            sizeof(void*))) {
        return false;
    }

    auto* bytes =
        static_cast<BYTE*>(
            vtable);

    for (SIZE_T offset = 0;
         offset + sizeof(void*) <=
             maxBytes;
         offset += sizeof(void*)) {

        auto* slot =
            bytes + offset;

        if (!IsReadableMemory(
                slot,
                sizeof(void*))) {
            break;
        }

        if (*reinterpret_cast<void**>(
                slot) == target) {
            return true;
        }
    }

    return false;
}

bool ValidateTaskBandInterface(
    void* taskBand) {

    if (!taskBand ||
        !IsReadableMemory(
            taskBand,
            sizeof(void*))) {
        return false;
    }

    void* vtable =
        *reinterpret_cast<void**>(
            taskBand);

    if (!vtable ||
        !IsReadableMemory(
            static_cast<BYTE*>(
                vtable) + 0x28,
            sizeof(void*))) {
        return false;
    }

    // Native CTaskListWnd::GetIconId dispatches slot +0x20 and
    // CTaskBand::GetImageList is the next slot (+0x28) in the validated native
    // task-band interface. Requiring both exact public-symbol targets makes
    // discovery fail closed instead of guessing from layout alone.
    void* getIconId =
        *reinterpret_cast<void**>(
            static_cast<BYTE*>(
                vtable) + 0x20);

    void* getImageList =
        *reinterpret_cast<void**>(
            static_cast<BYTE*>(
                vtable) + 0x28);

    return
        getIconId ==
            g_symbols.taskBandGetIconId &&
        getImageList ==
            g_symbols.taskBandGetImageList;
}

bool DiscoverTaskListSubobjects(
    void* taskList) {

    if (!taskList) {
        return false;
    }

    long iconKnown =
        g_taskListIconSubobjectOffset.load(
            std::memory_order_acquire);

    long hwndKnown =
        g_taskListHwndSubobjectOffset.load(
            std::memory_order_acquire);

    if (iconKnown >= 0 &&
        hwndKnown >= 0 &&
        g_taskBandMemberOffset.load(
            std::memory_order_acquire) >= 0) {
        return true;
    }

    const long taskBandMemberOffset =
        g_taskBandMemberOffset.load(
            std::memory_order_acquire);
    if (taskBandMemberOffset < 0) {
        return false;
    }

    int iconCandidate = -1;
    unsigned iconMatches = 0;

    int hwndCandidate = -1;
    unsigned hwndMatches = 0;

    // The supported x64 taskbar layouts place the relevant CTaskListWnd
    // interface subobjects in the first 0x80 bytes. Require exact vtable
    // membership and validate the task-band field and HWND before caching.
    for (int offset = 0;
         offset <= 0x80;
         offset +=
             static_cast<int>(
                 sizeof(void*))) {

        auto* subobject =
            static_cast<BYTE*>(
                taskList) +
            offset;

        if (!IsReadableMemory(
                subobject,
                sizeof(void*))) {
            continue;
        }

        void* vtable =
            *reinterpret_cast<void**>(
                subobject);

        if (!vtable) {
            continue;
        }

        // The validated family-specific GetIconId load identifies the task
        // band member on its CTaskListWnd interface-this. The value must be
        // the actual
        // CTaskBand interface whose slots +20/+28 are the exact symbols.
        if (VtableContainsExact(
                vtable,
                g_symbols.taskListGetIconId)) {

            auto* bandAddress =
                subobject +
                taskBandMemberOffset;

            if (IsReadableMemory(
                    bandAddress,
                    sizeof(void*))) {

                void* taskBand =
                    *reinterpret_cast<void**>(
                        bandAddress);

                if (ValidateTaskBandInterface(
                        taskBand)) {
                    iconCandidate =
                        offset;
                    ++iconMatches;
                }
            }
        }

        // GetHWND implementation is `mov rax,[rcx-20h]; ret`. Don't call it.
        // Validate the correct interface subobject by vtable membership plus
        // the field it would return being a real HWND.
        if (offset >= 0x20 &&
            VtableContainsExact(
                vtable,
                g_symbols.taskListGetHWND)) {

            auto* hwndAddress =
                subobject - 0x20;

            if (IsReadableMemory(
                    hwndAddress,
                    sizeof(HWND))) {

                HWND hwnd =
                    *reinterpret_cast<HWND*>(
                        hwndAddress);

                if (hwnd &&
                    IsWindow(hwnd)) {
                    hwndCandidate =
                        offset;
                    ++hwndMatches;
                }
            }
        }
    }

    if (iconMatches != 1 ||
        hwndMatches != 1) {

        ModLog(
            L"Couldn't uniquely discover CTaskListWnd subobjects "
            L"(iconMatches=%u hwndMatches=%u).",
            iconMatches,
            hwndMatches);

        return false;
    }

    long expected = -1;

    g_taskListIconSubobjectOffset
        .compare_exchange_strong(
            expected,
            iconCandidate,
            std::memory_order_acq_rel);

    expected = -1;

    g_taskListHwndSubobjectOffset
        .compare_exchange_strong(
            expected,
            hwndCandidate,
            std::memory_order_acq_rel);

    ModLog(
        L"Discovered crash-safe CTaskListWnd subobjects: "
        L"GetIconId-this=+0x%X GetHWND-this=+0x%X",
        iconCandidate,
        hwndCandidate);

    return true;
}

void* GetValidatedTaskBand(
    void* taskList) {

    if (!taskList ||
        !DiscoverTaskListSubobjects(
            taskList)) {
        return nullptr;
    }

    long offset =
        g_taskListIconSubobjectOffset.load(
            std::memory_order_acquire);

    if (offset < 0) {
        return nullptr;
    }

    auto* subobject =
        static_cast<BYTE*>(
            taskList) +
        offset;

    auto* bandAddress =
        subobject +
        g_taskBandMemberOffset.load(
            std::memory_order_acquire);

    if (!IsReadableMemory(
            bandAddress,
            sizeof(void*))) {
        return nullptr;
    }

    void* taskBand =
        *reinterpret_cast<void**>(
            bandAddress);

    return
        ValidateTaskBandInterface(
            taskBand)
            ? taskBand
            : nullptr;
}

HWND GetTaskListHwnd(
    void* taskList) {

    if (!taskList ||
        !DiscoverTaskListSubobjects(
            taskList)) {
        return nullptr;
    }

    long offset =
        g_taskListHwndSubobjectOffset.load(
            std::memory_order_acquire);

    if (offset < 0x20) {
        return nullptr;
    }

    auto* hwndAddress =
        static_cast<BYTE*>(
            taskList) +
        offset -
        0x20;

    if (!IsReadableMemory(
            hwndAddress,
            sizeof(HWND))) {
        return nullptr;
    }

    HWND hwnd =
        *reinterpret_cast<HWND*>(
            hwndAddress);

    return
        hwnd &&
        IsWindow(hwnd)
            ? hwnd
            : nullptr;
}

bool HasOrdinaryColorCallContext(
    const BYTE* start,
    SIZE_T callOffset) {

    bool sawR9One = false;
    bool sawR8Zero = false;

    const SIZE_T windowStart =
        callOffset > 0x20
            ? callOffset - 0x20
            : 0;

    for (SIZE_T j = windowStart;
         j < callOffset;
         ++j) {

        if (j + 6 <= callOffset &&
            start[j + 0] == 0x41 &&
            start[j + 1] == 0xB9 &&
            start[j + 2] == 0x01 &&
            start[j + 3] == 0x00 &&
            start[j + 4] == 0x00 &&
            start[j + 5] == 0x00) {
            sawR9One = true;
        }

        if (j + 3 <= callOffset &&
            start[j + 0] == 0x45 &&
            start[j + 1] == 0x33 &&
            start[j + 2] == 0xC0) {
            sawR8Zero = true;
        }
    }

    return sawR9One && sawR8Zero;
}

bool HasUxThemeOrdinalColorCallContext(
    const BYTE* start,
    SIZE_T callOffset) {

    bool sawR9One = false;
    bool sawR9FromR12 = false;
    bool sawR9FromR13 = false;
    bool sawR12One = false;
    bool sawR13One = false;
    bool sawR8Zero = false;
    bool sawEdxFromEbx = false;

    const SIZE_T windowStart =
        callOffset > 0xA0
            ? callOffset - 0xA0
            : 0;

    for (SIZE_T j = windowStart;
         j < callOffset;
         ++j) {
        if (j + 6 <= callOffset &&
            start[j + 0] == 0x41 &&
            start[j + 1] == 0xB9 &&
            start[j + 2] == 0x01 &&
            start[j + 3] == 0x00 &&
            start[j + 4] == 0x00 &&
            start[j + 5] == 0x00) {
            sawR9One = true;
        }

        if (j + 3 <= callOffset &&
            start[j + 0] == 0x45 &&
            start[j + 1] == 0x8B &&
            start[j + 2] == 0xCC) {
            sawR9FromR12 = true;
        }

        if (j + 3 <= callOffset &&
            start[j + 0] == 0x45 &&
            start[j + 1] == 0x8B &&
            start[j + 2] == 0xCD) {
            sawR9FromR13 = true;
        }

        if (j + 6 <= callOffset &&
            start[j + 0] == 0x41 &&
            start[j + 1] == 0xBC &&
            start[j + 2] == 0x01 &&
            start[j + 3] == 0x00 &&
            start[j + 4] == 0x00 &&
            start[j + 5] == 0x00) {
            sawR12One = true;
        }

        if (j + 6 <= callOffset &&
            start[j + 0] == 0x41 &&
            start[j + 1] == 0xBD &&
            start[j + 2] == 0x01 &&
            start[j + 3] == 0x00 &&
            start[j + 4] == 0x00 &&
            start[j + 5] == 0x00) {
            sawR13One = true;
        }

        if (j + 3 <= callOffset &&
            start[j + 0] == 0x45 &&
            start[j + 1] == 0x33 &&
            start[j + 2] == 0xC0) {
            sawR8Zero = true;
        }

        if (j + 2 <= callOffset &&
            start[j + 0] == 0x8B &&
            start[j + 1] == 0xD3) {
            sawEdxFromEbx = true;
        }
    }

    const bool sawExpectedR9Setup =
        sawR9One ||
        (sawR9FromR12 && sawR12One) ||
        (sawR9FromR13 && sawR13One);

    return sawExpectedR9Setup &&
           sawR8Zero &&
           sawEdxFromEbx;
}

bool DiscoverImmersiveImplColorCallsite() {
    auto* start =
        static_cast<BYTE*>(
            g_symbols.drawBar);

    auto* target =
        static_cast<BYTE*>(
            g_symbols.getColorFromPreferenceImpl);

    HMODULE explorer =
        GetModuleHandleW(nullptr);

    if (!start ||
        !explorer ||
        !IsExecutableAddress(start) ||
        (target && !IsExecutableAddress(target)) ||
        !IsReadableMemory(
            start,
            0x240)) {
        return false;
    }

    BYTE* match = nullptr;
    BYTE* matchedTarget = nullptr;
    unsigned count = 0;

    for (SIZE_T i = 0;
         i + 5 <= 0x240;
         ++i) {

        if (start[i] != 0xE8) {
            continue;
        }

        int32_t displacement = 0;
        memcpy(
            &displacement,
            start + i + 1,
            sizeof(displacement));

        BYTE* destination =
            start + i + 5 +
            displacement;

        if (target) {
            if (destination != target) {
                continue;
            }
        } else if (!IsExecutableAddressInModule(
                       explorer,
                       destination)) {
            continue;
        }

        if (!HasOrdinaryColorCallContext(
                start,
                i)) {
            continue;
        }

        match = start + i;
        matchedTarget = destination;
        ++count;
    }

    if (count != 1 ||
        !match ||
        !matchedTarget) {
        ModLog(
            L"Expected exactly one ordinary direct _DrawBar color call; "
            L"found %u.",
            count);
        return false;
    }

    if (!g_symbols.getColorFromPreferenceImpl) {
        g_symbols.getColorFromPreferenceImpl =
            matchedTarget;
    }

    g_exactColorCallReturn =
        match + 5;
    g_colorSourceTarget =
        matchedTarget;
    g_colorSourceHookKind =
        ColorSourceHookKind::ImmersiveImpl;

    ModLog(
        L"Validated ordinary _DrawBar direct color call=%p "
        L"exact return=%p target=%p.",
        match,
        g_exactColorCallReturn,
        matchedTarget);

    return true;
}

bool DiscoverApplyColorHSBThresholdCallsite() {
    auto* start =
        static_cast<BYTE*>(
            g_symbols.drawBar);

    HMODULE explorer =
        GetModuleHandleW(nullptr);

    if (!start ||
        !explorer ||
        !IsExecutableAddress(start) ||
        !IsReadableMemory(
            start,
            0x240)) {
        return false;
    }

    BYTE* match = nullptr;
    BYTE* matchedTarget = nullptr;
    unsigned count = 0;

    // Win11 classic _DrawBar calls ApplyColorHSBThreshold directly followed
    // by `mov r9d, eax` (44 8B C8).
    for (SIZE_T i = 0;
         i + 8 <= 0x240;
         ++i) {

        if (start[i] != 0xE8 ||
            start[i + 5] != 0x44 ||
            start[i + 6] != 0x8B ||
            start[i + 7] != 0xC8) {
            continue;
        }

        int32_t displacement = 0;
        memcpy(
            &displacement,
            start + i + 1,
            sizeof(displacement));

        BYTE* destination =
            start + i + 5 +
            displacement;

        if (!IsExecutableAddressInModule(
                explorer,
                destination)) {
            continue;
        }

        match = start + i;
        matchedTarget = destination;
        ++count;
    }

    if (count != 1 ||
        !match ||
        !matchedTarget) {
        ModLog(
            L"Expected exactly one ApplyColorHSBThreshold call in "
            L"_DrawBar; found %u.",
            count);
        return false;
    }

    g_exactColorCallReturn =
        match + 5;
    g_colorSourceTarget =
        matchedTarget;
    g_colorSourceHookKind =
        ColorSourceHookKind::ApplyColorHSBThreshold;

    ModLog(
        L"Validated Win11 classic ApplyColorHSBThreshold call=%p "
        L"exact return=%p target=%p.",
        match,
        g_exactColorCallReturn,
        matchedTarget);

    return true;
}

HMODULE g_loadedUxThemeModule = nullptr;
HMODULE g_loadedComctl32Module = nullptr;

bool DiscoverUxThemeOrdinalColorCallsite() {
    bool loadedUxTheme = false;
    HMODULE uxTheme =
        GetModuleHandleW(
            L"uxtheme.dll");

    if (!uxTheme) {
        uxTheme =
            LoadLibraryW(
                L"uxtheme.dll");
        loadedUxTheme = (uxTheme != nullptr);
    }

    if (!uxTheme) {
        return false;
    }

    auto releaseUxThemeIfLoaded = [&]() {
        if (loadedUxTheme) {
            FreeLibrary(uxTheme);
            loadedUxTheme = false;
        }
    };

    void* target =
        reinterpret_cast<void*>(
            GetProcAddress(
                uxTheme,
                MAKEINTRESOURCEA(121)));

    HMODULE explorer =
        GetModuleHandleW(nullptr);

    auto* start =
        static_cast<BYTE*>(
            g_symbols.drawBar);

    if (!target ||
        !explorer ||
        !start ||
        !IsExecutableAddressInModule(
            uxTheme,
            target) ||
        !IsReadableMemory(
            start,
            0x240)) {
        releaseUxThemeIfLoaded();
        return false;
    }

    BYTE* match = nullptr;
    SIZE_T matchedCallLength = 0;
    unsigned count = 0;

    for (SIZE_T i = 0;
         i + 6 <= 0x240;
         ++i) {

        SIZE_T callLength = 0;
        SIZE_T displacementOffset = 0;

        if (i + 7 <= 0x240 &&
            start[i + 0] == 0x48 &&
            start[i + 1] == 0xFF &&
            start[i + 2] == 0x15) {
            callLength = 7;
            displacementOffset = 3;
        } else if (start[i + 0] == 0xFF &&
                   start[i + 1] == 0x15) {
            callLength = 6;
            displacementOffset = 2;
        } else {
            continue;
        }

        int32_t displacement = 0;
        memcpy(
            &displacement,
            start + i + displacementOffset,
            sizeof(displacement));

        BYTE* iatSlot =
            start + i + callLength +
            displacement;

        if (!IsAddressInModule(
                explorer,
                iatSlot,
                sizeof(void*))) {
            continue;
        }

        void* destination =
            *reinterpret_cast<void**>(
                iatSlot);

        if (destination != target ||
            !HasUxThemeOrdinalColorCallContext(
                start,
                i)) {
            continue;
        }

        match = start + i;
        matchedCallLength = callLength;
        ++count;
        i += callLength - 1;
    }

    if (count != 1 ||
        !match) {
        ModLog(
            L"Expected exactly one ordinary UxTheme ordinal-121 "
            L"call; found %u.",
            count);
        releaseUxThemeIfLoaded();
        return false;
    }

    if (loadedUxTheme) {
        if (g_loadedUxThemeModule) {
            FreeLibrary(uxTheme);
        } else {
            g_loadedUxThemeModule = uxTheme;
        }
        loadedUxTheme = false;
    }

    g_exactColorCallReturn =
        match + matchedCallLength;
    g_colorSourceTarget =
        target;
    g_colorSourceHookKind =
        ColorSourceHookKind::UxThemeOrdinal121;

    ModLog(
        L"Validated UxTheme ordinal-121 color call=%p "
        L"exact return=%p target=%p.",
        match,
        g_exactColorCallReturn,
        target);

    return true;
}

bool DiscoverExactColorCallsite() {
    if (g_buildFamily ==
        BuildFamily::Win10_UxThemeOrdinal) {
        return
            DiscoverUxThemeOrdinalColorCallsite();
    }

    if (g_buildFamily ==
        BuildFamily::Win11_Classic) {
        return
            DiscoverApplyColorHSBThresholdCallsite();
    }

    return
        DiscoverImmersiveImplColorCallsite();
}

bool ResolveImageListExport() {
    bool loadedComctl32 = false;
    HMODULE comctl32 =
        GetModuleHandleW(
            L"comctl32.dll");

    if (!comctl32) {
        comctl32 =
            LoadLibraryW(
                L"comctl32.dll");
        loadedComctl32 = (comctl32 != nullptr);
    }

    if (!comctl32) {
        return false;
    }

    g_ImageListGetIcon =
        reinterpret_cast<
            ImageListGetIcon_t>(
                GetProcAddress(
                    comctl32,
                    "ImageList_GetIcon"));

    g_ImageListGetIconSize =
        reinterpret_cast<
            ImageListGetIconSize_t>(
                GetProcAddress(
                    comctl32,
                    "ImageList_GetIconSize"));

    const bool ok =
        g_ImageListGetIcon != nullptr &&
        g_ImageListGetIconSize != nullptr;
    if (loadedComctl32) {
        if (!ok || g_loadedComctl32Module) {
            FreeLibrary(comctl32);
        } else {
            g_loadedComctl32Module = comctl32;
        }
    }
    return ok;
}

// ---------------------------------------------------------------------------
// ITaskBtnGroup subobject discovery.
// ---------------------------------------------------------------------------

bool GetTaskGroupAndTaskList(
    void* rawTaskBtnGroup,
    void** taskGroupOut,
    void** taskListOut) {

    if (!rawTaskBtnGroup ||
        !taskGroupOut ||
        !taskListOut ||
        g_taskListMemberOffset < 0) {
        return false;
    }

    long offset =
        g_iTaskBtnGroupSubobjectOffset.load(
            std::memory_order_acquire);

    if (offset == -1) {
        int candidate = -1;
        unsigned matches = 0;

        for (int current = 0;
             current <= 0x50;
             current +=
                 static_cast<int>(
                     sizeof(void*))) {

            auto* address =
                static_cast<BYTE*>(
                    rawTaskBtnGroup) +
                current;

            if (!IsReadableMemory(
                    address,
                    sizeof(void*))) {
                continue;
            }

            void* vtable =
                *reinterpret_cast<void**>(
                    address);

            if (vtable ==
                g_symbols.taskBtnGroupITaskBtnGroupVtable) {
                candidate = current;
                ++matches;
            }
        }

        long resolved =
            matches == 1
                ? candidate
                : -2;

        long expected = -1;

        g_iTaskBtnGroupSubobjectOffset
            .compare_exchange_strong(
                expected,
                resolved,
                std::memory_order_acq_rel);

        offset =
            g_iTaskBtnGroupSubobjectOffset.load(
                std::memory_order_acquire);

        if (offset >= 0) {
            ModLog(
                L"Discovered ITaskBtnGroup subobject "
                L"offset: 0x%lX",
                offset);
        } else {
            ModLog(
                L"Couldn't uniquely discover "
                L"ITaskBtnGroup subobject offset.");
        }
    }

    if (offset < 0) {
        return false;
    }

    auto* iTaskBtnGroupThis =
        static_cast<BYTE*>(
            rawTaskBtnGroup) +
        offset;

    if (!IsReadableMemory(
            iTaskBtnGroupThis,
            sizeof(void*)) ||
        *reinterpret_cast<void**>(
            iTaskBtnGroupThis) !=
            g_symbols.taskBtnGroupITaskBtnGroupVtable) {
        return false;
    }

    void* taskGroup =
        g_TaskBtnGroupGetGroup(
            iTaskBtnGroupThis);

    auto* taskListAddress =
        static_cast<BYTE*>(
            rawTaskBtnGroup) +
        g_taskListMemberOffset;

    if (!IsReadableMemory(
            taskListAddress,
            sizeof(void*))) {
        return false;
    }

    void* taskList =
        *reinterpret_cast<void**>(
            taskListAddress);

    if (!taskGroup ||
        !taskList) {
        return false;
    }

    *taskGroupOut =
        taskGroup;
    *taskListOut =
        taskList;

    return true;
}

// ---------------------------------------------------------------------------
// renderInfo -> ITaskItem association.
//
// Consume-on-read is deliberate: if _DrawBar is ever reached without a fresh
// _GetStatesFromRenderInfo call, an old mapping cannot be mistaken for the
// current draw. A consumed null item is distinct from "not found"; null is the
// valid grouped/glommed case.
// ---------------------------------------------------------------------------

struct RenderItemEntry {
    const void* btnGroup = nullptr;
    const void* renderInfo = nullptr;
    void* taskItem = nullptr;
};

constexpr unsigned
    kRenderItemEntries = 8;

thread_local RenderItemEntry
    g_renderItems[kRenderItemEntries] = {};

thread_local unsigned
    g_renderItemWrite = 0;

void RememberRenderItem(
    const void* btnGroup,
    const void* renderInfo,
    void* taskItem) {

    if (!btnGroup ||
        !renderInfo) {
        return;
    }

    // renderInfo is commonly stack-backed and can be reused. Replace any
    // pending association for this button group and address so an older
    // association cannot win merely because it occupies a later ring slot.
    for (RenderItemEntry& existing :
         g_renderItems) {
        if (existing.btnGroup ==
                btnGroup &&
            existing.renderInfo ==
                renderInfo) {
            existing = {};
        }
    }

    RenderItemEntry& entry =
        g_renderItems[
            g_renderItemWrite %
            kRenderItemEntries];

    entry.btnGroup =
        btnGroup;
    entry.renderInfo =
        renderInfo;
    entry.taskItem =
        taskItem;

    ++g_renderItemWrite;
}

bool ConsumeRenderItem(
    const void* btnGroup,
    const void* renderInfo,
    void** taskItemOut) {

    if (!btnGroup ||
        !renderInfo ||
        !taskItemOut) {
        return false;
    }

    for (unsigned distance = 0;
         distance <
             kRenderItemEntries;
         ++distance) {

        unsigned index =
            (g_renderItemWrite +
             kRenderItemEntries -
             1 -
             distance) %
            kRenderItemEntries;

        RenderItemEntry& entry =
            g_renderItems[index];

        if (entry.btnGroup ==
                btnGroup &&
            entry.renderInfo ==
                renderInfo) {

            *taskItemOut =
                entry.taskItem;

            entry.btnGroup =
                nullptr;
            entry.renderInfo =
                nullptr;
            entry.taskItem =
                nullptr;

            return true;
        }
    }

    // A renderInfo pointer can be reused by the caller with another button
    // group. Once an unmatched draw proves that the old association cannot
    // belong to this draw, discard same-address entries so a later stack
    // reuse cannot inherit an unrelated task item.
    for (RenderItemEntry& entry :
         g_renderItems) {
        if (entry.renderInfo ==
            renderInfo) {
            entry = {};
        }
    }

    return false;
}

// ---------------------------------------------------------------------------
// ExplorerPatcher-compatible hot-track cache state.
//
// EP stores this state inside CTaskGroup / ITaskItem. We keep an external cache
// keyed by the same logical identity: (ITaskGroup, ITaskItem). item==nullptr
// is the group-level cache.
// ---------------------------------------------------------------------------

enum class HotColorState : BYTE {
    Uninitialized = 0,
    Value = 1,
    NoDominantColor = 2,
};

struct HotColorEntry {
    HotColorEntry* next = nullptr;
    void* taskGroup = nullptr;
    void* taskItem = nullptr;
    DWORD colorRef = 0;
    HotColorState state =
        HotColorState::Uninitialized;
};

// ExplorerPatcher stores the hot color directly in CTaskGroup / ITaskItem, so
// it has no arbitrary entry-count limit. The Windhawk backend can't extend
// those native objects safely, therefore it mirrors the same logical state in
// a small process-heap linked list. Allocation failure simply leaves the color
// uncached; the current draw still succeeds and a later draw can retry.
SRWLOCK
    g_hotColorLock = SRWLOCK_INIT;

HotColorEntry*
    g_hotColorHead = nullptr;

HotColorEntry* FindHotColorEntryLocked(
    void* taskGroup,
    void* taskItem) {

    if (!taskGroup) {
        return nullptr;
    }

    for (HotColorEntry* entry =
             g_hotColorHead;
         entry;
         entry = entry->next) {

        if (entry->taskGroup ==
                taskGroup &&
            entry->taskItem ==
                taskItem) {
            return entry;
        }
    }

    return nullptr;
}

bool ReadHotColorState(
    void* taskGroup,
    void* taskItem,
    HotColorState* stateOut,
    DWORD* colorRefOut) {

    if (!taskGroup ||
        !stateOut ||
        !colorRefOut) {
        return false;
    }

    bool found = false;

    AcquireSRWLockShared(
        &g_hotColorLock);

    HotColorEntry* entry =
        FindHotColorEntryLocked(
            taskGroup,
            taskItem);

    if (entry) {
        *stateOut =
            entry->state;
        *colorRefOut =
            entry->colorRef;
        found = true;
    }

    ReleaseSRWLockShared(
        &g_hotColorLock);

    return found;
}

// Returns false only when a new entry was needed and allocation failed.
// Updating an existing entry never allocates.
bool StoreHotColorState(
    void* taskGroup,
    void* taskItem,
    HotColorState state,
    DWORD colorRef) {

    if (!taskGroup) {
        return false;
    }

    AcquireSRWLockExclusive(
        &g_hotColorLock);

    HotColorEntry* entry =
        FindHotColorEntryLocked(
            taskGroup,
            taskItem);

    if (!entry) {
        entry =
            static_cast<HotColorEntry*>(
                HeapAlloc(
                    GetProcessHeap(),
                    HEAP_ZERO_MEMORY,
                    sizeof(HotColorEntry)));

        if (!entry) {
            ReleaseSRWLockExclusive(
                &g_hotColorLock);
            return false;
        }

        entry->taskGroup =
            taskGroup;
        entry->taskItem =
            taskItem;
        entry->next =
            g_hotColorHead;
        g_hotColorHead =
            entry;
    }

    entry->state =
        state;
    entry->colorRef =
        colorRef;

    ReleaseSRWLockExclusive(
        &g_hotColorLock);

    return true;
}

void ResetHotColor(
    void* taskGroup,
    void* taskItem) {

    if (!taskGroup) {
        return;
    }

    AcquireSRWLockExclusive(
        &g_hotColorLock);

    HotColorEntry** link =
        &g_hotColorHead;

    while (*link) {
        HotColorEntry* entry =
            *link;

        if (entry->taskGroup ==
                taskGroup &&
            entry->taskItem ==
                taskItem) {

            *link =
                entry->next;

            HeapFree(
                GetProcessHeap(),
                0,
                entry);
            break;
        }

        link =
            &entry->next;
    }

    ReleaseSRWLockExclusive(
        &g_hotColorLock);
}

void RemoveDestroyedHotColors(
    void* taskGroup,
    void* taskItem) {

    if (!taskGroup &&
        !taskItem) {
        return;
    }

    AcquireSRWLockExclusive(
        &g_hotColorLock);

    HotColorEntry** link =
        &g_hotColorHead;

    while (*link) {
        HotColorEntry* entry =
            *link;

        const bool itemMatch =
            taskItem &&
            entry->taskItem ==
                taskItem;

        const bool groupDestroyMatch =
            taskGroup &&
            !taskItem &&
            entry->taskGroup ==
                taskGroup;

        const bool groupLevelMatch =
            taskGroup &&
            entry->taskGroup ==
                taskGroup &&
            entry->taskItem ==
                nullptr;

        if (itemMatch ||
            groupDestroyMatch ||
            groupLevelMatch) {

            *link =
                entry->next;

            HeapFree(
                GetProcessHeap(),
                0,
                entry);
            continue;
        }

        link =
            &entry->next;
    }

    ReleaseSRWLockExclusive(
        &g_hotColorLock);
}

void FreeAllHotColors() {
    AcquireSRWLockExclusive(
        &g_hotColorLock);

    HotColorEntry* entry =
        g_hotColorHead;
    g_hotColorHead =
        nullptr;

    while (entry) {
        HotColorEntry* next =
            entry->next;

        HeapFree(
            GetProcessHeap(),
            0,
            entry);

        entry = next;
    }

    ReleaseSRWLockExclusive(
        &g_hotColorLock);
}

// ---------------------------------------------------------------------------
// Exact ExplorerPatcher dominant-color extractor.
// ---------------------------------------------------------------------------

enum class ExtractColorResult {
    InfrastructureFailure,
    Color,
    NoDominantColor,
};

ExtractColorResult ExtractEpHotTrackColor(
    HICON icon,
    int width,
    int height,
    DWORD* colorRefOut) {

    if (!icon || !colorRefOut) {
        return ExtractColorResult::InfrastructureFailure;
    }

    if (width <= 0 ||
        height <= 0 ||
        width > 256 ||
        height > 256) {
        return ExtractColorResult::InfrastructureFailure;
    }

    BITMAPINFO bmi = {};
    bmi.bmiHeader.biSize =
        sizeof(BITMAPINFOHEADER);
    bmi.bmiHeader.biWidth =
        width;
    bmi.bmiHeader.biHeight =
        -height;
    bmi.bmiHeader.biPlanes =
        1;
    bmi.bmiHeader.biBitCount =
        32;
    bmi.bmiHeader.biCompression =
        BI_RGB;

    HDC screen =
        GetDC(nullptr);

    if (!screen) {
        return ExtractColorResult::InfrastructureFailure;
    }

    HDC memory =
        CreateCompatibleDC(
            screen);

    void* pixels = nullptr;

    HBITMAP bitmap =
        CreateDIBSection(
            screen,
            &bmi,
            DIB_RGB_COLORS,
            &pixels,
            nullptr,
            0);

    ReleaseDC(
        nullptr,
        screen);

    if (!memory ||
        !bitmap ||
        !pixels) {

        if (bitmap) {
            DeleteObject(bitmap);
        }

        if (memory) {
            DeleteDC(memory);
        }

        return ExtractColorResult::InfrastructureFailure;
    }

    HGDIOBJ oldBitmap =
        SelectObject(
            memory,
            bitmap);

    if (!oldBitmap ||
        oldBitmap == HGDI_ERROR) {
        DeleteObject(bitmap);
        DeleteDC(memory);
        return ExtractColorResult::InfrastructureFailure;
    }

    ZeroMemory(
        pixels,
        static_cast<SIZE_T>(
            width) *
        static_cast<SIZE_T>(
            height) *
        4);

    BOOL drawn =
        DrawIconEx(
            memory,
            0,
            0,
            icon,
            width,
            height,
            0,
            nullptr,
            DI_NORMAL);

    if (!drawn) {
        SelectObject(memory, oldBitmap);
        DeleteObject(bitmap);
        DeleteDC(memory);
        return ExtractColorResult::InfrastructureFailure;
    }

    struct Bucket {
        uint32_t count = 0;
        uint64_t b = 0;
        uint64_t g = 0;
        uint64_t r = 0;
    };

    Bucket buckets[27] = {};
    uint32_t total = 0;

    {
        BYTE* bytes =
            static_cast<BYTE*>(
                pixels);

        SIZE_T pixelCount =
            static_cast<SIZE_T>(
                width) *
            static_cast<SIZE_T>(
                height);

        for (SIZE_T i = 0;
             i < pixelCount;
             ++i) {

            BYTE* pixel =
                bytes + i * 4;

            BYTE b = pixel[0];
            BYTE g = pixel[1];
            BYTE r = pixel[2];
            BYTE a = pixel[3];

            if (a == 0) {
                continue;
            }

            // EP un-premultiplies all nonzero-alpha pixels. Skipping the
            // division at alpha==255 is mathematically identical.
            if (a != 255) {
                b = static_cast<BYTE>(std::min<unsigned>(
                    255u,
                    (static_cast<unsigned>(
                         b) *
                     255u) /
                        a));

                g = static_cast<BYTE>(std::min<unsigned>(
                    255u,
                    (static_cast<unsigned>(
                         g) *
                     255u) /
                        a));

                r = static_cast<BYTE>(std::min<unsigned>(
                    255u,
                    (static_cast<unsigned>(
                         r) *
                     255u) /
                        a));
            }

            BYTE maxChannel = r;
            if (g > maxChannel) {
                maxChannel = g;
            }
            if (b > maxChannel) {
                maxChannel = b;
            }

            BYTE minChannel = r;
            if (g < minChannel) {
                minChannel = g;
            }
            if (b < minChannel) {
                minChannel = b;
            }

            // EP: (max - min) > 0x30.
            if (static_cast<unsigned>(
                    maxChannel) -
                    static_cast<unsigned>(
                        minChannel) <=
                0x30u) {
                continue;
            }

            // Exact 3-way bucket boundaries emitted by EP's multiply-high
            // sequence: 0..85, 86..171, 172..255.
            unsigned rBin =
                static_cast<unsigned>(
                    r) /
                86u;

            unsigned gBin =
                static_cast<unsigned>(
                    g) /
                86u;

            unsigned bBin =
                static_cast<unsigned>(
                    b) /
                86u;

            if (rBin > 2) rBin = 2;
            if (gBin > 2) gBin = 2;
            if (bBin > 2) bBin = 2;

            unsigned bucketIndex =
                9u * rBin +
                3u * gBin +
                bBin;

            Bucket& bucket =
                buckets[
                    bucketIndex];

            ++bucket.count;
            bucket.b += b;
            bucket.g += g;
            bucket.r += r;

            ++total;
        }
    }

    bool foundColor = false;

    if (total) {
        const Bucket* best = nullptr;

        // First bucket wins ties, matching EP's strict-greater scan.
        for (const Bucket& bucket :
             buckets) {

            if (bucket.count &&
                (!best ||
                 bucket.count >
                     best->count)) {
                best = &bucket;
            }
        }

        if (best &&
            best->count) {

            int share =
                MulDiv(
                    static_cast<int>(
                        best->count),
                    100,
                    static_cast<int>(
                        total));

            if (share >= 7) {
                BYTE b =
                    static_cast<BYTE>(
                        best->b /
                        best->count);

                BYTE g =
                    static_cast<BYTE>(
                        best->g /
                        best->count);

                BYTE r =
                    static_cast<BYTE>(
                        best->r /
                        best->count);

                // EP returns COLORREF order: 0x00BBGGRR.
                *colorRefOut =
                    static_cast<DWORD>(r) |
                    (static_cast<DWORD>(g)
                     << 8) |
                    (static_cast<DWORD>(b)
                     << 16);

                foundColor = true;
            }
        }
    }

    SelectObject(
        memory,
        oldBitmap);

    DeleteObject(bitmap);
    DeleteDC(memory);

    return foundColor
        ? ExtractColorResult::Color
        : ExtractColorResult::NoDominantColor;
}

// ---------------------------------------------------------------------------
// EP's "no dominant icon color" fallback.
//
// Old EP does NOT invent a neutral color. It reads:
//   GetThemeColor(taskListTheme, part 5, state 0, TMT_HOTTRACKING=1627)
// and caches the result. The mod re-queries the current task-list theme when it
// needs this fallback, so a first failed query or later theme change cannot pin
// an outdated color. If the theme handle is null or the query fails, it uses
// COLORREF 0x00FFFF00.
//
// v0.7.2 uses the native CTaskListWnd's actual HWND and GetWindowTheme(), so
// vertical/small-icon/composited TaskBand2 variants use the theme handle which
// Windows has already associated with that specific task-list window instead
// of reopening a guessed base class.
// ---------------------------------------------------------------------------

DWORD GetEpFallbackColorRef(
    HWND taskListHwnd) {

    if (!taskListHwnd) {
        return 0x00FFFF00;
    }

    HMODULE uxTheme =
        GetModuleHandleW(
            L"uxtheme.dll");

    if (!uxTheme) {
        return 0x00FFFF00;
    }

    using GetWindowTheme_t =
        HANDLE(WINAPI*)(HWND);

    using GetThemeColor_t =
        HRESULT(WINAPI*)(
            HANDLE,
            int,
            int,
            int,
            COLORREF*);

    auto getWindowTheme =
        reinterpret_cast<
            GetWindowTheme_t>(
                GetProcAddress(
                    uxTheme,
                    "GetWindowTheme"));

    auto getThemeColor =
        reinterpret_cast<
            GetThemeColor_t>(
                GetProcAddress(
                    uxTheme,
                    "GetThemeColor"));

    if (!getWindowTheme ||
        !getThemeColor) {
        return 0x00FFFF00;
    }

    HANDLE theme =
        getWindowTheme(taskListHwnd);
    if (!theme) {
        return 0x00FFFF00;
    }

    struct FallbackCache {
        HWND hwnd = nullptr;
        HANDLE theme = nullptr;
        DWORD color = 0x00FFFF00;
        ULONGLONG validUntil = 0;
    };

    thread_local FallbackCache cache;
    const ULONGLONG now = GetTickCount64();
    if (cache.hwnd == taskListHwnd &&
        cache.theme == theme &&
        now < cache.validUntil) {
        return cache.color;
    }

    COLORREF color = 0;
    constexpr int kTmtHotTracking = 1627;
    if (FAILED(
            getThemeColor(
                theme,
                5,
                0,
                kTmtHotTracking,
                &color))) {
        return 0x00FFFF00;
    }

    cache.hwnd = taskListHwnd;
    cache.theme = theme;
    cache.color = color;
    cache.validUntil = now + 500;
    return color;
}

// ---------------------------------------------------------------------------
// Synchronous same-paint hot-track resolution.
// ---------------------------------------------------------------------------

enum class ResolveResult {
    InfrastructureFailure,
    Color,
    NoDominantColor,
};

UINT GetTaskListDpi(
    void* taskList,
    HDC hdc) {

    HWND hwnd =
        GetTaskListHwnd(
            taskList);

    if (hwnd) {
        using GetDpiForWindow_t =
            UINT(WINAPI*)(HWND);

        static GetDpiForWindow_t getDpiForWindow = [] {
            HMODULE user32 =
                GetModuleHandleW(L"user32.dll");
            return user32
                ? reinterpret_cast<GetDpiForWindow_t>(
                      GetProcAddress(
                          user32,
                          "GetDpiForWindow"))
                : nullptr;
        }();

        UINT dpi =
            getDpiForWindow
                ? getDpiForWindow(hwnd)
                : 0;

        if (dpi > 0 &&
            dpi <= 960) {
            return dpi;
        }
    }

    // Safe fallback used by the known-good v0.6 path.
    int dpi =
        hdc
            ? GetDeviceCaps(
                  hdc,
                  LOGPIXELSX)
            : 0;

    if (dpi <= 0 ||
        dpi > 960) {
        dpi = 96;
    }

    return static_cast<UINT>(
        dpi);
}

ResolveResult ResolveHotTrackColor(
    HDC hdc,
    void* taskGroup,
    void* taskList,
    void* taskItem,
    DWORD* colorRefOut) {

    if (!taskGroup ||
        !taskList ||
        !colorRefOut ||
        !g_TaskBandGetIconId ||
        !g_TaskBandGetImageList ||
        !g_ImageListGetIcon ||
        !g_ImageListGetIconSize) {
        return
            ResolveResult::
                InfrastructureFailure;
    }

    void* taskBand =
        GetValidatedTaskBand(
            taskList);

    if (!taskBand) {
        return
            ResolveResult::
                InfrastructureFailure;
    }

    int iconId = -2;

    HRESULT hr =
        g_TaskBandGetIconId(
            taskBand,
            taskGroup,
            taskItem,
            0,
            &iconId);

    if (FAILED(hr) ||
        iconId < 0) {
        return
            ResolveResult::
                InfrastructureFailure;
    }

    UINT dpi =
        GetTaskListDpi(
            taskList,
            hdc);

    if (!dpi) {
        return
            ResolveResult::
                InfrastructureFailure;
    }

    HIMAGELIST imageList =
        nullptr;

    hr =
        g_TaskBandGetImageList(
            taskBand,
            dpi,
            &imageList);

    if (FAILED(hr) ||
        !imageList) {
        return
            ResolveResult::
                InfrastructureFailure;
    }

    int iconWidth = 0;
    int iconHeight = 0;
    if (!g_ImageListGetIconSize(
            imageList,
            &iconWidth,
            &iconHeight) ||
        iconWidth <= 0 ||
        iconHeight <= 0) {
        return
            ResolveResult::
                InfrastructureFailure;
    }

    constexpr UINT
        kEpImageListGetIconFlags =
            0x8001;

    HICON icon =
        g_ImageListGetIcon(
            imageList,
            iconId,
            kEpImageListGetIconFlags);

    if (!icon) {
        return
            ResolveResult::
                InfrastructureFailure;
    }

    DWORD colorRef = 0;

    const ExtractColorResult extracted =
        ExtractEpHotTrackColor(
            icon,
            iconWidth,
            iconHeight,
            &colorRef);

    DestroyIcon(icon);

    if (extracted ==
        ExtractColorResult::InfrastructureFailure) {
        return
            ResolveResult::
                InfrastructureFailure;
    }

    if (extracted ==
        ExtractColorResult::NoDominantColor) {
        return
            ResolveResult::
                NoDominantColor;
    }

    *colorRefOut =
        colorRef;

    return
        ResolveResult::Color;
}

bool GetOrResolveHotTrackColor(
    HDC hdc,
    void* taskGroup,
    void* taskList,
    void* taskItem,
    DWORD* colorRefOut) {

    if (!taskGroup ||
        !colorRefOut) {
        return false;
    }

    HotColorState state =
        HotColorState::
            Uninitialized;
    DWORD cached = 0;

    if (ReadHotColorState(
            taskGroup,
            taskItem,
            &state,
            &cached)) {

        if (state ==
            HotColorState::Value) {
            *colorRefOut =
                cached;
            return true;
        }

        if (state ==
            HotColorState::
                NoDominantColor) {

            HWND hwnd =
                GetTaskListHwnd(
                    taskList);

            *colorRefOut =
                GetEpFallbackColorRef(
                    hwnd);
            return true;
        }
    }

    DWORD resolved = 0;

    ResolveResult result =
        ResolveHotTrackColor(
            hdc,
            taskGroup,
            taskList,
            taskItem,
            &resolved);

    if (result ==
        ResolveResult::Color) {

        (void)StoreHotColorState(
            taskGroup,
            taskItem,
            HotColorState::Value,
            resolved);

        *colorRefOut =
            resolved;

        bool expected = false;

        if (g_loggedFirstResolve
                .compare_exchange_strong(
                    expected,
                    true)) {

            DWORD visualRgb =
                ((resolved &
                  0x0000FF) << 16) |
                (resolved &
                 0x00FF00) |
                ((resolved &
                  0xFF0000) >> 16);

            ModLog(
                L"First same-paint EP-style color "
                L"resolved: group=%p item=%p "
                L"visualRGB=#%06X colorRef=0x%06X",
                taskGroup,
                taskItem,
                visualRgb,
                resolved);
        }

        return true;
    }

    if (result ==
        ResolveResult::
            NoDominantColor) {

        (void)StoreHotColorState(
            taskGroup,
            taskItem,
            HotColorState::
                NoDominantColor,
            0);

        HWND hwnd =
            GetTaskListHwnd(
                taskList);

        DWORD fallback =
            GetEpFallbackColorRef(
                hwnd);

        *colorRefOut =
            fallback;

        bool expected = false;

        if (g_loggedFirstThemeFallback
                .compare_exchange_strong(
                    expected,
                    true)) {

            DWORD visualRgb =
                ((fallback &
                  0x0000FF) << 16) |
                (fallback &
                 0x00FF00) |
                ((fallback &
                  0xFF0000) >> 16);

            ModLog(
                L"First EP no-dominant-color "
                L"fallback: visualRGB=#%06X "
                L"colorRef=0x%06X",
                visualRgb,
                fallback);
        }

        return true;
    }

    // Infrastructure failure: EP leaves the caller's already initialized
    // native source color untouched.
    return false;
}

// ---------------------------------------------------------------------------
// Short _DrawBar context for exact source-color substitution.
// ---------------------------------------------------------------------------

struct DrawFrame {
    DWORD colorRef = 0;
    bool haveColor = false;
    bool awaitingMainBarStretch = false;
    uintptr_t indicatorKey = 0;
};

constexpr unsigned
    kDrawStackDepth = 8;

thread_local DrawFrame
    g_drawStack[kDrawStackDepth] = {};

thread_local unsigned
    g_drawDepth = 0;

thread_local bool
    g_drawOverflow = false;

DrawFrame* CurrentDrawFrame() {
    if (g_drawDepth == 0 ||
        g_drawDepth >
            kDrawStackDepth) {
        return nullptr;
    }

    return
        &g_drawStack[
            g_drawDepth - 1];
}

// ---------------------------------------------------------------------------
// Hooks.
// ---------------------------------------------------------------------------

void __fastcall
GetStatesFromRenderInfo_Hook(
    void* pThis,
    const void* renderInfo,
    bool unknownBool,
    void* taskItem,
    void* renderInfoStates) {
    wh_common::ActiveHookGuard activeGuard(g_hookDrain);

    g_GetStatesFromRenderInfo_Original(
        pThis,
        renderInfo,
        unknownBool,
        taskItem,
        renderInfoStates);

    if (g_hookDrain.IsUnloading() || g_epModulePresent.load()) {
        return;
    }

    RememberRenderItem(
        pThis,
        renderInfo,
        taskItem);
}

HRESULT __fastcall
TaskGroupSetIconId_Hook(
    void* taskGroup,
    void* taskItem,
    int iconId) {
    wh_common::ActiveHookGuard activeGuard(g_hookDrain);

    HRESULT hr =
        g_TaskGroupSetIconId_Original(
            taskGroup,
            taskItem,
            iconId);

    if (g_hookDrain.IsUnloading() || g_epModulePresent.load()) {
        return hr;
    }

    // ExplorerPatcher's CTaskGroup::SetIconId resets its hot-track value to
    // 0xFF000000 for every icon ID except -2 (the "not loaded yet" sentinel).
    if (iconId != -2) {
        ResetHotColor(
            taskGroup,
            taskItem);

        bool expected = false;

        if (g_loggedFirstReset
                .compare_exchange_strong(
                    expected,
                    true)) {

            ModLog(
                L"First EP-style hot-color reset: "
                L"group=%p item=%p iconId=%d",
                taskGroup,
                taskItem,
                iconId);
        }
    }

    return hr;
}

HRESULT __fastcall
TaskListTaskDestroyed_Hook(
    void* pThis,
    void* taskGroup,
    void* taskItem,
    int flags) {
    wh_common::ActiveHookGuard activeGuard(g_hookDrain);

    if (!g_hookDrain.IsUnloading() && !g_epModulePresent.load()) {
        RemoveDestroyedHotColors(
            taskGroup,
            taskItem);
    }

    return
        g_TaskListTaskDestroyed_Original(
            pThis,
            taskGroup,
            taskItem,
            flags);
}

HRESULT __fastcall
TaskListTaskDestroyedLegacy_Hook(
    void* pThis,
    void* taskGroup,
    void* taskItem) {
    wh_common::ActiveHookGuard activeGuard(g_hookDrain);

    if (!g_hookDrain.IsUnloading() && !g_epModulePresent.load()) {
        RemoveDestroyedHotColors(
            taskGroup,
            taskItem);
    }

    return
        g_TaskListTaskDestroyedLegacy_Original(
            pThis,
            taskGroup,
            taskItem);
}

void __fastcall
DrawBar_Hook(
    void* pThis,
    HDC hdc,
    const void* renderInfo,
    const void* renderInfoStates) {
    wh_common::ActiveHookGuard activeGuard(g_hookDrain);

    if (g_hookDrain.IsUnloading() || g_epModulePresent.load()) {
        g_DrawBar_Original(
            pThis,
            hdc,
            renderInfo,
            renderInfoStates);
        return;
    }


    if (g_drawDepth >=
        kDrawStackDepth) {

        bool oldOverflow =
            g_drawOverflow;
        g_drawOverflow = true;

        g_DrawBar_Original(
            pThis,
            hdc,
            renderInfo,
            renderInfoStates);

        g_drawOverflow =
            oldOverflow;
        return;
    }

    DrawFrame& frame =
        g_drawStack[
            g_drawDepth++];

    frame = {};
    frame.indicatorKey = reinterpret_cast<uintptr_t>(pThis);

    void* taskItem = nullptr;

    const Settings settings =
        GetSettingsCopy();

    if (settings.source == ColorSource::Icon &&
        settings.strength > 0 &&
        ConsumeRenderItem(
            pThis,
            renderInfo,
            &taskItem)) {

        if (taskItem) {
            frame.indicatorKey = reinterpret_cast<uintptr_t>(taskItem);
        }

        void* taskGroup = nullptr;
        void* taskList = nullptr;

        if (GetTaskGroupAndTaskList(
                pThis,
                &taskGroup,
                &taskList)) {

            DWORD colorRef = 0;

            if (GetOrResolveHotTrackColor(
                    hdc,
                    taskGroup,
                    taskList,
                    taskItem,
                    &colorRef)) {

                frame.colorRef = colorRef;
                frame.haveColor = true;
            }
        }
    } else {
        void* ignored = nullptr;
        ConsumeRenderItem(
            pThis,
            renderInfo,
            &ignored);
    }

    g_DrawBar_Original(
        pThis,
        hdc,
        renderInfo,
        renderInfoStates);

    --g_drawDepth;
}

DWORD ColorRefToSourceRgb(DWORD colorRef) {
    const DWORD r = colorRef & 0xFF;
    const DWORD g = (colorRef >> 8) & 0xFF;
    const DWORD b = (colorRef >> 16) & 0xFF;
    return (r << 16) | (g << 8) | b;
}

DWORD SourceRgbToColorRef(DWORD sourceRgb) {
    const DWORD r = (sourceRgb >> 16) & 0xFF;
    const DWORD g = (sourceRgb >> 8) & 0xFF;
    const DWORD b = sourceRgb & 0xFF;
    return r | (g << 8) | (b << 16);
}

DWORD SwapRedBlue(DWORD color) {
    return (color & 0xFF00FF00) |
           ((color & 0x000000FF) << 16) |
           ((color & 0x00FF0000) >> 16);
}

bool ComputeReplacementSourceRgb(
    const Settings& settings,
    const DrawFrame* frame,
    DWORD nativeSourceRgb,
    DWORD* blendedSourceRgbOut,
    DWORD* rawIconColorOut,
    DWORD* selectedSourceColorOut,
    bool* usedIconColorOut,
    bool* usedFallbackColorOut) {

    bool haveSelectedColor = false;
    bool usedIconColor = false;
    bool usedFallbackColor = false;
    DWORD rawIconColor = 0;
    DWORD selectedSourceColor = 0;

    if (settings.source == ColorSource::Fixed) {
        selectedSourceColor = settings.fixedColor;
        haveSelectedColor = true;
    } else if (frame && frame->haveColor) {
        rawIconColor =
            ColorRefToSourceRgb(frame->colorRef);

        const RgbColor rawRgb =
            SourceColorToRgb(rawIconColor);

        const int rawSaturation =
            static_cast<int>(std::lround(
                HsvSaturation(rawRgb) * 100.0));
        const int rawBrightness =
            static_cast<int>(std::lround(
                HsvBrightness(rawRgb) * 100.0));

        if (rawSaturation >= settings.filterMinRawSaturation &&
            rawBrightness >= settings.filterMinRawBrightness &&
            rawBrightness <= settings.filterMaxRawBrightness) {

            RgbColor processed =
                ProcessIconColor(rawRgb, settings);
            selectedSourceColor =
                RgbToSourceColor(processed);
            haveSelectedColor = true;
            usedIconColor = true;
        }
    }

    if (!haveSelectedColor &&
        settings.source == ColorSource::Icon &&
        settings.fallback == FallbackMode::Fixed) {
        selectedSourceColor = settings.fixedColor;
        haveSelectedColor = true;
        usedFallbackColor = true;
    }

    if (!haveSelectedColor) {
        return false;
    }

    RgbColor selected =
        SourceColorToRgb(selectedSourceColor);
    selected =
        ApplyTintAndPalette(selected, settings);

    const RgbColor nativeRgb =
        SourceColorToRgb(nativeSourceRgb);
    const RgbColor blended =
        BlendRgb(
            nativeRgb,
            selected,
            settings.strength / 100.0);

    *blendedSourceRgbOut = RgbToSourceColor(blended);
    *rawIconColorOut = rawIconColor;
    *selectedSourceColorOut = selectedSourceColor;
    *usedIconColorOut = usedIconColor;
    *usedFallbackColorOut = usedFallbackColor;
    return true;
}

DWORD __fastcall
GetColorFromPreferenceImpl_Hook(
    const void* preference,
    int colorType,
    bool unknownBool,
    int highContrastCacheMode) {
    wh_common::ActiveHookGuard activeGuard(g_hookDrain);

    DWORD nativeColor =
        g_ColorSource_Original(
            preference,
            colorType,
            unknownBool,
            highContrastCacheMode);

    if (g_hookDrain.IsUnloading() ||
        g_epModulePresent.load() ||
        g_drawOverflow ||
        __builtin_return_address(0) !=
            g_exactColorCallReturn) {
        return nativeColor;
    }

    const Settings settings =
        GetSettingsCopy();

    DrawFrame* frame = CurrentDrawFrame();
    if (frame && settings.finalOutputEnabled) {
        frame->awaitingMainBarStretch = true;
    }

    DWORD workingSourceRgb =
        ColorRefToSourceRgb(nativeColor & 0x00FFFFFF);
    bool substituted = false;
    DWORD rawIconColor = 0;
    DWORD selectedSourceColor = 0;
    bool usedIconColor = false;
    bool usedFallbackColor = false;

    if (settings.source != ColorSource::Native &&
        settings.strength > 0) {
        DWORD blendedSourceRgb = 0;
        if (ComputeReplacementSourceRgb(
                settings,
                frame,
                workingSourceRgb,
                &blendedSourceRgb,
                &rawIconColor,
                &selectedSourceColor,
                &usedIconColor,
                &usedFallbackColor)) {
            workingSourceRgb = blendedSourceRgb;
            substituted = true;
        }
    }

    if (settings.rhythmDoctorSyncEnabled &&
        settings.rhythmDoctorSyncStrength > 0) {
        bool rdApplied = false;
        const uintptr_t indicatorKey =
            frame ? frame->indicatorKey : 0;
        const RgbColor synced =
            RhythmDoctorSync::ApplyColorSync(
                SourceColorToRgb(workingSourceRgb),
                settings,
                indicatorKey,
                &rdApplied);
        if (rdApplied) {
            workingSourceRgb = RgbToSourceColor(synced);
            substituted = true;
        }
    }

    if (!substituted) {
        return nativeColor;
    }

    const DWORD replacement =
        (nativeColor & 0xFF000000) |
        SourceRgbToColorRef(workingSourceRgb);

    bool shouldLog = settings.logEverySubstitution;
    if (!shouldLog) {
        bool expected = false;
        shouldLog =
            g_firstSubstitutionLogged.compare_exchange_strong(
                expected,
                true);
    }

    if (shouldLog) {
        ModLog(
            L"Indicator color (native classic): native=0x%08X "
            L"rawIcon=0x%06X selected=0x%06X replacement=0x%08X "
            L"icon=%d fallback=%d strength=%d.",
            nativeColor,
            rawIconColor,
            selectedSourceColor,
            replacement,
            usedIconColor,
            usedFallbackColor,
            settings.strength);
    }

    return replacement;
}

int WINAPI StretchDIBits_Hook(
    HDC hdc,
    int xDest,
    int yDest,
    int destWidth,
    int destHeight,
    int xSrc,
    int ySrc,
    int srcWidth,
    int srcHeight,
    const void* lpBits,
    const BITMAPINFO* lpbmi,
    UINT iUsage,
    DWORD rop) {
    wh_common::ActiveHookGuard activeGuard(g_hookDrain);

    if (!g_hookDrain.IsUnloading() &&
        !g_epModulePresent.load() &&
        !g_drawOverflow) {
        DrawFrame* frame = CurrentDrawFrame();
        if (frame &&
            frame->awaitingMainBarStretch &&
            xSrc == 0 &&
            ySrc == 0 &&
            srcWidth == 1 &&
            srcHeight == 1 &&
            lpBits &&
            lpbmi &&
            lpbmi->bmiHeader.biSize >= sizeof(BITMAPINFOHEADER) &&
            lpbmi->bmiHeader.biWidth == 1 &&
            std::abs(lpbmi->bmiHeader.biHeight) == 1 &&
            lpbmi->bmiHeader.biBitCount == 32 &&
            iUsage == DIB_RGB_COLORS &&
            rop == SRCCOPY) {

            frame->awaitingMainBarStretch = false;

            const Settings settings = GetSettingsCopy();
            if (settings.finalOutputEnabled) {
                BYTE pixel[4] = {};
                memcpy(pixel, lpBits, sizeof(pixel));

                const BYTE a = pixel[3];
                BYTE r = 0;
                BYTE g = 0;
                BYTE b = 0;

                if (a > 0) {
                    const double invA = 255.0 / static_cast<double>(a);
                    b = static_cast<BYTE>(std::clamp<long>(
                        std::lround(pixel[0] * invA), 0L, 255L));
                    g = static_cast<BYTE>(std::clamp<long>(
                        std::lround(pixel[1] * invA), 0L, 255L));
                    r = static_cast<BYTE>(std::clamp<long>(
                        std::lround(pixel[2] * invA), 0L, 255L));
                }

                const DWORD argb =
                    (static_cast<DWORD>(a) << 24) |
                    (static_cast<DWORD>(r) << 16) |
                    (static_cast<DWORD>(g) << 8) |
                    static_cast<DWORD>(b);

                const DWORD adjusted =
                    ApplyFinalOutputAdjustments(argb, settings);

                const BYTE newA =
                    static_cast<BYTE>((adjusted >> 24) & 0xFF);
                const BYTE newR =
                    static_cast<BYTE>((adjusted >> 16) & 0xFF);
                const BYTE newG =
                    static_cast<BYTE>((adjusted >> 8) & 0xFF);
                const BYTE newB =
                    static_cast<BYTE>(adjusted & 0xFF);

                const double alphaScale =
                    static_cast<double>(newA) / 255.0;
                BYTE adjustedPixel[4] = {
                    static_cast<BYTE>(std::clamp<long>(
                        std::lround(newB * alphaScale), 0L, 255L)),
                    static_cast<BYTE>(std::clamp<long>(
                        std::lround(newG * alphaScale), 0L, 255L)),
                    static_cast<BYTE>(std::clamp<long>(
                        std::lround(newR * alphaScale), 0L, 255L)),
                    newA,
                };

                return g_StretchDIBits_Original(
                    hdc,
                    xDest,
                    yDest,
                    destWidth,
                    destHeight,
                    xSrc,
                    ySrc,
                    srcWidth,
                    srcHeight,
                    adjustedPixel,
                    lpbmi,
                    iUsage,
                    rop);
            }
        }
    }

    return g_StretchDIBits_Original(
        hdc,
        xDest,
        yDest,
        destWidth,
        destHeight,
        xSrc,
        ySrc,
        srcWidth,
        srcHeight,
        lpBits,
        lpbmi,
        iUsage,
        rop);
}

DWORD __fastcall
ApplyColorHSBThreshold_Hook(
    DWORD sourceColor,
    DWORD parameter1,
    DWORD parameter2) {
    wh_common::ActiveHookGuard activeGuard(g_hookDrain);

    const DWORD nativeSourceColor = sourceColor;

    if (g_hookDrain.IsUnloading() ||
        g_epModulePresent.load() ||
        g_drawOverflow ||
        __builtin_return_address(0) !=
            g_exactColorCallReturn) {
        return g_ApplyColorHSBThreshold_Original(
            sourceColor,
            parameter1,
            parameter2);
    }

    const Settings settings = GetSettingsCopy();
    bool substituted = false;
    DWORD rawIconColor = 0;
    DWORD selectedSourceColor = 0;
    bool usedIconColor = false;
    bool usedFallbackColor = false;

    if (settings.source != ColorSource::Native &&
        settings.strength > 0) {
        DrawFrame* frame = CurrentDrawFrame();
        DWORD blendedSourceRgb = 0;

        if (ComputeReplacementSourceRgb(
                settings,
                frame,
                ColorRefToSourceRgb(nativeSourceColor & 0x00FFFFFF),
                &blendedSourceRgb,
                &rawIconColor,
                &selectedSourceColor,
                &usedIconColor,
                &usedFallbackColor)) {
            sourceColor =
                (nativeSourceColor & 0xFF000000) |
                SourceRgbToColorRef(blendedSourceRgb);
            substituted = true;
        }
    }

    if (settings.rhythmDoctorSyncEnabled &&
        settings.rhythmDoctorSyncStrength > 0) {
        bool rdApplied = false;
        DrawFrame* rdFrame = CurrentDrawFrame();
        const uintptr_t indicatorKey =
            rdFrame ? rdFrame->indicatorKey : 0;
        const RgbColor synced =
            RhythmDoctorSync::ApplyColorSync(
                SourceColorToRgb(
                    ColorRefToSourceRgb(sourceColor & 0x00FFFFFF)),
                settings,
                indicatorKey,
                &rdApplied);
        if (rdApplied) {
            sourceColor =
                (sourceColor & 0xFF000000) |
                SourceRgbToColorRef(RgbToSourceColor(synced));
            substituted = true;
        }
    }

    DWORD transformed = g_ApplyColorHSBThreshold_Original(
        sourceColor,
        parameter1,
        parameter2);

    if (settings.finalOutputEnabled) {
        transformed = SwapRedBlue(
            ApplyFinalOutputAdjustments(
                SwapRedBlue(transformed),
                settings));
    }

    if (substituted || settings.finalOutputEnabled) {
        bool shouldLog = settings.logEverySubstitution;
        if (!shouldLog) {
            bool expected = false;
            shouldLog =
                g_firstSubstitutionLogged.compare_exchange_strong(
                    expected,
                    true);
        }

        if (shouldLog) {
            ModLog(
                L"Indicator color (Win11 classic): native=0x%08X "
                L"rawIcon=0x%06X selected=0x%06X source=0x%08X "
                L"transformed=0x%08X icon=%d fallback=%d strength=%d.",
                nativeSourceColor,
                rawIconColor,
                selectedSourceColor,
                sourceColor,
                transformed,
                usedIconColor,
                usedFallbackColor,
                settings.strength);
        }
    }

    return transformed;
}



enum class InitResult { NotApplicable, Hooked, Failed };

InitResult Initialize() {
    if (g_epModulePresent.load()) {
        return InitResult::NotApplicable;
    }

    ModLog(L"Inspecting native classic taskbar backend.");

    if (!IsApplicableBuild()) {
        return InitResult::NotApplicable;
    }

    HMODULE explorer = GetModuleHandleW(nullptr);
    if (!explorer) return InitResult::Failed;

    if (!ResolveExplorerSymbolsOffline(explorer)) {
        ModLog(L"Offline Explorer symbol resolution did not succeed; falling back to public symbols.");
        g_symbols = {};
        g_taskBandMemberOffset.store(-1, std::memory_order_release);
        if (!FindExplorerSymbols(explorer)) {
            ModLog(L"Required Microsoft public symbols weren't resolved; native backend failed closed.");
            return InitResult::Failed;
        }
    }

    if (!ValidateGetGroupAbi() ||
        !ValidateTaskBandGetImageListAbi() ||
        !DiscoverTaskListMemberOffset() ||
        !DiscoverTaskBandMemberOffset() ||
        !DiscoverExactColorCallsite() ||
        !ResolveImageListExport()) {
        ModLog(L"One or more native ABI/callsite validations failed; native backend failed closed.");
        return InitResult::Failed;
    }

    g_TaskBandGetIconId = reinterpret_cast<TaskBandGetIconId_t>(g_symbols.taskBandGetIconId);
    g_TaskBandGetImageList = reinterpret_cast<TaskBandGetImageList_t>(g_symbols.taskBandGetImageList);
    g_TaskBtnGroupGetGroup = reinterpret_cast<TaskBtnGroupGetGroup_t>(g_symbols.taskBtnGroupGetGroup);

    bool ok = true;
    ok &= !!Wh_SetFunctionHook(g_symbols.getStatesFromRenderInfo,
        reinterpret_cast<void*>(GetStatesFromRenderInfo_Hook),
        reinterpret_cast<void**>(&g_GetStatesFromRenderInfo_Original));
    ok &= !!Wh_SetFunctionHook(g_symbols.drawBar,
        reinterpret_cast<void*>(DrawBar_Hook),
        reinterpret_cast<void**>(&g_DrawBar_Original));
    ok &= !!Wh_SetFunctionHook(g_symbols.taskGroupSetIconId,
        reinterpret_cast<void*>(TaskGroupSetIconId_Hook),
        reinterpret_cast<void**>(&g_TaskGroupSetIconId_Original));
    if (g_nativeBuild >= 17763 ||
        g_buildFamily == BuildFamily::Win10_18362 ||
        g_buildFamily == BuildFamily::Win10_19041 ||
        g_buildFamily == BuildFamily::Server_20348 ||
        g_buildFamily == BuildFamily::Win11_Classic) {
        ok &= !!Wh_SetFunctionHook(
            g_symbols.taskListTaskDestroyed,
            reinterpret_cast<void*>(
                TaskListTaskDestroyed_Hook),
            reinterpret_cast<void**>(
                &g_TaskListTaskDestroyed_Original));
    } else {
        ok &= !!Wh_SetFunctionHook(
            g_symbols.taskListTaskDestroyed,
            reinterpret_cast<void*>(
                TaskListTaskDestroyedLegacy_Hook),
            reinterpret_cast<void**>(
                &g_TaskListTaskDestroyedLegacy_Original));
    }
    if (g_colorSourceHookKind == ColorSourceHookKind::ApplyColorHSBThreshold) {
        ok &= !!Wh_SetFunctionHook(g_colorSourceTarget,
            reinterpret_cast<void*>(ApplyColorHSBThreshold_Hook),
            reinterpret_cast<void**>(&g_ApplyColorHSBThreshold_Original));
    } else {
        ok &= !!Wh_SetFunctionHook(g_colorSourceTarget,
            reinterpret_cast<void*>(GetColorFromPreferenceImpl_Hook),
            reinterpret_cast<void**>(&g_ColorSource_Original));

        HMODULE gdiModule = GetModuleHandleW(L"gdi32full.dll");
        if (!gdiModule) {
            gdiModule = GetModuleHandleW(L"gdi32.dll");
        }
        void* stretchDIBits = gdiModule
            ? reinterpret_cast<void*>(GetProcAddress(gdiModule, "StretchDIBits"))
            : nullptr;
        if (stretchDIBits) {
            ok &= !!Wh_SetFunctionHook(
                stretchDIBits,
                reinterpret_cast<void*>(StretchDIBits_Hook),
                reinterpret_cast<void**>(&g_StretchDIBits_Original));
        } else {
            ModLog(L"StretchDIBits not found; native finalOutput adjustments unavailable.");
        }
    }

    if (!ok) {
        ModLog(L"One or more native classic-taskbar hooks failed.");
        return InitResult::Failed;
    }

    g_hooked.store(true);

    const wchar_t* familyName = L"unknown";
    switch (g_buildFamily) {
        case BuildFamily::Win10_UxThemeOrdinal:
            familyName = L"Windows 10 10240-17763 (UxTheme ordinal)";
            break;
        case BuildFamily::Win10_18362:
            familyName = L"Windows 10 18362-18363";
            break;
        case BuildFamily::Win10_19041:
            familyName = L"19041-19045";
            break;
        case BuildFamily::Server_20348:
            familyName = L"20348";
            break;
        case BuildFamily::Win11_Classic:
            familyName = L"Windows 11 22000-22631 (UndockingDisabled)";
            break;
        default:
            break;
    }

    ModLog(
        L"Native classic-taskbar colored-indicator backend hooked "
        L"(family=%s colorHook=%d).",
        familyName,
        static_cast<int>(
            g_colorSourceHookKind));

    if (g_buildFamily == BuildFamily::Win10_UxThemeOrdinal ||
        g_buildFamily == BuildFamily::Win10_18362 ||
        g_buildFamily == BuildFamily::Server_20348 ||
        g_buildFamily == BuildFamily::Win11_Classic) {
        ModLog(
            L"Native family %s is statically validated against the supplied "
            L"Explorer/PDB pair but has not yet been runtime stress-tested.",
            familyName);
    }

    return InitResult::Hooked;
}

bool IsHooked() { return g_hooked.load(); }
void Uninitialize() {
    FreeAllHotColors();
    g_ImageListGetIcon = nullptr;
    g_ImageListGetIconSize = nullptr;
    if (g_loadedComctl32Module) {
        FreeLibrary(g_loadedComctl32Module);
        g_loadedComctl32Module = nullptr;
    }
    if (g_loadedUxThemeModule) {
        FreeLibrary(g_loadedUxThemeModule);
        g_loadedUxThemeModule = nullptr;
    }
}

} // namespace NativeWin10

HMODULE WINAPI LoadLibraryExW_Hook(
    LPCWSTR lpLibFileName,
    HANDLE hFile,
    DWORD dwFlags) {
    wh_common::ActiveHookGuard activeGuard(g_hookDrain);

    HMODULE module =
        g_LoadLibraryExW_Original(
            lpLibFileName,
            hFile,
            dwFlags);
    const DWORD savedError = GetLastError();

    if (g_hookDrain.IsUnloading()) {
        SetLastError(savedError);
        return module;
    }

    constexpr DWORD kNonExecutableLoadFlags =
        LOAD_LIBRARY_AS_DATAFILE |
        LOAD_LIBRARY_AS_IMAGE_RESOURCE |
        LOAD_LIBRARY_AS_DATAFILE_EXCLUSIVE;

    if (module &&
        (dwFlags & kNonExecutableLoadFlags) == 0 &&
        (reinterpret_cast<ULONG_PTR>(module) & 3) == 0 &&
        IsExplorerPatcherTaskbarModule(
            module)) {

        g_epModulePresent.store(true);

        bool hooksQueued = false;
        if (HookExplorerPatcherTaskbar(
                module,
                &hooksQueued) &&
            hooksQueued) {
            if (g_modAfterInitReached.load(
                    std::memory_order_acquire)) {
                QueueDeferredEpHookApply();
            } else {
                // Hook operations cannot be explicitly applied from inside
                // ModInit. Defer the explicit apply until Wh_ModAfterInit.
                g_epApplyDeferredUntilAfterInit.store(
                    true,
                    std::memory_order_release);
                if (g_modAfterInitReached.load(
                        std::memory_order_acquire) &&
                    g_epApplyDeferredUntilAfterInit.exchange(
                        false,
                        std::memory_order_acq_rel)) {
                    QueueDeferredEpHookApply();
                }
            }
        } else if (!g_epHooked.load()) {
            ModLog(
                L"ExplorerPatcher taskbar module was detected but its "
                L"backend could not be initialized; leaving its taskbar "
                L"unmodified.");
        }
    }

    SetLastError(savedError);
    return module;
}

}  // namespace

// ---------------------------------------------------------------------------
// Windhawk Lifecycle
// ---------------------------------------------------------------------------

BOOL Wh_ModInit() {
    LoadFileLoggerSettings();
    g_fileLogger.Logf(__LINE__, __func__, L"Wh_ModInit: file logging active");
    g_hookDrain.Reset();
    g_epHookApplyQueued.store(false, std::memory_order_release);
    g_epApplyWorkInFlight.store(0, std::memory_order_release);
    LoadSettings();

    HMODULE kernelBase = GetModuleHandleW(L"kernelbase.dll");
    if (!kernelBase) {
        ModLog(L"kernelbase.dll not found.");
        return FALSE;
    }

    auto loadLibraryExW = reinterpret_cast<LoadLibraryExW_t>(
        GetProcAddress(kernelBase, "LoadLibraryExW"));
    if (!loadLibraryExW) {
        ModLog(L"LoadLibraryExW not found.");
        return FALSE;
    }

    if (!Wh_SetFunctionHook(
            reinterpret_cast<void*>(loadLibraryExW),
            reinterpret_cast<void*>(LoadLibraryExW_Hook),
            reinterpret_cast<void**>(&g_LoadLibraryExW_Original))) {
        ModLog(L"Failed to hook LoadLibraryExW.");
        return FALSE;
    }

    if (HMODULE module = FindLoadedExplorerPatcherTaskbarModule()) {
        g_epModulePresent.store(true);
        bool hooksQueued = false;
        if (!HookExplorerPatcherTaskbar(
                module,
                &hooksQueued)) {
            {
                ScopedSrwExclusiveLock applyLock(&g_epHookApplyLock);
                g_hookDrain.BeginUnloading();
            }
            g_hookDrain.DrainAndPin(L"Wh_ModInit");
            return FALSE;
        }
        if (hooksQueued) {
            g_epHooksQueuedDuringModInit.store(
                true,
                std::memory_order_release);
        }
        ModLog(L"ExplorerPatcher hook operations registered.");
        RhythmDoctorSync::SyncWithSettings(
            GetSettingsCopy().rhythmDoctorSyncEnabled);
        return TRUE;
    }

    const auto nativeResult = NativeWin10::Initialize();
    if (nativeResult == NativeWin10::InitResult::Failed) {
        NativeWin10::Uninitialize();
        {
            ScopedSrwExclusiveLock applyLock(&g_epHookApplyLock);
            g_hookDrain.BeginUnloading();
        }
        g_hookDrain.DrainAndPin(L"Wh_ModInit");
        return FALSE;
    }

    if (nativeResult == NativeWin10::InitResult::Hooked) {
        ModLog(L"Active backend: native classic taskbar.");
    } else {
        ModLog(L"No supported native backend active in this explorer.exe process; waiting for an ExplorerPatcher taskbar late load.");
    }

    RhythmDoctorSync::SyncWithSettings(
        GetSettingsCopy().rhythmDoctorSyncEnabled);
    return TRUE;
}

void Wh_ModAfterInit() {
    g_modAfterInitReached.store(
        true,
        std::memory_order_release);

    const bool hooksQueuedBeforeInitReturned =
        g_epHooksQueuedDuringModInit.exchange(
            false,
            std::memory_order_acq_rel);
    const bool applyDeferred =
        g_epApplyDeferredUntilAfterInit.exchange(
            false,
            std::memory_order_acq_rel);

    if (hooksQueuedBeforeInitReturned) {
        // Windhawk applies operations queued during Wh_ModInit after it
        // returns and before this callback.
        g_epHooksApplied.store(
            true,
            std::memory_order_release);
        g_epHookApplyAttempted.store(
            true,
            std::memory_order_release);
    } else if (applyDeferred) {
        // This batch may have been queued after Windhawk applied the original
        // ModInit operations, so give the deferred batch its own apply pass.
        g_epHookApplyAttempted.store(
            false,
            std::memory_order_release);
        ApplyQueuedEpHookOperationsOnce();
    }

    if (!g_epHooked.load(std::memory_order_acquire)) {
        if (HMODULE module = FindLoadedExplorerPatcherTaskbarModule()) {
            g_epModulePresent.store(true);
            bool hooksQueued = false;
            if (HookExplorerPatcherTaskbar(
                    module,
                    &hooksQueued) &&
                hooksQueued) {
                ApplyQueuedEpHookOperationsOnce();
            }
        }
    }
}

void Wh_ModSettingsChanged() {
    LoadFileLoggerSettings();
    g_fileLogger.Logf(__LINE__, __func__, L"Wh_ModSettingsChanged: reloaded file logger settings");
    if (g_hookDrain.IsUnloading()) {
        return;
    }

    LoadSettings();
    g_firstSubstitutionLogged.store(false);

    const Settings settings = GetSettingsCopy();
    RhythmDoctorSync::SyncWithSettings(
        settings.rhythmDoctorSyncEnabled);
    if (settings.refreshOnSettingsChange &&
        (g_epHooksApplied.load(std::memory_order_acquire) ||
         NativeWin10::IsHooked())) {
        RefreshTaskbars();
    }
}

void Wh_ModBeforeUninit() {
    {
        ScopedSrwExclusiveLock applyLock(&g_epHookApplyLock);
        g_hookDrain.BeginUnloading();
    }
    RhythmDoctorSync::Shutdown(L"Wh_ModBeforeUninit");
    g_hookDrain.DrainAndPin(L"Wh_ModBeforeUninit");
}

void Wh_ModUninit() {
    g_fileLogger.Logf(__LINE__, __func__, L"Wh_ModUninit");
    {
        ScopedSrwExclusiveLock applyLock(&g_epHookApplyLock);
        g_hookDrain.BeginUnloading();
    }
    RhythmDoctorSync::Shutdown(L"Wh_ModUninit");
    // Drain deferred Wh_ApplyHookOperations worker items only in Wh_ModUninit
    // (after Windhawk releases its internal hook lock) to avoid AB-BA deadlocks
    // with Wh_ModBeforeUninit.
    bool applyDrained = true;
    const ULONGLONG applyDeadline = GetTickCount64() + 2000;
    while (g_epApplyWorkInFlight.load(std::memory_order_acquire) > 0 &&
           GetTickCount64() < applyDeadline) {
        Sleep(1);
    }
    if (g_epApplyWorkInFlight.load(std::memory_order_acquire) > 0) {
        applyDrained = false;
        g_hookDrain.PinCurrentModule(reinterpret_cast<const void*>(&Wh_ModUninit));
        ModLog(L"Timed out in Wh_ModUninit waiting for deferred EP hook apply worker; pinning module.");
    }
    // Re-drain after Windhawk removes hooks so any call that entered between
    // Wh_ModBeforeUninit returning and unhooking completing drains safely.
    if (g_hookDrain.DrainAndPin(L"Wh_ModUninit") && applyDrained) {
        NativeWin10::Uninitialize();
    }
}
