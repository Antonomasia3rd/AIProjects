using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.Globalization;
using System.IO;
using System.Linq;
using System.Reflection;
using System.Text;
using AIProjects.Dependencies;

static class ChromeProfileCounter
{
    const string UserDataKey = "UserDataDirectory";
    const string BackupKey = "BackupDirectory";
    const string Section = "Settings";
    internal static Func<bool> ObserveBrowser = DiscoverBrowser;
    internal static Func<Options, ChromeProfileCounterEngine> EngineFactory = options =>
        new ChromeProfileCounterEngine(
            options.UserDataDirectory,
            options.BackupDirectory,
            () => IsBrowserRunning(options.UserDataDirectory));
    internal static Func<ManagedConfigurationTraySpec, int> TrayRunner = ManagedConfigurationTray.Run;
    internal static Func<ManagedConfigurationTraySpec, int> SettingsRunner = ManagedConfigurationTray.RunSettingsDialog;
    internal static Func<string> ReadAnswer = Console.ReadLine;
    internal static Action<string> OpenFolder = path =>
    {
        if (String.IsNullOrWhiteSpace(path) || !Directory.Exists(path))
            throw new DirectoryNotFoundException("User Data folder does not exist: " + (path ?? ""));
        string explorerPath = Path.Combine(
            Environment.GetFolderPath(Environment.SpecialFolder.Windows),
            "explorer.exe");
        using (Process started = Process.Start(new ProcessStartInfo(explorerPath, ManagedConfigurationStartup.QuoteArgument(path)) { UseShellExecute = true }))
        {
        }
    };

    internal sealed class Options
    {
        public string IniPath;
        public string UserDataDirectory;
        public string BackupDirectory;
        public bool RunAtStartup;
    }

    sealed class Command
    {
        public string IniPath;
        public bool ConfigureOnly;
        public bool ShowConfig;
        public bool ShowStrings;
        public bool Tray;
        public bool SettingsDialog;
        public bool Startup;
        public bool Yes;
        public string Action;
        public int Counter;
        public readonly Dictionary<string, string> Persistent = new Dictionary<string, string>(StringComparer.OrdinalIgnoreCase);
        public readonly Dictionary<string, string> PersistentStrings = new Dictionary<string, string>(StringComparer.OrdinalIgnoreCase);
        public readonly Dictionary<string, string> Direct = new Dictionary<string, string>(StringComparer.OrdinalIgnoreCase);
    }

    [STAThread]
    static int Main(string[] args)
    {
        // .NET Framework otherwise uses the console's legacy code page even
        // for redirected output, losing non-ASCII profile paths in pipelines.
        if (Console.IsOutputRedirected) Console.OutputEncoding = new UTF8Encoding(false);
        return Run(args);
    }

    internal static int Run(string[] args)
    {
        args = args ?? new string[0];
        if (args.Any(a => Is(a, "--help") || Is(a, "-h") || Is(a, "/?"))) { Usage(); return 0; }
        if (args.Any(a => Is(a, "--version") || Is(a, "-version"))) { Console.WriteLine("ChromeProfileCounter " + Version()); return 0; }
        try
        {
            Command command = Parse(args);
            string ini = ManagedProfile.ResolveIniPath(command.IniPath, AppDomain.CurrentDomain.BaseDirectory, "ChromeProfileCounter.ini");
            if (command.Startup)
            {
                var tray = BuildTraySpec(ini);
                tray.SaveSettings(command.Persistent);
                if (command.Tray) return TrayRunner(tray);
                Console.WriteLine("Saved Startup configuration: " + ini);
                return 0;
            }
            if (command.Tray) return TrayRunner(BuildTraySpec(ini));
            if (command.SettingsDialog) return SettingsRunner(BuildTraySpec(ini));
            var direct = new Dictionary<string, string>(StringComparer.OrdinalIgnoreCase);
            foreach (var entry in command.Direct)
                direct[entry.Key] = ManagedProfile.ResolvePath(Directory.GetCurrentDirectory(), Environment.ExpandEnvironmentVariables(entry.Value));
            Options options = ReadOptions(ini, command.Persistent, direct);
            if (command.ConfigureOnly)
            {
                if (command.Persistent.Count != 0 || command.PersistentStrings.Count == 0)
                    SaveProfile(ini, command.Persistent);
                if (command.PersistentStrings.Count != 0)
                    ManagedConfigurationStrings.Save(ini, command.PersistentStrings);
                options = ReadOptions(ini, new Dictionary<string, string>());
                if (command.ShowConfig) PrintOptions(options);
                if (command.ShowStrings) PrintStrings(ini);
                Console.WriteLine("Saved configuration: " + ini);
                return 0;
            }
            if (command.ShowConfig || command.ShowStrings)
            {
                if (command.ShowConfig) PrintOptions(options);
                if (command.ShowStrings) PrintStrings(ini);
                return 0;
            }
            // All information/configuration/Startup/tray paths returned above.
            // Creating a job engine is exclusive to explicit operational use.
            var engine = EngineFactory(options);
            IDictionary<string, string> uiStrings = ManagedConfigurationStrings.Load(ini);
            switch (command.Action ?? "menu")
            {
                case "status": ShowStatus(engine, uiStrings); return 0;
                case "first-free": Console.WriteLine(engine.GetFirstSafeNumber(engine.ReadStateText()).ToString(CultureInfo.InvariantCulture)); return 0;
                case "set-counter": Repair(engine, command.Counter, false, command.Yes, uiStrings); return 0;
                case "auto-fix": Repair(engine, 0, true, command.Yes, uiStrings); return 0;
                default: return Menu(engine, options, uiStrings);
            }
        }
        catch (Exception ex) { Console.Error.WriteLine("ERROR: " + ex.Message); return 1; }
    }

