using AIProjects.Dependencies;
using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.Drawing;
using System.Globalization;
using System.IO;
using System.Linq;
using System.Net;
using System.Net.NetworkInformation;
using System.Net.Sockets;
using System.Reflection;
using System.Security.AccessControl;
using System.Security.Cryptography;
using System.Security.Principal;
using System.Text;
using System.Text.RegularExpressions;
using System.Threading;
using System.Windows.Forms;

static class DNSAutoUpdate
{
    const string SettingsSection = "Settings";
    const string ZoneNameKey = "ZoneName";
    const string SubFolderKey = "SubFolder";
    const string ManagedRecordNameKey = "ManagedRecordName";
    const string NoRootRecordKey = "NoRootRecord";
    const string LogFileKey = "LogFile";
    const string MaxLogMegabytesKey = "MaxLogMegabytes";
    const string LogRetentionCountKey = "LogRetentionCount";
    const string SleepSecondsKey = "SleepSeconds";
    const string IncludeInterfaceAliasKey = "IncludeInterfaceAlias";
    const string ExcludeInterfaceAliasKey = "ExcludeInterfaceAlias";
    const string IncludeIPAddressKey = "IncludeIPAddress";
    const string IncludeUnpreferredKey = "IncludeUnpreferred";
    const string WhatIfKey = "WhatIf";
    const string ConfirmKey = "Confirm";
    const string EnabledKey = "Enabled";
    const string StartupKey = "RunAtStartup";
    const string ShowTrayKey = "ShowTrayIcon";
    const string DropdownKey = "ShowMenuAsDropdown";
    const string DefaultZoneName = "server.local";
    const string DefaultExcludedInterfaces = "Loopback*,vEthernet*,VMware*,VirtualBox*,Bluetooth*";

    static readonly string executablePath = GetExecutablePath();
    static readonly string executableDirectory = GetExecutableDirectory();
    static readonly string executableBaseName = GetExecutableBaseName();
    // Parse the selected profile before creating profile-dependent specs or
    // control identities. Help/version leave these uninitialized and inert.
    static string iniPath;
    static string profileIdentity;
    static ManagedStartupShortcutSpec startupShortcut;
    static ManagedIniFileSpec iniFile;
    static readonly object settingsLock = new object();
    static readonly object statusLock = new object();

    static EventWaitHandle reloadEvent;
    static EventWaitHandle exitEvent;
    static EventWaitHandle runNowEvent;
    static AutoResetEvent pauseStateChangedEvent;
    static Mutex profileMutex;
    static bool ownsProfileMutex;
    static Thread workerThread;
    static Exception workerFailure;
    static Options activeSettings;
    static int activeSettingsVersion;
    static int appliedSettingsVersion = -1;
    static string statusText = "Starting";
    static bool paused;
    static NotifyIcon tray;
    static Control uiDispatcher;
    static volatile bool uiShuttingDown;
    static System.Windows.Forms.Timer uiTimer;
    static Form activeConfirmDialog;
    static MenuItem statusItem;
    static MenuItem pauseItem;
    static readonly Dictionary<string, MenuItem> settingMenuItems =
        new Dictionary<string, MenuItem>(StringComparer.OrdinalIgnoreCase);
    static bool appliedDropdown;
    static string appliedStringsSignature;
    static Dictionary<string, string> activeUiStrings;
    static bool cachedStartupInstalled;
    static bool startupStateCached;
    static string lastRenderedTrayStatus;
    static bool lastRenderedTrayPaused;
    static int lastRenderedTrayVersion = -1;

    sealed class Options
    {
        public string ZoneName;
        public List<string> SubFolder;
        public List<string> ManagedRecordName;
        public bool NoRootRecord;
        public string LogFile;
        public int MaxLogMegabytes;
        public int LogRetentionCount;
        public int SleepSeconds;
        public List<string> IncludeInterfaceAlias;
        public List<string> ExcludeInterfaceAlias;
        public List<string> IncludeIPAddress;
        public bool IncludeUnpreferred;
        public bool WhatIf;
        public bool Confirm;
        public bool Enabled;
        public bool RunAtStartup;
        public bool ShowTrayIcon;
        public bool ShowMenuAsDropdown;
        public bool ResidentMode;
    }

    sealed class ParsedCommandLine
    {
        public readonly Dictionary<string, string> Settings =
            new Dictionary<string, string>(StringComparer.OrdinalIgnoreCase);
        public readonly Dictionary<string, string> Strings =
            new Dictionary<string, string>(StringComparer.OrdinalIgnoreCase);
        public bool ConfigureOnly;
        public bool ShowConfiguration;
        public bool ShowStrings;
        public string IniPath;
        public bool Once;
        public bool ReloadRequested;
        public bool ExitRequested;
        public bool RunNowRequested;
        public bool HasExplicitSet;
    }

    [STAThread]
    static int Main(string[] args)
    {
        if (HasOption(args, IsHelpOption))
        {
            Usage();
            return 0;
        }
        if (HasOption(args, IsVersionOption))
        {
            Console.WriteLine(executableBaseName + " " + ProductVersion());
            return 0;
        }

        ParsedCommandLine commandLine;
        try
        {
            commandLine = ParseCommandLine(args);
            InitializeProfile(commandLine.IniPath);
        }
        catch (Exception ex)
        {
            Console.Error.WriteLine("ERROR: " + ex.Message);
            Usage();
            return 2;
        }

        if (commandLine.ExitRequested)
            return SignalExistingControl(ExitEventName(), "exit") ? 0 : 1;
        if (commandLine.ReloadRequested)
            return SignalExistingControl(ReloadEventName(), "reload") ? 0 : 1;
        if (commandLine.RunNowRequested)
            return SignalExistingControl(RunNowEventName(), "run a cycle now") ? 0 : 1;

        try
        {
            return RunApplication(commandLine);
        }
        catch (Exception ex)
        {
            Diagnostic("Fatal error: " + ex);
            Console.Error.WriteLine("ERROR: " + ex.Message);
            return 1;
        }
        finally
        {
            RequestExit();
            DisposeUi();
            bool workerDrained = DrainWorker();
            DisposeControlObjects(workerDrained);
        }
    }

    static int RunApplication(ParsedCommandLine commandLine)
    {
        if (commandLine.ConfigureOnly || commandLine.ShowConfiguration || commandLine.ShowStrings)
        {
            // Passive edits never discover/reconcile the live Startup folder.
            // They validate and publish only this INI, preserving its existing
            // launch preference even if the corresponding shortcut is absent.
            if (commandLine.ConfigureOnly)
            {
                string error;
                if ((commandLine.Settings.Count != 0 || commandLine.Strings.Count == 0) &&
                    !PersistConfigurationOnly(commandLine.Settings, out error))
                    throw new IOException("Could not save configuration: " + error);
                if (commandLine.Strings.Count != 0)
                    SaveStrings(commandLine.Strings);
            }
            if (commandLine.ShowConfiguration) PrintConfiguration();
            if (commandLine.ShowStrings) PrintStrings();
            if (commandLine.ConfigureOnly) Console.WriteLine("Settings saved to " + iniPath + ".");
            return 0;
        }
        bool ephemeralOnce = commandLine.Once && !commandLine.HasExplicitSet;
        // Initialize profile control objects before mutating the INI or Startup
        // shortcut so access denial against an elevated resident fails cleanly
        // without leaving unsignaled configuration edits behind.
        InitializeControlObjects();
        Options initialSettings;
        if (ephemeralOnce)
        {
            initialSettings = OptionsFromValues(LoadEffectiveSettingValues(commandLine.Settings));
        }
        else
        {
            bool iniExisted = File.Exists(iniPath);
            if (!iniExisted && !commandLine.Settings.ContainsKey(StartupKey))
            {
                string startupQueryError;
                if (ManagedStartupShortcut.IsInstalled(startupShortcut, out startupQueryError))
                    commandLine.Settings[StartupKey] = "true";
                else if (!String.IsNullOrEmpty(startupQueryError))
                    throw new IOException("Could not inspect the existing Startup shortcut: " + startupQueryError);
            }

            string persistError;
            if (!PersistSettingsAtomically(commandLine.Settings, out persistError))
                throw new IOException(String.IsNullOrEmpty(persistError)
                    ? "Could not persist the command-line setting batch."
                    : "Could not persist the command-line setting batch: " + persistError);
            if (commandLine.Strings.Count != 0)
                SaveStrings(commandLine.Strings);

            initialSettings = LoadRuntimeSettings();
        }
        if (!commandLine.Once)
            ReconcileStartup();
        if (!AcquireProfileMutex())
        {
            if (!ephemeralOnce && (commandLine.Settings.Count != 0 || commandLine.Strings.Count != 0))
            {
                reloadEvent.Set();
                if (commandLine.Once)
                    runNowEvent.Set();
                Console.WriteLine(commandLine.Once
                    ? "Settings saved; the resident instance was asked to reload and run a cycle."
                    : "Settings saved; the resident instance was asked to reload.");
                return 0;
            }
            Console.Error.WriteLine("ERROR: Another " + executableBaseName +
                " instance is already using " + iniPath + ".");
            return 1;
        }

        if (commandLine.Once)
        {
            initialSettings.ResidentMode = false;
            return RunOneShot(initialSettings);
        }

        Console.CancelKeyPress += delegate(object sender, ConsoleCancelEventArgs e)
        {
            e.Cancel = true;
            RequestExit();
        };
        AppDomain.CurrentDomain.ProcessExit += delegate { RequestExit(); };

        initialSettings.ResidentMode = true;
        PublishSettings(initialSettings);
        Application.EnableVisualStyles();
        Application.SetCompatibleTextRenderingDefault(false);
        uiDispatcher = new Control();
        if (uiDispatcher.Handle == IntPtr.Zero)
            throw new InvalidOperationException("Could not create the UI dispatcher.");
        ApplyUiSettings(initialSettings);

        workerThread = new Thread(new ThreadStart(delegate { ResidentWorker(initialSettings); }));
        workerThread.Name = "DNSAutoUpdate worker";
        workerThread.IsBackground = true;
        workerThread.Start();

        uiTimer = new System.Windows.Forms.Timer();
        uiTimer.Interval = 250;
        uiTimer.Tick += delegate { OnUiTimer(); };
        uiTimer.Start();
        try
        {
            Application.Run();
        }
        finally
        {
            uiShuttingDown = true;
            RequestExit();
            DrainWorker();
            if (uiDispatcher != null)
            {
                uiDispatcher.Dispose();
                uiDispatcher = null;
            }
        }
        if (workerFailure != null)
            throw new InvalidOperationException("The DNS update worker failed.", workerFailure);
        return 0;
    }

