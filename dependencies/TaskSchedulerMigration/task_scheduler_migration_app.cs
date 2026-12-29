using System;
using System.Collections.Generic;
using System.Globalization;
using System.IO;
using System.Linq;
using System.Reflection;
using System.Runtime.InteropServices;
using System.Security.Cryptography;
using System.Security.Principal;
using System.Text;
using System.Text.RegularExpressions;
using System.Xml;
using AIProjects.Dependencies;

static class TaskSchedulerMigration
{
    const int TASK_CREATE_OR_UPDATE = 6;
    const int TASK_IGNORE_REGISTRATION_TRIGGERS = 32;
    const int TASK_REGISTRATION_FLAGS =
        TASK_CREATE_OR_UPDATE | TASK_IGNORE_REGISTRATION_TRIGGERS;

    const int TASK_LOGON_NONE = 0;
    const int TASK_LOGON_PASSWORD = 1;
    const int TASK_LOGON_S4U = 2;
    const int TASK_LOGON_INTERACTIVE_TOKEN = 3;
    const int TASK_LOGON_GROUP = 4;
    const int TASK_LOGON_SERVICE_ACCOUNT = 5;
    const int TASK_LOGON_INTERACTIVE_TOKEN_OR_PASSWORD = 6;

    const string SettingsSection = "Settings";
    const string OldSidKey = "OldSID";
    const string NewUserKey = "NewUser";
    const string BackupDirectoryKey = "BackupDirectory";
    const string TaskPathKey = "TaskPath";
    const string IncludeCredentialSensitiveTasksKey = "IncludeCredentialSensitiveTasks";
    const string WhatIfKey = "WhatIf";
    const string ConfirmKey = "Confirm";
    const string DefaultBackupDirectoryName = "TaskSchedulerMigrationBackup";

    sealed class Options
    {
        public string OldSID;
        public string NewUser;
        public string BackupDirectory;
        public string TaskPath;
        public bool IncludeCredentialSensitiveTasks;
        public bool WhatIf;
        public bool Confirm;
        public string IniPath;
        public bool RunAtStartup;
    }

    sealed class ParsedCommand
    {
        public string IniPath;
        public bool ProfileMode;
        public readonly Dictionary<string, string> DirectSettings =
            new Dictionary<string, string>(StringComparer.OrdinalIgnoreCase);
        public readonly Dictionary<string, string> PersistentSettings =
            new Dictionary<string, string>(StringComparer.OrdinalIgnoreCase);
        public readonly Dictionary<string, string> PersistentStrings =
            new Dictionary<string, string>(StringComparer.OrdinalIgnoreCase);
        public bool ConfigureOnly;
        public bool ShowConfiguration;
        public bool ShowStrings;
        public bool Tray;
        public bool SettingsDialog;
        public bool StartupManagement;
    }

    [STAThread]
    static int Main(string[] args)
    {
        // Informational options intentionally short-circuit before strict parsing,
        // filesystem access, or Task Scheduler COM activation. This also makes
        // `--help <otherwise-invalid arguments>` safe and predictable.
        if (args.Any(IsHelpOption))
        {
            Usage();
            return 0;
        }
        if (args.Any(IsVersionOption))
        {
            Console.WriteLine("TaskSchedulerMigration " + ProductVersion());
            return 0;
        }

        try
        {
            ParsedCommand command = ParseCommandLine(args);
            if (command.StartupManagement)
            {
                var traySpec = BuildConfigurationTraySpec(ResolveIniPath(command.IniPath));
                traySpec.SaveSettings(command.PersistentSettings);
                if (command.Tray) return ManagedConfigurationTray.Run(traySpec);
                Console.WriteLine("Saved Startup configuration for: " + traySpec.IniPath);
                return 0;
            }
            if (command.Tray)
                return ManagedConfigurationTray.Run(BuildConfigurationTraySpec(ResolveIniPath(command.IniPath)));
            if (command.SettingsDialog)
                return ManagedConfigurationTray.RunSettingsDialog(BuildConfigurationTraySpec(ResolveIniPath(command.IniPath)));
            Options options = BuildOptions(command);
            if (command.ConfigureOnly)
            {
                if (command.PersistentStrings.Count != 0)
                    ManagedConfigurationStrings.Save(options.IniPath, command.PersistentStrings);
                if (command.ShowConfiguration) PrintConfiguration(options);
                if (command.ShowStrings) PrintStrings(options.IniPath);
                Console.WriteLine("Configuration is valid: " + options.IniPath);
                return 0;
            }
            if (command.ShowConfiguration || command.ShowStrings)
            {
                if (command.ShowConfiguration) PrintConfiguration(options);
                if (command.ShowStrings) PrintStrings(options.IniPath);
                return 0;
            }
            if (String.IsNullOrWhiteSpace(options.OldSID) || String.IsNullOrWhiteSpace(options.NewUser))
            {
                Usage();
                return 2;
            }
            return Run(options);
        }
        catch (Exception ex)
        {
            Console.Error.WriteLine("ERROR: " + ex.Message);
            return 1;
        }
    }