    internal static string DetectBrowserProcessName(string userDataDirectory)
    {
        if (!String.IsNullOrWhiteSpace(userDataDirectory))
        {
            string normalized = userDataDirectory.Replace(Path.AltDirectorySeparatorChar, Path.DirectorySeparatorChar);
            string[] segments = normalized.Split(new[] { Path.DirectorySeparatorChar }, StringSplitOptions.RemoveEmptyEntries);
            for (int i = segments.Length - 1; i >= 0; --i)
            {
                string segment = segments[i];
                if (Is(segment, "Edge") || Is(segment, "Edge Beta") || Is(segment, "Edge Dev") || Is(segment, "Edge SxS"))
                    return "msedge";
                if (Is(segment, "Brave-Browser") || Is(segment, "Brave-Browser-Beta") || Is(segment, "Brave-Browser-Nightly") || Is(segment, "BraveSoftware"))
                    return "brave";
                if (Is(segment, "Vivaldi"))
                    return "vivaldi";
                if (Is(segment, "Opera Software") || segment.StartsWith("Opera", StringComparison.OrdinalIgnoreCase))
                    return "opera";
                if (Is(segment, "Chrome") || Is(segment, "Chrome Beta") || Is(segment, "Chrome SxS"))
                    return "chrome";
            }
        }
        return "chrome";
    }

    static bool IsBrowserRunning(string userDataDirectory)
    {
        if (ObserveBrowser != null && ObserveBrowser != (Func<bool>)DiscoverBrowser)
            return ObserveBrowser();
        return DiscoverBrowserProcess(DetectBrowserProcessName(userDataDirectory));
    }

    static bool DiscoverBrowser()
    {
        return DiscoverBrowserProcess("chrome");
    }

    static bool DiscoverBrowserProcess(string processName)
    {
        Process[] processes = Process.GetProcessesByName(processName);
        try { return processes.Length != 0; }
        finally { foreach (Process process in processes) process.Dispose(); }
    }

    static bool Is(string value, string option) { return String.Equals(value, option, StringComparison.OrdinalIgnoreCase); }
    static string Value(string[] args, ref int index, string option)
    { if (++index == args.Length) throw new ArgumentException(option + " requires a value."); return args[index]; }
    static int PositiveCounter(string text)
    {
        int value;
        if (!Int32.TryParse(text, NumberStyles.None, CultureInfo.InvariantCulture, out value) || value < 1)
            throw new ArgumentException("The counter must be an integer between 1 and " + Int32.MaxValue.ToString(CultureInfo.InvariantCulture) + ".");
        return value;
    }
    static void SelectAction(Command command, string action)
    { if (command.Action != null) throw new ArgumentException("Choose exactly one counter action."); command.Action = action; }