    static ParsedCommandLine ParseCommandLine(string[] args)
    {
        var parsed = new ParsedCommandLine();
        for (int i = 0; i < args.Length; ++i)
        {
            string argument = args[i];
            if (argument == null || argument.Length < 2 ||
                (argument[0] != '-' && !argument.Equals("/?", StringComparison.Ordinal)))
                throw new ArgumentException("Unknown argument: " + argument);

            int prefix = argument.StartsWith("--", StringComparison.Ordinal) ? 2 : 1;
            string token = argument.Substring(prefix);
            int equals = token.IndexOf('=');
            string name = equals >= 0 ? token.Substring(0, equals) : token;
            string inlineValue = equals >= 0 ? token.Substring(equals + 1) : null;
            string key;
            string flagValue;

            if (name.Equals("ini", StringComparison.OrdinalIgnoreCase))
            {
                string path = inlineValue ?? RequireNextValue(args, ref i, "--ini");
                // Resolve while parsing so an invalid or explicit empty path
                // fails before any selected-profile specs or file operations.
                parsed.IniPath = ManagedProfile.ResolveIniPath(path, executableDirectory, executableBaseName + ".ini");
                continue;
            }
            if (name.Equals("show-config", StringComparison.OrdinalIgnoreCase) ||
                name.Equals("print-config", StringComparison.OrdinalIgnoreCase))
            {
                RejectInlineValue(name, inlineValue);
                parsed.ShowConfiguration = true;
                continue;
            }
            if (name.Equals("show-strings", StringComparison.OrdinalIgnoreCase) ||
                name.Equals("print-strings", StringComparison.OrdinalIgnoreCase))
            {
                RejectInlineValue(name, inlineValue);
                parsed.ShowStrings = true;
                continue;
            }

            if (inlineValue == null && TryMapFlag(name, out key, out flagValue))
            {
                SetParsedSetting(parsed.Settings, key, flagValue);
                continue;
            }

            if (name.Equals("once", StringComparison.OrdinalIgnoreCase))
            {
                RejectInlineValue(name, inlineValue);
                parsed.Once = true;
                continue;
            }
            if (name.Equals("configure-only", StringComparison.OrdinalIgnoreCase) ||
                name.Equals("reload", StringComparison.OrdinalIgnoreCase) ||
                name.Equals("exit", StringComparison.OrdinalIgnoreCase) ||
                name.Equals("run-now", StringComparison.OrdinalIgnoreCase))
            {
                RejectInlineValue(name, inlineValue);
                if (name.Equals("configure-only", StringComparison.OrdinalIgnoreCase))
                    parsed.ConfigureOnly = true;
                else if (name.Equals("reload", StringComparison.OrdinalIgnoreCase))
                    parsed.ReloadRequested = true;
                else if (name.Equals("exit", StringComparison.OrdinalIgnoreCase))
                    parsed.ExitRequested = true;
                else
                    parsed.RunNowRequested = true;
                continue;
            }

            string value;
            if (name.Equals("set", StringComparison.OrdinalIgnoreCase))
            {
                value = inlineValue ?? RequireNextValue(args, ref i, "--set");
                int assignment = value.IndexOf('=');
                if (assignment <= 0)
                    throw new ArgumentException("--set requires Settings.Key=Value or Strings.Key=Value.");
                string rawKey = value.Substring(0, assignment).Trim();
                string rawValue = value.Substring(assignment + 1);
                int sectionSeparator = rawKey.IndexOf('.');
                if (sectionSeparator >= 0)
                {
                    string section = rawKey.Substring(0, sectionSeparator);
                    if (section.Equals("Strings", StringComparison.OrdinalIgnoreCase))
                    {
                        string stringKey = rawKey.Substring(sectionSeparator + 1).Trim();
                        if (String.IsNullOrEmpty(stringKey) || stringKey.IndexOfAny(new[] { '=', '[', ']', '\r', '\n', '\0' }) >= 0)
                            throw new ArgumentException("Invalid [Strings] key: " + stringKey);
                        if (rawValue.IndexOfAny(new[] { '\r', '\n', '\0' }) >= 0)
                            throw new ArgumentException("[Strings] values must be single-line.");
                        parsed.Strings[stringKey] = rawValue;
                        parsed.HasExplicitSet = true;
                        continue;
                    }
                    if (!section.Equals(SettingsSection, StringComparison.OrdinalIgnoreCase))
                        throw new ArgumentException("--set supports only the [Settings] and [Strings] sections.");
                    rawKey = rawKey.Substring(sectionSeparator + 1);
                }
                key = CanonicalSettingName(rawKey);
                if (key == null)
                    throw new ArgumentException("Unknown setting: " + rawKey);
                SetParsedSetting(parsed.Settings, key, NormalizeSettingValue(key, rawValue));
                parsed.HasExplicitSet = true;
                continue;
            }

            key = DirectOptionSetting(name);
            if (key == null)
                throw new ArgumentException("Unknown option: " + argument);
            value = inlineValue ?? RequireNextValue(args, ref i, argument);
            SetParsedSetting(parsed.Settings, key, NormalizeSettingValue(key, value));
        }

        int controlActions = (parsed.ReloadRequested ? 1 : 0) +
            (parsed.ExitRequested ? 1 : 0) + (parsed.RunNowRequested ? 1 : 0);
        if (controlActions > 1)
            throw new ArgumentException("--reload, --run-now, and --exit are mutually exclusive.");
        if (parsed.ConfigureOnly && (controlActions != 0 || parsed.Once))
            throw new ArgumentException("--configure-only cannot be combined with resident or one-shot actions.");
        if (parsed.ConfigureOnly && parsed.Settings.ContainsKey(StartupKey))
            throw new ArgumentException("Use --startup or --no-startup separately; --configure-only never changes Startup integration.");
        bool anyShow = parsed.ShowConfiguration || parsed.ShowStrings;
        bool anyChanges = parsed.Settings.Count != 0 || parsed.Strings.Count != 0;
        if (anyShow && (controlActions != 0 || parsed.Once))
            throw new ArgumentException("Configuration inspection cannot be combined with resident or one-shot actions.");
        if (anyShow && parsed.Settings.ContainsKey(StartupKey))
            throw new ArgumentException("Configuration inspection never changes Startup integration.");
        if (anyShow && anyChanges && !parsed.ConfigureOnly)
            throw new ArgumentException("Saving while showing requires --configure-only.");
        if (parsed.Once && controlActions != 0)
            throw new ArgumentException("--once cannot be combined with resident-control actions.");
        if (controlActions != 0 && anyChanges)
            throw new ArgumentException("Resident-control actions cannot be combined with setting changes.");
        return parsed;
    }

    static void SetParsedSetting(Dictionary<string, string> settings, string key, string value)
    {
        string existing;
        if (settings.TryGetValue(key, out existing) &&
            !String.Equals(existing, value, StringComparison.OrdinalIgnoreCase))
        {
            throw new ArgumentException("Conflicting values specified for setting " + key + ".");
        }
        settings[key] = value;
    }

    static bool TryMapFlag(string name, out string key, out string value)
    {
        key = null;
        value = null;
        if (name.Equals("NoRootRecord", StringComparison.OrdinalIgnoreCase) ||
            name.Equals("no-root-record", StringComparison.OrdinalIgnoreCase))
        {
            key = NoRootRecordKey;
            value = "true";
        }
        else if (name.Equals("root-record", StringComparison.OrdinalIgnoreCase))
        {
            key = NoRootRecordKey;
            value = "false";
        }
        else if (name.Equals("IncludeUnpreferred", StringComparison.OrdinalIgnoreCase) ||
            name.Equals("include-unpreferred", StringComparison.OrdinalIgnoreCase))
        {
            key = IncludeUnpreferredKey;
            value = "true";
        }
        else if (name.Equals("preferred-only", StringComparison.OrdinalIgnoreCase))
        {
            key = IncludeUnpreferredKey;
            value = "false";
        }
        else if (name.Equals("WhatIf", StringComparison.OrdinalIgnoreCase) ||
            name.Equals("what-if", StringComparison.OrdinalIgnoreCase))
        {
            key = WhatIfKey;
            value = "true";
        }
        else if (name.Equals("apply", StringComparison.OrdinalIgnoreCase))
        {
            key = WhatIfKey;
            value = "false";
        }
        else if (name.Equals("Confirm", StringComparison.OrdinalIgnoreCase) ||
            name.Equals("confirm", StringComparison.OrdinalIgnoreCase))
        {
            key = ConfirmKey;
            value = "true";
        }
        else if (name.Equals("no-confirm", StringComparison.OrdinalIgnoreCase))
        {
            key = ConfirmKey;
            value = "false";
        }
        else if (name.Equals("enabled", StringComparison.OrdinalIgnoreCase) ||
            name.Equals("enable", StringComparison.OrdinalIgnoreCase))
        {
            key = EnabledKey;
            value = "true";
        }
        else if (name.Equals("disabled", StringComparison.OrdinalIgnoreCase) ||
            name.Equals("disable", StringComparison.OrdinalIgnoreCase))
        {
            key = EnabledKey;
            value = "false";
        }
        else if (name.Equals("startup", StringComparison.OrdinalIgnoreCase))
        {
            key = StartupKey;
            value = "true";
        }
        else if (name.Equals("no-startup", StringComparison.OrdinalIgnoreCase))
        {
            key = StartupKey;
            value = "false";
        }
        else if (name.Equals("tray", StringComparison.OrdinalIgnoreCase))
        {
            key = ShowTrayKey;
            value = "true";
        }
        else if (name.Equals("no-tray", StringComparison.OrdinalIgnoreCase))
        {
            key = ShowTrayKey;
            value = "false";
        }
        else if (name.Equals("dropdown", StringComparison.OrdinalIgnoreCase))
        {
            key = DropdownKey;
            value = "true";
        }
        else if (name.Equals("flat-menu", StringComparison.OrdinalIgnoreCase))
        {
            key = DropdownKey;
            value = "false";
        }
        return key != null;
    }

    static string DirectOptionSetting(string name)
    {
        string key = CanonicalSettingName(name);
        return key;
    }

    static string CanonicalSettingName(string value)
    {
        if (MatchesSetting(value, ZoneNameKey, "zone-name")) return ZoneNameKey;
        if (MatchesSetting(value, SubFolderKey, "sub-folder")) return SubFolderKey;
        if (MatchesSetting(value, ManagedRecordNameKey, "managed-record-name")) return ManagedRecordNameKey;
        if (MatchesSetting(value, NoRootRecordKey, "no-root-record")) return NoRootRecordKey;
        if (MatchesSetting(value, LogFileKey, "log-file")) return LogFileKey;
        if (MatchesSetting(value, MaxLogMegabytesKey, "max-log-megabytes")) return MaxLogMegabytesKey;
        if (MatchesSetting(value, LogRetentionCountKey, "log-retention-count")) return LogRetentionCountKey;
        if (MatchesSetting(value, SleepSecondsKey, "sleep-seconds")) return SleepSecondsKey;
        if (MatchesSetting(value, IncludeInterfaceAliasKey, "include-interface-alias")) return IncludeInterfaceAliasKey;
        if (MatchesSetting(value, ExcludeInterfaceAliasKey, "exclude-interface-alias")) return ExcludeInterfaceAliasKey;
        if (MatchesSetting(value, IncludeIPAddressKey, "include-ip-address")) return IncludeIPAddressKey;
        if (MatchesSetting(value, IncludeUnpreferredKey, "include-unpreferred")) return IncludeUnpreferredKey;
        if (MatchesSetting(value, WhatIfKey, "what-if")) return WhatIfKey;
        if (MatchesSetting(value, ConfirmKey, "confirm")) return ConfirmKey;
        if (MatchesSetting(value, EnabledKey, "enabled")) return EnabledKey;
        if (MatchesSetting(value, StartupKey, "run-at-startup") ||
            String.Equals(value, "startup", StringComparison.OrdinalIgnoreCase)) return StartupKey;
        if (MatchesSetting(value, ShowTrayKey, "show-tray-icon") ||
            String.Equals(value, "show-tray", StringComparison.OrdinalIgnoreCase) ||
            String.Equals(value, "tray", StringComparison.OrdinalIgnoreCase)) return ShowTrayKey;
        if (MatchesSetting(value, DropdownKey, "show-menu-as-dropdown") ||
            String.Equals(value, "dropdown", StringComparison.OrdinalIgnoreCase)) return DropdownKey;
        return null;
    }

    static bool MatchesSetting(string value, string canonical, string alias)
    {
        return String.Equals(value, canonical, StringComparison.OrdinalIgnoreCase) ||
            String.Equals(value, alias, StringComparison.OrdinalIgnoreCase);
    }

    static void Usage()
    {
        Console.WriteLine("Usage: " + executableBaseName + ".exe [settings | action]");
        Console.WriteLine();
        Console.WriteLine("Persistent DNS settings (legacy -PascalName aliases are retained):");
        Console.WriteLine("  --zone-name ZONE              --sub-folder NAME[,NAME]");
        Console.WriteLine("  --managed-record-name NAME[,NAME]");
        Console.WriteLine("  --no-root-record | --root-record");
        Console.WriteLine("  --log-file PATH               --max-log-megabytes N");
        Console.WriteLine("  --log-retention-count N       --sleep-seconds N");
        Console.WriteLine("  --include-interface-alias PATTERN[,PATTERN]");
        Console.WriteLine("  --exclude-interface-alias PATTERN[,PATTERN]");
        Console.WriteLine("  --include-ip-address IP[,IP]");
        Console.WriteLine("  --include-unpreferred | --preferred-only");
        Console.WriteLine("  --enabled | --disabled        --what-if | --apply");
        Console.WriteLine("  --confirm | --no-confirm");
        Console.WriteLine();
        Console.WriteLine("Persistent app settings:");
        Console.WriteLine("  --ini FILE                    Select a profile (relative to the working directory)");
        Console.WriteLine("  --show-config | --print-config Inspect without creating files or touching Startup");
        Console.WriteLine("  --show-strings | --print-strings Inspect [Strings] overrides without modifying files");
        Console.WriteLine("  --startup | --no-startup      --tray | --no-tray");
        Console.WriteLine("  --dropdown | --flat-menu      --set Settings.Key=Value | Strings.Key=Value");
        Console.WriteLine("  --configure-only              Save without reading/changing DNS or Startup");
        Console.WriteLine();
        Console.WriteLine("Actions: --once | --run-now | --reload | --exit");
        Console.WriteLine("Information: --help | --version");
        Console.WriteLine("Configuration: " + (iniPath ?? Path.Combine(executableDirectory, executableBaseName + ".ini")));
        Console.WriteLine("Startup: per-user shell:startup shortcut only");
        Console.WriteLine("Requires dnscmd.exe and permission to update the DNS zone.");
    }

    static string NormalizeSettingValue(string key, string value)
    {
        if (value == null || value.IndexOfAny(new[] { '\r', '\n', '\0' }) >= 0)
            throw new ArgumentException(key + " contains an invalid value.");
        string trimmed = value.Trim();
        if (key.Equals(ZoneNameKey, StringComparison.OrdinalIgnoreCase))
        {
            ValidateDnsToken(trimmed, ZoneNameKey, false);
            return trimmed;
        }
        if (key.Equals(SubFolderKey, StringComparison.OrdinalIgnoreCase) ||
            key.Equals(ManagedRecordNameKey, StringComparison.OrdinalIgnoreCase))
        {
            bool allowRoot = true;
            return NormalizeListValue(trimmed, delegate(string item)
            {
                ValidateDnsToken(item, key, allowRoot);
            });
        }
        if (key.Equals(LogFileKey, StringComparison.OrdinalIgnoreCase))
        {
            if (trimmed.Length == 0 || trimmed.Length > 32767 ||
                trimmed.IndexOfAny(Path.GetInvalidPathChars()) >= 0)
                throw new ArgumentException(LogFileKey + " must be a non-empty valid path.");
            if (!IsAllowedTextExtension(trimmed))
                throw new ArgumentException(LogFileKey + " must use an allowed text/log file extension (.ini, .txt, .cfg, .log).");
            return trimmed;
        }
        if (key.Equals(MaxLogMegabytesKey, StringComparison.OrdinalIgnoreCase))
            return NormalizeInteger(trimmed, key, 0, 1048576);
        if (key.Equals(LogRetentionCountKey, StringComparison.OrdinalIgnoreCase))
            return NormalizeInteger(trimmed, key, 0, 100);
        if (key.Equals(SleepSecondsKey, StringComparison.OrdinalIgnoreCase))
            return NormalizeInteger(trimmed, key, 1, 86400);
        if (key.Equals(IncludeInterfaceAliasKey, StringComparison.OrdinalIgnoreCase) ||
            key.Equals(ExcludeInterfaceAliasKey, StringComparison.OrdinalIgnoreCase))
        {
            return NormalizeListValue(trimmed, delegate(string item)
            {
                if (item.Length > 1024)
                    throw new ArgumentException(key + " contains an overlong wildcard pattern.");
            });
        }
        if (key.Equals(IncludeIPAddressKey, StringComparison.OrdinalIgnoreCase))
        {
            return NormalizeListValue(trimmed, delegate(string item)
            {
                string normalized;
                if (!TryNormalizeUsableIPv4(item, out normalized))
                    throw new ArgumentException("Invalid or unusable IPv4 address for " + key + ": " + item);
            }, true);
        }
        if (key.Equals(NoRootRecordKey, StringComparison.OrdinalIgnoreCase) ||
            key.Equals(IncludeUnpreferredKey, StringComparison.OrdinalIgnoreCase) ||
            key.Equals(WhatIfKey, StringComparison.OrdinalIgnoreCase) ||
            key.Equals(ConfirmKey, StringComparison.OrdinalIgnoreCase) ||
            key.Equals(EnabledKey, StringComparison.OrdinalIgnoreCase) ||
            key.Equals(StartupKey, StringComparison.OrdinalIgnoreCase) ||
            key.Equals(ShowTrayKey, StringComparison.OrdinalIgnoreCase) ||
            key.Equals(DropdownKey, StringComparison.OrdinalIgnoreCase))
            return NormalizeBoolean(trimmed, key);
        throw new ArgumentException("Unknown setting: " + key);
    }

