bool UsePowerShell()
{
    return IniReadI(L"Settings", L"UsePowerShell", 0) != 0;
}

static LiveTileUpdateMode ConfiguredLiveTileUpdateMode()
{
    std::wstring scoped;
    if (aip::content::TryReadTilePolicy(L"Settings", L"ExperimentalLiveTileUpdate", scoped))
        return ParseLiveTileUpdateModeValue(scoped);
    LiveTileUpdateMode mode = static_cast<LiveTileUpdateMode>(g_liveTileUpdateMode.load());
    switch (mode)
    {
    case LiveTileUpdateMode::Registration:
    case LiveTileUpdateMode::LiveTile:
    case LiveTileUpdateMode::Auto:
        return mode;
    default:
        return LiveTileUpdateMode::Auto;
    }
}

static ContentSource ConfiguredContentSource()
{
    ContentSource source = static_cast<ContentSource>(g_contentSource.load());
    switch (source)
    {
    case ContentSource::Wallpaper:
    case ContentSource::RssFeed:
        return source;
    default:
        return ContentSource::Wallpaper;
    }
}

static LiveTileTemplateStyle ConfiguredLiveTileTemplateStyle()
{
    std::wstring scoped;
    if (aip::content::TryReadTilePolicy(L"Settings", L"LiveTileTemplateStyle", scoped))
        return ParseLiveTileTemplateStyleValue(scoped);
    LiveTileTemplateStyle style = static_cast<LiveTileTemplateStyle>(g_liveTileTemplateStyle.load());
    switch (style)
    {
    case LiveTileTemplateStyle::Adaptive:
    case LiveTileTemplateStyle::Windows81Preset:
        return style;
    default:
        return LiveTileTemplateStyle::Adaptive;
    }
}

static std::wstring LiveTileTemplateStyleSummaryText()
{
    return LiveTileTemplateStyleName(ConfiguredLiveTileTemplateStyle());
}

static LiveTileBranding ConfiguredLiveTileBranding()
{
    LiveTileBranding branding = static_cast<LiveTileBranding>(g_liveTileBranding.load());
    return IsValidLiveTileBranding(branding) ? branding : LiveTileBranding::Auto;
}

static LiveTileBranding EffectiveLiveTileBranding()
{
    LiveTileBranding branding = ConfiguredLiveTileBranding();
    if (branding != LiveTileBranding::Auto)
        return branding;

    return ConfiguredLiveTileTemplateStyle() == LiveTileTemplateStyle::Windows81Preset
        ? LiveTileBranding::Name
        : LiveTileBranding::NameAndLogo;
}

static const wchar_t* LiveTileBrandingXmlValue()
{
    switch (EffectiveLiveTileBranding())
    {
    case LiveTileBranding::None:
        return L"none";
    case LiveTileBranding::Logo:
        return L"logo";
    case LiveTileBranding::Name:
        return L"name";
    case LiveTileBranding::NameAndLogo:
    case LiveTileBranding::Auto:
    default:
        return L"nameAndLogo";
    }
}

static std::wstring LiveTileBrandingSummaryText()
{
    LiveTileBranding configured = ConfiguredLiveTileBranding();
    if (configured != LiveTileBranding::Auto)
        return LiveTileBrandingName(configured);

    return std::wstring(LiveTileBrandingName(configured)) +
        L" (" + LiveTileBrandingName(EffectiveLiveTileBranding()) + L")";
}

static ManifestCompatibilityTarget ConfiguredManifestCompatibilityTarget()
{
    std::wstring scoped;
    if (aip::content::TryReadTilePolicy(L"Settings", L"AppxManifestTarget", scoped))
        return ParseManifestCompatibilityTargetValue(scoped);
    ManifestCompatibilityTarget target = static_cast<ManifestCompatibilityTarget>(g_manifestCompatibilityTarget.load());
    switch (target)
    {
    case ManifestCompatibilityTarget::Windows10:
    case ManifestCompatibilityTarget::Windows81:
    case ManifestCompatibilityTarget::Windows8:
        return target;
    default:
        return ManifestCompatibilityTarget::Windows10;
    }
}

static std::wstring ManifestCompatibilityTargetSummaryText()
{
    return ManifestCompatibilityTargetName(ConfiguredManifestCompatibilityTarget());
}