    static Command Parse(string[] args)
    {
        var command = new Command();
        for (int i = 0; i < args.Length; ++i)
        {
            string arg = args[i];
            if (Is(arg, "--ini") || Is(arg, "-IniFile")) command.IniPath = Value(args, ref i, arg);
            else if (Is(arg, "--set")) ParseSetAssignment(command, Value(args, ref i, arg));
            else if (Is(arg, "--user-data")) command.Direct[UserDataKey] = Normalize(UserDataKey, Value(args, ref i, arg));
            else if (Is(arg, "--backup-directory")) command.Direct[BackupKey] = Normalize(BackupKey, Value(args, ref i, arg));
            else if (Is(arg, "--configure-only")) command.ConfigureOnly = true;
            else if (Is(arg, "--show-config") || Is(arg, "--print-config")) command.ShowConfig = true;
            else if (Is(arg, "--show-strings") || Is(arg, "--print-strings")) command.ShowStrings = true;
            else if (Is(arg, "--tray")) command.Tray = true;
            else if (Is(arg, "--settings") || Is(arg, "-Settings")) command.SettingsDialog = true;
            else if (Is(arg, "--startup") || Is(arg, "--no-startup"))
            {
                if (command.Startup) throw new ArgumentException("Choose either --startup or --no-startup once.");
                command.Startup = true;
                command.Persistent[ManagedConfigurationStartup.Key] = Is(arg, "--startup") ? "1" : "0";
            }
            else if (Is(arg, "--yes")) command.Yes = true;
            else if (Is(arg, "--status")) SelectAction(command, "status");
            else if (Is(arg, "--first-free")) SelectAction(command, "first-free");
            else if (Is(arg, "--auto-fix")) SelectAction(command, "auto-fix");
            else if (Is(arg, "--set-counter")) { SelectAction(command, "set-counter"); command.Counter = PositiveCounter(Value(args, ref i, arg)); }
            else if (Is(arg, "--menu") || Is(arg, "--interactive")) SelectAction(command, "menu");
            else throw new ArgumentException("Unknown argument: " + arg);
        }
        bool hasPersistentChanges = command.Persistent.Count != 0 || command.PersistentStrings.Count != 0;
        bool passive = command.ConfigureOnly || command.ShowConfig || command.ShowStrings || command.Tray || command.SettingsDialog || command.Startup;
        if (command.Action != null && passive) throw new ArgumentException("Counter actions cannot be combined with configuration, tray, or Startup commands.");
        if (command.Yes && (passive || (command.Action != "set-counter" && command.Action != "auto-fix")))
            throw new ArgumentException("--yes confirms only an explicit --set-counter or --auto-fix action.");
        if (command.Tray && (command.SettingsDialog || command.ConfigureOnly || command.ShowConfig || command.ShowStrings || command.Direct.Count != 0 ||
            command.PersistentStrings.Count != 0 || (command.Persistent.Count != 0 && !command.Startup)))
            throw new ArgumentException("--tray accepts --ini and optional Startup management, without job or offline configuration options.");
        if (command.SettingsDialog && (command.Tray || command.Startup || command.ConfigureOnly || command.ShowConfig || command.ShowStrings ||
            command.Direct.Count != 0 || hasPersistentChanges))
            throw new ArgumentException("--settings accepts only --ini without tray, Startup, job, or offline configuration options.");
        if (command.Startup && (command.ConfigureOnly || command.ShowConfig || command.ShowStrings || command.Direct.Count != 0 || command.PersistentStrings.Count != 0))
            throw new ArgumentException("Startup management cannot be combined with offline inspection/configuration or one-run path overrides.");
        if (command.Persistent.ContainsKey(ManagedConfigurationStartup.Key) && !command.Startup)
            throw new ArgumentException("Use --startup or --no-startup to change Startup; --configure-only never changes Startup integration.");
        if (command.ConfigureOnly && command.Direct.Count != 0)
            throw new ArgumentException("Use persistent --set values with --configure-only, not one-run path overrides.");
        if (hasPersistentChanges && !command.ConfigureOnly && !command.Startup)
            throw new ArgumentException("--set requires --configure-only or explicit Startup management.");
        return command;
    }