    static string NormalizeInteger(string value, string key, int minimum, int maximum)
    {
        int number;
        if (!Int32.TryParse(value, NumberStyles.Integer, CultureInfo.InvariantCulture, out number) ||
            number < minimum || number > maximum)
            throw new ArgumentException(key + " must be an integer from " + minimum + " through " + maximum + ".");
        return number.ToString(CultureInfo.InvariantCulture);
    }

    static string NormalizeBoolean(string value, string key)
    {
        if (value.Equals("true", StringComparison.OrdinalIgnoreCase) ||
            value.Equals("yes", StringComparison.OrdinalIgnoreCase) ||
            value.Equals("on", StringComparison.OrdinalIgnoreCase) || value == "1")
            return "true";
        if (value.Equals("false", StringComparison.OrdinalIgnoreCase) ||
            value.Equals("no", StringComparison.OrdinalIgnoreCase) ||
            value.Equals("off", StringComparison.OrdinalIgnoreCase) || value == "0")
            return "false";
        throw new ArgumentException(key + " must be true or false.");
    }

    static string NormalizeListValue(string value, Action<string> validate)
    {
        return NormalizeListValue(value, validate, false);
    }

    static string NormalizeListValue(string value, Action<string> validate, bool normalizeIp)
    {
        var normalized = new List<string>();
        var seen = new HashSet<string>(StringComparer.OrdinalIgnoreCase);
        foreach (string raw in (value ?? "").Split(','))
        {
            string item = raw.Trim();
            if (item.Length == 0)
                continue;
            validate(item);
            if (normalizeIp)
            {
                string ip;
                TryNormalizeUsableIPv4(item, out ip);
                item = ip;
            }
            if (seen.Add(item))
                normalized.Add(item);
        }
        return String.Join(",", normalized);
    }

    static Dictionary<string, string> DefaultSettingValues()
    {
        return new Dictionary<string, string>(StringComparer.OrdinalIgnoreCase)
        {
            { ZoneNameKey, DefaultZoneName },
            { SubFolderKey, "" },
            { ManagedRecordNameKey, "" },
            { NoRootRecordKey, "true" },
            { LogFileKey, executableBaseName + ".log" },
            { MaxLogMegabytesKey, "10" },
            { LogRetentionCountKey, "5" },
            { SleepSecondsKey, "20" },
            { IncludeInterfaceAliasKey, "" },
            { ExcludeInterfaceAliasKey, DefaultExcludedInterfaces },
            { IncludeIPAddressKey, "" },
            { IncludeUnpreferredKey, "false" },
            { WhatIfKey, "true" },
            { ConfirmKey, "false" },
            { EnabledKey, "false" },
            { StartupKey, "false" },
            { ShowTrayKey, "true" },
            { DropdownKey, "true" }
        };
    }

    static Options LoadRuntimeSettings()
    {
        return OptionsFromValues(LoadEffectiveSettingValues());
    }

    static void PrintConfiguration()
    {
        var values = LoadEffectiveSettingValues();
        var options = OptionsFromValues(values);
        values[LogFileKey] = options.LogFile;
        Console.WriteLine("Configuration: " + iniPath);
        foreach (var setting in values.OrderBy(value => value.Key, StringComparer.OrdinalIgnoreCase))
            Console.WriteLine(setting.Key + " = " + setting.Value);
    }

    static ManagedIniFileSpec BuildStringsIniSpec()
    {
        return new ManagedIniFileSpec
        {
            FilePath = iniPath,
            SectionName = "Strings",
            DefaultContents = ""
        };
    }

    static Dictionary<string, string> LoadStrings()
    {
        var values = new Dictionary<string, string>(StringComparer.OrdinalIgnoreCase);
        if (!String.IsNullOrWhiteSpace(iniPath) && File.Exists(iniPath))
        {
            foreach (var entry in ManagedIniFile.LoadSection(BuildStringsIniSpec(), false))
                if (!String.IsNullOrEmpty(entry.Key))
                    values[entry.Key] = entry.Value ?? "";
        }
        return values;
    }

    static void SaveStrings(IDictionary<string, string> changes)
    {
        if (changes == null || changes.Count == 0) return;
        string error;
        if (!ManagedIniFile.SaveSectionBatch(BuildStringsIniSpec(), changes,
            values => new Dictionary<string, string>(values, StringComparer.OrdinalIgnoreCase), out error))
            throw new IOException("Could not save [Strings]: " + error);
    }

    static void PrintStrings()
    {
        Console.WriteLine("Strings: " + iniPath);
        foreach (var entry in LoadStrings().OrderBy(value => value.Key, StringComparer.OrdinalIgnoreCase))
            Console.WriteLine("Strings." + entry.Key + " = " + entry.Value);
    }

    static Dictionary<string, string> LoadEffectiveSettingValues()
    {
        return LoadEffectiveSettingValues(new Dictionary<string, string>(StringComparer.OrdinalIgnoreCase));
    }

    static Dictionary<string, string> LoadEffectiveSettingValues(IDictionary<string, string> changes)
    {
        Dictionary<string, string> values = DefaultSettingValues();
        foreach (KeyValuePair<string, string> rawSetting in ManagedIniFile.LoadSection(iniFile, false))
        {
            string key = CanonicalSettingName(rawSetting.Key);
            if (key == null)
                throw new InvalidDataException("Unknown [Settings] key: " + rawSetting.Key);
            try
            {
                string replacement;
                values[key] = NormalizeSettingValue(key,
                    changes.TryGetValue(key, out replacement) ? replacement : rawSetting.Value);
            }
            catch (ArgumentException ex)
            {
                throw new InvalidDataException(
                    "Invalid [Settings] " + rawSetting.Key + ": " + ex.Message,
                    ex);
            }
        }
        foreach (var setting in changes) values[setting.Key] = NormalizeSettingValue(setting.Key, setting.Value);
        return values;
    }

    static Options OptionsFromValues(IDictionary<string, string> values)
    {
        var options = new Options
        {
            ZoneName = values[ZoneNameKey],
            SubFolder = SplitList(values[SubFolderKey]),
            ManagedRecordName = SplitList(values[ManagedRecordNameKey]),
            NoRootRecord = IsTrue(values[NoRootRecordKey]),
            LogFile = ResolveModuleLocalPath(values[LogFileKey]),
            MaxLogMegabytes = Int32.Parse(values[MaxLogMegabytesKey], CultureInfo.InvariantCulture),
            LogRetentionCount = Int32.Parse(values[LogRetentionCountKey], CultureInfo.InvariantCulture),
            SleepSeconds = Int32.Parse(values[SleepSecondsKey], CultureInfo.InvariantCulture),
            IncludeInterfaceAlias = SplitList(values[IncludeInterfaceAliasKey]),
            ExcludeInterfaceAlias = SplitList(values[ExcludeInterfaceAliasKey]),
            IncludeIPAddress = SplitList(values[IncludeIPAddressKey]),
            IncludeUnpreferred = IsTrue(values[IncludeUnpreferredKey]),
            WhatIf = IsTrue(values[WhatIfKey]),
            Confirm = IsTrue(values[ConfirmKey]),
            Enabled = IsTrue(values[EnabledKey]),
            RunAtStartup = IsTrue(values[StartupKey]),
            ShowTrayIcon = IsTrue(values[ShowTrayKey]),
            ShowMenuAsDropdown = IsTrue(values[DropdownKey])
        };
        if (options.Enabled)
        {
            ValidateAndBuildManagedRecordNames(options);
            if (!options.WhatIf && options.IncludeIPAddress.Count == 0 &&
                options.IncludeInterfaceAlias.Count == 0)
                throw new InvalidDataException(
                    "Enabled apply mode requires an explicit IncludeIPAddress or IncludeInterfaceAlias allowlist. Use * only when every eligible interface is intentionally authoritative.");
        }
        return options;
    }

    static List<string> SplitList(string value)
    {
        return (value ?? "").Split(',')
            .Select(item => item.Trim())
            .Where(item => item.Length != 0)
            .ToList();
    }

    static bool IsTrue(string value)
    {
        return String.Equals(value, "true", StringComparison.Ordinal);
    }

    static string ProfileDirectory()
    {
        string directory = String.IsNullOrEmpty(iniPath) ? null : Path.GetDirectoryName(iniPath);
        return String.IsNullOrEmpty(directory) ? executableDirectory : directory;
    }

    static string ResolveModuleLocalPath(string value)
    {
        string path = value;
        if (!Path.IsPathRooted(path))
            path = Path.Combine(ProfileDirectory(), path);
        return Path.GetFullPath(path);
    }

    static bool PersistSettingsAtomically(IDictionary<string, string> settings, out string error)
    {
        error = null;
        if (settings == null || settings.Count == 0)
        {
            try
            {
                ManagedIniFile.EnsureExists(iniFile);
                return true;
            }
            catch (Exception ex)
            {
                error = ex.Message;
                Diagnostic("Could not ensure settings file exists: " + ex.Message);
                return false;
            }
        }

        try
        {
            BuildStartupConfiguration().Save(NormalizeSettingBatch(settings));
            return true;
        }
        catch (Exception ex)
        {
            error = ex.Message;
            Diagnostic("Could not commit setting batch: " + ex.Message);
            return false;
        }
    }

    static bool PersistConfigurationOnly(IDictionary<string, string> settings, out string error)
    {
        // Keep this path independent of the Startup adapter/platform. The
        // whole prospective profile is validated under the INI publication lock,
        // so a failed new-file batch cannot leave a default profile behind.
        try
        {
            var changes = NormalizeSettingBatch(settings);
            if (changes.ContainsKey(StartupKey))
                throw new ArgumentException("--configure-only cannot change RunAtStartup.");
            return ManagedIniFile.SaveSectionBatch(iniFile, changes, prospective =>
            {
                var values = ManagedProfile.ResolveSettings(DefaultSettingValues(), prospective,
                    new Dictionary<string, string>(StringComparer.OrdinalIgnoreCase),
                    CanonicalSettingName, NormalizeSettingValue);
                OptionsFromValues(values);
            }, out error);
        }
        catch (Exception ex) { error = ex.Message; return false; }
    }

    static ManagedConfigurationStartup BuildStartupConfiguration()
    {
        return new ManagedConfigurationStartup(iniFile, startupShortcut,
            delegate { return ManagedConfigurationStartup.ReadPreference(iniFile, CanonicalSettingName); },
            delegate(IDictionary<string, string> changes)
            {
                string error;
                if (!SaveIniOptions(NormalizeSettingBatch(changes), out error))
                    throw new IOException(error ?? "Could not save the setting batch.");
            },
            ValidateEffectiveSettingBatch);
    }

    static void ValidateEffectiveSettingBatch(IDictionary<string, string> settings)
    {
        Dictionary<string, string> effective = LoadEffectiveSettingValues(NormalizeSettingBatch(settings));
        OptionsFromValues(effective);
    }

    static Dictionary<string, string> NormalizeSettingBatch(
        IDictionary<string, string> settings)
    {
        var normalized = new Dictionary<string, string>(StringComparer.OrdinalIgnoreCase);
        foreach (KeyValuePair<string, string> setting in settings)
        {
            string key = CanonicalSettingName(setting.Key);
            if (key == null)
                throw new ArgumentException("Unknown setting: " + setting.Key);
            normalized[key] = NormalizeSettingValue(key, setting.Value);
        }
        return normalized;
    }

    static bool SaveIniOptions(IDictionary<string, string> settings)
    {
        string error;
        return SaveIniOptions(settings, out error);
    }

    static bool SaveIniOptions(
        IDictionary<string, string> settings,
        out string error)
    {
        bool saved = ManagedIniFile.SaveSectionBatch(iniFile, settings, out error);
        if (!saved && !String.IsNullOrEmpty(error))
            Diagnostic(error);
        return saved;
    }

    static void ReconcileStartup()
    {
        BuildStartupConfiguration().Reconcile();
    }