// CurrentProcessHasPackageIdentity now lives in the shared
// dependencies/core.inc (aip::), exposed unqualified via ga_core.inc.

static LiveTileUpdateMode EffectiveLiveTileUpdateMode()
{
    LiveTileUpdateMode mode = ConfiguredLiveTileUpdateMode();
    if (mode != LiveTileUpdateMode::Auto)
        return mode;

    // Windows 8/8.1 manifest mode is meant for the Start Screen / Live Tile
    // compatibility path. The resident tray process is still unpackaged, but it
    // can ask the registered package activation stub to perform the actual
    // TileUpdateManager call under package identity. Treat Auto as LiveTile for
    // these manifest targets so wallpaper changes generate live-tile assets and
    // route the update through the stub.
    ManifestCompatibilityTarget target = ConfiguredManifestCompatibilityTarget();
    if (target == ManifestCompatibilityTarget::Windows81 ||
        target == ManifestCompatibilityTarget::Windows8)
        return LiveTileUpdateMode::LiveTile;

    return CurrentProcessHasPackageIdentity()
        ? LiveTileUpdateMode::LiveTile
        : LiveTileUpdateMode::Registration;
}

static bool UseExperimentalLiveTileUpdate()
{
    return EffectiveLiveTileUpdateMode() == LiveTileUpdateMode::LiveTile;
}

static bool LiveTileModeHasFixedRuntime(LiveTileUpdateMode mode, ManifestCompatibilityTarget target, bool& shouldRunPackaged)
{
    // Windows 10 Registration mode must run from the normal unpackaged desktop
    // process so it can re-register the loose AppX package. LiveTile mode must
    // run with package identity so TileUpdateManager has the required context.
    // Auto is intentionally excluded because its effective mode depends on the
    // current package identity and would otherwise cause pointless relaunches.
    if (target != ManifestCompatibilityTarget::Windows10)
        return false;

    if (mode == LiveTileUpdateMode::LiveTile)
    {
        shouldRunPackaged = true;
        return true;
    }

    if (mode == LiveTileUpdateMode::Registration)
    {
        shouldRunPackaged = false;
        return true;
    }

    return false;
}

static std::wstring LiveTileUpdateModeSummaryText()
{
    LiveTileUpdateMode configured = ConfiguredLiveTileUpdateMode();
    if (configured != LiveTileUpdateMode::Auto)
        return LiveTileUpdateModeName(configured);

    std::wstring text = LiveTileUpdateModeName(LiveTileUpdateMode::Auto);
    text += L" (";
    text += LiveTileUpdateModeName(EffectiveLiveTileUpdateMode());
    text += L")";
    return text;
}

static ErrorAction ParseErrorAction(const std::wstring& value)
{
    std::wstring v = ToLowerCopy(TrimCopy(value));
    if (v == L"ignore" || v == L"none" || v == L"do nothing" || v == L"do_nothing")
        return ErrorAction::Ignore;
    if (v == L"exit" || v == L"exit program" || v == L"exit_program")
        return ErrorAction::Exit;
    if (v == L"crash" || v == L"crash program" || v == L"crash_program" || v == L"failfast" || v == L"fail fast")
        return ErrorAction::Crash;
    return ErrorAction::Warn;
}

static const wchar_t* ErrorActionName(ErrorAction action)
{
    const auto& ui = GetThreadUiStringsSnapshot();
    switch (action)
    {
    case ErrorAction::Ignore: return ui.singleInstanceActionIgnore.c_str();
    case ErrorAction::Exit: return ui.singleInstanceActionExit.c_str();
    case ErrorAction::Crash: return ui.singleInstanceActionCrash.c_str();
    case ErrorAction::Warn:
    default:
        return ui.singleInstanceActionWarn.c_str();
    }
}

static ErrorAction CurrentSingleInstanceFailureAction()
{
    return ParseErrorAction(IniReadS(L"Settings", L"SingleInstanceFailureAction", L"Warn"));
}

static AlreadyRunningAction ParseAlreadyRunningAction(const std::wstring& value)
{
    std::wstring v = ToLowerCopy(TrimCopy(value));
    if (v == L"generate" || v == L"generate now" || v == L"generate_now")
        return AlreadyRunningAction::Generate;
    if (v == L"showconsole" || v == L"show console" || v == L"show_console" || v == L"console")
        return AlreadyRunningAction::ShowConsole;
    if (v == L"ignore" || v == L"none" || v == L"do nothing" || v == L"do_nothing")
        return AlreadyRunningAction::Ignore;
    return AlreadyRunningAction::ShowTray;
}