    static void ParseSetAssignment(Command command, string assignment)
    {
        if (!String.IsNullOrEmpty(assignment) && assignment.TrimStart().StartsWith("Strings.", StringComparison.OrdinalIgnoreCase))
        {
            int eq = assignment.IndexOf('=');
            if (eq <= 0) throw new ArgumentException("--set requires Strings.Key=Value.");
            string key = assignment.Substring(0, eq).Trim().Substring("Strings.".Length).Trim();
            string val = assignment.Substring(eq + 1);
            if (String.IsNullOrEmpty(key) || key.IndexOfAny(new[] { '=', '[', ']', '\r', '\n', '\0' }) >= 0)
                throw new ArgumentException("Invalid [Strings] key: " + key);
            if (val.IndexOfAny(new[] { '\r', '\n', '\0' }) >= 0)
                throw new ArgumentException("[Strings] values must be single-line.");
            command.PersistentStrings[ManagedConfigurationStrings.CanonicalKey(key) ?? key] = val;
            return;
        }
        ManagedProfile.SetAssignment(command.Persistent, assignment, Section, CanonicalKey, Normalize);
    }
    static void PrintStrings(string iniPath)
    {
        Console.WriteLine("Strings: " + iniPath);
        foreach (var entry in ManagedConfigurationStrings.Load(iniPath).OrderBy(p => p.Key, StringComparer.OrdinalIgnoreCase))
            Console.WriteLine("Strings." + entry.Key + " = " + entry.Value);
    }
    static string CanonicalKey(string name)
    {
        foreach (string key in new[] { UserDataKey, BackupKey, ManagedConfigurationStartup.Key })
            if (Is((name ?? "").Trim(), key)) return key;
        return null;
    }
    static string Normalize(string key, string value)
    {
        if (Is(key, ManagedConfigurationStartup.Key)) return ManagedConfigurationStartup.NormalizeValue(value);
        if (String.IsNullOrWhiteSpace(value) || value.IndexOfAny(new[] { '\0', '\r', '\n' }) >= 0)
            throw new ArgumentException(key + " must be a nonempty single-line path.");
        ManagedProfile.ValidatePath(Environment.ExpandEnvironmentVariables(value), key);
        return value;
    }
    static Dictionary<string, string> Defaults()
    {
        return new Dictionary<string, string>(StringComparer.OrdinalIgnoreCase) {
            { UserDataKey, "%LOCALAPPDATA%\\Google\\Chrome\\User Data" },
            { BackupKey, "Profile Counter Backups" }, { ManagedConfigurationStartup.Key, "0" }
        };
    }
    internal static ManagedIniFileSpec IniSpec(string path)
    {
        return new ManagedIniFileSpec { FilePath = path, SectionName = Section,
            DefaultContents = "[Settings]\r\nUserDataDirectory=%LOCALAPPDATA%\\Google\\Chrome\\User Data\r\nBackupDirectory=Profile Counter Backups\r\nRunAtStartup=0\r\n" };
    }
    static Options Resolve(
        string ini,
        IDictionary<string, string> stored,
        IDictionary<string, string> changes,
        IDictionary<string, string> directOverrides = null)
    {
        var values = ManagedProfile.ResolveSettings(Defaults(), stored, changes, CanonicalKey, Normalize);
        string directUserData;
        string userData = (directOverrides != null && directOverrides.TryGetValue(UserDataKey, out directUserData))
            ? directUserData
            : ManagedProfile.ResolvePath(Path.GetDirectoryName(ini), Environment.ExpandEnvironmentVariables(values[UserDataKey]));
        string directBackup;
        string backupDirectory = (directOverrides != null && directOverrides.TryGetValue(BackupKey, out directBackup))
            ? directBackup
            : ManagedProfile.ResolvePath(userData, Environment.ExpandEnvironmentVariables(values[BackupKey]));
        var options = new Options { IniPath = ini, UserDataDirectory = userData,
            BackupDirectory = backupDirectory,
            RunAtStartup = values[ManagedConfigurationStartup.Key] == "1" };
        string state = Path.Combine(userData, "Local State");
        if (Is(ini, state) || Is(options.BackupDirectory, state) || Is(ini, options.BackupDirectory))
            throw new ArgumentException("The INI, Chrome Local State file, and backup directory must use different paths.");
        return options;
    }
    internal static Options ReadOptions(
        string ini,
        IDictionary<string, string> changes,
        IDictionary<string, string> directOverrides = null)
    { return Resolve(ini, ManagedIniFile.LoadSection(IniSpec(ini), false), changes, directOverrides); }
    static void SaveProfile(string ini, IDictionary<string, string> changes)
    {
        string error;
        if (!ManagedIniFile.SaveSectionBatch(IniSpec(ini), changes,
            prospective => Resolve(ini, prospective, new Dictionary<string, string>()), out error))
            throw new IOException("Could not save ChromeProfileCounter configuration: " + error);
    }
    internal static ManagedConfigurationTraySpec BuildTraySpec(string ini)
    {
        var spec = new ManagedConfigurationTraySpec { ProductName = "ChromeProfileCounter", Version = Version(), IniPath = ini,
            ReadSettings = () => ManagedConfigurationTray.ReadForEditing(Defaults(), IniSpec(ini)) };
        spec.Startup = new ManagedConfigurationStartup(IniSpec(ini),
            ManagedConfigurationStartup.BuildShortcut(spec.ProductName, Assembly.GetExecutingAssembly().Location, ini),
            spec.ReadSettings, changes => SaveProfile(ini, changes), changes => ReadOptions(ini, changes));
        spec.SaveSettings = spec.Startup.Save;
        return spec;
    }
    static void PrintOptions(Options options)
    {
        Console.WriteLine("Configuration: " + options.IniPath);
        Console.WriteLine(UserDataKey + " = " + options.UserDataDirectory);
        Console.WriteLine(BackupKey + " = " + options.BackupDirectory);
        Console.WriteLine(ManagedConfigurationStartup.Key + " = " + (options.RunAtStartup ? "1" : "0"));
    }

