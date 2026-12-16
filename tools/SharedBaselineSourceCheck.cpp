#define SOURCE_CHECK_LABEL "Shared baseline"
#include "source_check_common.h"
#include <utility>

int main()
{
    try
    {
        const std::string appPaths = ReadAll("dependencies/app_paths.inc");
        const std::string baselineApp = ReadAll("dependencies/baseline_app.h");
        const std::string commandLine = ReadAll("dependencies/command_line.inc");
        const std::string sharedCore = ReadAll("dependencies/core.inc");
        const std::string configIni = ReadAll("dependencies/config_ini.inc");
        const std::string dpapi = ReadAll("dependencies/dpapi.inc");
        const std::string logging = ReadAll("dependencies/logging.inc");
        const std::string tray = ReadAll("dependencies/tray.inc");
        const std::string startupShortcut = ReadAll("dependencies/startup_shortcut.inc");
        const std::string packagedStartup = ReadAll("dependencies/packaged_startup.inc");
        const std::string powershellRunner = ReadAll("dependencies/powershell_runner.inc");
        const std::string managedNamedObjects = ReadAll("dependencies/managed_named_objects.cs");
        const std::string managedIni = ReadAll("dependencies/managed_ini.cs");
        const std::string managedStartup = ReadAll("dependencies/managed_startup_shortcut.cs");
        const std::string managedTray = ReadAll("dependencies/managed_tray.cs");
        const std::string releaseVersion = ReadAll("dependencies/release_version.inc");
        const std::string releaseVersionResource = ReadAll("dependencies/release_version_resource.rc.inc");
        const std::string releaseVersionResolver = ReadAll("dependencies/resolve_release_version.ps1");
        const std::string baselineHeader = ReadAll("dependencies/desktop_app_baseline.h");
        const std::string sharedTestScript = ReadAll("tools/TestSharedBaseline.cmd");
        const std::string desktopSourceTestScript = ReadAll("DesktopStub/TestDesktopStubSource.cmd");
        const std::string secureSourceTestScript = ReadAll("legacy/SecureDesktopLauncher/TestSecureDesktopLauncherSource.cmd");
        const std::string discordMain = ReadAll("dependencies/DiscordRPC/drpc_environment.inc");
        const std::string discordCore = ReadAll("dependencies/DiscordRPC/drpc_core.inc");
        const std::string desktopMain = ReadAll("DesktopStub/DesktopStub.cpp");
        const std::string namedObjects = ReadAll("dependencies/named_objects.inc");
        const std::string httpFetch = ReadAll("dependencies/http_fetch.inc");
        const std::string registryNotificationService = ReadAll("dependencies/registry_notification_service.cs");
        const std::string secureDesktopControl = ReadAll("dependencies/SecureDesktopLauncher/control_app.cs");
        const std::string secureDesktopPassword = ReadAll("dependencies/SecureDesktopLauncher/password_app.inc");
        const std::string secureDesktopService = ReadAll("dependencies/SecureDesktopLauncher/service_app.inc");
        const std::string ytmWorkerBridge = ReadAll("dependencies/YouTubeMusicMigrate/youtube_music_worker_bridge.ps1");
        const std::string ytmTidyApp = ReadAll("dependencies/YouTubeMusicMigrate/youtube_music_tidy_app.ps1");
        const std::string photoCollage = ReadAll("dependencies/PhotoCollage/photo_collage_app.cs");
        const std::string charmTray = ReadAll("dependencies/CharmTray/charm_app.inc");
        const std::string dnsAutoUpdate = ReadAll("dependencies/DNSAutoUpdate/dns_auto_update_app.cs");
        const std::string dnsOverlay = ReadAll("legacy/DNSAutoUpdate/DNSAutoUpdate.cs");
        const std::string dnsBuild = ReadAll("legacy/DNSAutoUpdate/BuildDNSAutoUpdate.cmd");
        const std::string windowsBuild = ReadAll(".github/scripts/build-windows.cmd");
        for (const char* retired : {"AsusBlink", "CapsBlink", "NowPlayingTile", "RealTimeNotesDeskband", "DiscordRPC"})
            RequireNotContains(std::string("retired donor has no build entry: ") + retired,
                ".github/scripts/build-windows.cmd", windowsBuild, std::string(":Build") + retired);

        RequireContains(
            "baseline aggregate owns include order",
            "dependencies/desktop_app_baseline.h",
            baselineHeader,
            "#include \"baseline_app.h\"");
        RequireOrderedContains(
            "baseline aggregate includes shared modules in dependency order",
            "dependencies/desktop_app_baseline.h",
            baselineHeader,
            {
                "#include \"core.inc\"",
                "#include \"app_paths.inc\"",
                "#include \"logging.inc\"",
                "#include \"config_ini.inc\"",
                "#include \"command_line.inc\"",
                "#include \"tray.inc\""
            });

        RequireContains(
            "INI writer emits DesktopStub quoted assignment syntax",
            "dependencies/config_ini.inc",
            configIni,
            "return quotedKey + L\" = \" + QuoteIniString(value);");
        RequireContains(
            "shared command-line dependency provides baseline primitives",
            "dependencies/command_line.inc",
            commandLine,
            "ParseIniSetSpec");
        RequireContains(
            "shared command-line dependency provides strict option-value extraction",
            "dependencies/command_line.inc",
            commandLine,
            "TakeCommandLineValue");
        RequireContains(
            "shared command-line dependency provides strict integer parsing",
            "dependencies/command_line.inc",
            commandLine,
            "ParseIntValueInRange");
        RequireContains(
            "shared command-line dependency handles parent-console output",
            "dependencies/command_line.inc",
            commandLine,
            "AttachConsole(ATTACH_PARENT_PROCESS)");
        RequireContains(
            "shared command-line dependency loops console writes",
            "dependencies/command_line.inc",
            commandLine,
            "while (offset < output.size())");
        RequireContains(
            "shared command-line dependency binds runtime console streams",
            "dependencies/command_line.inc",
            commandLine,
            "BindStandardConsoleStreams");
        RequireContains(
            "shared logger supports runtime console mirroring",
            "dependencies/logging.inc",
            logging,
            "options.consoleEnabled");
        RequireContains(
            "shared logger can replay recent lines after console allocation",
            "dependencies/logging.inc",
            logging,
            "ReplayRecentToConsole");
        RequireContains(
            "shared command-line integer parser checks overflow",
            "dependencies/command_line.inc",
            commandLine,
            "errno == ERANGE");
        RequireContains(
            "shared command-line integer parser uses wide long long parsing",
            "dependencies/command_line.inc",
            commandLine,
            "wcstoll");
        RequireContains(
            "shared PowerShell runner validates an absolute executable path",
            "dependencies/powershell_runner.inc",
            powershellRunner,
            "IsLocalAbsoluteFilePath(powerShellExe)");
        RequireContains(
            "shared PowerShell runner pins CreateProcess to the selected executable",
            "dependencies/powershell_runner.inc",
            powershellRunner,
            "CreateProcessW(powerShellExe.c_str()");
        RequireNotContains(
            "shared PowerShell runner never relies on first-token executable resolution",
            "dependencies/powershell_runner.inc",
            powershellRunner,
            "CreateProcessW(nullptr");
        RequireContains(
            "shared tray dependency provides baseline menu primitives",
            "dependencies/tray.inc",
            tray,
            "AppendTrayMenuItem");
        RequireContains(
            "shared tray registration couples version 4 with hover tooltip support",
            "dependencies/tray.inc",
            tray,
            "candidate.uFlags |= NIF_SHOWTIP;");
        RequireContains(
            "shared tray dependency owns notification-area registration",
            "dependencies/tray.inc",
            tray,
            "RegisterTrayIcon");
        RequireContains(
            "shared tray dependency owns tooltip updates",
            "dependencies/tray.inc",
            tray,
            "ModifyTrayIconTooltip");
        RequireOrderedContains(
            "shared tray dependency supplies a nonblank hover fallback",
            "dependencies/tray.inc",
            tray,
            {
                "NormalizeTrayTooltip",
                "visibleText(tooltip)",
                "visibleText(fallbackTooltip)",
                "L\"Application\""
            });
        RequireContains(
            "shared tray dependency owns notification-area removal",
            "dependencies/tray.inc",
            tray,
            "UnregisterTrayIcon");
        RequireOrderedContains(
            "shared tray header fixes the DesktopStub root ordering contract",
            "dependencies/tray.inc",
            tray,
            {
                "AppendBaselineTrayMenuHeader",
                "dropdownCommand",
                "primaryCommand",
                "versionText",
                "MF_SEPARATOR"
            });
        RequireContains(
            "shared tray dependency provides submenu primitives",
            "dependencies/tray.inc",
            tray,
            "BeginTrayNestedMenu");
        RequireContains(
            "shared tray balloon helper reports notification-area failures",
            "dependencies/tray.inc",
            tray,
            "Shell_NotifyIconW(NIM_MODIFY, &notification)");
        RequireOrderedContains(
            "shared startup helper resolves only the per-user Startup folder",
            "dependencies/startup_shortcut.inc",
            startupShortcut,
            {"SHGetKnownFolderPath", "FOLDERID_Startup"});
        RequireContains(
            "shared startup helper writes ShellLink shortcuts",
            "dependencies/startup_shortcut.inc",
            startupShortcut,
            "CLSID_ShellLink");
        RequireContains(
            "shared startup helper validates shortcut working directories",
            "dependencies/startup_shortcut.inc",
            startupShortcut,
            "GetWorkingDirectory");
        RequireContains(
            "shared startup helper atomically replaces its shortcut",
            "dependencies/startup_shortcut.inc",
            startupShortcut,
            "MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH");
        RequireContains(
            "shared startup helper uses a stable caller-provided profile identity",
            "dependencies/startup_shortcut.inc",
            startupShortcut,
            "identityPath");
        RequireContains(
            "shared startup helper isolates short concurrent temporary links",
            "dependencies/startup_shortcut.inc",
            startupShortcut,
            "BuildStartupShortcutTemporaryPath");
        RequireContains(
            "shared startup helper serializes cross-process shortcut mutation",
            "dependencies/startup_shortcut.inc",
            startupShortcut,
            "named_objects::CurrentUserScopedName(L\"StartupShortcut\"");
        RequireContains(
            "shared startup desired-state operation locks across query and mutation",
            "dependencies/startup_shortcut.inc",
            startupShortcut,
            "StartupShortcutMutationLock transactionLock");
        RequireContains(
            "shared startup desired-state operation exposes previous state",
            "dependencies/startup_shortcut.inc",
            startupShortcut,
            "SetStartupShortcutDesiredAtPath");
        RequireContains(
            "shared startup helper centralizes INI-coupled commit",
            "dependencies/startup_shortcut.inc",
            startupShortcut,
            "CommitStartupShortcutIniState");
        RequireContains(
            "shared startup helper holds the INI lock across coupled commit",
            "dependencies/startup_shortcut.inc",
            startupShortcut,
            "IniWriteMutexGuard iniLock");
        RequireContains(
            "shared startup helper reconciles prior config and launch state",
            "dependencies/startup_shortcut.inc",
            startupShortcut,
            "Could not reconcile Startup before the INI transaction");
        RequireContains(
            "shared config helper owns direction-safe launch/config sequencing",
            "dependencies/config_ini.inc",
            configIni,
            "ExecuteCrashConsistentLaunchConfigState");
        RequireContains(
            "shared startup helper refuses cross-target replacement",
            "dependencies/startup_shortcut.inc",
            startupShortcut,
            "Refusing to replace a same-named Startup shortcut that points to another executable.");
        RequireContains(
            "shared startup helper refuses cross-target deletion",
            "dependencies/startup_shortcut.inc",
            startupShortcut,
            "Refusing to remove a same-named Startup shortcut that points to another executable.");
        RequireContains(
            "shared packaged startup helper uses the manifest StartupTask API",
            "dependencies/packaged_startup.inc",
            packagedStartup,
            "AwaitPackagedStartupOperation(factory.GetAsync(taskId))");
        RequireContains(
            "shared packaged startup factory is apartment-local",
            "dependencies/packaged_startup.inc", packagedStartup,
            "AcquireUncachedActivationFactory<StartupTask");
        RequireNotContains(
            "shared packaged startup does not cache proxies across worker exit",
            "dependencies/packaged_startup.inc", packagedStartup,
            "StartupTask::GetAsync");
        RequireContains(
            "shared packaged startup helper enables through its bounded await",
            "dependencies/packaged_startup.inc",
            packagedStartup,
            "AwaitPackagedStartupOperation(task.RequestEnableAsync())");
        RequireContains(
            "shared packaged startup await has a finite default deadline",
            "dependencies/packaged_startup.inc", packagedStartup, "std::chrono::milliseconds(5000)");
        RequireContains(
            "shared packaged startup await uses the timeout",
            "dependencies/packaged_startup.inc", packagedStartup, "operation.wait_for(timeout)");
        RequireContains(
            "shared packaged startup await requests cancellation on timeout",
            "dependencies/packaged_startup.inc", packagedStartup, "operation.Cancel()");
        RequireNotContains(
            "shared packaged startup helper has no unbounded async get",
            "dependencies/packaged_startup.inc", packagedStartup, ".get()");
        RequireContains(
            "shared packaged startup helper disables through StartupTask",
            "dependencies/packaged_startup.inc",
            packagedStartup,
            "task.Disable()");
        RequireContains(
            "shared packaged startup helper keeps blocking WinRT work off an STA caller",
            "dependencies/packaged_startup.inc",
            packagedStartup,
            "winrt::init_apartment(winrt::apartment_type::multi_threaded)");
        RequireContains(
            "shared packaged startup helper serializes cross-process mutation",
            "dependencies/packaged_startup.inc",
            packagedStartup,
            "AIProjects.PackagedStartup.");
        RequireContains(
            "shared packaged startup helper centralizes INI-coupled commit",
            "dependencies/packaged_startup.inc",
            packagedStartup,
            "CommitPackagedStartupTaskIniState");
        RequireContains(
            "shared packaged startup helper uses direction-safe sequencing",
            "dependencies/packaged_startup.inc",
            packagedStartup,
            "ExecuteCrashConsistentLaunchConfigState");
        RequireContains(
            "shared packaged startup helper lets enforced matching state repair INI",
            "dependencies/packaged_startup.inc",
            packagedStartup,
            "if (desired != previousStartup.enabled)");
        RequireContains(
            "shared packaged startup helper requires package identity",
            "dependencies/packaged_startup.inc",
            packagedStartup,
            "CurrentProcessHasPackageIdentity()");
        RequireContains(
            "shared packaged startup helper preserves explicit user disables",
            "dependencies/packaged_startup.inc",
            packagedStartup,
            "PackagedStartupState::DisabledByUser");
        RequireContains(
            "shared packaged startup helper preserves administrator policy",
            "dependencies/packaged_startup.inc",
            packagedStartup,
            "The administrator policy cannot be overridden by this app.");
        RequireNotContains(
            "shared packaged startup helper never writes the Startup folder",
            "dependencies/packaged_startup.inc",
            packagedStartup,
            "FOLDERID_Startup");
        RequireNotContains(
            "shared packaged startup helper never writes the Run registry key",
            "dependencies/packaged_startup.inc",
            packagedStartup,
            "HKEY_CURRENT_USER");
        RequireNotContains(
            "shared packaged startup helper never creates scheduled tasks",
            "dependencies/packaged_startup.inc",
            packagedStartup,
            "TaskScheduler");
        RequireContains(
            "shared managed named objects coordinate across Windows sessions",
            "dependencies/managed_named_objects.cs",
            managedNamedObjects,
            "@\"Global\\AIProjects.\"");
        RequireContains(
            "shared managed named objects isolate per-user controls by SID",
            "dependencies/managed_named_objects.cs",
            managedNamedObjects,
            "WindowsIdentity.GetCurrent()");
        RequireContains(
            "shared managed INI helper coordinates the same file across native and managed processes",
            "dependencies/managed_ini.cs",
            managedIni,
            "ManagedNamedObjects.MachineScopedName(");
        RequireContains(
            "shared managed INI helper rejects malformed encoded input",
            "dependencies/managed_ini.cs",
            managedIni,
            "new UTF8Encoding(false, true)");
        RequireContains(
            "shared managed INI helper atomically replaces batches",
            "dependencies/managed_ini.cs",
            managedIni,
            "File.Replace(temporaryPath, spec.FilePath, null)");
        RequireContains(
            "shared managed INI helper collapses duplicate assignments",
            "dependencies/managed_ini.cs",
            managedIni,
            "lines.RemoveAt(matches[i])");
        RequireContains(
            "shared managed INI helper checks the committed byte limit",
            "dependencies/managed_ini.cs",
            managedIni,
            "GuardFileSize(spec, temporaryPath)");
        RequireContains(
            "shared managed startup helper targets the per-user Startup folder",
            "dependencies/managed_startup_shortcut.cs",
            managedStartup,
            "Environment.GetFolderPath(Environment.SpecialFolder.Startup)");
        RequireContains(
            "shared managed startup helper serializes cross-process and cross-session mutation",
            "dependencies/managed_startup_shortcut.cs",
            managedStartup,
            "ManagedNamedObjects.CurrentUserScopedName(");
        RequireContains(
            "shared managed startup helper validates all ShellLink launch metadata",
            "dependencies/managed_startup_shortcut.cs",
            managedStartup,
            "MatchesExactLaunch");
        RequireContains(
            "shared managed startup helper can recognize owned legacy targets for migration",
            "dependencies/managed_startup_shortcut.cs",
            managedStartup,
            "public static bool HasOwnedTarget(");
        RequireContains(
            "shared managed startup helper refuses foreign replacement",
            "dependencies/managed_startup_shortcut.cs",
            managedStartup,
            "Refusing to replace a same-named Startup shortcut that points to another executable.");
        RequireContains(
            "shared managed startup helper atomically replaces owned links",
            "dependencies/managed_startup_shortcut.cs",
            managedStartup,
            "File.Replace(temporary, destination, null)");
        RequireContains(
            "shared managed startup helper binds under-lock mutations to the requested profile",
            "dependencies/managed_startup_shortcut.cs",
            managedStartup,
            "The Startup shortcut mutation lock belongs to another profile.");
        RequireContains(
            "shared managed startup helper centralizes the INI-coupled transaction",
            "dependencies/managed_startup_shortcut.cs",
            managedStartup,
            "public static bool CommitIniCoupledState(");
        RequireContains(
            "shared managed startup helper stages outside the enumerated Startup folder",
            "dependencies/managed_startup_shortcut.cs",
            managedStartup,
            ".AIProjects-StartupStaging");
        RequireNotContains(
            "shared managed startup helper never writes the Run registry key",
            "dependencies/managed_startup_shortcut.cs",
            managedStartup,
            "HKEY_CURRENT_USER");
        RequireNotContains(
            "shared managed startup helper never creates scheduled tasks",
            "dependencies/managed_startup_shortcut.cs",
            managedStartup,
            "TaskScheduler");
        RequireContains(
            "shared managed tray helper owns notification-icon construction",
            "dependencies/managed_tray.cs",
            managedTray,
            "CreateNotifyIcon");
        RequireContains(
            "shared managed tray helper owns the WinForms tooltip limit",
            "dependencies/managed_tray.cs",
            managedTray,
            "NotifyIconTooltipLimit = 63");
        RequireContains(
            "shared managed tray helper owns the product/version header",
            "dependencies/managed_tray.cs",
            managedTray,
            "AppendHeader");
        RequireContains(
            "shared managed tray helper owns validated text prompts",
            "dependencies/managed_tray.cs",
            managedTray,
            "TryPromptText");
        RequireContains(
            "DNSAutoUpdate project source is a metadata overlay",
            "legacy/DNSAutoUpdate/DNSAutoUpdate.cs",
            dnsOverlay,
            "implementation is compiled from");
        RequireContains(
            "DNSAutoUpdate consumes the shared managed INI lifecycle",
            "dependencies/DNSAutoUpdate/dns_auto_update_app.cs",
            dnsAutoUpdate,
            "ManagedIniFile.SaveSectionBatch");
        RequireContains(
            "DNSAutoUpdate consumes the shared managed Startup lifecycle",
            "dependencies/DNSAutoUpdate/dns_auto_update_app.cs",
            dnsAutoUpdate,
            "new ManagedConfigurationStartup(iniFile, startupShortcut");
        RequireContains(
            "DNSAutoUpdate consumes the shared managed tray lifecycle",
            "dependencies/DNSAutoUpdate/dns_auto_update_app.cs",
            dnsAutoUpdate,
            "ManagedTrayBaseline.CreateNotifyIcon");
        RequireContains(
            "DNSAutoUpdate first-run mutation is disabled",
            "dependencies/DNSAutoUpdate/dns_auto_update_app.cs",
            dnsAutoUpdate,
            "{ EnabledKey, \"false\" }");
        RequireContains(
            "DNSAutoUpdate first-run profile does not implicitly own the root",
            "dependencies/DNSAutoUpdate/dns_auto_update_app.cs",
            dnsAutoUpdate,
            "{ NoRootRecordKey, \"true\" }");
        RequireOrderedContains(
            "DNSAutoUpdate verifies additions before stale-record removal",
            "dependencies/DNSAutoUpdate/dns_auto_update_app.cs",
            dnsAutoUpdate,
            {
                "Adding and verifying replacements before any deletion.",
                "Removing stale IP "
            });
        RequireContains(
            "DNSAutoUpdate requires stable automatic discovery before deletion",
            "dependencies/DNSAutoUpdate/dns_auto_update_app.cs",
            dnsAutoUpdate,
            "consecutiveObservations >= 2");
        RequireContains(
            "DNSAutoUpdate uses strict dotted-decimal parsing",
            "dependencies/DNSAutoUpdate/dns_auto_update_app.cs",
            dnsAutoUpdate,
            "parts.Length != 4");
        RequireNotContains(
            "DNSAutoUpdate no longer treats generic localized text as missing DNS records",
            "dependencies/DNSAutoUpdate/dns_auto_update_app.cs",
            dnsAutoUpdate,
            "not found|does not exist");
        RequireContains(
            "DNSAutoUpdate owns a zone for the resident lifetime",
            "dependencies/DNSAutoUpdate/dns_auto_update_app.cs",
            dnsAutoUpdate,
            "EnsureZoneOwnership(settings.ZoneName");
        RequireContains(
            "DNSAutoUpdate process waits are cancellable",
            "dependencies/DNSAutoUpdate/dns_auto_update_app.cs",
            dnsAutoUpdate,
            "p.WaitForExit(250)");
        RequireNotContains(
            "DNSAutoUpdate never creates scheduled tasks",
            "dependencies/DNSAutoUpdate/dns_auto_update_app.cs",
            dnsAutoUpdate,
            "TaskScheduler");
        RequireContains(
            "DNSAutoUpdate build compiles its product dependency overlay",
            "legacy/DNSAutoUpdate/BuildDNSAutoUpdate.cmd",
            dnsBuild,
            "dependencies\\DNSAutoUpdate\\dns_auto_update_app.cs");
        RequireContains(
            "DNSAutoUpdate build compiles the shared named-object source",
            "legacy/DNSAutoUpdate/BuildDNSAutoUpdate.cmd",
            dnsBuild,
            "dependencies\\managed_named_objects.cs");
        RequireContains(
            "DNSAutoUpdate build compiles the shared managed INI source",
            "legacy/DNSAutoUpdate/BuildDNSAutoUpdate.cmd",
            dnsBuild,
            "dependencies\\managed_ini.cs");
        RequireContains(
            "DNSAutoUpdate build compiles the shared managed Startup source",
            "legacy/DNSAutoUpdate/BuildDNSAutoUpdate.cmd",
            dnsBuild,
            "dependencies\\managed_startup_shortcut.cs");
        RequireContains(
            "DNSAutoUpdate build compiles the shared managed tray source",
            "legacy/DNSAutoUpdate/BuildDNSAutoUpdate.cmd",
            dnsBuild,
            "dependencies\\managed_tray.cs");
        RequireContains(
            "shared release helper formats tag and four-part version",
            "dependencies/release_version.inc",
            releaseVersion,
            "ReleaseVersionDisplayText");
        RequireContains(
            "shared release resource keeps file and product versions aligned",
            "dependencies/release_version_resource.rc.inc",
            releaseVersionResource,
            "PRODUCTVERSION AIP_VERSION_COMMA");
        RequireContains(
            "shared release resolver accepts explicit CI version overrides",
            "dependencies/resolve_release_version.ps1",
            releaseVersionResolver,
            "VersionEnvironment");
        RequireContains(
            "shared release resolver rejects zero major versions",
            "dependencies/resolve_release_version.ps1",
            releaseVersionResolver,
            "$versionParts[0] -lt 1");
        RequireContains(
            "shared application baseline exposes reusable subsystem contracts",
            "dependencies/baseline_app.h",
            baselineApp,
            "BuildInstanceIdentity");
        RequireContains(
            "shared application baseline supports acknowledged instance requests",
            "dependencies/baseline_app.h",
            baselineApp,
            "SendMessageTimeoutW");
        RequireContains(
            "shared application baseline requires an explicit handled result",
            "dependencies/baseline_app.h",
            baselineApp,
            "static_cast<LRESULT>(result) == INSTANCE_REQUEST_HANDLED");
        RequireContains(
            "shared application baseline exposes resident shutdown state",
            "dependencies/baseline_app.h",
            baselineApp,
            "ResidentShutdownState");
        RequireContains(
            "shared application baseline exposes stable hash helper",
            "dependencies/baseline_app.h",
            baselineApp,
            "StableHashHex64");
        RequireContains(
            "shared application baseline exposes path-scoped instance identity",
            "dependencies/baseline_app.h",
            baselineApp,
            "BuildPathScopedInstanceIdentity");
        RequireContains(
            "shared config dependency exposes an explicit config store",
            "dependencies/config_ini.inc",
            configIni,
            "class IniConfigStore");
        RequireContains(
            "shared config store supports fresh mutations",
            "dependencies/config_ini.inc",
            configIni,
            "MutateFresh");
        RequireContains(
            "shared config dependency supports value removal",
            "dependencies/config_ini.inc",
            configIni,
            "RemoveIniValueFromText");
        RequireContains(
            "shared config dependency supports section removal",
            "dependencies/config_ini.inc",
            configIni,
            "RemoveIniSectionFromText");

        RequireContains(
            "app path helper derives sidecar paths",
            "dependencies/app_paths.inc",
            appPaths,
            "BuildSidecarPathsFromExecutable");
        RequireContains(
            "app path helper supports configured INI overrides",
            "dependencies/app_paths.inc",
            appPaths,
            "configOverride");
        RequireContains(
            "app path helper exposes strict configured INI resolution",
            "dependencies/app_paths.inc",
            appPaths,
            "TryBuildSidecarPathsFromExecutable");
        RequireContains(
            "app path helper validates configured INI file paths",
            "dependencies/app_paths.inc",
            appPaths,
            "TryResolveConfigFilePath");
        RequireContains(
            "app path helper rejects directory config paths",
            "dependencies/app_paths.inc",
            appPaths,
            "FILE_ATTRIBUTE_DIRECTORY");
        RequireContains(
            "app path helper rejects reserved device config paths",
            "dependencies/app_paths.inc",
            appPaths,
            "IsReservedWindowsDeviceBaseName");
        RequireContains(
            "app path helper rejects alternate data stream config paths",
            "dependencies/app_paths.inc",
            appPaths,
            "ConfigFileNameContainsColon");
        RequireContains(
            "app path helper rejects invalid Windows config filename characters",
            "dependencies/app_paths.inc",
            appPaths,
            "ConfigFileNameHasInvalidCharacters");
        RequireContains(
            "app path helper exposes safe current-process path builder",
            "dependencies/app_paths.inc",
            appPaths,
            "TryBuildCurrentProcessSidecarPaths");
        RequireContains(
            "safe current-process path builder validates user config overrides",
            "dependencies/app_paths.inc",
            appPaths,
            "GetCurrentExecutablePath(),");
        RequireContains(
            "app path helper exposes executable-side log paths",
            "dependencies/app_paths.inc",
            appPaths,
            "BuildExecutableSidecarLogPath");
        RequireContains(
            "app path helper exposes explicit default log path policy",
            "dependencies/app_paths.inc",
            appPaths,
            "DefaultLogPathPolicy");
        RequireContains(
            "shared core exposes strict absolute path helper",
            "dependencies/core.inc",
            sharedCore,
            "TryMakeAbsolutePath");
        RequireContains(
            "shared core exposes exception-safe Win32 critical-section locking",
            "dependencies/core.inc",
            sharedCore,
            "class CriticalSectionLock");
        RequireContains(
            "shared critical-section lock is non-copyable",
            "dependencies/core.inc",
            sharedCore,
            "CriticalSectionLock(const CriticalSectionLock&) = delete;");
        RequireContains(
            "shared core exposes move-only kernel handle ownership",
            "dependencies/core.inc",
            sharedCore,
            "class UniqueKernelHandle");
        RequireContains(
            "shared kernel handle owner rejects invalid handles",
            "dependencies/core.inc",
            sharedCore,
            "handle != nullptr && handle != INVALID_HANDLE_VALUE");
        RequireContains(
            "shared core exposes growable temporary-directory lookup",
            "dependencies/core.inc",
            sharedCore,
            "GetTemporaryDirectoryPath");
        RequireContains(
            "shared core exposes growable system-directory lookup",
            "dependencies/core.inc",
            sharedCore,
            "GetSystemDirectoryPath");
        RequireContains(
            "shared core exposes checked UTF-8 conversion",
            "dependencies/core.inc",
            sharedCore,
            "TryWideToUtf8");
        RequireContains(
            "shared core exposes checked UTF-8 decoding",
            "dependencies/core.inc",
            sharedCore,
            "TryUtf8ToWide");
        RequireContains(
            "shared UTF-8 encoder verifies exact second conversion length",
            "dependencies/core.inc",
            sharedCore,
            "if (written != length)");
        RequireContains(
            "shared config decoder verifies exact second decode length",
            "dependencies/config_ini.inc",
            configIni,
            "if (written != need)");
        RequireContains(
            "shared INI reader bounds sidecar allocation",
            "dependencies/config_ini.inc",
            configIni,
            "kMaxIniFileBytes");
        RequireContains(
            "shared JSON decoding rejects invalid UTF-8",
            "dependencies/core.inc",
            sharedCore,
            "return TryUtf8ToWide(utf8, value);");
        RequireContains(
            "shared JSON decoding rejects raw control characters",
            "dependencies/core.inc",
            sharedCore,
            "uch < 0x20");
        RequireContains(
            "shared JSON string scanner rejects raw control characters",
            "dependencies/core.inc",
            sharedCore,
            "static_cast<unsigned char>(ch) < 0x20");
        RequireContains(
            "shared JSON string scanner rejects invalid escapes",
            "dependencies/core.inc",
            sharedCore,
            "JsonEscapeEnd(json, i, next)");
        RequireContains(
            "shared JSON scanner validates primitive tokens",
            "dependencies/core.inc",
            sharedCore,
            "JsonPrimitiveTokenIsValid");
        RequireContains(
            "shared JSON primitive scanner rejects malformed values",
            "dependencies/core.inc",
            sharedCore,
            "JsonPrimitiveValueEnd");
        RequireContains(
            "shared JSON lookup decodes object keys",
            "dependencies/core.inc",
            sharedCore,
            "DecodeJsonStringUtf8Range(json, pos, stringEnd, decodedKey)");
        RequireContains(
            "shared JSON top-level scanner tracks comma/member state",
            "dependencies/core.inc",
            sharedCore,
            "bool firstMember = true;");
        RequireContains(
            "shared JSON helper exposes try-extract variant",
            "dependencies/core.inc",
            sharedCore,
            "TryExtractJsonStringValue");
        RequireContains(
            "shared core exposes looped file writes",
            "dependencies/core.inc",
            sharedCore,
            "WriteAllBytes");
        RequireContains(
            "shared core exposes lossy UTF-8 conversion for JSON",
            "dependencies/core.inc",
            sharedCore,
            "WideToUtf8Lossy");
        RequireContains(
            "app path helper uses growable module path lookup",
            "dependencies/app_paths.inc",
            appPaths,
            "GetCurrentExecutablePath");
        RequireContains(
            "app path helper does not use fixed module path buffer",
            "dependencies/app_paths.inc",
            appPaths,
            "buffer.resize(buffer.size() * 2)");
        RequireContains(
            "shared logging helper exposes a reusable recent log buffer",
            "dependencies/logging.inc",
            logging,
            "class RecentLogBuffer");
        RequireContains(
            "shared logging helper keeps a bounded recent buffer",
            "dependencies/logging.inc",
            logging,
            "class Utf8Logger");
        RequireContains(
            "shared logging helper writes UTF-8 sidecar log lines",
            "dependencies/logging.inc",
            logging,
            "AppendUtf8LineToFile");
        RequireContains(
            "shared logging helper preserves synchronized UTF-16 compatibility logs",
            "dependencies/logging.inc",
            logging,
            "AppendUtf16LineToFile");
        RequireContains(
            "shared UTF-16 compatibility logger writes complete records",
            "dependencies/logging.inc",
            logging,
            "text.size() * sizeof(wchar_t)");
        RequireContains(
            "shared logging helper writes UTF-8 BOM for new files",
            "dependencies/logging.inc",
            logging,
            "{ 0xEF, 0xBB, 0xBF }");
        RequireContains(
            "shared logging helper uses cross-process append locking",
            "dependencies/logging.inc",
            logging,
            "LockFileEx");
        RequireContains(
            "shared logging helper opens append handle with write access for locking",
            "dependencies/logging.inc",
            logging,
            "FILE_APPEND_DATA | FILE_WRITE_DATA | SYNCHRONIZE");
        RequireContains(
            "shared logging helper retries transient sharing violations while opening append files",
            "dependencies/logging.inc",
            logging,
            "OpenAppendLogFileWithRetry");
        RequireContains(
            "shared logging helper limits append-open retries with the configured wait",
            "dependencies/logging.inc",
            logging,
            "error != ERROR_SHARING_VIOLATION && error != ERROR_LOCK_VIOLATION");
        RequireContains(
            "shared logging helper seeks to EOF after acquiring the append lock",
            "dependencies/logging.inc",
            logging,
            "SetFilePointerEx(file, end, nullptr, FILE_END)");
        RequireContains(
            "shared logging helper loops on partial writes",
            "dependencies/logging.inc",
            logging,
            "WriteAllBytes");
        RequireContains(
            "shared config writer loops on partial writes",
            "dependencies/config_ini.inc",
            configIni,
            "WriteAllBytes(file");
        RequireContains(
            "shared config writer uses checked UTF-8 conversion",
            "dependencies/config_ini.inc",
            configIni,
            "TryWideToUtf8(text, utf8)");
        RequireContains(
            "shared JSON escaping avoids strict conversion data loss",
            "dependencies/core.inc",
            sharedCore,
            "WideToUtf8Lossy(value)");
        RequireContains(
            "shared logging helper exposes bounded append lock wait",
            "dependencies/logging.inc",
            logging,
            "DWORD lockWaitMs = 5000");
        RequireContains(
            "shared logging helper uses lossy UTF-8 conversion so unpaired surrogates do not drop lines",
            "dependencies/logging.inc",
            logging,
            "WideToUtf8Lossy(text)");
        RequireContains(
            "shared logging helper exposes file write failure state",
            "dependencies/logging.inc",
            logging,
            "LastFileWriteFailed");
        RequireContains(
            "shared logging helper reports write failures to recent log",
            "dependencies/logging.inc",
            logging,
            "Log file write failed");
        RequireContains(
            "shared config mutex uses the normalized native and managed file identity",
            "dependencies/config_ini.inc",
            configIni,
            "named_objects::IniMutationName(path, name)");
        RequireContains(
            "shared config mutex supports bounded waits",
            "dependencies/config_ini.inc",
            configIni,
            "WaitForSingleObject(handle_, waitMs)");
        RequireNotContains(
            "shared config dependency does not keep a private mutex hash",
            "dependencies/config_ini.inc",
            configIni,
            std::string("Ini") + "MutexHash");
        RequireNotContains(
            "shared baseline does not expose environment-backed config primitives",
            "dependencies/core.inc",
            sharedCore,
            std::string("Read") + "EnvironmentString");

        RequireContains(
            "INI parser preserves unknown backslash escapes",
            "dependencies/config_ini.inc",
            configIni,
            "out.push_back(ch);");
        RequireContains(
            "shared DPAPI helper uses checked UTF-8 encoding",
            "dependencies/dpapi.inc",
            dpapi,
            "TryWideToUtf8(secret, utf8.value)");
        RequireContains(
            "shared DPAPI helper validates Win32 plaintext blob lengths",
            "dependencies/dpapi.inc",
            dpapi,
            "utf8.value.size() > static_cast<size_t>(MAXDWORD) - envelopeSize");
        RequireContains(
            "shared DPAPI helper validates Win32 encrypted blob lengths",
            "dependencies/dpapi.inc",
            dpapi,
            "cipherBytes.size() > MAXDWORD");
        RequireContains(
            "shared DPAPI helper rejects invalid decrypted UTF-8",
            "dependencies/dpapi.inc",
            dpapi,
            "TryUtf8ToWide(utf8.value, result)");
        RequireContains(
            "shared DPAPI writes an explicit versioned encoding",
            "dependencies/dpapi.inc",
            dpapi,
            "kDpapiV1Utf8Prefix = L\"dpapi:v1:utf8:\"");
        RequireContains(
            "shared DPAPI protect guards empty encrypted buffers",
            "dependencies/dpapi.inc",
            dpapi,
            "cipher.cbData == 0 || cipher.pbData == nullptr");
        RequireContains(
            "shared DPAPI requires callers to identify legacy encoding",
            "dependencies/dpapi.inc",
            dpapi,
            "DpapiLegacyEncoding legacyEncoding");
        RequireContains(
            "shared DPAPI supports deskband legacy UTF-16LE values",
            "dependencies/dpapi.inc",
            dpapi,
            "DpapiLegacyEncoding::Utf16LittleEndian");
        RequireContains(
            "shared DPAPI authenticates the new encoding inside ciphertext",
            "dependencies/dpapi.inc",
            dpapi,
            "kV1Utf8Envelope");
        RequireContains(
            "shared DPAPI wipes decrypted Win32 buffers",
            "dependencies/dpapi.inc",
            dpapi,
            "SecureZeroMemory(decrypted.pbData, decrypted.cbData)");
        RequireContains(
            "shared DPAPI forbids unexpected credential UI",
            "dependencies/dpapi.inc",
            dpapi,
            "CRYPTPROTECT_UI_FORBIDDEN");

        RequireContains(
            "shared baseline test script reports test exit code",
            "tools/TestSharedBaseline.cmd",
            sharedTestScript,
            "SharedBaselineTests exit code");
        for (const auto& script : std::vector<std::pair<std::string, std::string>>{
                 { "tools/TestSharedBaseline.cmd", sharedTestScript },
                 { "DesktopStub/TestDesktopStubSource.cmd", desktopSourceTestScript },
                 { "legacy/SecureDesktopLauncher/TestSecureDesktopLauncherSource.cmd", secureSourceTestScript } })
        {
            RequireOrderedContains(
                "native test launcher prefers vcvars before a PATH compiler fallback: " + script.first,
                script.first,
                script.second,
                {
                    "if defined VCVARS",
                    "where cl.exe",
                    "goto HaveCompiler"
                });
        }


        RequireContains(
            "DiscordRPC consumes the aggregate desktop baseline",
            "dependencies/DiscordRPC/drpc_environment.inc",
            discordMain,
            "../desktop_app_baseline.h");

        RequireContains(
            "DesktopStub consumes the aggregate desktop baseline",
            "DesktopStub/DesktopStub.cpp",
            desktopMain,
            "dependencies\\desktop_app_baseline.h");
        RequireContains(
            "DiscordRPC uses the shared INI store",
            "dependencies/DiscordRPC/drpc_core.inc",
            discordCore,
            "aip::IniConfigStore");
        RequireNotContains(
            "DiscordRPC does not use Win32 profile INI APIs",
            "dependencies/DiscordRPC/drpc_core.inc",
            discordCore,
            "GetPrivateProfileStringW");
        RequireNotContains(
            "DiscordRPC does not use Win32 profile INI writers",
            "dependencies/DiscordRPC/drpc_core.inc",
            discordCore,
            "WritePrivateProfileStringW");

        RequireContains(
            "config INI Program Files detection uses SHGetKnownFolderPath",
            "dependencies/config_ini.inc",
            configIni,
            "SHGetKnownFolderPath(*folderId");
        RequireContains(
            "config INI write mutex defaults to a bounded 15-second wait",
            "dependencies/config_ini.inc",
            configIni,
            "kDefaultIniWriteMutexWaitMs = 15000");
        RequireContains(
            "named_objects verifies privileged kernel object owners via GetSecurityInfo",
            "dependencies/named_objects.inc",
            namedObjects,
            "IsPrivilegedKernelObjectOwner");
        RequireContains(
            "config INI write mutex verifies privileged owner on protected paths",
            "dependencies/config_ini.inc",
            configIni,
            "named_objects::IsPrivilegedKernelObjectOwner(handle_)");
        RequireContains(
            "managed named objects verify privileged mutex owner via GetAccessControl",
            "dependencies/managed_named_objects.cs",
            managedNamedObjects,
            "IsPrivilegedMutexOwner");
        RequireContains(
            "DNSAutoUpdate zone mutex uses privilegedOnly DACL and owner verification",
            "dependencies/DNSAutoUpdate/dns_auto_update_app.cs",
            dnsAutoUpdate,
            "Refusing untrusted DNS zone mutex");
        RequireContains(
            "SecureDesktopLauncher control checks ProgramW6432 and owner/DACL before elevation",
            "dependencies/SecureDesktopLauncher/control_app.cs",
            secureDesktopControl,
            "HasTrustedOwnerAndDacl");
        RequireContains(
            "YouTubeMusicMigrate worker mutex uses Local namespace",
            "dependencies/YouTubeMusicMigrate/youtube_music_worker_bridge.ps1",
            ytmWorkerBridge,
            "Local\\AIProjects.YouTubeMusicWorker.");
        RequireContains(
            "YouTubeMusicMigrate keeps cookie header in -Headers when no session cookies were parsed",
            "dependencies/YouTubeMusicMigrate/youtube_music_tidy_app.ps1",
            ytmTidyApp,
            "if ($name -eq \"cookie\" -and $cookiePairs.Count -gt 0)");
        RequireContains(
            "YouTubeMusicMigrate avoids mixing CookieContainer and raw Cookie header",
            "dependencies/YouTubeMusicMigrate/youtube_music_tidy_app.ps1",
            ytmTidyApp,
            "$useRawCookieHeader = $true");
        RequireContains(
            "YouTubeMusicMigrate Write-AtomicUtf8File writes UTF-8 without BOM consistently",
            "dependencies/YouTubeMusicMigrate/youtube_music_tidy_app.ps1",
            ytmTidyApp,
            "[System.IO.File]::WriteAllText($tmp, $Content, (New-Object System.Text.UTF8Encoding($false)))");
        RequireContains(
            "http_fetch disables automatic redirects when Authorization or Cookie headers are present",
            "dependencies/http_fetch.inc",
            httpFetch,
            "HasSensitiveAuthHeader(options.headers)");
        RequireContains(
            "powershell_runner clamps pollMs to [10, timeoutMs]",
            "dependencies/powershell_runner.inc",
            powershellRunner,
            "DWORD effectivePollMs = options.pollMs < 10 ? 10 : options.pollMs;");
        RequireContains(
            "registry_notification_service falls back to Encoding.Default on BOM-less ANSI INI files",
            "dependencies/registry_notification_service.cs",
            registryNotificationService,
            "Encoding.Default.GetString(contents, 0, total)");
        RequireContains(
            "managed_ini only strips UTF-8 BOM on line 0 in ParseTargetSection",
            "dependencies/managed_ini.cs",
            managedIni,
            "if (firstLine)");
        RequireContains(
            "SecureDesktopLauncher password app unregisters its control window class on cleanup",
            "dependencies/SecureDesktopLauncher/password_app.inc",
            secureDesktopPassword,
            "UnregisterClassW(className, instance);");
        RequireContains(
            "SecureDesktopLauncher service sanitizes {ProgramName} token",
            "dependencies/SecureDesktopLauncher/service_app.inc",
            secureDesktopService,
            "{ L\"{ProgramName}\", &program.name, true }");
        RequireContains(
            "PhotoCollage compacts trailing blank rows when images fail to open",
            "dependencies/PhotoCollage/photo_collage_app.cs",
            photoCollage,
            "int actualRows = (renderableFiles.Count + o.Cols - 1) / o.Cols;");
        RequireContains(
            "CharmTray uses shared ReleaseVersionDisplayText for --version",
            "dependencies/CharmTray/charm_app.inc",
            charmTray,
            "aip::ReleaseVersionDisplayText()");
        const std::string drpcGateway = ReadAll("dependencies/DiscordRPC/drpc_gateway.inc");
        const std::string drpcService = ReadAll("dependencies/DiscordRPC/service.cpp");
        const std::string drpcPresence = ReadAll("dependencies/DiscordRPC/drpc_presence.inc");
        const std::string registryNotificationApp = ReadAll("dependencies/registry_notification_app.cs");
        const std::string managedConfigStartup = ReadAll("dependencies/managed_configuration_startup.cs");
        const std::string taskSchedulerMigration = ReadAll("dependencies/TaskSchedulerMigration/task_scheduler_migration_app.cs");
        const std::string ytmFrontend = ReadAll("dependencies/YouTubeMusicMigrate/youtube_music_frontend.cs");
        RequireContains(
            "DiscordRPC gateway tracks Op 7 reconnectRequested_ separately",
            "dependencies/DiscordRPC/drpc_gateway.inc",
            drpcGateway,
            "reconnectRequested_");
        RequireContains(
            "DiscordRPC gateway records non-zero WebSocket close statuses",
            "dependencies/DiscordRPC/drpc_gateway.inc",
            drpcGateway,
            "else if (closeStatus != 0)");
        RequireContains(
            "DiscordRPC service wipes resolved token with RAII SecureZeroMemory",
            "dependencies/DiscordRPC/service.cpp",
            drpcService,
            "TokenWiper tokenWiper{ token };");
        RequireContains(
            "DiscordRPC service skips redundant immediate Op 3 after IDENTIFY",
            "dependencies/DiscordRPC/service.cpp",
            drpcService,
            "InitialPresenceSentInIdentify()");
        RequireContains(
            "DiscordRPC presence short-circuits foreground lookup when disabled",
            "dependencies/DiscordRPC/drpc_presence.inc",
            drpcPresence,
            "if (IniReadB(L\"general\", L\"window_title_detection_enabled\", true))");
        RequireContains(
            "managed_ini checks LocalSystemSid for privilegedOnly mutation mutex",
            "dependencies/managed_ini.cs",
            managedIni,
            "WellKnownSidType.LocalSystemSid");
        RequireContains(
            "registry_notification_app disposes service in finally block",
            "dependencies/registry_notification_app.cs",
            registryNotificationApp,
            "finally");
        RequireContains(
            "registry_notification_service checks UTF-32 BOM before UTF-16 BOM",
            "dependencies/registry_notification_service.cs",
            registryNotificationService,
            "new UTF32Encoding(false, true, true)");
        RequireContains(
            "managed_configuration_startup checks owned shortcut before disabled commit",
            "dependencies/managed_configuration_startup.cs",
            managedConfigStartup,
            "IManagedConfigurationStartupOwnedShortcutQuery");
        RequireContains(
            "DNSAutoUpdate toggles startup from cachedStartupInstalled",
            "dependencies/DNSAutoUpdate/dns_auto_update_app.cs",
            dnsAutoUpdate,
            "(!cachedStartupInstalled).ToString()");
        RequireContains(
            "DNSAutoUpdate tracks safetyHoldDeferred as non-error pending state",
            "dependencies/DNSAutoUpdate/dns_auto_update_app.cs",
            dnsAutoUpdate,
            "Safety hold pending confirmation");
        RequireContains(
            "TaskSchedulerMigration blocks non-Startup --set bypass with --startup",
            "dependencies/TaskSchedulerMigration/task_scheduler_migration_app.cs",
            taskSchedulerMigration,
            "hasNonStartupPersistentSettings");
        RequireContains(
            "YouTubeMusicMigrate blocks non-Startup --set bypass with --startup",
            "dependencies/YouTubeMusicMigrate/youtube_music_frontend.cs",
            ytmFrontend,
            "hasNonStartupChanges");
        RequireContains(
            "PhotoCollage probes oriented dimensions without double-rotating",
            "dependencies/PhotoCollage/photo_collage_app.cs",
            photoCollage,
            "GetOrientedDimensions(probe, out orientedWidth, out orientedHeight)");
        RequireContains(
            "YouTubeMusicMigrate uses -UseBasicParsing on Invoke-RestMethod",
            "dependencies/YouTubeMusicMigrate/youtube_music_tidy_app.ps1",
            ytmTidyApp,
            "-UseBasicParsing");
        RequireContains(
            "YouTubeMusicMigrate tracks confirmed multi-playlist additions by pair",
            "dependencies/YouTubeMusicMigrate/youtube_music_tidy_app.ps1",
            ytmTidyApp,
            "$confirmedAddPairs");
        RequireNotContains(
            "YouTubeMusicMigrate removed dead function Get-PlaylistIdFromState",
            "dependencies/YouTubeMusicMigrate/youtube_music_tidy_app.ps1",
            ytmTidyApp,
            "function Get-PlaylistIdFromState");

        std::cout << "Shared baseline source checks passed (" << g_checks << " checks).\n";
        return 0;
    }
    catch (const std::exception& ex)
    {
        std::cerr << ex.what() << "\n";
        return 1;
    }
}