static const wchar_t* AlreadyRunningActionName(AlreadyRunningAction action)
{
    const auto& ui = GetThreadUiStringsSnapshot();
    switch (action)
    {
    case AlreadyRunningAction::Generate: return ui.alreadyRunningActionGenerate.c_str();
    case AlreadyRunningAction::ShowConsole: return ui.alreadyRunningActionShowConsole.c_str();
    case AlreadyRunningAction::Ignore: return ui.alreadyRunningActionIgnore.c_str();
    case AlreadyRunningAction::ShowTray:
    default:
        return ui.alreadyRunningActionShowTray.c_str();
    }
}

static AlreadyRunningAction CurrentAlreadyRunningAction()
{
    return ParseAlreadyRunningAction(IniReadS(L"Settings", L"AlreadyRunningAction", L"ShowTray"));
}

static constexpr int SUPPORTED_ASSET_SCALES[] = { 100, 125, 150, 200, 400 };

static int SnapToSupportedScale(int percent)
{
    for (int scale : SUPPORTED_ASSET_SCALES)
    {
        if (percent <= scale)
            return scale;
    }
    return 400;
}

static HMONITOR GetPrimaryMonitorHandle()
{
    struct MonitorSearch
    {
        HMONITOR primary = nullptr;
    } search;

    EnumDisplayMonitors(nullptr, nullptr,
        [](HMONITOR monitor, HDC, LPRECT, LPARAM param) noexcept -> BOOL
        {
            auto* search = reinterpret_cast<MonitorSearch*>(param);
            MONITORINFO mi{};
            mi.cbSize = sizeof(mi);
            if (GetMonitorInfoW(monitor, &mi) && (mi.dwFlags & MONITORINFOF_PRIMARY))
            {
                search->primary = monitor;
                return FALSE;
            }
            return TRUE;
        },
        reinterpret_cast<LPARAM>(&search));

    if (search.primary)
        return search.primary;
    return MonitorFromWindow(GetDesktopWindow(), MONITOR_DEFAULTTOPRIMARY);
}

static bool GetPrimaryMonitorRect(RECT& rect)
{
    HMONITOR monitor = GetPrimaryMonitorHandle();
    if (!monitor)
        return false;

    MONITORINFO mi{};
    mi.cbSize = sizeof(mi);
    if (!GetMonitorInfoW(monitor, &mi))
        return false;

    rect = mi.rcMonitor;
    return true;
}

