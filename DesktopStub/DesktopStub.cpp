// compile command: cl /std:c++17 /EHsc /W4 /DUNICODE /D_UNICODE DesktopStub.cpp /link kernel32.lib gdiplus.lib windowscodecs.lib gdi32.lib user32.lib shlwapi.lib shell32.lib ole32.lib uuid.lib comdlg32.lib advapi32.lib windowsapp.lib runtimeobject.lib /SUBSYSTEM:WINDOWS
#define NOMINMAX
#include <windows.h>
#include <algorithm>
namespace Gdiplus
{
using std::max;
using std::min;
}
#include <gdiplus.h>
#include <wincodec.h>
#include <shlwapi.h>
#include <shellapi.h>
#include <shlobj.h>
#include <shobjidl.h>
#include <stdio.h>
#include <string>
#include <cwctype>
#include <cstring>
#include <vector>
#include <mutex>
#include <condition_variable>
#include <thread>
#include <atomic>
#include <exception>
#include <chrono>
#include <climits>
#include <cerrno>
#include <cstdlib>
#include <malloc.h>
#include <initializer_list>
#include <utility>
#include <cstdint>
#include <memory>
#include <functional>
#include <new>
#include <cmath>
#include <commdlg.h>
#include <appmodel.h>
#include <tlhelp32.h>
#include <roapi.h>
#include <activation.h>
#include <inspectable.h>
#include <winstring.h>
#include <winhttp.h>
#include <winrt/base.h>
#include <winrt/Windows.Foundation.h>
#include <winrt/Windows.Foundation.Collections.h>
#include <winrt/Windows.ApplicationModel.h>
#include <winrt/Windows.ApplicationModel.Background.h>
#include <winrt/Windows.Data.Xml.Dom.h>
#include <winrt/Windows.Management.Deployment.h>
#include <winrt/Windows.UI.Notifications.h>

#pragma comment(linker, "\"/manifestdependency:type='win32' name='Microsoft.Windows.Common-Controls' version='6.0.0.0' processorArchitecture='*' publicKeyToken='6595b64144ccf1df' language='*'\"")

INT_PTR CALLBACK RenameDlgProc(HWND, UINT, WPARAM, LPARAM) noexcept;
static BOOL WINAPI ConsoleCtrlHandler(DWORD ctrlType) noexcept;

#ifndef DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2
#define DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2 ((DPI_AWARENESS_CONTEXT)-4)
#endif

enum class FitMode {
    Fill,
    Fit,
    Stretch,
    Center,
    Tile,
    Span
};
static bool TryContentWallpaperFit(FitMode& result);

using namespace Gdiplus;
using namespace std::chrono;

std::wstring IniReadS(const wchar_t* s, const wchar_t* k, const wchar_t* d);
int IniReadI(const wchar_t* s, const wchar_t* k, int d);
bool IniWrite(const wchar_t* s, const wchar_t* k, const wchar_t* v);

enum class ErrorAction
{
    Ignore,
    Warn,
    Exit,
    Crash
};

enum class AlreadyRunningAction
{
    ShowTray,
    Generate,
    ShowConsole,
    Ignore
};

enum class LiveTileUpdateMode
{
    Registration,
    LiveTile,
    Auto
};

enum class LiveTileTemplateStyle
{
    Adaptive,
    Windows81Preset
};

enum class LiveTileBranding
{
    Auto,
    None,
    Logo,
    Name,
    NameAndLogo
};

enum class ManifestCompatibilityTarget
{
    Windows10,
    Windows81,
    Windows8
};

// What drives this instance's Live Tile content. Wallpaper is the original,
// default behavior (unchanged). RssFeed lets a renamed/reconfigured copy of
// DesktopStub (its own INI, its own AppX package identity per
// ManifestDefaultIdentityForExecutable) show feed headlines on its own tile
// instead -- the capability RssLiveTile used to provide as a separate binary.
enum class ContentSource
{
    Wallpaper,
    RssFeed
};

static const wchar_t* StateEnabled(bool v);
static const wchar_t* StateOn(bool v);
static int ClampInt(int value, int minValue, int maxValue);
static bool TryParseIntStrict(const std::wstring& value, int& parsed);