    static List<string> ValidateAndBuildManagedRecordNames(Options options)
    {
        List<string> managed = BuildManagedRecordNames(options);
        if (managed.Count == 0)
            throw new InvalidOperationException(
                "No managed DNS owner names were selected. Disable NoRootRecord, set SubFolder, or set ManagedRecordName.");
        ValidateDnsToken(options.ZoneName, ZoneNameKey, false);
        foreach (string recordName in managed)
            ValidateDnsToken(recordName, "managed record name", true);
        return managed;
    }

    static ManagedStartupShortcutSpec BuildStartupShortcutSpec()
    {
        return new ManagedStartupShortcutSpec
        {
            ProductName = executableBaseName,
            ExecutablePath = executablePath,
            WorkingDirectory = executableDirectory,
            Arguments = IsDefaultProfile() ? "" : "--ini " + ManagedConfigurationStartup.QuoteArgument(iniPath),
            IdentityPath = iniPath,
            LegacyFileName = IsDefaultProfile() ? executableBaseName + ".lnk" : null,
            Log = Diagnostic
        };
    }

    static bool IsDefaultProfile()
    {
        return String.Equals(iniPath,
            Path.GetFullPath(Path.Combine(executableDirectory, executableBaseName + ".ini")),
            StringComparison.OrdinalIgnoreCase);
    }

    static void InitializeProfile(string supplied)
    {
        iniPath = ManagedProfile.ResolveIniPath(supplied, executableDirectory, executableBaseName + ".ini");
        profileIdentity = ManagedStartupShortcut.StableIdentityHash(iniPath);
        startupShortcut = BuildStartupShortcutSpec();
        iniFile = BuildIniFileSpec();
    }

    static ManagedIniFileSpec BuildIniFileSpec()
    {
        Dictionary<string, string> defaults = DefaultSettingValues();
        var text = new StringBuilder();
        text.AppendLine("[Settings]");
        text.AppendLine("; Every setting is available through INI, command line, and tray.");
        text.AppendLine("; WhatIf defaults to true so a first launch cannot change DNS silently.");
        foreach (string key in new[]
        {
            ZoneNameKey, SubFolderKey, ManagedRecordNameKey, NoRootRecordKey,
            LogFileKey, MaxLogMegabytesKey, LogRetentionCountKey, SleepSecondsKey,
            IncludeInterfaceAliasKey, ExcludeInterfaceAliasKey, IncludeIPAddressKey,
            IncludeUnpreferredKey, WhatIfKey, ConfirmKey, EnabledKey, StartupKey, ShowTrayKey,
            DropdownKey
        })
            text.AppendLine(key + "=" + defaults[key]);
        return new ManagedIniFileSpec
        {
            FilePath = iniPath,
            SectionName = SettingsSection,
            DefaultContents = text.ToString(),
            Log = Diagnostic
        };
    }

    static string GetExecutablePath()
    {
        Assembly entry = Assembly.GetEntryAssembly();
        string location = entry == null ? null : entry.Location;
        if (String.IsNullOrEmpty(location))
            location = Process.GetCurrentProcess().MainModule.FileName;
        return Path.GetFullPath(location);
    }

    static string GetExecutableDirectory()
    {
        string directory = Path.GetDirectoryName(executablePath);
        return String.IsNullOrEmpty(directory) ? AppDomain.CurrentDomain.BaseDirectory : directory;
    }

    static string GetExecutableBaseName()
    {
        string name = Path.GetFileNameWithoutExtension(executablePath);
        return String.IsNullOrEmpty(name) ? "DNSAutoUpdate" : name;
    }

    static string ProductVersion()
    {
        Version version = Assembly.GetExecutingAssembly().GetName().Version;
        return version == null ? "1.0.0.0" : version.ToString();
    }

    static bool IsKnownOptionToken(string argument)
    {
        if (String.IsNullOrEmpty(argument))
            return false;
        if (IsHelpOption(argument) || IsVersionOption(argument))
            return true;
        if (argument.Length < 2 || argument[0] != '-')
            return false;
        int prefix = argument.StartsWith("--", StringComparison.Ordinal) ? 2 : 1;
        string token = argument.Substring(prefix);
        int equals = token.IndexOf('=');
        string name = equals >= 0 ? token.Substring(0, equals) : token;
        if (name.Equals("ini", StringComparison.OrdinalIgnoreCase) ||
            name.Equals("show-config", StringComparison.OrdinalIgnoreCase) ||
            name.Equals("print-config", StringComparison.OrdinalIgnoreCase) ||
            name.Equals("show-strings", StringComparison.OrdinalIgnoreCase) ||
            name.Equals("print-strings", StringComparison.OrdinalIgnoreCase) ||
            name.Equals("once", StringComparison.OrdinalIgnoreCase) ||
            name.Equals("configure-only", StringComparison.OrdinalIgnoreCase) ||
            name.Equals("reload", StringComparison.OrdinalIgnoreCase) ||
            name.Equals("exit", StringComparison.OrdinalIgnoreCase) ||
            name.Equals("run-now", StringComparison.OrdinalIgnoreCase) ||
            name.Equals("set", StringComparison.OrdinalIgnoreCase))
            return true;
        string key;
        string flagValue;
        if (TryMapFlag(name, out key, out flagValue))
            return true;
        return DirectOptionSetting(name) != null;
    }

    static string RequireNextValue(string[] args, ref int index, string option)
    {
        if (index + 1 >= args.Length || IsKnownOptionToken(args[index + 1]))
            throw new ArgumentException("Missing value for " + option + ".");
        return args[++index];
    }

    static void RejectInlineValue(string option, string value)
    {
        if (value != null)
            throw new ArgumentException("--" + option + " does not accept a value.");
    }

    static bool IsHelpOption(string value)
    {
        return String.Equals(value, "--help", StringComparison.OrdinalIgnoreCase) ||
            String.Equals(value, "-h", StringComparison.OrdinalIgnoreCase) ||
            String.Equals(value, "/?", StringComparison.OrdinalIgnoreCase);
    }

    static bool IsVersionOption(string value)
    {
        return String.Equals(value, "--version", StringComparison.OrdinalIgnoreCase);
    }

    static bool HasOption(string[] args, Func<string, bool> predicate)
    {
        return args != null && args.Any(predicate);
    }

    static void Diagnostic(string message)
    {
        try { Console.Error.WriteLine(message); }
        catch { }
    }

    static bool IsCurrentProcessElevated()
    {
        try
        {
            using (WindowsIdentity identity = WindowsIdentity.GetCurrent())
            {
                if (identity == null)
                    return false;
                return new WindowsPrincipal(identity).IsInRole(WindowsBuiltInRole.Administrator);
            }
        }
        catch
        {
            return false;
        }
    }

    static bool IsCurrentProcessLocalSystem()
    {
        try
        {
            using (WindowsIdentity identity = WindowsIdentity.GetCurrent())
            {
                return identity != null && identity.User != null &&
                    identity.User.IsWellKnown(WellKnownSidType.LocalSystemSid);
            }
        }
        catch
        {
            return false;
        }
    }

    static bool IsPrivilegedControlEventSid(SecurityIdentifier sid)
    {
        if (sid == null)
            return false;
        // Do not accept identity.User when elevated: an unelevated split-token
        // process of the same admin user shares identity.User and could squat
        // the control event before elevation.
        return sid.IsWellKnown(WellKnownSidType.BuiltinAdministratorsSid) ||
            sid.IsWellKnown(WellKnownSidType.LocalSystemSid);
    }

    static void VerifyExistingControlEventSecurity(EventWaitHandle handle, string name)
    {
        EventWaitHandleSecurity existing = handle.GetAccessControl();
        SecurityIdentifier owner = existing.GetOwner(typeof(SecurityIdentifier)) as SecurityIdentifier;
        if (!IsPrivilegedControlEventSid(owner))
            throw new UnauthorizedAccessException(
                "Existing control event '" + name + "' is not owned by BuiltinAdministrators or LocalSystem.");

        AuthorizationRuleCollection rules = existing.GetAccessRules(true, true, typeof(SecurityIdentifier));
        if (rules == null || rules.Count == 0)
            throw new UnauthorizedAccessException(
                "Existing control event '" + name + "' has an empty or missing DACL.");

        const EventWaitHandleRights MutatingRights =
            EventWaitHandleRights.Modify |
            EventWaitHandleRights.Delete |
            EventWaitHandleRights.ChangePermissions |
            EventWaitHandleRights.TakeOwnership;

        foreach (AuthorizationRule rawRule in rules)
        {
            EventWaitHandleAccessRule rule = rawRule as EventWaitHandleAccessRule;
            if (rule == null)
                throw new UnauthorizedAccessException(
                    "Existing control event '" + name + "' contains an uninspectable access rule.");
            if (rule.AccessControlType != AccessControlType.Allow)
                continue;
            if ((rule.EventWaitHandleRights & MutatingRights) == 0)
                continue;
            SecurityIdentifier sid = rule.IdentityReference as SecurityIdentifier;
            if (!IsPrivilegedControlEventSid(sid))
                throw new UnauthorizedAccessException(
                    "Existing control event '" + name + "' grants non-privileged modify/write access.");
        }
    }

    static EventWaitHandleSecurity BuildControlEventSecurity()
    {
        var security = new EventWaitHandleSecurity();
        if (IsCurrentProcessElevated() && !IsCurrentProcessLocalSystem())
        {
            try
            {
                security.SetOwner(new SecurityIdentifier(WellKnownSidType.BuiltinAdministratorsSid, null));
            }
            catch (Exception ex)
            {
                throw new UnauthorizedAccessException(
                    "Could not assign BuiltinAdministrators ownership to the control event security descriptor: " + ex.Message,
                    ex);
            }
        }
        security.SetAccessRuleProtection(true, false);
        security.AddAccessRule(new EventWaitHandleAccessRule(
            new SecurityIdentifier(WellKnownSidType.BuiltinAdministratorsSid, null),
            EventWaitHandleRights.FullControl,
            AccessControlType.Allow));
        security.AddAccessRule(new EventWaitHandleAccessRule(
            new SecurityIdentifier(WellKnownSidType.LocalSystemSid, null),
            EventWaitHandleRights.FullControl,
            AccessControlType.Allow));
        return security;
    }

    static EventWaitHandleSecurity BuildUserControlEventSecurity()
    {
        var security = new EventWaitHandleSecurity();
        security.SetAccessRuleProtection(true, false);
        using (WindowsIdentity identity = WindowsIdentity.GetCurrent())
        {
            if (identity != null && identity.User != null)
            {
                security.AddAccessRule(new EventWaitHandleAccessRule(
                    identity.User,
                    EventWaitHandleRights.FullControl,
                    AccessControlType.Allow));
            }
        }
        security.AddAccessRule(new EventWaitHandleAccessRule(
            new SecurityIdentifier(WellKnownSidType.BuiltinAdministratorsSid, null),
            EventWaitHandleRights.FullControl,
            AccessControlType.Allow));
        security.AddAccessRule(new EventWaitHandleAccessRule(
            new SecurityIdentifier(WellKnownSidType.LocalSystemSid, null),
            EventWaitHandleRights.FullControl,
            AccessControlType.Allow));
        return security;
    }

    static EventWaitHandle CreateControlEvent(EventResetMode mode, string name, bool hardenAcl)
    {
        if (!hardenAcl)
        {
            EventWaitHandleSecurity userSec = BuildUserControlEventSecurity();
            bool createdUserNew;
            return new EventWaitHandle(false, mode, name, out createdUserNew, userSec);
        }
        EventWaitHandleSecurity security = BuildControlEventSecurity();
        bool createdNew;
        EventWaitHandle handle;
        try
        {
            handle = new EventWaitHandle(false, mode, name, out createdNew, security);
        }
        catch (UnauthorizedAccessException ex)
        {
            throw new UnauthorizedAccessException(
                "Control event '" + name + "' already exists with an incompatible or untrusted ACL.", ex);
        }
        if (!createdNew)
        {
            bool verified = false;
            try
            {
                VerifyExistingControlEventSecurity(handle, name);
                verified = true;
                handle.SetAccessControl(security);
            }
            catch (Exception ex)
            {
                handle.Dispose();
                if (!verified && ex is UnauthorizedAccessException)
                    throw;
                if (ex is UnauthorizedAccessException || ex is PrivilegeNotHeldException)
                    throw new UnauthorizedAccessException(
                        "Existing control event '" + name + "' could not be hardened with an elevated ACL.", ex);
                throw;
            }
        }
        return handle;
    }

    static void InitializeControlObjects()
    {
        bool elevated = IsCurrentProcessElevated();
        reloadEvent = CreateControlEvent(EventResetMode.AutoReset, ReloadEventName(), elevated);
        exitEvent = CreateControlEvent(EventResetMode.ManualReset, ExitEventName(), elevated);
        runNowEvent = CreateControlEvent(EventResetMode.AutoReset, RunNowEventName(), elevated);
        pauseStateChangedEvent = new AutoResetEvent(false);
        profileMutex = ManagedNamedObjects.CreateMutex(false, ProfileMutexName());
    }

    static bool AcquireProfileMutex()
    {
        try
        {
            ownsProfileMutex = profileMutex.WaitOne(0);
        }
        catch (AbandonedMutexException)
        {
            ownsProfileMutex = true;
        }
        return ownsProfileMutex;
    }

    static string ProfileMutexName()
    {
        return @"Local\AIProjects.DNSAutoUpdate.Profile." + profileIdentity;
    }

    static string ReloadEventName()
    {
        return @"Local\AIProjects.DNSAutoUpdate.Reload." + profileIdentity;
    }

    static string ExitEventName()
    {
        return @"Local\AIProjects.DNSAutoUpdate.Exit." + profileIdentity;
    }

    static string RunNowEventName()
    {
        return @"Local\AIProjects.DNSAutoUpdate.RunNow." + profileIdentity;
    }