static int CurrentDpiPercent()
{
    UINT dpiX = 96;
    UINT dpiY = 96;

    HMODULE shcore = LoadLibraryExW(L"shcore.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
    if (shcore)
    {
        using GetDpiForMonitorFn = HRESULT(WINAPI*)(HMONITOR, int, UINT*, UINT*);
#pragma warning(suppress: 4191)
        auto getDpiForMonitor = (GetDpiForMonitorFn)GetProcAddress(shcore, "GetDpiForMonitor");
        if (getDpiForMonitor)
        {
            HMONITOR monitor = GetPrimaryMonitorHandle();
            if (SUCCEEDED(getDpiForMonitor(monitor, 0, &dpiX, &dpiY)) && dpiX > 0)
            {
                FreeLibrary(shcore);
                return MulDiv((int)dpiX, 100, 96);
            }
        }
        FreeLibrary(shcore);
    }

    HMODULE user32 = GetModuleHandleW(L"user32.dll");
    if (user32)
    {
        using GetDpiForSystemFn = UINT(WINAPI*)();
#pragma warning(suppress: 4191)
        auto getDpiForSystem = (GetDpiForSystemFn)GetProcAddress(user32, "GetDpiForSystem");
        if (getDpiForSystem)
        {
            dpiX = getDpiForSystem();
            if (dpiX > 0)
                return MulDiv((int)dpiX, 100, 96);
        }
    }

    HDC dc = GetDC(nullptr);
    if (dc)
    {
        int dpi = GetDeviceCaps(dc, LOGPIXELSX);
        ReleaseDC(nullptr, dc);
        if (dpi > 0)
            return MulDiv(dpi, 100, 96);
    }

    return 100;
}

static int CurrentAssetScale()
{
    return SnapToSupportedScale(CurrentDpiPercent());
}

static bool AddScale(std::vector<int>& scales, int scale)
{
    if (std::find(scales.begin(), scales.end(), scale) != scales.end())
        return false;
    scales.push_back(scale);
    return true;
}

static std::vector<int> GetConfiguredScales()
{
    std::vector<int> scales;
    const auto enabled = [](const wchar_t* key, bool fallback) {
        std::wstring value;
        if (!aip::content::TryReadTilePolicy(L"Settings", key, value)) return fallback;
        return value == L"1";
    };
    if (enabled(L"GenerateScaleAuto", g_generateScaleAuto.load()))
    {
        // Auto mode: use only the detected DPI scale; manual flags are ignored
        AddScale(scales, CurrentAssetScale());
    }
    else
    {
        if (enabled(L"GenerateScale100", g_generateScale100.load())) AddScale(scales, 100);
        if (enabled(L"GenerateScale125", g_generateScale125.load())) AddScale(scales, 125);
        if (enabled(L"GenerateScale150", g_generateScale150.load())) AddScale(scales, 150);
        if (enabled(L"GenerateScale200", g_generateScale200.load())) AddScale(scales, 200);
        if (enabled(L"GenerateScale400", g_generateScale400.load())) AddScale(scales, 400);
    }
    if (scales.empty()) AddScale(scales, 100);
    std::sort(scales.begin(), scales.end());
    return scales;
}

static int ScalePixels(int value, int scale)
{
    return MulDiv(value, scale, 100);
}

static std::wstring ScaleAssetPath(const std::wstring& path, int scale)
{
    size_t slash = path.find_last_of(L"\\/");
    size_t dot = path.find_last_of(L'.');
    if (dot == std::wstring::npos || (slash != std::wstring::npos && dot < slash))
        dot = path.size();

    return path.substr(0, dot) + L".scale-" + IntToWString(scale) + path.substr(dot);
}

static bool DeleteFileIfExistsForDisabledAsset(const std::wstring& path)
{
    if (!PathFileExistsW(path.c_str()))
        return true;

    if (DeleteFileW(path.c_str()))
    {
        Log(GetUiStringsSnapshot()->deletedDisabledAsset.c_str(), path.c_str());
        return true;
    }

    const DWORD err = GetLastError();
    Log(GetUiStringsSnapshot()->failedDeleteDisabledAsset.c_str(), path.c_str());
    LogWin32Failure(L"DeleteFileW", err);
    return false;
}

static bool DeleteDisabledAssetFiles(const std::wstring& basePath)
{
    bool ok = DeleteFileIfExistsForDisabledAsset(basePath);
    for (int scale : SUPPORTED_ASSET_SCALES)
        ok = DeleteFileIfExistsForDisabledAsset(ScaleAssetPath(basePath, scale)) && ok;
    return ok;
}

static const wchar_t* FitModeToString(FitMode m, const UiStrings& ui)
{
    switch (m)
    {
    case FitMode::Fill:    return ui.fitFill.c_str();
    case FitMode::Fit:     return ui.fitFit.c_str();
    case FitMode::Stretch: return ui.fitStretch.c_str();
    case FitMode::Center:  return ui.fitCenter.c_str();
    case FitMode::Tile:    return ui.fitTile.c_str();
    case FitMode::Span:    return ui.fitSpan.c_str();
    default:               return L"?";
    }
}

const wchar_t* FitModeToString(FitMode m)
{
    return FitModeToString(m, g_ui);
}

static void AppendDialogTemplateString(WORD*& dst, const std::wstring& text)
{
    memcpy(dst, text.c_str(), (text.size() + 1) * sizeof(wchar_t));
    dst += text.size() + 1;
}

static DLGITEMTEMPLATE* AlignDialogItem(WORD*& p)
{
    DLGITEMTEMPLATE* item = (DLGITEMTEMPLATE*)(((DWORD_PTR)p + 3) & ~3);
    p = (WORD*)item;
    return item;
}

#include "ga_text_input_dialog.inc"

INT_PTR ShowRenameDialog(HWND parent, std::wstring& path)
{
    const auto ui = GetUiStringsSnapshot();
    return ShowTextInputDialog(parent, ui->renameDialogTitle, ui->renameDialogPrompt, path, false);
}

#include "ga_paged_text_dialog.inc"