    static ParsedCommand ParseCommandLine(string[] args)
    {
        var parsed = new ParsedCommand();
        if (args == null)
            args = new string[0];
        for (int i = 0; i < args.Length; ++i)
        {
            string a = args[i];
            if (Is(a, "-IncludeCredentialSensitiveTasks") || Is(a, "--include-credential-sensitive-tasks"))
                SetDirectSetting(parsed, IncludeCredentialSensitiveTasksKey, "1");
            else if (Is(a, "--no-include-credential-sensitive-tasks"))
                SetDirectSetting(parsed, IncludeCredentialSensitiveTasksKey, "0");
            else if (Is(a, "-WhatIf") || Is(a, "--what-if"))
                SetDirectSetting(parsed, WhatIfKey, "1");
            else if (Is(a, "--apply") || Is(a, "--no-what-if"))
                SetDirectSetting(parsed, WhatIfKey, "0");
            else if (Is(a, "-Confirm") || Is(a, "--confirm"))
                SetDirectSetting(parsed, ConfirmKey, "1");
            else if (Is(a, "--no-confirm"))
                SetDirectSetting(parsed, ConfirmKey, "0");
            else if (Is(a, "-OldSID") || Is(a, "--old-sid"))
                SetDirectSetting(parsed, OldSidKey, RequireValue(args, ref i, a));
            else if (Is(a, "-NewUser") || Is(a, "--new-user"))
                SetDirectSetting(parsed, NewUserKey, RequireValue(args, ref i, a));
            else if (Is(a, "-BackupDirectory") || Is(a, "--backup-directory"))
                SetDirectSetting(parsed, BackupDirectoryKey, RequireValue(args, ref i, a));
            else if (Is(a, "-TaskPath") || Is(a, "--task-path"))
                SetDirectSetting(parsed, TaskPathKey, RequireValue(args, ref i, a));
            else if (Is(a, "--ini") || Is(a, "-IniFile"))
                parsed.IniPath = RequireValue(args, ref i, a);
            else if (Is(a, "--set"))
                SetPersistentSetting(parsed, RequireValue(args, ref i, a));
            else if (Is(a, "--configure-only"))
                parsed.ConfigureOnly = true;
            else if (Is(a, "--tray"))
                parsed.Tray = true;
            else if (Is(a, "--settings") || Is(a, "-Settings"))
                parsed.SettingsDialog = true;
            else if (Is(a, "--startup") || Is(a, "--no-startup"))
            {
                string desired = Is(a, "--startup") ? "1" : "0";
                string existing;
                if (parsed.PersistentSettings.TryGetValue(ManagedConfigurationStartup.Key, out existing) &&
                    !String.Equals(existing, desired, StringComparison.OrdinalIgnoreCase))
                    throw new ArgumentException("Cannot combine --startup and --no-startup.");
                parsed.StartupManagement = true;
                SetPersistentSetting(parsed, ManagedConfigurationStartup.Key + "=" + desired);
            }
            else if (Is(a, "--show-config") || Is(a, "--print-config"))
                parsed.ShowConfiguration = true;
            else if (Is(a, "--show-strings") || Is(a, "--print-strings"))
                parsed.ShowStrings = true;
            else throw new ArgumentException("Unknown argument: " + a);
        }

        parsed.ProfileMode = parsed.IniPath != null ||
            parsed.PersistentSettings.Count != 0 ||
            parsed.PersistentStrings.Count != 0 ||
            parsed.ConfigureOnly ||
            parsed.ShowConfiguration ||
            parsed.ShowStrings;
        bool hasNonStartupPersistentSettings = parsed.PersistentStrings.Count != 0 || parsed.PersistentSettings.Keys.Any(
            key => !String.Equals(key, ManagedConfigurationStartup.Key, StringComparison.OrdinalIgnoreCase));
        if (parsed.SettingsDialog && (parsed.Tray || parsed.StartupManagement || parsed.ConfigureOnly ||
            parsed.ShowConfiguration || parsed.ShowStrings || parsed.DirectSettings.Count != 0 ||
            parsed.PersistentSettings.Count != 0 || parsed.PersistentStrings.Count != 0))
            throw new ArgumentException("--settings accepts --ini only, with no migration, tray, Startup, or offline configuration options.");
        if (parsed.Tray && (parsed.ConfigureOnly || parsed.ShowConfiguration || parsed.ShowStrings ||
            parsed.DirectSettings.Count != 0 || hasNonStartupPersistentSettings ||
            (parsed.PersistentSettings.Count != 0 && !parsed.StartupManagement)))
            throw new ArgumentException("--tray accepts --ini and optional Startup management, but no migration or offline configuration options.");
        if (parsed.StartupManagement && (parsed.ConfigureOnly || parsed.ShowConfiguration || parsed.ShowStrings ||
            parsed.DirectSettings.Count != 0 || hasNonStartupPersistentSettings))
            throw new ArgumentException("Startup management cannot be combined with migrations or offline configuration/inspection.");
        if (parsed.PersistentSettings.ContainsKey(ManagedConfigurationStartup.Key) && !parsed.StartupManagement)
            throw new ArgumentException("Use --startup or --no-startup to change Startup; --configure-only does not perform Startup operations.");
        if (parsed.ConfigureOnly && parsed.DirectSettings.Count != 0)
            throw new ArgumentException("--configure-only accepts persistent --set values, not one-run migration options.");
        if (hasNonStartupPersistentSettings && !parsed.ConfigureOnly)
            throw new ArgumentException("--set requires --configure-only so a configuration change cannot also start a migration.");
        return parsed;
    }

    static ManagedConfigurationTraySpec BuildConfigurationTraySpec(string iniPath)
    {
        var spec = new ManagedConfigurationTraySpec
        {
            ProductName = "TaskSchedulerMigration",
            Version = ProductVersion(),
            IniPath = iniPath,
            ReadSettings = () => ManagedConfigurationTray.ReadForEditing(DefaultSettingValues(true), BuildIniFileSpec(iniPath))
        };
        spec.Startup = new ManagedConfigurationStartup(BuildIniFileSpec(iniPath),
            ManagedConfigurationStartup.BuildShortcut(spec.ProductName, Assembly.GetExecutingAssembly().Location, iniPath),
            spec.ReadSettings, changes => ApplyTraySettings(iniPath, changes, true),
            changes => ApplyTraySettings(iniPath, changes, false));
        spec.SaveSettings = spec.Startup.Save;
        return spec;
    }

    static void ApplyTraySettings(string iniPath, IDictionary<string, string> changes, bool persist)
    {
        var command = new ParsedCommand { IniPath = iniPath, ProfileMode = true, ConfigureOnly = persist };
        foreach (var entry in changes) SetPersistentSetting(command, entry.Key + "=" + entry.Value);
        BuildOptions(command);
    }

    static void SetDirectSetting(ParsedCommand parsed, string key, string value)
    {
        parsed.DirectSettings[key] = NormalizeSettingValue(key, value);
    }