    static bool SignalExistingControl(string name, string action)
    {
        try
        {
            using (EventWaitHandle control = EventWaitHandle.OpenExisting(name))
            {
                control.Set();
                Console.WriteLine("The resident instance was asked to " + action + ".");
                return true;
            }
        }
        catch (WaitHandleCannotBeOpenedException)
        {
            Console.Error.WriteLine("ERROR: No resident " + executableBaseName +
                " instance is running for " + iniPath + ".");
            return false;
        }
        catch (UnauthorizedAccessException)
        {
            Console.Error.WriteLine("ERROR: Access denied while signaling the resident " + executableBaseName +
                " instance to " + action + ". Run from an elevated Administrator prompt to control an elevated resident instance.");
            return false;
        }
    }

    static void RequestReload()
    {
        if (reloadEvent != null)
            reloadEvent.Set();
    }

    static void RequestRunNow()
    {
        if (runNowEvent != null)
            runNowEvent.Set();
    }

    static void NotifyPauseStateChanged()
    {
        if (pauseStateChangedEvent != null)
            pauseStateChangedEvent.Set();
    }

    static void RequestExit()
    {
        if (ownsProfileMutex && exitEvent != null)
            exitEvent.Set();
    }

    static bool ExitRequested()
    {
        ManualResetEvent evt = exitEvent;
        if (evt == null) return false;
        try { return evt.WaitOne(0); }
        catch (ObjectDisposedException) { return true; }
    }

    static void DisposeControlObjects(bool disposeExitEvent = true)
    {
        if (ownsProfileMutex && profileMutex != null)
        {
            try { profileMutex.ReleaseMutex(); }
            catch (ApplicationException) { }
            ownsProfileMutex = false;
        }
        if (profileMutex != null)
        {
            profileMutex.Dispose();
            profileMutex = null;
        }
        if (reloadEvent != null)
        {
            reloadEvent.Dispose();
            reloadEvent = null;
        }
        if (disposeExitEvent && exitEvent != null)
        {
            exitEvent.Dispose();
            exitEvent = null;
        }
        if (runNowEvent != null)
        {
            runNowEvent.Dispose();
            runNowEvent = null;
        }
        if (pauseStateChangedEvent != null)
        {
            pauseStateChangedEvent.Dispose();
            pauseStateChangedEvent = null;
        }
    }

    sealed class AddressObservation
    {
        string previousSignature;
        int consecutiveObservations;

        public bool Observe(List<string> addresses)
        {
            string signature = String.Join("\n", addresses);
            if (String.Equals(signature, previousSignature, StringComparison.Ordinal))
                ++consecutiveObservations;
            else
            {
                previousSignature = signature;
                consecutiveObservations = 1;
            }
            return consecutiveObservations >= 2;
        }

        public void Reset()
        {
            previousSignature = null;
            consecutiveObservations = 0;
        }
    }

    static void ResidentWorker(Options initialSettings)
    {
        Options settings = initialSettings;
        var observation = new AddressObservation();
        bool forcedCycle = false;
        Mutex ownedZoneMutex = null;
        string ownedZone = null;
        bool ownedZonePrivileged = false;
        try
        {
            LogStart(settings, settings.Enabled
                ? ValidateAndBuildManagedRecordNames(settings)
                : BuildManagedRecordNames(settings),
                "Resident DNS updater starting");
            while (!ExitRequested())
            {
                if (!settings.Enabled)
                {
                    ReleaseZoneOwnership(ref ownedZoneMutex, ref ownedZone, ref ownedZonePrivileged);
                    SetStatus("Disabled - configure Enabled to begin");
                }
                else if (IsPaused() && !forcedCycle)
                {
                    SetStatus("Paused");
                }
                else
                {
                    forcedCycle = false;
                    List<string> managed = ValidateAndBuildManagedRecordNames(settings);
                    if (!EnsureZoneOwnership(settings.ZoneName, settings.WhatIf, ref ownedZoneMutex, ref ownedZone, ref ownedZonePrivileged))
                    {
                        SetStatus("Zone owned by another local profile");
                        Log(settings, "ERROR: Another local DNSAutoUpdate profile owns zone " +
                            settings.ZoneName + "; no DNS operation was attempted.");
                    }
                    else
                    {
                        SetStatus(settings.WhatIf ? "Previewing DNS cycle" : "Running DNS cycle");
                        bool succeeded;
                        bool safetyHoldDeferred = false;
                        try
                        {
                            succeeded = RunCycle(settings, managed, observation, out safetyHoldDeferred, false);
                        }
                        catch (OperationCanceledException)
                        {
                            if (ExitRequested())
                                break;
                            throw;
                        }
                        catch (Exception ex)
                        {
                            Log(settings, "ERROR: DNS cycle failed safely and will be retried: " + ex.Message);
                            succeeded = false;
                        }
                        SetStatus(succeeded
                            ? (safetyHoldDeferred
                                ? (settings.WhatIf ? "Preview cycle complete (safety hold)" : "Safety hold pending confirmation")
                                : (settings.WhatIf ? "Preview cycle complete" : "Cycle complete"))
                            : "Cycle incomplete - see log");
                    }
                }

                int timeout = settings.Enabled && !IsPaused()
                    ? checked(settings.SleepSeconds * 1000)
                    : Timeout.Infinite;
                int signaled = WaitHandle.WaitAny(
                    new WaitHandle[] { exitEvent, reloadEvent, runNowEvent, pauseStateChangedEvent },
                    timeout);
                if (signaled == 0)
                    break;
                if (signaled == 1)
                {
                    try
                    {
                        Options reloaded = LoadRuntimeSettings();
                        reloaded.ResidentMode = true;
                        ReconcileStartup();
                        settings = reloaded;
                        observation.Reset();
                        PublishSettings(settings);
                        Log(settings, "Settings reloaded from " + iniPath + ".");
                    }
                    catch (Exception ex)
                    {
                        Log(settings, "ERROR: Could not reload settings; retaining the last valid profile: " + ex.Message);
                        SetStatus("Reload failed - using prior settings");
                    }
                    continue;
                }
                if (signaled == 2)
                {
                    forcedCycle = true;
                    continue;
                }
                if (signaled == 3)
                {
                    continue;
                }
                // WaitHandle.WaitTimeout means the normal polling interval elapsed.
            }
        }
        catch (OperationCanceledException)
        {
            if (!ExitRequested())
                throw;
        }
        catch (Exception ex)
        {
            workerFailure = ex;
            Diagnostic("DNS worker error: " + ex);
            SetStatus("Worker failed");
            RequestExit();
        }
        finally
        {
            ReleaseZoneOwnership(ref ownedZoneMutex, ref ownedZone, ref ownedZonePrivileged);
        }
    }

    static bool ShouldRequirePrivilegedZoneMutex(bool whatIf)
    {
        return !whatIf && IsCurrentProcessElevated();
    }

    static bool EnsureZoneOwnership(
        string zone,
        bool whatIf,
        ref Mutex ownedMutex,
        ref string ownedZone,
        ref bool ownedZonePrivileged)
    {
        bool requirePrivileged = ShouldRequirePrivilegedZoneMutex(whatIf);
        if (ownedMutex != null &&
            String.Equals(ownedZone, zone, StringComparison.OrdinalIgnoreCase) &&
            (!requirePrivileged || ownedZonePrivileged))
            return true;
        ReleaseZoneOwnership(ref ownedMutex, ref ownedZone, ref ownedZonePrivileged);
        bool zoneCreated;
        Mutex candidate;
        try
        {
            candidate = ManagedNamedObjects.CreateMutex(
                false,
                @"Global\AIProjects.DNSAutoUpdate.Zone." + StableTextHash(zone),
                true,
                requirePrivileged,
                out zoneCreated);
        }
        catch (UnauthorizedAccessException ex)
        {
            Diagnostic("Refusing untrusted DNS zone mutex for " + zone + ": " + ex.Message);
            return false;
        }
        bool owns = false;
        try
        {
            try { owns = candidate.WaitOne(0); }
            catch (AbandonedMutexException) { owns = true; }
            if (!owns)
            {
                candidate.Dispose();
                return false;
            }
            ownedMutex = candidate;
            ownedZone = zone;
            ownedZonePrivileged = requirePrivileged;
            return true;
        }
        catch
        {
            if (owns)
            {
                try { candidate.ReleaseMutex(); }
                catch { }
            }
            candidate.Dispose();
            throw;
        }
    }

    static void ReleaseZoneOwnership(ref Mutex ownedMutex, ref string ownedZone, ref bool ownedZonePrivileged)
    {
        Mutex releasing = ownedMutex;
        ownedMutex = null;
        ownedZone = null;
        ownedZonePrivileged = false;
        if (releasing == null)
            return;
        try { releasing.ReleaseMutex(); }
        catch (ApplicationException) { }
        releasing.Dispose();
    }

    static bool RunCycleSerialized(
        Options options,
        List<string> managed,
        AddressObservation observation,
        bool allowImmediateRemoval = false)
    {
        string mutexName = @"Global\AIProjects.DNSAutoUpdate.Zone." +
            StableTextHash(options.ZoneName);
        bool zoneCreated;
        Mutex createdZoneMutex;
        bool privilegedOnly = ShouldRequirePrivilegedZoneMutex(options.WhatIf);
        try
        {
            createdZoneMutex = ManagedNamedObjects.CreateMutex(false, mutexName, true, privilegedOnly, out zoneCreated);
        }
        catch (UnauthorizedAccessException ex)
        {
            Log(options, "ERROR: Refusing untrusted DNS zone mutex for " + options.ZoneName + ": " + ex.Message);
            return false;
        }
        using (var zoneMutex = createdZoneMutex)
        {
            bool owns = false;
            Stopwatch wait = Stopwatch.StartNew();
            try
            {
                while (!owns && wait.ElapsedMilliseconds < 10000)
                {
                    try { owns = zoneMutex.WaitOne(250); }
                    catch (AbandonedMutexException) { owns = true; }
                    if (ExitRequested())
                        throw new OperationCanceledException();
                }
                if (!owns)
                {
                    Log(options, "ERROR: Timed out waiting for exclusive ownership of DNS zone " + options.ZoneName + ".");
                    return false;
                }
                bool ignoredSafetyHold;
                return RunCycle(options, managed, observation, out ignoredSafetyHold, allowImmediateRemoval);
            }
            finally
            {
                if (owns)
                {
                    try { zoneMutex.ReleaseMutex(); }
                    catch (ApplicationException) { }
                }
            }
        }
    }

    static string StableTextHash(string value)
    {
        using (SHA256 sha = SHA256.Create())
        {
            byte[] bytes = sha.ComputeHash(Encoding.UTF8.GetBytes((value ?? "").Trim().ToUpperInvariant()));
            var result = new StringBuilder(16);
            for (int i = 0; i < 8; ++i)
                result.Append(bytes[i].ToString("X2", CultureInfo.InvariantCulture));
            return result.ToString();
        }
    }

    static void LogStart(Options options, List<string> managed, string heading)
    {
        Log(options, "=============================================");
        Log(options, " " + heading + " ");
        Log(options, " Zone: " + options.ZoneName);
        Log(options, " Managed exact A record owner names: " + String.Join(", ", managed));
        Log(options, " Mode: " + (options.Enabled
            ? (options.WhatIf ? "enabled preview (WhatIf)" : "enabled apply")
            : "disabled"));
        Log(options, " Records outside this allowlist are ignored.");
        Log(options, "=============================================");
    }

    static void PublishSettings(Options settings)
    {
        lock (settingsLock)
        {
            activeSettings = settings;
            ++activeSettingsVersion;
        }
    }

    static Options GetPublishedSettings(out int version)
    {
        lock (settingsLock)
        {
            version = activeSettingsVersion;
            return activeSettings;
        }
    }

    static void SetStatus(string value)
    {
        lock (statusLock)
            statusText = value;
    }

    static string GetStatus()
    {
        lock (statusLock)
            return statusText;
    }

    static bool IsPaused()
    {
        lock (statusLock)
            return paused;
    }

    static bool DrainWorker()
    {
        Thread draining = workerThread;
        if (draining == null || draining == Thread.CurrentThread)
            return true;
        bool drained = draining.Join(75000);
        if (!drained)
            Diagnostic("Timed out waiting for the DNS worker to stop.");
        else
            workerThread = null;
        return drained;
    }

    static void CloseActiveConfirmDialog()
    {
        Form dialog = activeConfirmDialog;
        if (dialog != null && !dialog.IsDisposed)
        {
            dialog.DialogResult = DialogResult.Cancel;
            dialog.Close();
        }
    }

    static void OnUiTimer()
    {
        if (ExitRequested())
        {
            CloseActiveConfirmDialog();
            Application.ExitThread();
            return;
        }
        int version;
        Options settings = GetPublishedSettings(out version);
        if (settings != null && version != appliedSettingsVersion)
        {
            ApplyUiSettings(settings);
            appliedSettingsVersion = version;
            lastRenderedTrayVersion = version;
        }
        else if (settings != null && tray != null)
        {
            string currentStatus = GetStatus();
            bool currentPaused;
            lock (statusLock)
                currentPaused = paused;
            if (version != lastRenderedTrayVersion ||
                currentPaused != lastRenderedTrayPaused ||
                !String.Equals(currentStatus, lastRenderedTrayStatus, StringComparison.Ordinal))
            {
                RefreshTray(settings);
                lastRenderedTrayVersion = version;
            }
        }
    }

    static string UiStr(Dictionary<string, string> strings, string key, string fallback)
    {
        string value;
        if (strings != null && strings.TryGetValue(key, out value) && !String.IsNullOrEmpty(value))
            return value;
        return fallback;
    }