    static string UiStr(IDictionary<string, string> strings, string key, string fallback)
    {
        string value = ManagedConfigurationStrings.Get(strings, key, null);
        return !String.IsNullOrEmpty(value) ? value : fallback;
    }

    static void ShowStatus(ChromeProfileCounterEngine engine, IDictionary<string, string> uiStrings)
    {
        string text = engine.ReadStateText();
        Console.WriteLine(UiStr(uiStrings, "CliUserDataPrefix", "User Data: ") + engine.UserDataDirectory);
        Console.WriteLine(UiStr(uiStrings, "CliCurrentChromeCounterPrefix", "Current Chrome counter: ") + ChromeProfileCounterEngine.GetCounter(text).ToString(CultureInfo.InvariantCulture));
        Console.WriteLine(UiStr(uiStrings, "CliFirstSafeFreePrefix", "First safe free number: ") + engine.GetFirstSafeNumber(text).ToString(CultureInfo.InvariantCulture));
        var disk = engine.GetDiskProfiles();
        var registered = ChromeProfileCounterEngine.GetRegisteredProfiles(text);
        Console.WriteLine(UiStr(uiStrings, "CliStatusHeader", "PROFILE      ON DISK   REGISTERED"));
        string yes = UiStr(uiStrings, "CliYes", "Yes");
        string no = UiStr(uiStrings, "CliNo", "-");
        foreach (int number in disk.Union(registered).OrderBy(number => number))
            Console.WriteLine("{0,-12} {1,-9} {2}", "Profile " + number.ToString(CultureInfo.InvariantCulture), disk.Contains(number) ? yes : no, registered.Contains(number) ? yes : no);
    }
    static void Repair(ChromeProfileCounterEngine engine, int number, bool automatic, bool confirmed, IDictionary<string, string> uiStrings)
    {
        if (IsBrowserRunning(engine.UserDataDirectory))
        {
            string processName = DetectBrowserProcessName(engine.UserDataDirectory);
            string displayName = Is(processName, "chrome") ? "Chrome" : processName;
            throw new IOException(displayName + " is currently running. Close all " + displayName + " windows before editing the counter.");
        }
        string reviewed = engine.ReadStateText();
        int previous = ChromeProfileCounterEngine.GetCounter(reviewed);
        if (automatic) number = engine.GetFirstSafeNumber(reviewed);
        if (engine.GetDiskProfiles().Contains(number) || ChromeProfileCounterEngine.GetRegisteredProfiles(reviewed).Contains(number))
            throw new IOException("Profile " + number.ToString(CultureInfo.InvariantCulture) + " already exists on disk or is registered in Chrome.");
        Console.WriteLine(UiStr(uiStrings, "CliUserDataPrefix", "User Data: ") + engine.UserDataDirectory);
        Console.WriteLine(UiStr(uiStrings, "CliCurrentCounterPrefix", "Current counter: ") + previous.ToString(CultureInfo.InvariantCulture));
        Console.WriteLine(UiStr(uiStrings, "CliNewCounterPrefix", "New counter: ") + number.ToString(CultureInfo.InvariantCulture));
        Console.WriteLine(UiStr(uiStrings, "CliNextProfilePrefix", "Next profile: Profile ") + number.ToString(CultureInfo.InvariantCulture));
        if (!confirmed)
        {
            Console.Write(UiStr(uiStrings, "CliConfirmPrompt", "Type YES to apply: "));
            if (!String.Equals(ReadAnswer(), "YES", StringComparison.Ordinal)) { Console.WriteLine(UiStr(uiStrings, "CliCancelled", "Cancelled; Local State was left unchanged.")); return; }
        }
        string backup = engine.ChangeCounter(reviewed, number);
        Console.WriteLine(UiStr(uiStrings, "CliBackupPrefix", "Backup: ") + backup);
        try
        {
            int actual = ChromeProfileCounterEngine.GetCounter(engine.ReadStateText());
            if (actual != number) throw new IOException("Expected " + number.ToString(CultureInfo.InvariantCulture) + ", found " + actual.ToString(CultureInfo.InvariantCulture) + ".");
        }
        catch (Exception ex) { throw new IOException("The replacement completed, but verification failed. Backup: " + backup + ". " + ex.Message, ex); }
        Console.WriteLine(UiStr(uiStrings, "CliSuccessPrefix", "SUCCESS. profiles_created = ") + number.ToString(CultureInfo.InvariantCulture));
    }
    static int Menu(ChromeProfileCounterEngine engine, Options options, IDictionary<string, string> uiStrings)
    {
        while (true)
        {
            Console.WriteLine("\n" + UiStr(uiStrings, "CliMenuTitle", "CHROME PROFILE COUNTER TOOL") +
                "\n[1] " + UiStr(uiStrings, "CliMenuStatus", "Show profile status") +
                "\n[2] " + UiStr(uiStrings, "CliMenuAutoFix", "Auto-fix counter to first free number") +
                "\n[3] " + UiStr(uiStrings, "CliMenuSetManual", "Set counter manually") +
                "\n[4] " + UiStr(uiStrings, "CliMenuOpenFolder", "Open Chrome User Data folder") +
                "\n[Q] " + UiStr(uiStrings, "CliMenuQuit", "Quit"));
            Console.Write(UiStr(uiStrings, "CliMenuChoose", "Choose: "));
            string choice = ReadAnswer();
            if (choice == null || Is(choice, "Q")) return 0;
            try
            {
                switch (choice)
                {
                    case "1": ShowStatus(engine, uiStrings); break;
                    case "2": Repair(engine, 0, true, false, uiStrings); break;
                    case "3": Console.Write(UiStr(uiStrings, "CliMenuEnterNumber", "Enter desired next Profile number: ")); Repair(engine, PositiveCounter(ReadAnswer()), false, false, uiStrings); break;
                    case "4": OpenFolder(options.UserDataDirectory); break;
                    default: Console.WriteLine(UiStr(uiStrings, "CliMenuUnknown", "Unknown option.")); break;
                }
            }
            catch (Exception ex) { Console.Error.WriteLine(UiStr(uiStrings, "CliErrorPrefix", "ERROR: ") + ex.Message); }
        }
    }
    static string Version() { return Assembly.GetExecutingAssembly().GetName().Version.ToString(); }
    static void Usage()
    {
        Console.WriteLine("ChromeProfileCounter " + Version());
        Console.WriteLine("No action opens the interactive menu. Counter changes require typed YES, or explicit --yes.");
        Console.WriteLine("  --ini <file>                         select a profile (relative to the working directory)");
        Console.WriteLine("  --show-config | --print-config        inspect effective settings without creating files");
        Console.WriteLine("  --show-strings | --print-strings      inspect effective [Strings] UI labels");
        Console.WriteLine("  --configure-only --set Settings.Key=Value  save settings without reading Chrome data (also accepts Strings.Key=Value)");
        Console.WriteLine("  --tray                               open the shared configuration tray; no repair runs");
        Console.WriteLine("  --settings                           open the shared settings editor dialog directly; no repair runs");
        Console.WriteLine("  --startup | --no-startup              per-user Startup folder; sign-in opens --tray --ini");
        Console.WriteLine("  --status | --first-free               inspect Chrome state without modifying it");
        Console.WriteLine("  --set-counter <integer> | --auto-fix   review and repair; --yes explicitly confirms this action");
        Console.WriteLine("  --user-data <directory> --backup-directory <directory>  one-run paths, relative to the working directory");
        Console.WriteLine("  --menu | --interactive                status/auto-fix/manual/folder/quit menu");
        Console.WriteLine("Settings: UserDataDirectory, BackupDirectory, RunAtStartup. Relative UserDataDirectory uses the INI folder; relative BackupDirectory uses UserDataDirectory. Environment variables are expanded in paths.");
        Console.WriteLine("Keep Chrome closed throughout a repair. Backups contain the exact replaced Local State file; output is UTF-8 without BOM. Chrome does not acquire this tool's mutex, so concurrent external edits remain possible.");
    }
}