    static void SetPersistentSetting(ParsedCommand parsed, string assignment)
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
            parsed.PersistentStrings[ManagedConfigurationStrings.CanonicalKey(key) ?? key] = val;
            return;
        }
        ManagedProfile.SetAssignment(parsed.PersistentSettings, assignment,
            SettingsSection, CanonicalSettingName, NormalizeSettingValue);
    }

    static void PrintStrings(string iniPath)
    {
        Console.WriteLine("Strings: " + iniPath);
        foreach (var entry in ManagedConfigurationStrings.Load(iniPath).OrderBy(p => p.Key, StringComparer.OrdinalIgnoreCase))
            Console.WriteLine("Strings." + entry.Key + " = " + entry.Value);
    }

    static Options BuildOptions(ParsedCommand command)
    {
        if (!command.ProfileMode)
        {
            Options direct = OptionsFromSettings(DefaultSettingValues(false), AppDomain.CurrentDomain.BaseDirectory);
            ApplyDirectSettings(direct, command.DirectSettings);
            ValidateOptions(direct);
            return direct;
        }

        string iniPath = ResolveIniPath(command.IniPath);
        ManagedIniFileSpec iniFile = BuildIniFileSpec(iniPath);
        var overrides = new Dictionary<string, string>(command.PersistentSettings, StringComparer.OrdinalIgnoreCase);
        foreach (var setting in command.DirectSettings) overrides[setting.Key] = setting.Value;
        var values = ManagedProfile.ResolveSettings(DefaultSettingValues(true),
            ManagedIniFile.LoadSection(iniFile, false), overrides, CanonicalSettingName, NormalizeSettingValue);
        Options options = OptionsFromSettings(values, Path.GetDirectoryName(iniPath));
        options.IniPath = iniPath;
        ApplyDirectSettings(options, command.DirectSettings);
        ValidateOptions(options);
        if (command.ConfigureOnly)
        {
            string error;
            if (!ManagedIniFile.SaveSectionBatch(iniFile, command.PersistentSettings, prospective =>
            {
                var fresh = ManagedProfile.ResolveSettings(DefaultSettingValues(true), prospective,
                    new Dictionary<string, string>(), CanonicalSettingName, NormalizeSettingValue);
                var validated = OptionsFromSettings(fresh, Path.GetDirectoryName(iniPath));
                validated.IniPath = iniPath;
                ValidateOptions(validated);
                options = validated;
            }, out error))
                throw new IOException("Could not save TaskSchedulerMigration configuration: " + error);
        }
        return options;
    }

    static Dictionary<string, string> DefaultSettingValues(bool profileDefaults)
    {
        return new Dictionary<string, string>(StringComparer.OrdinalIgnoreCase)
        {
            { ManagedConfigurationStartup.Key, "0" },
            { OldSidKey, "" },
            { NewUserKey, "" },
            { BackupDirectoryKey, DefaultBackupDirectoryName },
            { TaskPathKey, "" },
            { IncludeCredentialSensitiveTasksKey, "0" },
            { WhatIfKey, profileDefaults ? "1" : "0" },
            { ConfirmKey, profileDefaults ? "1" : "0" }
        };
    }

    static Options OptionsFromSettings(Dictionary<string, string> values, string profileDirectory)
    {
        return new Options
        {
            RunAtStartup = values[ManagedConfigurationStartup.Key] == "1",
            OldSID = values[OldSidKey],
            NewUser = values[NewUserKey],
            BackupDirectory = ResolveProfilePath(
                profileDirectory,
                String.IsNullOrWhiteSpace(values[BackupDirectoryKey])
                    ? DefaultBackupDirectoryName
                    : values[BackupDirectoryKey]),
            TaskPath = values[TaskPathKey],
            IncludeCredentialSensitiveTasks = ParseBoolean(
                values[IncludeCredentialSensitiveTasksKey],
                IncludeCredentialSensitiveTasksKey),
            WhatIf = ParseBoolean(values[WhatIfKey], WhatIfKey),
            Confirm = ParseBoolean(values[ConfirmKey], ConfirmKey)
        };
    }

    static void ApplyDirectSettings(Options options, Dictionary<string, string> values)
    {
        string value;
        if (values.TryGetValue(OldSidKey, out value)) options.OldSID = value;
        if (values.TryGetValue(NewUserKey, out value)) options.NewUser = value;
        if (values.TryGetValue(BackupDirectoryKey, out value))
            options.BackupDirectory = ResolveProfilePath(
                Environment.CurrentDirectory,
                String.IsNullOrWhiteSpace(value) ? DefaultBackupDirectoryName : value);
        if (values.TryGetValue(TaskPathKey, out value)) options.TaskPath = value;
        if (values.TryGetValue(IncludeCredentialSensitiveTasksKey, out value))
            options.IncludeCredentialSensitiveTasks = ParseBoolean(value, IncludeCredentialSensitiveTasksKey);
        if (values.TryGetValue(WhatIfKey, out value)) options.WhatIf = ParseBoolean(value, WhatIfKey);
        if (values.TryGetValue(ConfirmKey, out value)) options.Confirm = ParseBoolean(value, ConfirmKey);
    }

    static void ValidateOptions(Options options)
    {
        options.OldSID = NormalizeOldSid(options.OldSID);
        options.NewUser = NormalizeNewUser(options.NewUser);
        options.TaskPath = NormalizeTaskPath(options.TaskPath);
        if (String.IsNullOrEmpty(options.BackupDirectory))
            throw new InvalidDataException("BackupDirectory must not be empty.");
    }

    static void PrintConfiguration(Options options)
    {
        Console.WriteLine("Configuration: " + options.IniPath);
        Console.WriteLine("RunAtStartup = " + (options.RunAtStartup ? "1" : "0"));
        Console.WriteLine("OldSID = " + (options.OldSID ?? ""));
        Console.WriteLine("NewUser = " + (options.NewUser ?? ""));
        Console.WriteLine("BackupDirectory = " + options.BackupDirectory);
        Console.WriteLine("TaskPath = " + (options.TaskPath ?? ""));
        Console.WriteLine("IncludeCredentialSensitiveTasks = " + options.IncludeCredentialSensitiveTasks.ToString().ToLowerInvariant());
        Console.WriteLine("WhatIf = " + options.WhatIf.ToString().ToLowerInvariant());
        Console.WriteLine("Confirm = " + options.Confirm.ToString().ToLowerInvariant());
    }

    static ManagedIniFileSpec BuildIniFileSpec(string iniPath)
    {
        return new ManagedIniFileSpec
        {
            FilePath = iniPath,
            SectionName = SettingsSection,
            DefaultContents =
                "[Settings]" + Environment.NewLine +
                "RunAtStartup=0" + Environment.NewLine +
                "; Profile runs default to preview and confirmation. Direct CLI use keeps its legacy behavior." + Environment.NewLine +
                OldSidKey + "=" + Environment.NewLine +
                NewUserKey + "=" + Environment.NewLine +
                BackupDirectoryKey + "=" + DefaultBackupDirectoryName + Environment.NewLine +
                TaskPathKey + "=" + Environment.NewLine +
                IncludeCredentialSensitiveTasksKey + "=0" + Environment.NewLine +
                WhatIfKey + "=1" + Environment.NewLine +
                ConfirmKey + "=1" + Environment.NewLine,
            Log = delegate(string message)
            {
                Console.Error.WriteLine("TaskSchedulerMigration configuration: " + message);
            }
        };
    }

    static string ResolveIniPath(string value)
    {
        return ManagedProfile.ResolveIniPath(value, AppDomain.CurrentDomain.BaseDirectory, "TaskSchedulerMigration.ini");
    }

    static string ResolveProfilePath(string profileDirectory, string value)
    {
        return ManagedProfile.ResolvePath(profileDirectory, value);
    }

    static string CanonicalSettingName(string value)
    {
        if (String.IsNullOrWhiteSpace(value))
            return null;
        string key = value.Trim();
        if (key.Equals(ManagedConfigurationStartup.Key, StringComparison.OrdinalIgnoreCase)) return ManagedConfigurationStartup.Key;
        if (key.Equals(OldSidKey, StringComparison.OrdinalIgnoreCase)) return OldSidKey;
        if (key.Equals(NewUserKey, StringComparison.OrdinalIgnoreCase)) return NewUserKey;
        if (key.Equals(BackupDirectoryKey, StringComparison.OrdinalIgnoreCase)) return BackupDirectoryKey;
        if (key.Equals(TaskPathKey, StringComparison.OrdinalIgnoreCase)) return TaskPathKey;
        if (key.Equals(IncludeCredentialSensitiveTasksKey, StringComparison.OrdinalIgnoreCase)) return IncludeCredentialSensitiveTasksKey;
        if (key.Equals(WhatIfKey, StringComparison.OrdinalIgnoreCase)) return WhatIfKey;
        if (key.Equals(ConfirmKey, StringComparison.OrdinalIgnoreCase)) return ConfirmKey;
        return null;
    }

    static string NormalizeSettingValue(string key, string value)
    {
        if (key.Equals(ManagedConfigurationStartup.Key, StringComparison.OrdinalIgnoreCase)) return ManagedConfigurationStartup.NormalizeValue(value);
        if (value == null || value.IndexOfAny(new[] { '\r', '\n', '\0' }) >= 0)
            throw new ArgumentException("The setting value is invalid.");
        if (key.Equals(OldSidKey, StringComparison.OrdinalIgnoreCase))
            return NormalizeOldSid(value);
        if (key.Equals(NewUserKey, StringComparison.OrdinalIgnoreCase))
            return NormalizeNewUser(value);
        if (key.Equals(BackupDirectoryKey, StringComparison.OrdinalIgnoreCase))
        {
            if (String.IsNullOrWhiteSpace(value)) return "";
            ValidatePath(value, BackupDirectoryKey);
            return value;
        }
        if (key.Equals(TaskPathKey, StringComparison.OrdinalIgnoreCase))
            return NormalizeTaskPath(value);
        if (key.Equals(IncludeCredentialSensitiveTasksKey, StringComparison.OrdinalIgnoreCase) ||
            key.Equals(WhatIfKey, StringComparison.OrdinalIgnoreCase) ||
            key.Equals(ConfirmKey, StringComparison.OrdinalIgnoreCase))
        {
            return ParseBoolean(value, key) ? "1" : "0";
        }
        throw new ArgumentException("Unknown setting: " + key);
    }

    static string NormalizeOldSid(string value)
    {
        if (String.IsNullOrWhiteSpace(value))
            return "";
        try
        {
            return new SecurityIdentifier(value).Value;
        }
        catch (ArgumentException)
        {
            throw new ArgumentException("OldSID is not a valid Windows SID: " + value);
        }
    }

    static string NormalizeNewUser(string value)
    {
        if (String.IsNullOrWhiteSpace(value))
            return "";
        if (value.Any(ch => Char.IsControl(ch)))
            throw new ArgumentException("NewUser contains control characters.");
        return value.Trim();
    }

    static string NormalizeTaskPath(string value)
    {
        if (String.IsNullOrWhiteSpace(value))
            return "";
        if (value.Any(ch => Char.IsControl(ch)))
            throw new ArgumentException("TaskPath contains control characters.");
        string trimmed = value.TrimEnd('\\');
        if (trimmed.Length == 0)
            trimmed = "\\";
        return trimmed;
    }

    static bool ParseBoolean(string value, string settingName)
    {
        string normalized = (value ?? "").Trim().ToLowerInvariant();
        if (normalized == "1" || normalized == "true" || normalized == "yes" || normalized == "on")
            return true;
        if (normalized == "0" || normalized == "false" || normalized == "no" || normalized == "off")
            return false;
        throw new ArgumentException(settingName + " expects a boolean value.");
    }

    static void ValidatePath(string value, string settingName)
    {
        ManagedProfile.ValidatePath(value, settingName);
    }

    static void Usage()
    {
        Console.WriteLine("Usage:");
        Console.WriteLine("  TaskSchedulerMigration.exe [-OldSID S-1-5-21-... -NewUser DOMAIN\\User] [options]");
        Console.WriteLine();
        Console.WriteLine("One-run migration options:");
        Console.WriteLine("  -TaskPath \\Folder\\                 scan only one task folder");
        Console.WriteLine("  -BackupDirectory PATH              choose the XML backup directory");
        Console.WriteLine("  -IncludeCredentialSensitiveTasks   allow S4U tasks (password modes remain blocked)");
        Console.WriteLine("  -WhatIf | --what-if                preview without backups or registration");
        Console.WriteLine("  --apply | --no-what-if             allow registration for this invocation");
        Console.WriteLine("  -Confirm | --confirm               prompt before each registration");
        Console.WriteLine("  --no-confirm                       skip prompts for this invocation");
        Console.WriteLine();
        Console.WriteLine("Persistent profile:");
        Console.WriteLine("  --ini PATH                         use a profile (default profile values preview and confirm)");
        Console.WriteLine("  --set Settings.Key=Value           persist OldSID, NewUser, BackupDirectory, TaskPath,");
        Console.WriteLine("                                     IncludeCredentialSensitiveTasks, WhatIf, or Confirm");
        Console.WriteLine("  --set Strings.Key=Value            persist a [Strings] UI label override");
        Console.WriteLine("  --configure-only                   validate/create the profile and save --set values without Task Scheduler access");
        Console.WriteLine("  --tray                             open a configuration tray; no migration runs (optionally use --ini)");
        Console.WriteLine("  --settings                         open the settings dialog directly; no migration runs (optionally use --ini)");
        Console.WriteLine("  --startup | --no-startup            save Startup-folder preference; sign-in opens --tray, never a migration");
        Console.WriteLine("  --show-config                      print effective profile values without Task Scheduler access");
        Console.WriteLine("  --show-strings                     print effective [Strings] UI labels without Task Scheduler access");
        Console.WriteLine("  --help                             show help without side effects");
        Console.WriteLine("  --version                          show version without side effects");
    }

    static int Run(Options o)
    {
        Console.ForegroundColor = ConsoleColor.Cyan;
        Console.WriteLine("=== Task Migration START (SID -> User) ===");
        Console.ResetColor();
        Console.WriteLine("Old SID : " + o.OldSID);
        Console.WriteLine("New User: " + o.NewUser);
        Console.WriteLine();

        Type serviceType = Type.GetTypeFromProgID("Schedule.Service");
        if (serviceType == null)
            throw new InvalidOperationException("Task Scheduler COM service is not available.");
        dynamic service = null;
        var taskRefs = new List<TaskRef>();
        var folders = new List<object>();
        try
        {
            service = Activator.CreateInstance(serviceType);
            service.Connect();

            int enumerationFailures = 0;
            if (!String.IsNullOrWhiteSpace(o.TaskPath))
            {
                dynamic folder = service.GetFolder(o.TaskPath);
                EnumerateFolders(folder, taskRefs, folders, false, ref enumerationFailures);
            }
            else
            {
                dynamic root = service.GetFolder("\\");
                EnumerateFolders(root, taskRefs, folders, true, ref enumerationFailures);
            }

            int updated = 0;
            int skippedLogonPolicy = 0;
            int skippedUninspectable = 0;
            int failed = 0;
            string newUserSid = null;
            try
            {
                newUserSid = ResolveUserSid(o.NewUser);
            }
            catch (Exception ex)
            {
                if (!o.WhatIf)
                    throw;
                Console.ForegroundColor = ConsoleColor.Red;
                Console.WriteLine("[ERROR] Could not resolve target NewUser SID for '" + o.NewUser + "': " + Unwrap(ex).Message);
                Console.ResetColor();
                Console.WriteLine();
                return 3;
            }

            foreach (var taskRef in taskRefs)
            {
                string fullName = taskRef.FullName;
                try
                {
                    string xml = (string)taskRef.Task.Xml;
                    bool principalMatched;
                    bool triggerMatched;
                    if (!TryMatchTaskXmlUserId(xml, o.OldSID, out principalMatched, out triggerMatched))
                        continue;

                    Console.ForegroundColor = ConsoleColor.Yellow;
                    Console.WriteLine((principalMatched ? "[MATCH] UserId: " : "[MATCH] Trigger UserId: ") + fullName);
                    Console.ResetColor();

                    int logonType;
                    string logonError;
                    if (!TryGetLogonType(taskRef, xml, out logonType, out logonError))
                    {
                        Console.ForegroundColor = ConsoleColor.Red;
                        Console.WriteLine("[SKIP] Could not inspect task logon type safely: " + fullName);
                        Console.ResetColor();
                        Console.WriteLine(logonError);
                        Console.WriteLine();
                        skippedUninspectable++;
                        continue;
                    }

                    int registrationLogonType;
                    string logonPolicyReason;
                    if (!TrySelectRegistrationLogonType(
                        logonType,
                        o.IncludeCredentialSensitiveTasks,
                        out registrationLogonType,
                        out logonPolicyReason))
                    {
                        Console.ForegroundColor = ConsoleColor.Magenta;
                        Console.WriteLine("[SKIP] Cannot preserve task logon safely: " + fullName + " (LogonType=" + LogonTypeName(logonType) + ")");
                        Console.ResetColor();
                        Console.WriteLine(logonPolicyReason);
                        Console.WriteLine();
                        skippedLogonPolicy++;
                        continue;
                    }

                    if (!principalMatched)
                    {
                        // Trigger-only matches do not change the task principal; pass
                        // TASK_LOGON_NONE so RegisterTask keeps the XML principal logon
                        // type instead of rewriting it.
                        registrationLogonType = TASK_LOGON_NONE;
                    }
                    else if (logonType == TASK_LOGON_S4U)
                    {
                        Console.ForegroundColor = ConsoleColor.Magenta;
                        Console.WriteLine("[WARN] Updating opted-in S4U task: " + fullName);
                        Console.ResetColor();
                    }

                    string updatedXml = UpdateTaskXmlUserId(xml, o.OldSID, o.NewUser);
                    string actionDescription = principalMatched
                        ? "Re-register scheduled task with matching UserId values changed to '" +
                            o.NewUser + "', preserving LogonType=" +
                            LogonTypeName(registrationLogonType) +
                            " and suppressing registration triggers"
                        : "Re-register scheduled task with matching trigger UserId values changed to '" +
                            o.NewUser + "', preserving existing principal logon type and SDDL" +
                            " while suppressing registration triggers";
                    if (!ShouldApply(o, fullName, actionDescription))
                        continue;

                    // Request only DACL_SECURITY_INFORMATION (0x4) so RegisterTask does not
                    // fail with E_ACCESSDENIED when rewriting an O: owner SID without SeRestorePrivilege.
                    // Validate the security descriptor and SDDL rewrite before writing a backup file.
                    string existingSddl = (string)taskRef.Task.GetSecurityDescriptor(0x4);
                    string migratedSddl = principalMatched
                        ? RewriteSddlSid(existingSddl, o.OldSID, newUserSid)
                        : existingSddl;

                    string backupPath = SaveBackupAtomically(
                        o.BackupDirectory,
                        fullName,
                        xml);
                    Console.ForegroundColor = ConsoleColor.DarkCyan;
                    Console.WriteLine("[BACKUP] " + backupPath);
                    Console.ResetColor();

                    Console.ForegroundColor = ConsoleColor.Cyan;
                    Console.WriteLine("[ACTION] Re-registering: " + fullName);
                    Console.ResetColor();
                    object registeredTask = taskRef.Folder.RegisterTask(
                        taskRef.Name,
                        updatedXml,
                        TASK_REGISTRATION_FLAGS,
                        null,
                        null,
                        registrationLogonType,
                        migratedSddl);
                    ReleaseComObject(registeredTask);

                    Console.ForegroundColor = ConsoleColor.Green;
                    Console.WriteLine("[SUCCESS] Updated: " + fullName);
                    Console.ResetColor();
                    Console.WriteLine();
                    updated++;
                }
                catch (Exception ex)
                {
                    failed++;
                    Console.ForegroundColor = ConsoleColor.Red;
                    Console.WriteLine("[ERROR] Failed: " + fullName);
                    Console.ResetColor();
                    Console.WriteLine(Unwrap(ex).Message);
                    Console.WriteLine();
                }
            }

            Console.ForegroundColor = ConsoleColor.Cyan;
            Console.WriteLine("========================================");
            Console.ResetColor();
            Console.ForegroundColor = ConsoleColor.Green;
            Console.WriteLine("Total updated tasks: " + updated);
            Console.ResetColor();
            Console.ForegroundColor = ConsoleColor.Yellow;
            Console.WriteLine("Tasks skipped by logon-preservation policy: " + skippedLogonPolicy);
            Console.WriteLine("Tasks skipped because logon type could not be inspected: " + skippedUninspectable);
            Console.WriteLine("Task folders/items that could not be enumerated: " + enumerationFailures);
            Console.ResetColor();
            Console.ForegroundColor =
                failed == 0 && skippedUninspectable == 0 && enumerationFailures == 0
                    ? ConsoleColor.Green
                    : ConsoleColor.Red;
            Console.WriteLine("Failed tasks: " + failed);
            Console.ResetColor();
            Console.WriteLine("=== Task Migration COMPLETE ===");
            return failed == 0 && skippedUninspectable == 0 && enumerationFailures == 0 ? 0 : 3;
        }
        finally
        {
            foreach (TaskRef taskRef in taskRefs)
            {
                ReleaseComObject(taskRef.Task);
            }
            foreach (object folder in folders)
                ReleaseComObject(folder);
            ReleaseComObject(service);
        }
    }

    sealed class TaskRef
    {
        public dynamic Folder;
        public dynamic Task;
        public string Name;
        public string FullName;
    }

    static void EnumerateFolders(
        dynamic initialFolder,
        List<TaskRef> tasks,
        List<object> folders,
        bool recursive,
        ref int failures)
    {
        var pending = new Stack<object>();
        pending.Push(initialFolder);
        try
        {
        while (pending.Count != 0)
        {
            dynamic folder = pending.Pop();
            folders.Add(folder);
            string folderPath = SafeFolderPath(folder);

            dynamic taskCollection = null;
            try
            {
                taskCollection = folder.GetTasks(1);
                int taskCount = (int)taskCollection.Count;
                for (int i = 1; i <= taskCount; ++i)
                {
                    dynamic task = null;
                    try
                    {
                        task = taskCollection.Item(i);
                        string name = (string)task.Name;
                        string path = (string)task.Path;
                        tasks.Add(new TaskRef
                        {
                            Folder = folder,
                            Task = task,
                            Name = name,
                            FullName = path
                        });
                        task = null;
                    }
                    catch (Exception ex)
                    {
                        ReleaseComObject(task);
                        ReportEnumerationFailure(
                            "task item " + i + " in " + folderPath,
                            ex);
                        failures++;
                    }
                }
            }
            catch (Exception ex)
            {
                ReportEnumerationFailure("tasks in " + folderPath, ex);
                failures++;
            }
            finally
            {
                ReleaseComObject(taskCollection);
            }

            if (!recursive)
                continue;

            dynamic folderCollection = null;
            try
            {
                folderCollection = folder.GetFolders(0);
                int folderCount = (int)folderCollection.Count;
                for (int i = 1; i <= folderCount; ++i)
                {
                    dynamic child = null;
                    try
                    {
                        child = folderCollection.Item(i);
                        pending.Push(child);
                        child = null;
                    }
                    catch (Exception ex)
                    {
                        ReleaseComObject(child);
                        ReportEnumerationFailure(
                            "child folder " + i + " in " + folderPath,
                            ex);
                        failures++;
                    }
                }
            }
            catch (Exception ex)
            {
                ReportEnumerationFailure("child folders in " + folderPath, ex);
                failures++;
            }
            finally
            {
                ReleaseComObject(folderCollection);
            }
        }
        }
        finally
        {
            while (pending.Count != 0)
                ReleaseComObject(pending.Pop());
        }
    }

    static string SafeFolderPath(dynamic folder)
    {
        try
        {
            return (string)folder.Path;
        }
        catch
        {
            return "<unknown task folder>";
        }
    }

    static void ReportEnumerationFailure(string target, Exception ex)
    {
        Console.ForegroundColor = ConsoleColor.Red;
        Console.WriteLine("[ERROR] Could not enumerate " + target + ".");
        Console.ResetColor();
        Console.WriteLine(Unwrap(ex).Message);
    }

    static string ResolveUserSid(string accountName)
    {
        string trimmed = (accountName ?? "").Trim();
        if (trimmed.Length == 0)
            throw new InvalidOperationException("Target NewUser cannot be empty when resolving its SID.");
        try
        {
            return new SecurityIdentifier(trimmed).Value;
        }
        catch (ArgumentException)
        {
            return ((SecurityIdentifier)new NTAccount(trimmed).Translate(typeof(SecurityIdentifier))).Value;
        }
    }

    static string RewriteSddlSid(string sddl, string oldSid, string newSid)
    {
        if (String.IsNullOrEmpty(sddl) || String.IsNullOrWhiteSpace(oldSid) || String.IsNullOrWhiteSpace(newSid))
            return sddl;
        string pattern = @"(?<![A-Za-z0-9\-])" + Regex.Escape(oldSid.Trim()) + @"(?![A-Za-z0-9\-])";
        return Regex.Replace(sddl, pattern, newSid.Trim(), RegexOptions.IgnoreCase);
    }

    static bool IsPrincipalUserIdNode(XmlNode node)
    {
        if (node == null || node.NodeType != XmlNodeType.Element ||
            !String.Equals(node.LocalName, "UserId", StringComparison.Ordinal))
            return false;
        XmlNode parent = node.ParentNode;
        if (parent == null || parent.NodeType != XmlNodeType.Element)
            return false;
        XmlNode grandParent = parent.ParentNode;
        if (grandParent == null || grandParent.NodeType != XmlNodeType.Element)
            return false;
        return String.Equals(parent.LocalName, "Principal", StringComparison.Ordinal) &&
            String.Equals(grandParent.LocalName, "Principals", StringComparison.Ordinal);
    }

    static bool IsTriggerUserIdNode(XmlNode node)
    {
        if (node == null || node.NodeType != XmlNodeType.Element ||
            !String.Equals(node.LocalName, "UserId", StringComparison.Ordinal))
            return false;
        XmlNode parent = node.ParentNode;
        if (parent == null || parent.NodeType != XmlNodeType.Element)
            return false;
        XmlNode grandParent = parent.ParentNode;
        if (grandParent == null || grandParent.NodeType != XmlNodeType.Element)
            return false;
        return (String.Equals(parent.LocalName, "LogonTrigger", StringComparison.Ordinal) ||
                String.Equals(parent.LocalName, "SessionStateChangeTrigger", StringComparison.Ordinal)) &&
            String.Equals(grandParent.LocalName, "Triggers", StringComparison.Ordinal);
    }

    static bool IsMigratableUserIdNode(XmlNode node)
    {
        return IsPrincipalUserIdNode(node) || IsTriggerUserIdNode(node);
    }

    static bool TaskXmlContainsUserId(string xml, string oldSid)
    {
        bool principalMatched;
        bool triggerMatched;
        return TryMatchTaskXmlUserId(xml, oldSid, out principalMatched, out triggerMatched);
    }

    static bool TryMatchTaskXmlUserId(
        string xml,
        string oldSid,
        out bool principalMatched,
        out bool triggerMatched)
    {
        principalMatched = false;
        triggerMatched = false;
        string target = (oldSid ?? "").Trim();
        XmlDocument doc = LoadTaskXml(xml);
        foreach (XmlNode node in doc.GetElementsByTagName("UserId", "*"))
        {
            if (!String.Equals((node.InnerText ?? "").Trim(), target, StringComparison.OrdinalIgnoreCase))
                continue;
            if (IsPrincipalUserIdNode(node))
                principalMatched = true;
            else if (IsTriggerUserIdNode(node))
                triggerMatched = true;
        }
        return principalMatched || triggerMatched;
    }

    static string UpdateTaskXmlUserId(string xml, string from, string to)
    {
        string target = (from ?? "").Trim();
        XmlDocument doc = LoadTaskXml(xml);
        bool changed = false;
        foreach (XmlNode node in doc.GetElementsByTagName("UserId", "*"))
        {
            if (IsMigratableUserIdNode(node) &&
                String.Equals((node.InnerText ?? "").Trim(), target, StringComparison.OrdinalIgnoreCase))
            {
                node.InnerText = to;
                changed = true;
            }
        }
        if (!changed)
            throw new InvalidOperationException("Matched task XML did not contain a migratable UserId node for " + from);
        return doc.OuterXml;
    }

    static XmlDocument LoadTaskXml(string xml)
    {
        var settings = new XmlReaderSettings
        {
            DtdProcessing = DtdProcessing.Prohibit,
            XmlResolver = null
        };
        var doc = new XmlDocument
        {
            PreserveWhitespace = true,
            XmlResolver = null
        };
        using (var text = new StringReader(xml ?? ""))
        using (XmlReader reader = XmlReader.Create(text, settings))
            doc.Load(reader);
        return doc;
    }

    static bool TryParseXmlLogonType(string raw, out int logonType)
    {
        string trimmed = (raw ?? "").Trim();
        if (String.Equals(trimmed, "None", StringComparison.OrdinalIgnoreCase)) { logonType = TASK_LOGON_NONE; return true; }
        if (String.Equals(trimmed, "Password", StringComparison.OrdinalIgnoreCase)) { logonType = TASK_LOGON_PASSWORD; return true; }
        if (String.Equals(trimmed, "S4U", StringComparison.OrdinalIgnoreCase)) { logonType = TASK_LOGON_S4U; return true; }
        if (String.Equals(trimmed, "InteractiveToken", StringComparison.OrdinalIgnoreCase)) { logonType = TASK_LOGON_INTERACTIVE_TOKEN; return true; }
        if (String.Equals(trimmed, "Group", StringComparison.OrdinalIgnoreCase)) { logonType = TASK_LOGON_GROUP; return true; }
        if (String.Equals(trimmed, "ServiceAccount", StringComparison.OrdinalIgnoreCase)) { logonType = TASK_LOGON_SERVICE_ACCOUNT; return true; }
        if (String.Equals(trimmed, "InteractiveTokenOrPassword", StringComparison.OrdinalIgnoreCase)) { logonType = TASK_LOGON_INTERACTIVE_TOKEN_OR_PASSWORD; return true; }
        logonType = TASK_LOGON_NONE;
        return false;
    }

    static bool TryInspectXmlPrincipalLogonTypes(string xml, int comLogonType, out int resolvedLogonType, out string error)
    {
        resolvedLogonType = comLogonType;
        error = "";
        XmlDocument doc = LoadTaskXml(xml);
        var principals = new List<XmlElement>();
        foreach (XmlNode node in doc.GetElementsByTagName("Principal", "*"))
        {
            XmlElement element = node as XmlElement;
            if (element != null &&
                element.ParentNode != null &&
                element.ParentNode.NodeType == XmlNodeType.Element &&
                String.Equals(element.ParentNode.LocalName, "Principals", StringComparison.Ordinal))
            {
                principals.Add(element);
            }
        }
        if (principals.Count == 0)
            return true;

        var discovered = new List<int>();
        foreach (XmlElement principalElement in principals)
        {
            XmlElement logonNode = null;
            foreach (XmlNode child in principalElement.ChildNodes)
            {
                XmlElement childElement = child as XmlElement;
                if (childElement != null && String.Equals(childElement.LocalName, "LogonType", StringComparison.Ordinal))
                {
                    logonNode = childElement;
                    break;
                }
            }
            if (logonNode == null)
                continue;

            int parsed;
            if (!TryParseXmlLogonType(logonNode.InnerText, out parsed))
            {
                resolvedLogonType = TASK_LOGON_NONE;
                error = "Task XML contains an unrecognized <LogonType> value: " + (logonNode.InnerText ?? "").Trim();
                return false;
            }
            if (!discovered.Contains(parsed))
                discovered.Add(parsed);
        }

        if (discovered.Count > 1)
        {
            resolvedLogonType = TASK_LOGON_NONE;
            error = "Task XML declares multiple <Principal> elements with conflicting <LogonType> values; refusing to collapse them into one registration logon type.";
            return false;
        }
        if (discovered.Count == 1 && discovered[0] != comLogonType)
        {
            if (principals.Count > 1 ||
                discovered[0] == TASK_LOGON_PASSWORD ||
                discovered[0] == TASK_LOGON_INTERACTIVE_TOKEN_OR_PASSWORD ||
                discovered[0] == TASK_LOGON_S4U)
            {
                resolvedLogonType = discovered[0];
                return true;
            }
        }
        return true;
    }

    static bool TryGetLogonType(TaskRef taskRef, string xml, out int logonType, out string error)
    {
        dynamic definition = null;
        dynamic principal = null;
        try
        {
            definition = taskRef.Task.Definition;
            principal = definition.Principal;
            int comLogonType = (int)principal.LogonType;
            return TryInspectXmlPrincipalLogonTypes(xml, comLogonType, out logonType, out error);
        }
        catch (Exception ex)
        {
            logonType = TASK_LOGON_NONE;
            error = Unwrap(ex).Message;
            return false;
        }
        finally
        {
            ReleaseComObject(principal);
            ReleaseComObject(definition);
        }
    }

    static bool ShouldApply(Options o, string target, string action)
    {
        if (o.WhatIf)
        {
            Console.WriteLine("WHATIF: " + action + " -> " + target);
            return false;
        }
        if (!o.Confirm)
            return true;
        Console.Write(action + " " + target + "? [y/N] ");
        string answer = Console.ReadLine() ?? "";
        return answer.Equals("y", StringComparison.OrdinalIgnoreCase) || answer.Equals("yes", StringComparison.OrdinalIgnoreCase);
    }

    static bool TrySelectRegistrationLogonType(
        int originalLogonType,
        bool includeCredentialSensitiveTasks,
        out int registrationLogonType,
        out string reason)
    {
        registrationLogonType = originalLogonType;
        reason = "";

        switch (originalLogonType)
        {
            case TASK_LOGON_NONE:
            case TASK_LOGON_INTERACTIVE_TOKEN:
            case TASK_LOGON_GROUP:
            case TASK_LOGON_SERVICE_ACCOUNT:
                return true;

            case TASK_LOGON_S4U:
                if (includeCredentialSensitiveTasks)
                    return true;
                reason =
                    "S4U tasks require explicit opt-in because their restricted token can change which resources are available to the migrated account. " +
                    "Re-run with -IncludeCredentialSensitiveTasks after reviewing the task.";
                return false;

            case TASK_LOGON_PASSWORD:
                reason =
                    "Password logon tasks are not migrated because Task Scheduler does not expose the saved password, and re-registering without it cannot preserve the task's credentials.";
                return false;

            case TASK_LOGON_INTERACTIVE_TOKEN_OR_PASSWORD:
                reason =
                    "InteractiveOrPassword tasks are not migrated because the existing password cannot be recovered and silently falling back to an interactive token would change logon behavior.";
                return false;

            default:
                reason =
                    "Unknown Task Scheduler logon type " + originalLogonType +
                    " is not safe to pass through without defined credential semantics.";
                return false;
        }
    }

    static string LogonTypeName(int logonType)
    {
        if (logonType == TASK_LOGON_NONE) return "None";
        if (logonType == TASK_LOGON_PASSWORD) return "Password";
        if (logonType == TASK_LOGON_S4U) return "S4U";
        if (logonType == TASK_LOGON_INTERACTIVE_TOKEN) return "InteractiveToken";
        if (logonType == TASK_LOGON_GROUP) return "Group";
        if (logonType == TASK_LOGON_SERVICE_ACCOUNT) return "ServiceAccount";
        if (logonType == TASK_LOGON_INTERACTIVE_TOKEN_OR_PASSWORD) return "InteractiveOrPassword";
        return logonType.ToString();
    }

    static string ProductVersion()
    {
        Version version = Assembly.GetExecutingAssembly().GetName().Version;
        return version == null ? "1.0.0.0" : version.ToString();
    }

    static Exception Unwrap(Exception ex)
    {
        while ((ex is TargetInvocationException || ex is COMException) && ex.InnerException != null)
            ex = ex.InnerException;
        return ex;
    }

    static string SafeFileName(string name)
    {
        string invalid = Regex.Escape(new string(Path.GetInvalidFileNameChars()));
        return Regex.Replace(name, "[" + invalid + "]", "_");
    }

    static string BuildBackupPath(string backupDirectory, string fullTaskName)
    {
        string trimmed = (fullTaskName ?? "").Trim('\\');
        string leaf = trimmed;
        int separator = trimmed.LastIndexOf('\\');
        if (separator >= 0 && separator + 1 < trimmed.Length)
            leaf = trimmed.Substring(separator + 1);
        leaf = SafeFileName(leaf);
        if (String.IsNullOrWhiteSpace(leaf))
            leaf = "task";
        if (leaf.Length > 80)
            leaf = leaf.Substring(0, 80);

        string hash;
        using (SHA256 sha = SHA256.Create())
        {
            byte[] digest = sha.ComputeHash(Encoding.UTF8.GetBytes(fullTaskName ?? ""));
            hash = BitConverter.ToString(digest, 0, 8).Replace("-", "").ToLowerInvariant();
        }

        string timestamp = DateTime.UtcNow.ToString("yyyyMMdd-HHmmssfff", CultureInfo.InvariantCulture);
        string nonce = Guid.NewGuid().ToString("N");
        string directory = Path.GetFullPath(backupDirectory);
        string suffix = "-" + hash + "-" + timestamp + "-" + nonce + ".xml";
        // The .NET Framework build does not opt into extended-length paths.
        // Adding a nonce must not make long task names exceed MAX_PATH.
        int maximumLeaf = Math.Min(80, 259 - directory.TrimEnd('\\', '/').Length - 1 - suffix.Length);
        if (maximumLeaf < 1) throw new PathTooLongException("Choose a shorter task-backup directory.");
        if (leaf.Length > maximumLeaf) leaf = leaf.Substring(0, maximumLeaf);
        if (Char.IsHighSurrogate(leaf[leaf.Length - 1])) leaf = leaf.Substring(0, leaf.Length - 1);
        if (leaf.Length == 0) leaf = "t";
        return Path.Combine(directory, leaf + suffix);
    }

    static string NormalizeBackupXmlEncodingDeclaration(string xml)
    {
        if (String.IsNullOrEmpty(xml))
            return xml;
        return Regex.Replace(
            xml,
            @"^(\uFEFF?\s*<\?xml\b[^>]*?\bencoding\s*=\s*)([""'])UTF-16(?:LE|BE)?\2",
            "$1$2UTF-8$2",
            RegexOptions.IgnoreCase);
    }

    static string SaveBackupAtomically(
        string backupDirectory,
        string fullTaskName,
        string xml)
    {
        Directory.CreateDirectory(backupDirectory);
        const int MaximumNameReservations = 16;
        for (int attempt = 0; attempt < MaximumNameReservations; ++attempt)
        {
            string backupPath = BuildBackupPath(backupDirectory, fullTaskName);
            string temporaryPath = Path.Combine(
                backupDirectory,
                ".TaskSchedulerMigration-" + Guid.NewGuid().ToString("N") + ".tmp");
            try
            {
                string backupXml = NormalizeBackupXmlEncodingDeclaration(xml);
                File.WriteAllText(temporaryPath, backupXml, new UTF8Encoding(true));
                try
                {
                    // The temporary file is in the destination directory, so this is
                    // a same-volume rename. File.Move refuses to overwrite an existing
                    // backup and therefore closes the name-reservation race.
                    File.Move(temporaryPath, backupPath);
                    return backupPath;
                }
                catch (IOException)
                {
                    if (!File.Exists(backupPath))
                        throw;
                }
            }
            finally
            {
                try
                {
                    if (File.Exists(temporaryPath))
                        File.Delete(temporaryPath);
                }
                catch
                {
                }
            }
        }
        throw new IOException(
            "Could not reserve a unique task-backup filename after " +
            MaximumNameReservations + " attempts.");
    }

    static void ReleaseComObject(object value)
    {
        if (value == null || !Marshal.IsComObject(value))
            return;
        try
        {
            Marshal.FinalReleaseComObject(value);
        }
        catch
        {
        }
    }

    static string RequireValue(string[] args, ref int index, string option)
    {
        if (index + 1 >= args.Length || IsKnownOption(args[index + 1]))
            throw new ArgumentException("Missing value for " + option + ".");
        return args[++index];
    }

    static bool IsKnownOption(string value)
    {
        string[] options =
        {
            "-h", "--help", "/?", "-v", "--version", "-Version",
            "-IncludeCredentialSensitiveTasks",
            "--include-credential-sensitive-tasks", "-WhatIf", "--what-if",
            "--no-include-credential-sensitive-tasks", "--apply", "--no-what-if",
            "-Confirm", "--confirm", "--no-confirm", "-OldSID", "--old-sid", "-NewUser",
            "--new-user", "-BackupDirectory", "--backup-directory", "-TaskPath",
            "--task-path", "--ini", "-IniFile", "--set", "--configure-only",
            "--show-config", "--print-config", "--show-strings", "--print-strings", "--tray", "--settings", "-Settings", "--startup", "--no-startup"
        };
        return options.Any(option => Is(value, option));
    }

    static bool IsHelpOption(string value)
    {
        return Is(value, "-h") || Is(value, "--help") || Is(value, "/?");
    }

    static bool IsVersionOption(string value)
    {
        return Is(value, "-v") || Is(value, "--version") || Is(value, "-Version");
    }

    static bool Is(string a, string b) { return String.Equals(a, b, StringComparison.OrdinalIgnoreCase); }
}