    static string BuildStringsSignature(Dictionary<string, string> strings)
    {
        if (strings == null || strings.Count == 0)
            return "";
        var keys = new List<string>(strings.Keys);
        keys.Sort(StringComparer.OrdinalIgnoreCase);
        var sb = new System.Text.StringBuilder();
        foreach (string key in keys)
            sb.Append(key).Append('=').Append(strings[key]).Append('\0');
        return sb.ToString();
    }

    static void ApplyUiSettings(Options settings)
    {
        if (!settings.ShowTrayIcon)
        {
            DisposeTray();
            return;
        }
        Dictionary<string, string> uiStrings = LoadStrings();
        string stringsSig = BuildStringsSignature(uiStrings);
        if (tray == null || appliedDropdown != settings.ShowMenuAsDropdown ||
            !String.Equals(appliedStringsSignature, stringsSig, StringComparison.Ordinal))
            CreateTray(settings, uiStrings, stringsSig);
        else
            RefreshTray(settings);
    }

    static void CreateTray(Options settings, Dictionary<string, string> uiStrings, string stringsSig)
    {
        DisposeTray();
        activeUiStrings = uiStrings;
        appliedStringsSignature = stringsSig;
        ContextMenu menu = new ContextMenu();
        try
        {
            Func<string, string, string> uiStr = delegate(string key, string fallback)
            {
                return UiStr(uiStrings, key, fallback);
            };
            ManagedTrayBaseline.AppendHeader(menu, executableBaseName, "Version " + ProductVersion());
            statusItem = new MenuItem() { Enabled = false };
            menu.MenuItems.Add(statusItem);
            menu.MenuItems.Add("-");
            menu.MenuItems.Add(new MenuItem(uiStr("MenuRunCycleNow", "Run cycle now"), delegate { RequestRunNow(); }));
            pauseItem = new MenuItem(uiStr("MenuPause", "Pause"));
            pauseItem.Click += delegate
            {
                lock (statusLock)
                {
                    paused = !paused;
                }
                NotifyPauseStateChanged();
            };
            menu.MenuItems.Add(pauseItem);
            menu.MenuItems.Add("-");

            var productSettings = new List<MenuItem>();
            AddBooleanSettingItem(productSettings, EnabledKey, uiStr("MenuEnabled", "Enabled"));
            AddTextSettingItem(productSettings, ZoneNameKey);
            AddTextSettingItem(productSettings, ManagedRecordNameKey);
            AddTextSettingItem(productSettings, SubFolderKey);
            AddBooleanSettingItem(productSettings, NoRootRecordKey, uiStr("MenuNoRootRecord", "Exclude zone root (@)"));
            AddTextSettingItem(productSettings, IncludeIPAddressKey);
            AddTextSettingItem(productSettings, IncludeInterfaceAliasKey);
            AddTextSettingItem(productSettings, ExcludeInterfaceAliasKey);
            AddBooleanSettingItem(productSettings, IncludeUnpreferredKey, uiStr("MenuIncludeUnpreferred", "Include unpreferred addresses"));
            AddTextSettingItem(productSettings, SleepSecondsKey);
            AddBooleanSettingItem(productSettings, WhatIfKey, uiStr("MenuWhatIf", "WhatIf preview mode"));
            AddBooleanSettingItem(productSettings, ConfirmKey, uiStr("MenuConfirm", "Confirm each change"));
            AddTextSettingItem(productSettings, LogFileKey);
            AddTextSettingItem(productSettings, MaxLogMegabytesKey);
            AddTextSettingItem(productSettings, LogRetentionCountKey);
            productSettings.Add(new MenuItem("-"));
            AddBooleanSettingItem(productSettings, StartupKey, uiStr("MenuStartup", "Run at startup"));
            AddBooleanSettingItem(productSettings, ShowTrayKey, uiStr("MenuShowTray", "Show tray icon"));
            AddBooleanSettingItem(productSettings, DropdownKey, uiStr("MenuDropdown", "Show menu as dropdown"));

            if (settings.ShowMenuAsDropdown)
                menu.MenuItems.Add(new MenuItem(uiStr("MenuSettings", "Settings"), productSettings.ToArray()));
            else
            {
                foreach (MenuItem item in productSettings)
                    menu.MenuItems.Add(item);
            }

            menu.MenuItems.Add("-");
            menu.MenuItems.Add(new MenuItem(uiStr("MenuReload", "Reload settings"), delegate { RequestReload(); }));
            menu.MenuItems.Add(new MenuItem(uiStr("MenuOpenConfig", "Open configuration"), delegate { OpenPath(iniPath, false); }));
            menu.MenuItems.Add(new MenuItem(uiStr("MenuOpenLog", "Open log"), delegate
            {
                int ignored;
                Options current = GetPublishedSettings(out ignored);
                OpenPath(current == null ? null : current.LogFile, true);
            }));
            menu.MenuItems.Add("-");
            menu.MenuItems.Add(new MenuItem(uiStr("MenuExit", "Exit"), delegate
            {
                RequestExit();
                Application.ExitThread();
            }));

            menu.Popup += delegate
            {
                RefreshStartupStateCache();
                int ignored;
                Options current = GetPublishedSettings(out ignored);
                if (current != null)
                    RefreshTray(current);
            };
            RefreshStartupStateCache();
            tray = ManagedTrayBaseline.CreateNotifyIcon(
                SystemIcons.Application,
                BuildTooltip(settings),
                executableBaseName,
                menu);
            menu = null;
            appliedDropdown = settings.ShowMenuAsDropdown;
            RefreshTray(settings);
        }
        finally
        {
            if (menu != null)
                menu.Dispose();
        }
    }

    static void AddTextSettingItem(List<MenuItem> items, string key)
    {
        MenuItem item = new MenuItem();
        item.Click += delegate
        {
            int ignored;
            Options current = GetPublishedSettings(out ignored);
            if (current != null)
                PromptForSetting(key, SerializeSetting(current, key));
        };
        settingMenuItems[key] = item;
        items.Add(item);
    }

    static void AddBooleanSettingItem(List<MenuItem> items, string key, string label)
    {
        MenuItem item = new MenuItem(label);
        item.Click += delegate
        {
            if (key.Equals(StartupKey, StringComparison.OrdinalIgnoreCase))
            {
                if (!startupStateCached)
                    RefreshStartupStateCache();
                PersistTraySetting(key, (!cachedStartupInstalled).ToString());
                return;
            }
            int ignored;
            Options current = GetPublishedSettings(out ignored);
            if (current != null)
                PersistTraySetting(key, (!GetBooleanSetting(current, key)).ToString());
        };
        settingMenuItems[key] = item;
        items.Add(item);
    }

    static void RefreshTray(Options settings)
    {
        if (tray == null)
            return;
        string status = GetStatus();
        ManagedTrayBaseline.UpdateTooltip(tray, BuildTooltip(settings), executableBaseName);
        if (statusItem != null)
            statusItem.Text = UiStr(activeUiStrings, "MenuStatusPrefix", "Status: ") + status;
        bool isPaused;
        lock (statusLock)
            isPaused = paused;
        if (pauseItem != null)
        {
            pauseItem.Checked = isPaused;
            pauseItem.Text = isPaused ? UiStr(activeUiStrings, "MenuResume", "Resume") : UiStr(activeUiStrings, "MenuPause", "Pause");
        }
        lastRenderedTrayStatus = status;
        lastRenderedTrayPaused = isPaused;

        foreach (KeyValuePair<string, MenuItem> entry in settingMenuItems)
        {
            if (IsBooleanSetting(entry.Key))
                entry.Value.Checked = GetBooleanSetting(settings, entry.Key);
            else
                entry.Value.Text = SettingLabel(entry.Key) + ": " + DisplayValue(SerializeSetting(settings, entry.Key));
        }
        MenuItem startupItem;
        if (settingMenuItems.TryGetValue(StartupKey, out startupItem))
        {
            if (!startupStateCached)
                RefreshStartupStateCache();
            startupItem.Checked = cachedStartupInstalled;
        }
    }

    static void RefreshStartupStateCache()
    {
        string error;
        cachedStartupInstalled = ManagedStartupShortcut.IsInstalled(startupShortcut, out error);
        startupStateCached = true;
        if (!String.IsNullOrEmpty(error))
            Diagnostic("Could not refresh Startup menu state: " + error);
    }

    static string BuildTooltip(Options settings)
    {
        return executableBaseName + " - " + settings.ZoneName + " - " + GetStatus();
    }

    static string SettingLabel(string key)
    {
        if (key == ZoneNameKey) return UiStr(activeUiStrings, "SettingLabelZoneName", "Zone");
        if (key == ManagedRecordNameKey) return UiStr(activeUiStrings, "SettingLabelManagedRecordName", "Managed names");
        if (key == SubFolderKey) return UiStr(activeUiStrings, "SettingLabelSubFolder", "Legacy subfolders");
        if (key == IncludeIPAddressKey) return UiStr(activeUiStrings, "SettingLabelIncludeIPAddress", "Explicit IPv4 addresses");
        if (key == IncludeInterfaceAliasKey) return UiStr(activeUiStrings, "SettingLabelIncludeInterfaceAlias", "Included interfaces");
        if (key == ExcludeInterfaceAliasKey) return UiStr(activeUiStrings, "SettingLabelExcludeInterfaceAlias", "Excluded interfaces");
        if (key == SleepSecondsKey) return UiStr(activeUiStrings, "SettingLabelSleepSeconds", "Polling interval (seconds)");
        if (key == LogFileKey) return UiStr(activeUiStrings, "SettingLabelLogFile", "Log file");
        if (key == MaxLogMegabytesKey) return UiStr(activeUiStrings, "SettingLabelMaxLogMegabytes", "Maximum log MiB");
        if (key == LogRetentionCountKey) return UiStr(activeUiStrings, "SettingLabelLogRetentionCount", "Rotated logs retained");
        return key;
    }

    static string DisplayValue(string value)
    {
        if (String.IsNullOrEmpty(value))
            return UiStr(activeUiStrings, "MenuValueEmpty", "(empty)");
        return value.Length <= 48 ? value : value.Substring(0, 45) + "...";
    }

    static void PromptForSetting(string key, string currentValue)
    {
        string value;
        if (!ManagedTrayBaseline.TryPromptText(
            executableBaseName,
            UiStr(activeUiStrings, "PromptEnterPrefix", "Enter ") + SettingLabel(key) + UiStr(activeUiStrings, "PromptEnterSuffix", ":"),
            currentValue,
            out value))
            return;
        try
        {
            value = NormalizeSettingValue(key, value);
        }
        catch (Exception ex)
        {
            ShowTrayError(ex.Message);
            return;
        }
        PersistTraySetting(key, value);
    }

    static bool PersistTraySetting(string key, string value)
    {
        var settings = new Dictionary<string, string>(StringComparer.OrdinalIgnoreCase)
        {
            { key, value }
        };
        string persistError;
        if (!PersistSettingsAtomically(settings, out persistError))
        {
            ShowTrayError(String.IsNullOrEmpty(persistError)
                ? "Could not save " + key + " to " + iniPath + "."
                : "Could not save " + key + " to " + iniPath + ": " + persistError);
            return false;
        }
        if (key.Equals(StartupKey, StringComparison.OrdinalIgnoreCase))
            RefreshStartupStateCache();
        if (key.Equals(ShowTrayKey, StringComparison.OrdinalIgnoreCase) &&
            String.Equals(value, "false", StringComparison.OrdinalIgnoreCase) && tray != null)
            tray.Visible = false;
        RequestReload();
        return true;
    }

    static bool IsBooleanSetting(string key)
    {
        return key == EnabledKey || key == NoRootRecordKey ||
            key == IncludeUnpreferredKey || key == WhatIfKey || key == ConfirmKey ||
            key == StartupKey || key == ShowTrayKey || key == DropdownKey;
    }

    static bool GetBooleanSetting(Options settings, string key)
    {
        if (key == EnabledKey) return settings.Enabled;
        if (key == NoRootRecordKey) return settings.NoRootRecord;
        if (key == IncludeUnpreferredKey) return settings.IncludeUnpreferred;
        if (key == WhatIfKey) return settings.WhatIf;
        if (key == ConfirmKey) return settings.Confirm;
        if (key == StartupKey) return settings.RunAtStartup;
        if (key == ShowTrayKey) return settings.ShowTrayIcon;
        if (key == DropdownKey) return settings.ShowMenuAsDropdown;
        throw new ArgumentException("Not a boolean setting: " + key);
    }

    static string SerializeSetting(Options settings, string key)
    {
        if (key == ZoneNameKey) return settings.ZoneName;
        if (key == SubFolderKey) return String.Join(",", settings.SubFolder);
        if (key == ManagedRecordNameKey) return String.Join(",", settings.ManagedRecordName);
        if (key == LogFileKey)
        {
            string profileDirectory = ProfileDirectory();
            if (settings.LogFile.StartsWith(profileDirectory + Path.DirectorySeparatorChar,
                StringComparison.OrdinalIgnoreCase))
                return settings.LogFile.Substring(profileDirectory.Length + 1);
            return settings.LogFile;
        }
        if (key == MaxLogMegabytesKey) return settings.MaxLogMegabytes.ToString(CultureInfo.InvariantCulture);
        if (key == LogRetentionCountKey) return settings.LogRetentionCount.ToString(CultureInfo.InvariantCulture);
        if (key == SleepSecondsKey) return settings.SleepSeconds.ToString(CultureInfo.InvariantCulture);
        if (key == IncludeInterfaceAliasKey) return String.Join(",", settings.IncludeInterfaceAlias);
        if (key == ExcludeInterfaceAliasKey) return String.Join(",", settings.ExcludeInterfaceAlias);
        if (key == IncludeIPAddressKey) return String.Join(",", settings.IncludeIPAddress);
        if (IsBooleanSetting(key)) return GetBooleanSetting(settings, key) ? "true" : "false";
        throw new ArgumentException("Unknown setting: " + key);
    }