static std::wstring g_iniPath, g_logPath, g_exePath;
static std::mutex g_pathMutex;
static std::atomic<int> g_logAppendLockWaitMs(1000);
static std::atomic<int> g_iniWriteLockWaitMs(5000);
static constexpr const wchar_t* WINDOW_CLASS_NAME = L"DesktopStubTrayWnd";
static constexpr const wchar_t* COM_REGISTRATION_HELPER_ARG = L"--ds-com-register";
static constexpr const wchar_t* COM_REGISTRATION_HELPER_ARG_LEGACY = L"--ga-com-register";
static constexpr const wchar_t* WAIT_FOR_PID_ARG = L"--ds-wait-for-pid";
static constexpr const wchar_t* WAIT_FOR_PID_ARG_LEGACY = L"--ga-wait-for-pid";
static std::wstring g_singleInstanceMutexName;
static std::wstring g_singleInstanceMessageName;
static std::wstring g_instanceWindowTitle;
static UINT g_singleInstanceMessage = 0;
static UINT g_taskbarCreatedMessage = 0;
static HANDLE g_singleInstanceMutex = nullptr;
static bool ProfileManagerSuppressTray();
static bool EnsureProfileBalloonTray();
static bool ProfileManagerCurrentIniOwnerAllowed(const std::wstring&,std::wstring&);
static bool RouteDefaultProfileForCurrentUser(const std::wstring&,const std::vector<std::wstring>&,int&,std::wstring&);
static bool RouteCurrentProfileToOwnedRuntime(const std::vector<std::wstring>&,const std::function<void()>&,int&,std::wstring&);
static bool EnsureCurrentProfileIdentity(std::wstring&);
static bool ResolveManagedRuntimeDefaultIni(std::wstring&,std::wstring&);
static bool HandleProfileManagerArguments(const std::vector<std::wstring>&,int&,std::wstring&);
static void ShowProfileManager(HWND);
static void OfferFreshDesktopStubProfile(HWND);
static void AppendProfilesMenu(HMENU);
static bool DispatchProfileManagerCommand(HWND,UINT);
static void StartConfiguredProfiles();
static void ClearProfileManager();
static bool HandleProfileManagerMessage(UINT);
static bool IsProfileManagerDialogMessage(MSG*);
static bool FinalizePendingProfileIdentityMigration(std::wstring&);
static bool CompleteProfileIdentityMigration(bool,bool&,std::wstring&);
static bool RecoverProfileIdentityMigration(bool,bool&,std::wstring&);

#include "..\dependencies\desktop_app_baseline.h"
#include "..\dependencies\startup_shortcut.inc"
#include "..\dependencies\packaged_startup.inc"
#include "../dependencies/packaged_startup_manifest.h"
#include "..\dependencies\powershell_runner.inc"
#include "../dependencies/appx_registration_script.h"
#include "../dependencies/content_engine.h"
#include "../dependencies/tile_policy_scope.h"
#include "../dependencies/tile_registration.h"
#include "../dependencies/DesktopStub/ga_core.inc"
#if __has_include("DesktopStubVersionDefines.inc")
#include "DesktopStubVersionDefines.inc"
#endif
#include "../dependencies/DesktopStub/core/ga_version.h"
#include "../dependencies/DesktopStub/ga_config_defaults.inc"
#include "../dependencies/DesktopStub/ga_ui_wording.inc"
#include "../dependencies/DesktopStub/ga_command_line.inc"
#include "../dependencies/DesktopStub/ga_ui_logging.inc"
#include "../dependencies/DesktopStub/ga_packaged_startup.inc"
#include "../dependencies/DesktopStub/ga_wallpaper.inc"
#include "../dependencies/DesktopStub/ga_content_state.inc"
#include "../dependencies/DesktopStub/ga_gallery_runtime.inc"
#include "../dependencies/app_launcher_win32.inc"
#include "../dependencies/DesktopStub/ga_secondary_tile_api.inc"
static aip::tile_visual::FontPreference DesktopStubIconFontPreference()
{
    aip::tile_visual::FontPreference preference=aip::tile_visual::FontPreference::Auto;
    aip::tile_visual::ParseFontPreference(IniReadS(L"Settings",L"TileIconFont",L"Auto"),preference);
    return preference;
}
#include "../dependencies/DesktopStub/tile_text_layout.h"
#include "../dependencies/mail_tile_layout.h"
#include "../dependencies/DesktopStub/ga_image.inc"
#include "../dependencies/DesktopStub/ga_registration.inc"
#include "../dependencies/DesktopStub/ga_generation.inc"
#include "../dependencies/DesktopStub/ga_live_tile.inc"
#include "../dependencies/DesktopStub/ga_tile_registration.inc"
#include "../dependencies/DesktopStub/ga_rss_feed.inc"
#include "../dependencies/DesktopStub/ga_content_runtime.inc"
#include "../dependencies/DesktopStub/ga_discord_profile.inc"
#include "../dependencies/DesktopStub/ga_media_actions.inc"
#include "../dependencies/DesktopStub/ga_tray.inc"
#include "../dependencies/DesktopStub/ga_profile_manager.inc"
#include "../dependencies/DesktopStub/ga_render_only.inc"
#include "../dependencies/DesktopStub/ga_app.inc"
#undef MessageBoxW
#undef CreateWindowExW
#undef SetWindowTextW
