#include <fstream>
#include <iostream>
#include <iterator>
#include <stdexcept>
#include <string>

static int g_checks = 0;

static std::string ReadAll(const std::string& path)
{
    std::ifstream in(path, std::ios::binary);
    if (!in)
    {
        throw std::runtime_error("missing source file: " + path);
    }
    return std::string(
        (std::istreambuf_iterator<char>(in)),
        std::istreambuf_iterator<char>());
}

static void RequireContains(
    const std::string& name,
    const std::string& source,
    const std::string& needle)
{
    ++g_checks;
    if (source.find(needle) == std::string::npos)
    {
        std::cerr << "CharmTray source regression: " << name
            << " missing " << needle << "\n";
        throw std::runtime_error("source regression");
    }
    std::cout << "ok - " << name << "\n";
}

static void RequireNotContains(
    const std::string& name,
    const std::string& source,
    const std::string& needle)
{
    ++g_checks;
    if (source.find(needle) != std::string::npos)
    {
        std::cerr << "CharmTray source regression: " << name
            << " still contains " << needle << "\n";
        throw std::runtime_error("source regression");
    }
    std::cout << "ok - " << name << "\n";
}

int main()
{
    try
    {
        const std::string wrapper = ReadAll("CharmTray.cpp");
        const std::string source = ReadAll("../../dependencies/CharmTray/charm_app.inc");
        const std::string tray = ReadAll("../../dependencies/tray.inc");
        const std::string startup = ReadAll("../../dependencies/startup_shortcut.inc");
        const std::string build = ReadAll("BuildCharmTray.cmd");
        const std::string manifest = ReadAll("CharmTray.manifest");

        RequireContains(
            "project entry point is a dependency overlay",
            wrapper,
            "../../dependencies/CharmTray/charm_app.inc");
        RequireContains(
            "shared desktop baseline is used",
            source,
            "../desktop_app_baseline.h");
        RequireContains(
            "settings are created through the synchronized INI store",
            source,
            "config.EnsureDefaults(defaults, ARRAYSIZE(defaults))");
        RequireContains(
            "invalid logging booleans are rejected",
            source,
            "aip::ParseBoolValue(rawLogging, loggingEnabled)");
        RequireContains(
            "startup setting is shared by INI command line and tray",
            source,
            "L\"RunAtStartup\"");
        RequireContains(
            "logging uses the shared UTF-8 logger",
            source,
            "aip::Utf8LoggerOptions options;");
        RequireContains(
            "the shared Startup-folder helper is consumed",
            source,
            "../startup_shortcut.inc");
        RequireContains(
            "startup ownership follows the effective INI profile",
            source,
            "spec.identityPath = g_paths.configPath;");
        RequireContains(
            "startup launches preserve the effective INI profile",
            source,
            "spec.arguments = L\"--ini \" + aip::QuoteCommandLineArg(g_paths.configPath);");
        RequireContains(
            "custom INI paths retain executable-side logging",
            source,
            "aip::DefaultLogPathPolicy::BesideExecutable");
        RequireContains(
            "custom INI paths are validated",
            source,
            "aip::TryResolveConfigFilePath");
        RequireContains(
            "command-line settings use one fresh atomic mutation",
            source,
            "ConfigStore().MutateFresh");
        RequireContains(
            "Startup and INI changes use the shared cross-resource transaction",
            source,
            "aip::CommitStartupShortcutIniState(");
        RequireContains(
            "shared Startup transaction uses direction-safe commit and rollback",
            startup,
            "ExecuteCrashConsistentLaunchConfigState(");
        RequireContains(
            "the singleton uses a stable shared path-scoped identity",
            source,
            "aip::BuildPathScopedInstanceIdentity(");
        RequireContains(
            "the singleton is scoped by the effective INI path",
            source,
            "g_paths.configPath);");
        RequireContains(
            "secondary instances receive acknowledged requests",
            source,
            "aip::SendInstanceWindowRequest(");
        RequireContains(
            "the tray exposes Startup preference",
            source,
            "L\"Run at startup\"");
        RequireContains(
            "the tray exposes file logging preference",
            source,
            "L\"File logging\"");
        RequireContains(
            "help works through shared command-line output",
            source,
            "aip::WriteCommandLineText");
        RequireContains(
            "unsupported Windows versions are rejected",
            source,
            "version.dwMajorVersion == 6");
        RequireContains(
            "shell service creation checks HRESULT",
            source,
            "FAILED(result) || *shell == nullptr");
        RequireContains(
            "immersive monitor manager checks HRESULT",
            source,
            "IImmersiveMonitorManager::GetFromHandle");
        RequireNotContains(
            "legacy IEdgeUiTracker name was replaced",
            source,
            "IEdgeUiTracker");
        RequireNotContains(
            "legacy SetMonitorEdge name was replaced",
            source,
            "SetMonitorEdge");
        RequireContains(
            "immersive HWND lookup calls IShellHostContainer::GetItem (vtable[3])",
            source,
            "pContainer->GetItem(");
        RequireNotContains(
            "broken container QueryService(GUID_NULL) was removed",
            source,
            "GUID_NULL");
        RequireContains(
            "Start charm uses WM_SYSCOMMAND SC_TASKLIST",
            source,
            "WM_SYSCOMMAND, SC_TASKLIST");
        RequireContains(
            "Start charm targets GetShellWindow",
            source,
            "HWND shell = GetShellWindow();");
        RequireContains(
            "GetImmersiveHWND defaults to GetDesktopWindow",
            source,
            "HWND hwnd = GetDesktopWindow();");
        RequireContains(
            "GetImmersiveHWND falls back to g_lastForegroundWindow when valid",
            source,
            "if (g_lastForegroundWindow != nullptr && IsWindow(g_lastForegroundWindow))");
        {
            ++g_checks;
            size_t comPos = source.find("CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED)");
            size_t initPos = source.find("if (!InitializeSettings(commandLine, startupWarning))");
            if (comPos == std::string::npos || initPos == std::string::npos || comPos >= initPos)
            {
                std::cerr << "CharmTray source regression: CoInitializeEx must run before InitializeSettings\n";
                throw std::runtime_error("source regression");
            }
            std::cout << "ok - CoInitializeEx runs before InitializeSettings\n";
        }
        RequireContains(
            "Search charm uses two-level QueryService",
            source,
            "SID_SearchIntermediate");
        RequireContains(
            "Devices charm uses SID_IDevicesFlyout",
            source,
            "SID_IDevicesFlyout");
        RequireContains(
            "Settings charm uses ISettingsPane::Show",
            source,
            "else if (charmId == CHARM_SETTINGS)");
        RequireNotContains(
            "synthetic SendInput hotkey fallback was removed",
            source,
            "SendInput(");
        RequireContains(
            "Settings charm falls back to ms-settings: via ShellExecuteW",
            source,
            "L\"ms-settings:\"");
        RequireContains(
            "single-instance mutex uses user-scoped security descriptor",
            source,
            "CreateCurrentUserScopedMutex");
        RequireNotContains(
            "Share charm does not fall back to Win+H (Voice Typing on Windows 10/11)",
            source,
            "SendCharmHotkey('H')");
        RequireNotContains(
            "Start charm does not fall back to fake VK_LWIN",
            source,
            "SendCharmHotkey(0)");
        RequireContains(
            "CreateMutexW handles ERROR_ACCESS_DENIED for elevated existing instances",
            source,
            "mutexError == ERROR_ACCESS_DENIED");
        RequireContains(
            "flyout Show failures are checked",
            source,
            "ICharmFlyout::Show");
        RequireContains(
            "modern tray notification version is selected",
            tray,
            "NOTIFYICON_VERSION_4");
        RequireContains(
            "tray version 4 keeps the standard hover tooltip",
            source,
            "aip::RegisterTrayIcon(");
        RequireContains(
            "Explorer restart restores the tray icon",
            source,
            "msg == g_taskbarCreated");
        RequireContains(
            "startup tray icon failure retries via timer instead of exiting",
            source,
            "SetTimer(hwnd, kTrayRetryTimerId, kTrayRetryIntervalMs, nullptr)");
        RequireContains(
            "WM_DESTROY cleans up the tray retry timer",
            source,
            "KillTimer(hwnd, kTrayRetryTimerId);");
        RequireNotContains(
            "startup tray icon failure does not abort with MessageBox",
            source,
            "ShowStartupError(L\"Failed to add the tray icon.\")");
        RequireContains(
            "tray activation supports keyboard selection",
            source,
            "notification == NIN_KEYSELECT");
        RequireContains(
            "tray menus dispatch returned commands",
            source,
            "TPM_RETURNCMD");
        RequireNotContains(
            "tray version 4 does not double-trigger on WM_LBUTTONUP",
            source,
            "notification == WM_LBUTTONUP");
        RequireNotContains(
            "tray version 4 does not double-trigger on WM_RBUTTONUP",
            source,
            "notification == WM_RBUTTONUP");
        RequireContains(
            "tray context menu has a re-entrancy guard",
            source,
            "g_menuOpen");
        RequireContains(
            "tray context menu uses WM_TRAY_ICON anchor coordinates",
            source,
            "GET_X_LPARAM(wp)");
        RequireContains(
            "previous foreground window is captured before SetForegroundWindow",
            source,
            "GetForegroundWindow()");
        RequireContains(
            "tray menu dispatches commands asynchronously via PostMessageW",
            source,
            "PostMessageW(hwnd, WM_COMMAND, command, 0)");
        RequireNotContains(
            "synchronous SendMessageW command dispatch was removed",
            source,
            "SendMessageW(hwnd, WM_COMMAND");
        RequireContains(
            "foreground handoff allows shell activation before ShowCharm",
            source,
            "AllowSetForegroundWindow(ASFW_ANY)");
        RequireNotContains(
            "fixed MAX_PATH executable lookup was removed",
            source,
            "wchar_t buffer[MAX_PATH]");
        RequireNotContains(
            "Win32 profile API settings were removed",
            source,
            "WritePrivateProfileStringW");
        RequireNotContains(
            "registry startup writes are forbidden",
            source,
            "RegSetValue");
        RequireNotContains(
            "Task Scheduler startup is forbidden",
            source,
            "schtasks");
        RequireContains(
            "Startup helper uses only the per-user Startup known folder",
            startup,
            "FOLDERID_Startup");
        RequireContains(
            "CharmTray links ShellLink GUID definitions",
            build,
            "uuid.lib");
        RequireContains(
            "BuildCharmTray embeds CharmTray.manifest",
            build,
            "/MANIFEST:EMBED /MANIFESTINPUT:\"%~dp0CharmTray.manifest\"");
        RequireContains(
            "manifest declares Windows 8 compatibility",
            manifest,
            "{4a2f28e3-53b9-4441-ba9c-d69d4a4a6e38}");
        RequireContains(
            "manifest declares Windows 8.1 compatibility",
            manifest,
            "{1f676c76-80e1-4239-95bb-83d0f6d0da78}");
        RequireContains(
            "manifest declares Windows 10/11 compatibility",
            manifest,
            "{8e0f7a12-bfb3-4fe8-b9a5-48fd50a15a9a}");
        RequireContains(
            "Windows 10 and 11 are permitted by IsSupportedWindowsVersion",
            source,
            "version.dwMajorVersion > 6");
        RequireContains(
            "manifest enables per-monitor DPI awareness",
            manifest,
            ">true/pm</dpiAware>");
        RequireContains(
            "manifest enables PerMonitorV2 DPI awareness",
            manifest,
            ">PerMonitorV2</dpiAwareness>");

        std::cout << "CharmTray source checks passed (" << g_checks << " checks).\n";
        return 0;
    }
    catch (const std::exception& ex)
    {
        std::cerr << ex.what() << "\n";
        return 1;
    }
}