    static bool IsAllowedTextExtension(string path)
    {
        string ext = Path.GetExtension(path ?? "");
        if (String.IsNullOrEmpty(ext))
            return false;
        string[] allowed = new[] { ".ini", ".txt", ".cfg", ".log" };
        for (int i = 0; i < allowed.Length; ++i)
        {
            if (ext.Equals(allowed[i], StringComparison.OrdinalIgnoreCase))
                return true;
        }
        return false;
    }

    static void OpenPath(string path, bool createLog)
    {
        try
        {
            if (String.IsNullOrWhiteSpace(path))
                throw new InvalidOperationException("The path is unavailable.");
            if (!IsAllowedTextExtension(path))
                throw new InvalidOperationException("Refusing to open a path without an allowed text/config file extension (.ini, .txt, .cfg, .log).");
            if (createLog && !File.Exists(path))
            {
                int ignored;
                Options settings = GetPublishedSettings(out ignored);
                if (settings != null)
                    Log(settings, "Log opened from tray.");
            }
            if (path.IndexOf('"') >= 0 || path.IndexOf('\0') >= 0 ||
                path.IndexOf('\r') >= 0 || path.IndexOf('\n') >= 0)
                throw new InvalidOperationException("Refusing to open a path containing unsupported quote or control characters.");
            string notepad = Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.System), "notepad.exe");
            Process started = Process.Start(new ProcessStartInfo(notepad, "\"" + path + "\"") { UseShellExecute = false });
            if (started != null)
                started.Dispose();
        }
        catch (Exception ex)
        {
            ShowTrayError("Could not open " + path + ": " + ex.Message);
        }
    }

    static void ShowTrayError(string message)
    {
        MessageBox.Show(message, executableBaseName, MessageBoxButtons.OK, MessageBoxIcon.Error);
    }

    static void DisposeTray()
    {
        if (tray != null && tray.ContextMenu != null)
            tray.ContextMenu.Dispose();
        ManagedTrayBaseline.DisposeNotifyIcon(ref tray);
        settingMenuItems.Clear();
        statusItem = null;
        pauseItem = null;
        lastRenderedTrayStatus = null;
        lastRenderedTrayPaused = false;
        lastRenderedTrayVersion = -1;
    }

    static void DisposeUi()
    {
        CloseActiveConfirmDialog();
        if (uiTimer != null)
        {
            uiTimer.Stop();
            uiTimer.Dispose();
            uiTimer = null;
        }
        DisposeTray();
    }

    static int RunOneShot(Options o)
    {
        if (!o.Enabled)
        {
            Console.Error.WriteLine("ERROR: DNS updates are disabled. Persist Enabled=true or pass --enabled.");
            return 3;
        }
        List<string> managed = ValidateAndBuildManagedRecordNames(o);
        LogStart(o, managed, "One-shot DNS update starting");
        SetStatus("Running one-shot cycle");
        bool succeeded;
        try
        {
            succeeded = RunCycleSerialized(o, managed, new AddressObservation(), true);
        }
        catch (Exception ex)
        {
            Log(o, "ERROR: One-shot DNS cycle failed: " + ex.Message);
            succeeded = false;
        }
        SetStatus(succeeded ? "One-shot cycle succeeded" : "One-shot cycle failed");
        return succeeded ? 0 : 3;
    }

    static bool RunCycle(
        Options o,
        List<string> managed,
        AddressObservation observation,
        out bool safetyHoldDeferred,
        bool allowImmediateRemoval = false)
    {
        safetyHoldDeferred = false;
        var serverIps = GetEligibleServerIPv4(o);
        if (serverIps.Count == 0)
        {
            Log(o, "No eligible server IPv4 addresses detected; skipping DNS changes this cycle.");
            return false;
        }

        bool succeeded = true;
        bool stableAutomaticObservation = observation.Observe(serverIps);
        bool removalsAllowed = allowImmediateRemoval || o.IncludeIPAddress.Count != 0 || stableAutomaticObservation;
        if (!Log(o, "Eligible server IPs detected: " + String.Join(", ", serverIps)))
        {
            Console.Error.WriteLine("ERROR: DNS changes are blocked because the audit log is not writable.");
            return false;
        }
        if (!removalsAllowed)
            Log(o, "Safety hold: stale-record deletion is deferred until the same automatically discovered address set is observed in two consecutive cycles.");
        foreach (string recordName in managed)
        {
            bool recordDeferred;
            succeeded = SyncARecords(o, recordName, serverIps, removalsAllowed, out recordDeferred) && succeeded;
            safetyHoldDeferred = safetyHoldDeferred || recordDeferred;
        }
        return succeeded;
    }

    static List<string> BuildManagedRecordNames(Options o)
    {
        var set = new SortedSet<string>(StringComparer.OrdinalIgnoreCase);
        if (o.ManagedRecordName.Count > 0)
        {
            foreach (string name in o.ManagedRecordName.Select(NormalizeRecordName).Where(s => s.Length > 0))
                set.Add(name);
        }
        else
        {
            if (!o.NoRootRecord)
                set.Add("@");
            foreach (string name in o.SubFolder.Select(NormalizeRecordName).Where(s => s.Length > 0 && s != "@"))
                set.Add(name);
        }
        return set.ToList();
    }

    static bool SyncARecords(
        Options o,
        string recordName,
        List<string> serverIps,
        bool removalsAllowed,
        out bool deferredBySafetyHold)
    {
        bool succeeded = true;
        deferredBySafetyHold = false;
        List<string> existing;
        try
        {
            existing = GetExactARecords(o, recordName);
        }
        catch (Exception ex)
        {
            Log(o, "ERROR reading A records for '" + recordName + "'; skipping this owner name this cycle: " + ex.Message);
            return false;
        }

        Log(o, "Found " + existing.Count + " A records for '" + recordName + "'. Adding and verifying replacements before any deletion.");
        foreach (string ip in serverIps)
        {
            if (!existing.Contains(ip))
            {
                Log(o, "   Adding missing IP " + ip);
                if (ShouldApply(o, o.ZoneName + "/" + recordName + " " + ip, "Add missing A record"))
                {
                    try
                    {
                        succeeded = RunDnsCmd(o, "/RecordAdd " + Quote(o.ZoneName) + " " +
                            Quote(recordName) + " A " + Quote(ip), "   Added successfully.") && succeeded;
                    }
                    catch (Exception ex)
                    {
                        Log(o, "   ERROR: add result is uncertain and will be re-read: " + ex.Message);
                        succeeded = false;
                    }
                }
                else
                {
                    Log(o, "   Add skipped.");
                    if (!o.WhatIf)
                        succeeded = false;
                }
            }
        }

        try
        {
            existing = GetExactARecords(o, recordName);
        }
        catch (Exception ex)
        {
            Log(o, "ERROR re-reading A records for '" + recordName +
                "' after additions; no stale records will be removed: " + ex.Message);
            return false;
        }

        bool verifiedReplacementExists = serverIps.Count > 0 && serverIps.All(ip => existing.Contains(ip));
        foreach (string ip in existing.Where(ip => !serverIps.Contains(ip)).ToList())
        {
            if (!removalsAllowed)
            {
                Log(o, "   Stale IP " + ip + " retained during the address-stability safety hold.");
                deferredBySafetyHold = true;
                continue;
            }
            if (!o.WhatIf && !verifiedReplacementExists)
            {
                Log(o, "   ERROR: stale IP " + ip +
                    " retained because not all desired replacements were verified present.");
                succeeded = false;
                continue;
            }

            Log(o, "   Removing stale IP " + ip);
            if (ShouldApply(o, o.ZoneName + "/" + recordName + " " + ip,
                "Remove stale A record"))
            {
                try
                {
                    succeeded = RunDnsCmd(o, "/RecordDelete " + Quote(o.ZoneName) + " " +
                        Quote(recordName) + " A " + Quote(ip) + " /f",
                        "   Removed successfully.") && succeeded;
                }
                catch (Exception ex)
                {
                    Log(o, "   ERROR: removal result is uncertain and will be re-read: " + ex.Message);
                    succeeded = false;
                }
            }
            else
            {
                Log(o, "   Removal skipped.");
                if (!o.WhatIf)
                    succeeded = false;
            }
        }

        if (!o.WhatIf)
        {
            try
            {
                List<string> finalRecords = GetExactARecords(o, recordName);
                bool verified = deferredBySafetyHold
                    ? serverIps.All(ip => finalRecords.Contains(ip, StringComparer.OrdinalIgnoreCase))
                    : finalRecords.SequenceEqual(serverIps, StringComparer.OrdinalIgnoreCase);
                if (!verified)
                {
                    Log(o, "ERROR: final A-record verification for '" + recordName +
                        "' did not match the desired set. Found: " + String.Join(", ", finalRecords));
                    succeeded = false;
                }
            }
            catch (Exception ex)
            {
                Log(o, "ERROR: final A-record verification failed for '" +
                    recordName + "': " + ex.Message);
                succeeded = false;
            }
        }
        return succeeded;
    }

    static string ResolveDnsCmdPath()
    {
        return Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.System), "dnscmd.exe");
    }

    static List<string> GetExactARecords(Options o, string recordName)
    {
        var result = RunProcess(ResolveDnsCmdPath(), ". /EnumRecords " + Quote(o.ZoneName) + " " + Quote(recordName) + " /Type A /Node", 60000);
        string combined = result.Output + "\n" + result.Error;
        if (result.ExitCode != 0)
        {
            if (Regex.IsMatch(
                combined,
                @"(?i)\bDNS_ERROR_(?:RECORD|NAME)_DOES_NOT_EXIST\b|\bStatus\s*=\s*(?:9701|9714)\b|\b0x(?:0000)?25(?:e5|f2)\b"))
                return new List<string>();
            throw new InvalidOperationException(combined.Trim());
        }

        return ParseExactARecords(result.Output);
    }

    static List<string> ParseExactARecords(string output)
    {
        var set = new SortedSet<string>(StringComparer.OrdinalIgnoreCase);
        using (var reader = new StringReader(output ?? ""))
        {
            string line;
            while ((line = reader.ReadLine()) != null)
            {
                Match m = Regex.Match(
                    line,
                    @"^\s*(?:[^\s]+\s+)?(?:\[Aging:\d+\]\s+)?\d+\s+A\s+(\d{1,3}(?:\.\d{1,3}){3})\s*$",
                    RegexOptions.CultureInvariant);
                if (!m.Success)
                    continue;
                string ip;
                if (TryNormalizeStrictIPv4(m.Groups[1].Value, out ip))
                    set.Add(ip);
            }
        }
        return set.ToList();
    }

    static bool RunDnsCmd(Options o, string args, string success)
    {
        var result = RunProcess(ResolveDnsCmdPath(), ". " + args, 60000);
        if (result.ExitCode == 0)
            return Log(o, success);
        else
        {
            Log(o, "   ERROR: " + (result.Output + " " + result.Error).Trim());
            return false;
        }
    }

    static List<string> GetEligibleServerIPv4(Options o)
    {
        var set = new SortedSet<string>(StringComparer.OrdinalIgnoreCase);
        if (o.IncludeIPAddress.Count > 0)
        {
            foreach (string raw in o.IncludeIPAddress)
            {
                string ip;
                if (!TryNormalizeUsableIPv4(raw, out ip))
                    throw new ArgumentException("Invalid or unusable IPv4 address for -IncludeIPAddress: " + raw);
                set.Add(ip);
            }
            return set.ToList();
        }

        foreach (NetworkInterface ni in NetworkInterface.GetAllNetworkInterfaces())
        {
            if (ni.OperationalStatus != OperationalStatus.Up)
                continue;

            string alias = ni.Name ?? "";
            if (o.IncludeInterfaceAlias.Count > 0 && !WildcardAny(alias, o.IncludeInterfaceAlias))
                continue;
            if (o.ExcludeInterfaceAlias.Count > 0 && WildcardAny(alias, o.ExcludeInterfaceAlias))
                continue;

            IPInterfaceProperties ipProps;
            try
            {
                ipProps = ni.GetIPProperties();
            }
            catch (NetworkInformationException)
            {
                continue;
            }
            foreach (UnicastIPAddressInformation addr in ipProps.UnicastAddresses)
            {
                if (addr.Address.AddressFamily != AddressFamily.InterNetwork)
                    continue;
                if (!o.IncludeUnpreferred && addr.DuplicateAddressDetectionState != DuplicateAddressDetectionState.Preferred)
                    continue;
                string ip;
                if (TryNormalizeUsableIPv4(addr.Address.ToString(), out ip))
                    set.Add(ip);
            }
        }
        return set.ToList();
    }

    static bool ShouldApply(Options o, string target, string action)
    {
        if (o.WhatIf)
        {
            Log(o, "WHATIF: " + action + " -> " + target);
            return false;
        }
        if (!o.Confirm)
            return Log(o, "AUDIT: approved " + action + " -> " + target);
        if (o.ResidentMode)
        {
            if (ExitRequested() || uiShuttingDown)
            {
                Log(o, "AUDIT: cancelled confirmation during shutdown " + action + " -> " + target);
                return false;
            }
            string promptText = action + Environment.NewLine + target + Environment.NewLine +
                Environment.NewLine + UiStr(activeUiStrings, "ConfirmPromptText", "Apply this DNS change?");
            DialogResult choice = PromptResidentConfirmation(o, action, target, promptText);
            return choice == DialogResult.Yes &&
                Log(o, "AUDIT: user approved " + action + " -> " + target);
        }
        Console.Write(action + " " + target + UiStr(activeUiStrings, "ConfirmConsoleSuffix", "? [y/N] "));
        string answer = Console.ReadLine() ?? "";
        bool approved = answer.Equals("y", StringComparison.OrdinalIgnoreCase) ||
            answer.Equals("yes", StringComparison.OrdinalIgnoreCase);
        if (approved)
            return Log(o, "AUDIT: user approved " + action + " -> " + target);
        Log(o, "AUDIT: user declined " + action + " -> " + target);
        return false;
    }

    static Form BuildConfirmationDialog(string promptText)
    {
        Form form = new Form();
        form.Text = executableBaseName;
        form.FormBorderStyle = FormBorderStyle.FixedDialog;
        form.StartPosition = FormStartPosition.CenterScreen;
        form.MinimizeBox = false;
        form.MaximizeBox = false;
        form.ShowInTaskbar = true;
        form.TopMost = true;
        form.AutoScaleMode = AutoScaleMode.Font;
        form.ClientSize = new Size(440, 170);

        Label message = new Label();
        message.Text = promptText;
        message.Location = new Point(16, 16);
        message.Size = new Size(408, 102);
        message.AutoEllipsis = true;
        form.Controls.Add(message);

        Button yesButton = new Button();
        yesButton.Text = UiStr(activeUiStrings, "ConfirmYes", "&Yes");
        yesButton.DialogResult = DialogResult.Yes;
        yesButton.Size = new Size(88, 28);
        yesButton.Location = new Point(240, 128);
        yesButton.Click += delegate { form.DialogResult = DialogResult.Yes; form.Close(); };
        form.Controls.Add(yesButton);

        Button noButton = new Button();
        noButton.Text = UiStr(activeUiStrings, "ConfirmNo", "&No");
        noButton.DialogResult = DialogResult.No;
        noButton.Size = new Size(88, 28);
        noButton.Location = new Point(336, 128);
        noButton.Click += delegate { form.DialogResult = DialogResult.No; form.Close(); };
        form.Controls.Add(noButton);

        form.AcceptButton = noButton;
        form.CancelButton = noButton;
        return form;
    }

    static DialogResult PromptResidentConfirmation(Options o, string action, string target, string promptText)
    {
        Control dispatcher = uiDispatcher;
        if (dispatcher != null && !dispatcher.IsDisposed && !dispatcher.Disposing && dispatcher.InvokeRequired)
        {
            object stateLock = new object();
            bool disposed = false;
            DialogResult result = DialogResult.Cancel;
            using (ManualResetEvent completed = new ManualResetEvent(false))
            {
                Action complete = delegate
                {
                    lock (stateLock)
                    {
                        if (!disposed)
                            completed.Set();
                    }
                };
                try
                {
                    dispatcher.BeginInvoke((Action)delegate
                    {
                        if (ExitRequested() || uiShuttingDown)
                        {
                            result = DialogResult.Cancel;
                            complete();
                            return;
                        }
                        CloseActiveConfirmDialog();
                        Form dialog = BuildConfirmationDialog(promptText);
                        activeConfirmDialog = dialog;
                        dialog.FormClosed += delegate
                        {
                            if (activeConfirmDialog == dialog)
                                activeConfirmDialog = null;
                            result = dialog.DialogResult == DialogResult.Yes ? DialogResult.Yes : DialogResult.No;
                            complete();
                        };
                        dialog.Show();
                        dialog.Activate();
                    });

                    WaitHandle stopHandle = exitEvent;
                    int signaled = stopHandle != null
                        ? WaitHandle.WaitAny(new WaitHandle[] { completed, stopHandle })
                        : (completed.WaitOne() ? 0 : WaitHandle.WaitTimeout);
                    if (signaled != 0 || ExitRequested() || uiShuttingDown || dispatcher.IsDisposed || dispatcher.Disposing)
                    {
                        try
                        {
                            if (!dispatcher.IsDisposed && !dispatcher.Disposing)
                                dispatcher.BeginInvoke((Action)CloseActiveConfirmDialog);
                        }
                        catch (ObjectDisposedException) { }
                        catch (InvalidOperationException) { }
                        Log(o, "AUDIT: cancelled confirmation during shutdown " + action + " -> " + target);
                        return DialogResult.Cancel;
                    }
                    return result;
                }
                catch (ObjectDisposedException)
                {
                    return DialogResult.Cancel;
                }
                catch (InvalidOperationException)
                {
                    return DialogResult.Cancel;
                }
                finally
                {
                    lock (stateLock)
                        disposed = true;
                }
            }
        }
        if (ExitRequested() || uiShuttingDown)
            return DialogResult.Cancel;

        using (Form dialog = BuildConfirmationDialog(promptText))
        using (System.Windows.Forms.Timer closeWatch = new System.Windows.Forms.Timer())
        {
            activeConfirmDialog = dialog;
            closeWatch.Interval = 250;
            closeWatch.Tick += delegate
            {
                if (ExitRequested() || uiShuttingDown)
                {
                    dialog.DialogResult = DialogResult.Cancel;
                    dialog.Close();
                }
            };
            closeWatch.Start();
            try
            {
                return dialog.ShowDialog();
            }
            finally
            {
                closeWatch.Stop();
                if (activeConfirmDialog == dialog)
                    activeConfirmDialog = null;
            }
        }
    }

    static bool Log(Options o, string msg)
    {
        string line = DateTime.Now.ToString(
            "yyyy-MM-dd HH:mm:ss",
            CultureInfo.InvariantCulture) + "  " + msg;
        bool written = false;
        string logError;
        if (ManagedLogFile.AppendLine(
            new ManagedLogFileSpec
            {
                FilePath = o.LogFile,
                LockWaitMilliseconds = 10000,
                MaximumBytes = (long)o.MaxLogMegabytes * 1024L * 1024L,
                RetentionCount = o.LogRetentionCount,
                WriteUtf8Bom = true
            },
            line,
            out logError))
        {
            written = true;
        }
        else
        {
            Console.Error.WriteLine(
                "WARNING: Could not write DNSAutoUpdate log '" + o.LogFile +
                "': " + logError);
        }
        try { Console.WriteLine(line); }
        catch { }
        return written;
    }

    static ProcessResult RunProcess(string file, string args, int timeoutMs)
    {
        var psi = new ProcessStartInfo(file, args)
        {
            UseShellExecute = false,
            RedirectStandardOutput = true,
            RedirectStandardError = true,
            CreateNoWindow = true
        };
        using (var p = new Process())
        using (var outputComplete = new ManualResetEvent(false))
        using (var errorComplete = new ManualResetEvent(false))
        {
            const int maxCapturedChars = 1024 * 1024; // 2 MiB UTF-16
            var output = new StringBuilder();
            var error = new StringBuilder();
            bool outputTruncated = false;
            bool errorTruncated = false;
            int disposed = 0;
            p.StartInfo = psi;
            p.OutputDataReceived += delegate(object sender, DataReceivedEventArgs e)
            {
                if (e.Data == null)
                {
                    if (Interlocked.CompareExchange(ref disposed, 0, 0) == 0)
                    {
                        try { outputComplete.Set(); }
                        catch (ObjectDisposedException) { }
                    }
                }
                else if (!outputTruncated)
                {
                    if (output.Length + e.Data.Length + Environment.NewLine.Length <= maxCapturedChars)
                    {
                        output.AppendLine(e.Data);
                    }
                    else
                    {
                        int remaining = maxCapturedChars - output.Length;
                        if (remaining > 0)
                            output.Append(e.Data, 0, Math.Min(remaining, e.Data.Length));
                        output.AppendLine();
                        output.AppendLine("[output truncated at 2 MiB]");
                        outputTruncated = true;
                    }
                }
            };
            p.ErrorDataReceived += delegate(object sender, DataReceivedEventArgs e)
            {
                if (e.Data == null)
                {
                    if (Interlocked.CompareExchange(ref disposed, 0, 0) == 0)
                    {
                        try { errorComplete.Set(); }
                        catch (ObjectDisposedException) { }
                    }
                }
                else if (!errorTruncated)
                {
                    if (error.Length + e.Data.Length + Environment.NewLine.Length <= maxCapturedChars)
                    {
                        error.AppendLine(e.Data);
                    }
                    else
                    {
                        int remaining = maxCapturedChars - error.Length;
                        if (remaining > 0)
                            error.Append(e.Data, 0, Math.Min(remaining, e.Data.Length));
                        error.AppendLine();
                        error.AppendLine("[output truncated at 2 MiB]");
                        errorTruncated = true;
                    }
                }
            };

            if (!p.Start())
                throw new InvalidOperationException("Could not start " + file + ".");
            p.BeginOutputReadLine();
            p.BeginErrorReadLine();

            try
            {
                Stopwatch elapsed = Stopwatch.StartNew();
                while (!p.WaitForExit(250))
                {
                    if (ExitRequested())
                    {
                        try { p.Kill(); } catch { }
                        try { p.WaitForExit(5000); } catch { }
                        throw new OperationCanceledException(file + " was cancelled during application exit.");
                    }
                    if (elapsed.ElapsedMilliseconds >= timeoutMs)
                    {
                        try { p.Kill(); } catch { }
                        try { p.WaitForExit(5000); } catch { }
                        throw new TimeoutException(file + " timed out; the DNS mutation result is uncertain.");
                    }
                }
                if (!outputComplete.WaitOne(2000) || !errorComplete.WaitOne(2000))
                    throw new TimeoutException(file + " output did not finish draining.");
                return new ProcessResult { ExitCode = p.ExitCode, Output = output.ToString(), Error = error.ToString() };
            }
            finally
            {
                Interlocked.Exchange(ref disposed, 1);
                try { p.CancelOutputRead(); } catch { }
                try { p.CancelErrorRead(); } catch { }
            }
        }
    }

    sealed class ProcessResult
    {
        public int ExitCode;
        public string Output;
        public string Error;
    }

    static string NormalizeIP(string ip) { return (ip ?? "").Trim(); }
    static string NormalizeRecordName(string name) { string n = (name ?? "").Trim(); return n.Length == 0 ? "@" : n; }
    static bool IsUsableIPv4(string ip) { string normalized; return TryNormalizeUsableIPv4(ip, out normalized); }
    static bool TryNormalizeUsableIPv4(string raw, out string ip)
    {
        if (!TryNormalizeStrictIPv4(raw, out ip))
            return false;
        byte[] bytes = ip.Split('.').Select(part => Byte.Parse(
            part,
            NumberStyles.None,
            CultureInfo.InvariantCulture)).ToArray();
        if (bytes[0] == 0 || bytes[0] == 127 || bytes[0] >= 224 ||
            (bytes[0] == 169 && bytes[1] == 254) ||
            (bytes[0] == 255 && bytes[1] == 255 && bytes[2] == 255 && bytes[3] == 255))
        {
            ip = "";
            return false;
        }
        return true;
    }

    static bool TryNormalizeStrictIPv4(string raw, out string ip)
    {
        ip = "";
        string[] parts = NormalizeIP(raw).Split('.');
        if (parts.Length != 4)
            return false;
        byte[] bytes = new byte[4];
        for (int index = 0; index < parts.Length; ++index)
        {
            string part = parts[index];
            if (part.Length == 0 || part.Length > 3 ||
                part.Any(character => character < '0' || character > '9'))
                return false;
            int octet;
            if (!Int32.TryParse(part, NumberStyles.None, CultureInfo.InvariantCulture, out octet) ||
                octet < 0 || octet > 255)
                return false;
            bytes[index] = (byte)octet;
        }
        ip = String.Join(".", bytes.Select(value =>
            value.ToString(CultureInfo.InvariantCulture)).ToArray());
        return true;
    }
    static bool WildcardAny(string value, List<string> patterns) { return patterns.Any(p => Wildcard(value, p)); }
    static bool Wildcard(string value, string pattern)
    {
        string text = value ?? "";
        string pat = pattern ?? "";
        int ti = 0;
        int pi = 0;
        int starIndex = -1;
        int matchIndex = 0;
        while (ti < text.Length)
        {
            if (pi < pat.Length && (pat[pi] == '?' ||
                Char.ToUpperInvariant(pat[pi]) == Char.ToUpperInvariant(text[ti])))
            {
                ++ti;
                ++pi;
            }
            else if (pi < pat.Length && pat[pi] == '*')
            {
                starIndex = pi++;
                matchIndex = ti;
            }
            else if (starIndex >= 0)
            {
                pi = starIndex + 1;
                ti = ++matchIndex;
            }
            else
            {
                return false;
            }
        }
        while (pi < pat.Length && pat[pi] == '*')
            ++pi;
        return pi == pat.Length;
    }
    static string Quote(string value)
    {
        if (value == null || value.IndexOf('"') >= 0 || value.IndexOf('\0') >= 0 ||
            value.IndexOf('\r') >= 0 || value.IndexOf('\n') >= 0)
        {
            throw new ArgumentException("DNS command argument contains unsupported characters.");
        }
        return "\"" + value + "\"";
    }
    static void ValidateDnsToken(string value, string name, bool allowRoot)
    {
        string token = (value ?? "").Trim();
        if (token.Length == 0)
            throw new ArgumentException(name + " cannot be empty.");
        if (allowRoot && token == "@")
            return;
        if (token[0] == '-' ||
            token.IndexOf("..", StringComparison.Ordinal) >= 0 ||
            token.Any(ch => Char.IsWhiteSpace(ch) || Char.IsControl(ch) || ch == '"' || ch == '/' || ch == '\\' || ch == ';' || ch == '*'))
            throw new ArgumentException(name + " contains unsupported characters: " + value);
    }
}
