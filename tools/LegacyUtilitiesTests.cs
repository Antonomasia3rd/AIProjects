using System;
using System.Collections;
using System.Collections.Generic;
using System.Drawing;
using System.IO;
using System.Linq;
using System.Reflection;
using System.Text;
using System.Threading;
using AIProjects.Dependencies;

static class LegacyUtilitiesTests
{
    static int checks, failures;

    static bool allowStartupIntegration;
    static int Main(string[] args)
    {
        if (args.Length == 0 || !Directory.Exists(args[0]) ||
            args.Skip(1).Any(arg => arg != "--allow-startup-integration")) return 2;
        allowStartupIntegration = args.Skip(1).Any(arg => arg == "--allow-startup-integration");
        string repositoryRoot =
            args.Length > 0 ? Path.GetFullPath(args[0]) : Directory.GetCurrentDirectory();
        TestDnsRecordParsing();
        TestDnsSafetyDefaults(repositoryRoot);
        TestStrictArgumentParsing();
        TestManagedProfiles();
        TestConfigurationTrayEditing();
        TestConfigurationStartupIntegration();
        TestResidentStartupTransactions();
        TestDnsPassiveConfiguration();
        TestDnsSelectedProfiles();
        TestPhotoCollageAtomicOutput(repositoryRoot);
        TestTaskXmlHardening(repositoryRoot);
        TestManagedTrayTooltip();
        TestManagedNamedObjectScoping();
        TestManagedLoggingLifecycle();
        TestManagedIniLifecycle();
        TestManagedIniDialect(repositoryRoot);
        TestManagedStartupShortcutLifecycle(repositoryRoot);
        TestAlwaysUiAccessSource(repositoryRoot);

        if (failures != 0)
        {
            Console.Error.WriteLine("Legacy utility tests failed: " + failures);
            return 1;
        }

        Console.WriteLine("Legacy utility tests passed: " + checks + " scoped checks; real Startup integration " +
            (allowStartupIntegration ? "explicitly enabled" : "disabled") + ".");
        return 0;
    }

    static void TestDnsRecordParsing()
    {
        MethodInfo parse = PrivateMethod(typeof(DNSAutoUpdate), "ParseExactARecords");
        string sample =
            "Server address 10.0.0.53\r\n" +
            "@ 3600 A 192.168.1.10\r\n" +
            "unrelated 172.16.0.1\r\n" +
            "app 300 A 192.168.1.11\r\n";
        var values = ((IEnumerable)parse.Invoke(null, new object[] { sample }))
            .Cast<object>()
            .Select(value => value.ToString())
            .ToArray();
        Check(
            values.SequenceEqual(new[] { "192.168.1.10", "192.168.1.11" }),
            "DNS parser accepts only IPv4 values from A-record lines");
    }

    static void TestStrictArgumentParsing()
    {
        CheckThrows<ArgumentException>(
            delegate
            {
                InvokePrivate(
                    typeof(DNSAutoUpdate),
                    "ParseCommandLine",
                    new object[] { new[] { "--zone-name", "--once" } });
            },
            "DNS parser rejects a missing option value");

        CheckThrows<ArgumentOutOfRangeException>(
            delegate
            {
                InvokePrivate(
                    typeof(PhotoCollage),
                    "ParseArgs",
                    new object[] { new[] { "--cols", "0" } });
            },
            "PhotoCollage rejects out-of-range numeric options");

        CheckThrows<ArgumentException>(
            delegate
            {
                InvokePrivate(
                    typeof(TaskSchedulerMigration),
                    "ParseArgs",
                    new object[] { new[] { "--old-sid", "not-a-sid", "--new-user", "User" } });
            },
            "TaskSchedulerMigration validates the source SID");
    }

    static void TestManagedProfiles()
    {
        string root = Path.Combine(Path.GetTempPath(), "AIProjects-ProfileReview-" + Guid.NewGuid().ToString("N"));
        Directory.CreateDirectory(root);
        try
        {
            Check(AIProjects.Dependencies.ManagedProfile.ResolveIniPath("relative.ini", root, "default.ini") ==
                Path.Combine(Directory.GetCurrentDirectory(), "relative.ini"),
                "explicit relative INI paths match DesktopStub working-directory resolution");
            foreach (Type product in new[] { typeof(PhotoCollage), typeof(TaskSchedulerMigration) })
            {
                string profile = Path.Combine(root, product.Name + ".ini");
                string output;
                int result = InvokeMainAndCapture(product, new[] { "--ini", profile, "--show-config" }, out output);
                Check(result == 0 && !File.Exists(profile), product.Name + " inspection of missing profile has no write side effect");
                result = InvokeMainAndCapture(product, new[] { "--ini", "", "--show-config" }, out output);
                Check(result == 1, product.Name + " rejects an explicitly empty INI override");
                result = InvokeMainAndCapture(product, new[] { "--ini", root, "--show-config" }, out output);
                Check(result == 1, product.Name + " rejects an INI directory");
                string key = product == typeof(PhotoCollage) ? "Cols" : "WhatIf";
                string valid = product == typeof(PhotoCollage) ? "3" : "1";
                File.WriteAllText(profile, "[Settings]\n" + key + "=invalid\n");
                result = InvokeMainAndCapture(product, new[] {
                    "--ini", profile, "--set", "Settings." + key + "=" + valid,
                    "--configure-only", "--show-config" }, out output);
                Check(result == 0 && output.Contains("Configuration:") &&
                    File.ReadAllText(profile).Contains("\"" + key + "\" = \"" + valid + "\""),
                    product.Name + " repairs a bad saved value before validation and prints the saved profile");
            }
            string photoIni = Path.Combine(root, "PhotoCollage.ini");
            string text;
            int collision = InvokeMainAndCapture(typeof(PhotoCollage), new[] {
                "--ini", photoIni, "--output-file", Path.Combine(root, "same.png"),
                "--log-file", Path.Combine(root, "same.png"), "--show-config" }, out text);
            Check(collision == 1, "PhotoCollage prevents the log from corrupting the output image");

            var spec = new AIProjects.Dependencies.ManagedIniFileSpec {
                FilePath = Path.Combine(root, "transaction.ini"), SectionName = "Settings",
                DefaultContents = "[Settings]\nCols=5\n"
            };
            string error;
            bool saved = AIProjects.Dependencies.ManagedIniFile.SaveSectionBatch(spec,
                new Dictionary<string, string> { { "Cols", "0" } },
                delegate(IDictionary<string, string> prospective) {
                    if (prospective["Cols"] == "0") throw new ArgumentException("Rejected fixture");
                }, out error);
            Check(!saved && !File.Exists(spec.FilePath), "prospective INI validation rejects a new file before creating it");
            File.WriteAllText(spec.FilePath, "[Settings]\nCols=8\nUnknown=bad\n");
            string before = File.ReadAllText(spec.FilePath);
            saved = AIProjects.Dependencies.ManagedIniFile.SaveSectionBatch(spec,
                new Dictionary<string, string> { { "Cols", "2" } },
                delegate(IDictionary<string, string> prospective) {
                    if (prospective.ContainsKey("Unknown")) throw new ArgumentException("Concurrent invalid field");
                }, out error);
            Check(!saved && File.ReadAllText(spec.FilePath) == before,
                "INI validation sees fresh stored fields and leaves rejected updates intact");
        }
        finally { Directory.Delete(root, true); }
    }

    static void TestConfigurationTrayEditing()
    {
        string temporary = Path.GetFullPath(Path.GetTempPath());
        string name = "AIProjects-TrayEditor-" + Guid.NewGuid().ToString("N");
        string root = Path.GetFullPath(Path.Combine(temporary, name));
        Directory.CreateDirectory(root);
        try
        {
            foreach (Type product in new[] { typeof(PhotoCollage), typeof(TaskSchedulerMigration) })
            {
                string ini = Path.Combine(root, product.Name + ".ini");
                var parsed = InvokePrivate(product, "ParseCommandLine", new object[] { new[] { "--tray", "--ini", ini } });
                Check((bool)parsed.GetType().GetField("Tray").GetValue(parsed), product.Name + " recognizes the configuration-only tray mode");
                CheckThrows<ArgumentException>(delegate {
                    InvokePrivate(product, "ParseCommandLine", new object[] { new[] { "--ini", "--tray" } });
                }, product.Name + " does not swallow --tray as a missing INI argument");
                string directOption = product == typeof(PhotoCollage) ? "--cols" : "--what-if";
                string[] mixed = product == typeof(PhotoCollage)
                    ? new[] { "--tray", directOption, "3" } : new[] { "--tray", directOption };
                CheckThrows<ArgumentException>(delegate {
                    InvokePrivate(product, "ParseCommandLine", new object[] { mixed });
                }, product.Name + " rejects mixing the tray with job arguments");
                var spec = (ManagedConfigurationTraySpec)InvokePrivate(product, "BuildConfigurationTraySpec", new object[] { ini });
                var editor = new ManagedConfigurationEditor(spec);
                Check(!File.Exists(ini), product.Name + " opening an editor model does not create a profile or run a job");
                string key = product == typeof(PhotoCollage) ? "Cols" : "WhatIf";
                string otherKey = product == typeof(PhotoCollage) ? "MaxImages" : "Confirm";
                string first = product == typeof(PhotoCollage) ? "3" : "1";
                string second = product == typeof(PhotoCollage) ? "4" : "0";
                string external = product == typeof(PhotoCollage) ? "8" : "0";
                var edited = editor.Values;
                edited[key] = first;
                editor.Save(edited);
                Check(File.Exists(ini) && spec.ReadSettings()[key] == first,
                    product.Name + " tray save uses the real validated profile writer");
                var externalSpec = new ManagedIniFileSpec { FilePath = ini, SectionName = "Settings" };
                string error;
                Check(ManagedIniFile.SaveSectionBatch(externalSpec,
                    new Dictionary<string, string> { { otherKey, external } }, out error), "external profile edit fixture");
                edited = editor.Values;
                edited[key] = second;
                editor.Save(edited);
                Check(spec.ReadSettings()[otherKey] == external && editor.Values[otherKey] == external,
                    product.Name + " tray preserves and reloads unrelated concurrent edits");
                byte[] before = File.ReadAllBytes(ini);
                edited = editor.Values;
                edited[key] = "invalid";
                CheckThrows<ArgumentException>(delegate { editor.Save(edited); }, product.Name + " tray rejects invalid typed values");
                Check(before.SequenceEqual(File.ReadAllBytes(ini)) && editor.Values[key] == second,
                    product.Name + " rejected edits preserve disk and editor state");
                edited = editor.Values;
                edited[key] = first;
                using (var reader = new FileStream(ini, FileMode.Open, FileAccess.Read, FileShare.Read))
                {
                    CheckThrows<IOException>(delegate { editor.Save(edited); }, product.Name + " tray surfaces replacement failures");
                }
                Check(before.SequenceEqual(File.ReadAllBytes(ini)) && editor.Values[key] == second,
                    product.Name + " failed persistence does not claim the new value was saved");
                editor.Save(edited);
                Check(spec.ReadSettings()[key] == first, product.Name + " retry succeeds after the file lock is released");

                File.WriteAllText(ini, "; preserve this comment\r\n[Settings]\r\n" + key + "=invalid\r\n" + otherKey + "=invalid\r\n");
                editor = new ManagedConfigurationEditor(spec);
                Check(editor.Values[key] == "invalid" && editor.Values[otherKey] == "invalid",
                    product.Name + " invalid profiles remain editable before validation");
                edited = editor.Values;
                edited[key] = first;
                edited[otherKey] = external;
                editor.Save(edited);
                Check(spec.ReadSettings()[key] == first && spec.ReadSettings()[otherKey] == external &&
                    File.ReadAllText(ini).Contains("; preserve this comment"),
                    product.Name + " tray can repair multiple invalid fields in one preserved-comment batch");
                string output;
                Check(InvokeMainAndCapture(product, new[] { "--ini", ini, "--show-config" }, out output) == 0,
                    product.Name + " CLI accepts the tray-saved profile");
            }
        }
        finally
        {
            if (!String.Equals(root, Path.GetFullPath(Path.Combine(temporary, name)), StringComparison.OrdinalIgnoreCase))
                throw new InvalidOperationException("Unexpected fixture cleanup path.");
            Directory.Delete(root, true);
        }
    }

    sealed class FixtureConfigurationStartupPlatform : IManagedConfigurationStartupPlatform, IManagedConfigurationStartupOwnedShortcutQuery
    {
        readonly object mutationGate = new object();
        public bool LaunchExists;
        public bool ExactLaunch;
        public bool RejectEnable;
        public bool RejectPersistence;
        public int FailRemovals;
        public string QueryError;
        public int Queries;
        public int Commits;
        public ManagedStartupShortcutSpec LastShortcut;
        public Action<bool> BeforeMutation;
        public Action BeforeScope;
        public readonly List<string> Order = new List<string>();

        public bool IsInstalled(ManagedStartupShortcutSpec spec, out string error)
        {
            ++Queries;
            LastShortcut = spec;
            error = QueryError;
            return String.IsNullOrEmpty(error) && LaunchExists && ExactLaunch;
        }

        public bool HasOwnedShortcut(ManagedStartupShortcutSpec spec, out string error)
        {
            ++Queries;
            LastShortcut = spec;
            error = QueryError;
            return String.IsNullOrEmpty(error) && LaunchExists;
        }

        public bool Commit(ManagedStartupShortcutSpec spec, bool desired, Func<IDisposable> acquireScope,
            ManagedStartupPersistenceSnapshot capture, ManagedStartupPersistenceMutation persist,
            ManagedStartupPersistenceMutation restore, out string error)
        {
            ++Commits;
            LastShortcut = spec;
            lock (mutationGate)
            {
                try
                {
                    if (BeforeScope != null) BeforeScope();
                    // Exercise the adapter's real INI transaction and the
                    // production commit algorithm. Only shortcut I/O is fake.
                    using (acquireScope())
                    {
                        bool previous;
                        if (!capture(out previous, out error)) return false;
                        bool installed = IsInstalled(spec, out error);
                        if (!String.IsNullOrEmpty(error)) return false;
                        return ManagedStartupShortcut.CommitObservedCoupledState(desired, previous, installed,
                            delegate(bool state, out string mutationError)
                            {
                                Order.Add("shortcut=" + state);
                                if (BeforeMutation != null) BeforeMutation(state);
                                if (state && RejectEnable) { mutationError = "fixture installation prohibited"; return false; }
                                if (!state && FailRemovals > 0)
                                {
                                    --FailRemovals;
                                    LaunchExists = false; ExactLaunch = false;
                                    mutationError = "fixture removal failed after changing launch state";
                                    return false;
                                }
                                LaunchExists = state; ExactLaunch = state;
                                mutationError = null;
                                return true;
                            },
                            delegate(out string persistenceError)
                            {
                                Order.Add("persist");
                                if (RejectPersistence) { persistenceError = "fixture persistence rejected"; return false; }
                                return persist(out persistenceError);
                            },
                            delegate(out string restoreError)
                            {
                                Order.Add("restore");
                                return restore(out restoreError);
                            }, out error);
                    }
                }
                catch (Exception ex) { error = ex.Message; return false; }
            }
        }
    }

    static void TestResidentStartupTransactions()
    {
        InvokePrivate(typeof(DNSAutoUpdate), "InitializeProfile", new object[] { null });
        string temporary = Path.GetFullPath(Path.GetTempPath()).TrimEnd(Path.DirectorySeparatorChar);
        string root = Path.GetFullPath(Path.Combine(temporary, "AIProjects-ResidentStartup-" + Guid.NewGuid().ToString("N")));
        if (!String.Equals(Path.GetDirectoryName(root), temporary, StringComparison.OrdinalIgnoreCase))
            throw new IOException("Resident fixture must stay inside its temporary parent.");
        Directory.CreateDirectory(root);
        var previousFactory = ManagedConfigurationStartup.PlatformFactory;
        try
        {
            foreach (Type product in new[] { typeof(DNSAutoUpdate) })
            {
                var profile = (ManagedIniFileSpec)product.GetField("iniFile", BindingFlags.NonPublic | BindingFlags.Static).GetValue(null);
                string oldPath = profile.FilePath;
                string ini = Path.Combine(root, product.Name + ".ini");
                profile.FilePath = ini;
                var platform = new FixtureConfigurationStartupPlatform();
                ManagedConfigurationStartup.PlatformFactory = delegate { return platform; };
                Func<IDictionary<string, string>, bool> save = delegate(IDictionary<string, string> changes)
                {
                    object[] args = new object[] { changes, null };
                    return (bool)InvokePrivate(product, "PersistSettingsAtomically", args);
                };
                string key = "SleepSeconds", first = "60", second = "90";
                try
                {
                    File.WriteAllText(ini, "; keep exact bytes and omitted defaults\r\n[Settings]\r\nRunAtStartup = true\r\n" +
                        key + " = " + first + "\r\n", Encoding.Unicode);
                    byte[] original = File.ReadAllBytes(ini);
                    platform.LaunchExists = true; platform.ExactLaunch = true; platform.FailRemovals = 1;
                    platform.BeforeMutation = delegate(bool desired)
                    {
                        CheckStartupScope(ini, true, product.Name + " holds INI lock during shortcut mutation and rollback");
                    };
                    Check(!save(new Dictionary<string, string> { { "RunAtStartup", "false" }, { key, second } }) &&
                        original.SequenceEqual(File.ReadAllBytes(ini)) && platform.LaunchExists,
                        product.Name + " removal failure restores exact UTF-16 bytes and the previous launch");
                    platform.BeforeMutation = null;
                    CheckStartupScopeReleased(ini, product.Name + " failed transaction releases its INI scope");

                    File.Delete(ini);
                    platform.RejectEnable = true; platform.LaunchExists = false; platform.ExactLaunch = false;
                    Check(!save(new Dictionary<string, string> { { "RunAtStartup", "true" }, { key, second } }) && !File.Exists(ini),
                        product.Name + " denied enable does not create a default INI during validation or capture");
                    platform.RejectEnable = false; platform.FailRemovals = 1;
                    Check(!save(new Dictionary<string, string> { { "RunAtStartup", "false" }, { key, second } }) && !File.Exists(ini),
                        product.Name + " failed disable restores the original absence of a profile");
                    CheckStartupScopeReleased(ini, product.Name + " missing-file rollback releases its INI scope");

                    Check(save(new Dictionary<string, string> { { "RunAtStartup", "yes" }, { key, second } }) &&
                        ManagedIniFile.LoadSection(profile, false)["RunAtStartup"] == "true" && platform.LaunchExists,
                        product.Name + " shared adapter retains canonical product booleans and commits the complete batch");
                    platform.RejectEnable = true; platform.LaunchExists = false; platform.ExactLaunch = false;
                    Check(save(new Dictionary<string, string> { { "RunAtStartup", "false" } }) && !platform.LaunchExists,
                        product.Name + " disabling a missing shortcut never attempts installation");

                    int commits = platform.Commits;
                    Check(save(new Dictionary<string, string> { { key, first } }) && platform.Commits == commits &&
                        ManagedIniFile.LoadSection(profile, false)[key] == first,
                        product.Name + " ordinary settings use the same adapter without touching Startup");
                    {
                        // Simulate a cooperating writer finishing before the
                        // Startup transaction acquires its INI scope.
                        byte[] latest = Encoding.UTF8.GetBytes("; changed while waiting\n[Settings]\n" + key + "=invalid\n");
                        platform.BeforeScope = delegate { File.WriteAllBytes(ini, latest); };
                        Check(!save(new Dictionary<string, string> { { "RunAtStartup", "false" } }) &&
                            latest.SequenceEqual(File.ReadAllBytes(ini)),
                            product.Name + " validates the latest profile inside the transaction before mutation");
                        platform.BeforeScope = null;
                    }
                    File.WriteAllText(ini, "[Settings]\nRunAtStartup=false\n");
                    platform.LaunchExists = true; platform.ExactLaunch = true;
                    platform.BeforeScope = delegate { File.WriteAllText(ini, "[Settings]\nRunAtStartup=true\n"); };
                    bool rejectedStale = false;
                    try
                    {
                        object result = InvokePrivate(product, "ReconcileStartup", new object[0]);
                        rejectedStale = result is bool && !(bool)result;
                    }
                    catch (IOException) { rejectedStale = true; }
                    Check(rejectedStale && platform.LaunchExists &&
                        ManagedIniFile.LoadSection(profile, false)["RunAtStartup"] == "true",
                        product.Name + " reload refuses a stale Startup preference after acquiring the INI lock");
                    platform.BeforeScope = null;
                    File.WriteAllText(ini, "[Settings]\nRunAtStartup=false\n");
                    InvokePrivate(product, "ReconcileStartup", new object[0]);
                    Check(!platform.LaunchExists, product.Name + " reload applies the current saved Startup preference");

                    File.WriteAllText(ini, "; retain invalid original on failure\r\n[Settings]\r\nRunAtStartup=broken\r\n" + key + "=invalid\r\n", Encoding.Unicode);
                    byte[] invalidOriginal = File.ReadAllBytes(ini);
                    platform.RejectEnable = false; platform.LaunchExists = true; platform.ExactLaunch = true;
                    int beforeInvalid = platform.Commits;
                    Check(!save(new Dictionary<string, string> { { key, first } }) && platform.Commits == beforeInvalid &&
                        invalidOriginal.SequenceEqual(File.ReadAllBytes(ini)),
                        product.Name + " an incomplete repair leaves the invalid profile untouched");
                    platform.FailRemovals = 1;
                    Check(!save(new Dictionary<string, string> { { "RunAtStartup", "false" }, { key, first } }) &&
                        invalidOriginal.SequenceEqual(File.ReadAllBytes(ini)) && platform.LaunchExists,
                        product.Name + " failed repair restores exact invalid bytes and the observed launch state");
                    Check(save(new Dictionary<string, string> { { "RunAtStartup", "true" }, { key, second } }) &&
                        ManagedIniFile.LoadSection(profile, false)["RunAtStartup"] == "true" &&
                        ManagedIniFile.LoadSection(profile, false)[key] == second && platform.LaunchExists,
                        product.Name + " a complete batch repairs invalid Startup and ordinary saved values together");
                    Check(save(new Dictionary<string, string> { { "RunAtStartup", "false" } }) && !platform.LaunchExists,
                        product.Name + " repaired profile supports normal later Startup changes");
                    Check(!Directory.GetFiles(root, ".AIProjects-*.tmp").Any(), product.Name + " transaction leaves no staging files");
                }
                finally
                {
                    profile.FilePath = oldPath;
                }
            }

            var local = new ManagedIniFileSpec { FilePath = Path.Combine(root, "local.ini"), SectionName = "Settings" };
            var adapter = new ManagedConfigurationStartup(local, new ManagedStartupShortcutSpec(),
                delegate { return ManagedIniFile.LoadSection(local, false); },
                delegate(IDictionary<string, string> changes)
                {
                    CheckStartupScope(local.FilePath, true, "ordinary configuration publication retains the validation lock");
                    string error;
                    if (!ManagedIniFile.SaveSectionBatch(local, changes, out error)) throw new IOException(error);
                },
                delegate(IDictionary<string, string> changes)
                {
                    CheckStartupScope(local.FilePath, true, "ordinary configuration validation holds the INI lock");
                });
            adapter.Save(new Dictionary<string, string> { { "Value", "saved" } });
            CheckStartupScopeReleased(local.FilePath, "ordinary configuration releases its INI scope after publication");
        }
        finally
        {
            ManagedConfigurationStartup.PlatformFactory = previousFactory;
            if (!String.Equals(Path.GetDirectoryName(Path.GetFullPath(root)), temporary, StringComparison.OrdinalIgnoreCase))
                throw new IOException("Unexpected resident fixture cleanup path.");
            Directory.Delete(root, true);
        }
    }

    static void TestDnsPassiveConfiguration()
    {
        string temporary = Path.GetFullPath(Path.GetTempPath()).TrimEnd(Path.DirectorySeparatorChar);
        string root = Path.GetFullPath(Path.Combine(temporary, "AIProjects-DnsPassive-" + Guid.NewGuid().ToString("N")));
        if (!String.Equals(Path.GetDirectoryName(root), temporary, StringComparison.OrdinalIgnoreCase))
            throw new IOException("Passive DNS fixture must stay inside its temporary parent.");
        Directory.CreateDirectory(root);
        var profile = (ManagedIniFileSpec)typeof(DNSAutoUpdate).GetField("iniFile", BindingFlags.NonPublic | BindingFlags.Static).GetValue(null);
        string oldPath = profile.FilePath;
        var oldLog = profile.Log;
        string ini = Path.Combine(root, "passive.ini");
        var previousFactory = ManagedConfigurationStartup.PlatformFactory;
        int factories = 0;
        profile.FilePath = ini;
        profile.Log = null;
        ManagedConfigurationStartup.PlatformFactory = delegate
        {
            ++factories;
            throw new InvalidOperationException("Passive DNS configuration must not construct a Startup platform.");
        };
        try
        {
            foreach (string preference in new[] { "true", "false" })
            {
                File.WriteAllText(ini, "; keep launch preference\r\n[Settings]\r\nRunAtStartup=" + preference + "\r\nSleepSeconds=60\r\n");
                object command = InvokePrivate(typeof(DNSAutoUpdate), "ParseCommandLine", new object[] {
                    new[] { "--configure-only", "--sleep-seconds", "90" }
                });
                Check((int)InvokePrivate(typeof(DNSAutoUpdate), "RunApplication", new[] { command }) == 0 && factories == 0 &&
                    ManagedIniFile.LoadSection(profile, false)["RunAtStartup"] == preference &&
                    ManagedIniFile.LoadSection(profile, false)["SleepSeconds"] == "90" &&
                    File.ReadAllText(ini).Contains("; keep launch preference"),
                    "DNS passive edit preserves saved Startup without constructing/querying/reconciling a platform");
            }
            File.Delete(ini);
            object fresh = InvokePrivate(typeof(DNSAutoUpdate), "ParseCommandLine", new object[] {
                new[] { "--configure-only", "--sleep-seconds", "120" }
            });
            Check((int)InvokePrivate(typeof(DNSAutoUpdate), "RunApplication", new[] { fresh }) == 0 && factories == 0 &&
                ManagedIniFile.LoadSection(profile, false)["RunAtStartup"] == "false",
                "DNS first passive profile uses its inert default without legacy Startup discovery");
            foreach (string[] args in new[] {
                new[] { "--configure-only", "--startup" },
                new[] { "--no-startup", "--configure-only" },
                new[] { "--configure-only", "--set", "Settings.RunAtStartup=true" },
                new[] { "--configure-only", "--run-at-startup", "true" }
            })
            {
                byte[] original = File.ReadAllBytes(ini);
                CheckThrows<ArgumentException>(delegate {
                    InvokePrivate(typeof(DNSAutoUpdate), "ParseCommandLine", new object[] { args });
                }, "DNS passive parser rejects every explicit Startup setting surface");
                Check(original.SequenceEqual(File.ReadAllBytes(ini)) && factories == 0,
                    "rejected DNS passive Startup combinations preserve profile and never construct a platform");
            }
            File.WriteAllText(ini, "; preserve invalid original\r\n[Settings]\r\nRunAtStartup=true\r\nSleepSeconds=broken\r\n", Encoding.Unicode);
            byte[] invalidOriginal = File.ReadAllBytes(ini);
            object rejected = InvokePrivate(typeof(DNSAutoUpdate), "ParseCommandLine", new object[] {
                new[] { "--configure-only", "--zone-name", "example.local" }
            });
            CheckThrows<IOException>(delegate {
                InvokePrivate(typeof(DNSAutoUpdate), "RunApplication", new[] { rejected });
            }, "DNS passive prospective validation rejects an incomplete repair");
            Check(invalidOriginal.SequenceEqual(File.ReadAllBytes(ini)) && factories == 0,
                "failed DNS passive validation retains exact original bytes without Startup access");
            object repair = InvokePrivate(typeof(DNSAutoUpdate), "ParseCommandLine", new object[] {
                new[] { "--configure-only", "--sleep-seconds", "180" }
            });
            Check((int)InvokePrivate(typeof(DNSAutoUpdate), "RunApplication", new[] { repair }) == 0 &&
                ManagedIniFile.LoadSection(profile, false)["SleepSeconds"] == "180" && factories == 0,
                "DNS passive replacement repairs a bad saved value before prospective validation");
            File.Delete(ini);
            object invalidNew = InvokePrivate(typeof(DNSAutoUpdate), "ParseCommandLine", new object[] {
                new[] { "--configure-only", "--enabled", "--apply", "--managed-record-name", "app" }
            });
            CheckThrows<IOException>(delegate {
                InvokePrivate(typeof(DNSAutoUpdate), "RunApplication", new[] { invalidNew });
            }, "DNS passive apply configuration still requires its existing explicit DNS allowlist");
            Check(!File.Exists(ini) && factories == 0,
                "invalid DNS passive new-file batch creates no defaults and performs no Startup operation");
        }
        finally
        {
            ManagedConfigurationStartup.PlatformFactory = previousFactory;
            profile.FilePath = oldPath;
            profile.Log = oldLog;
            if (!String.Equals(Path.GetDirectoryName(Path.GetFullPath(root)), temporary, StringComparison.OrdinalIgnoreCase))
                throw new IOException("Refusing passive fixture cleanup outside its temporary parent.");
            Directory.Delete(root, true);
        }
    }

    static void TestDnsSelectedProfiles()
    {
        string temporary = Path.GetFullPath(Path.GetTempPath()).TrimEnd(Path.DirectorySeparatorChar);
        string root = Path.GetFullPath(Path.Combine(temporary, "AIProjects-DnsProfiles-" + Guid.NewGuid().ToString("N")));
        if (!String.Equals(Path.GetDirectoryName(root), temporary, StringComparison.OrdinalIgnoreCase))
            throw new IOException("Selected DNS fixtures must stay inside their temporary parent.");
        Directory.CreateDirectory(root);
        string[] fieldNames = { "iniPath", "profileIdentity", "startupShortcut", "iniFile" };
        var fields = fieldNames.Select(name => typeof(DNSAutoUpdate).GetField(name, BindingFlags.NonPublic | BindingFlags.Static)).ToArray();
        object[] previous = fields.Select(field => field.GetValue(null)).ToArray();
        var previousFactory = ManagedConfigurationStartup.PlatformFactory;
        string oldDirectory = Directory.GetCurrentDirectory();
        int platforms = 0;
        ManagedConfigurationStartup.PlatformFactory = delegate
        {
            ++platforms;
            throw new InvalidOperationException("Passive profile commands must not construct Startup.");
        };
        try
        {
            string first = Path.Combine(root, "first profile 亚洲.ini");
            string second = Path.Combine(root, "second.ini");
            string output;
            Check(InvokeMainAndCapture(typeof(DNSAutoUpdate), new[] { "--ini", first, "--show-config" }, out output) == 0 &&
                !File.Exists(first) && output.Contains("Configuration: " + first) && output.Contains("RunAtStartup = false") && platforms == 0,
                "DNS selected missing-profile inspection prints defaults without writes or Startup");
            Check(InvokeMainAndCapture(typeof(DNSAutoUpdate), new[] { "--ini=" + first, "--print-config" }, out output) == 0 &&
                !File.Exists(first) && output.Contains("SleepSeconds = 20") && platforms == 0,
                "DNS inline INI and print-config aliases share the read-only selected profile");
            Check(InvokeMainAndCapture(typeof(DNSAutoUpdate), new[] { "--ini", first, "--configure-only", "--sleep-seconds", "90", "--show-config" }, out output) == 0 &&
                File.ReadAllText(first).Contains("\"SleepSeconds\" = \"90\"") && output.Contains("SleepSeconds = 90") && platforms == 0,
                "DNS combined save/show prints the validated committed selected profile");
            byte[] original = File.ReadAllBytes(first);
            Check(InvokeMainAndCapture(typeof(DNSAutoUpdate), new[] { "--ini", first, "--show-config", "--sleep-seconds", "120" }, out output) != 0 &&
                original.SequenceEqual(File.ReadAllBytes(first)) && platforms == 0,
                "DNS inspection rejects implicit saving without configure-only");
            foreach (string supplied in new[] { "", root, root + Path.DirectorySeparatorChar })
                Check(InvokeMainAndCapture(typeof(DNSAutoUpdate), new[] { "--ini", supplied, "--show-config" }, out output) != 0 && platforms == 0,
                    "DNS rejects explicit empty or directory INI selection before mutation");
            Directory.SetCurrentDirectory(root);
            Check(InvokeMainAndCapture(typeof(DNSAutoUpdate), new[] { "--ini", "relative.ini", "--show-config" }, out output) == 0 &&
                output.Contains("Configuration: " + Path.Combine(root, "relative.ini")) && !File.Exists(Path.Combine(root, "relative.ini")),
                "DNS explicit relative INI selection follows the working-directory rule");
            Directory.SetCurrentDirectory(oldDirectory);

            File.WriteAllText(second, "[Settings]\r\nRunAtStartup=true\r\nSleepSeconds=broken\r\n", Encoding.Unicode);
            byte[] invalidSecond = File.ReadAllBytes(second);
            Check(InvokeMainAndCapture(typeof(DNSAutoUpdate), new[] { "--ini", second, "--show-config" }, out output) != 0 &&
                invalidSecond.SequenceEqual(File.ReadAllBytes(second)) && platforms == 0,
                "DNS invalid selected-profile inspection reports an error without repairing or publishing defaults");
            Check(InvokeMainAndCapture(typeof(DNSAutoUpdate), new[] { "--ini", second, "--configure-only", "--sleep-seconds", "180", "--print-config" }, out output) == 0 &&
                output.Contains("SleepSeconds = 180") && output.Contains("RunAtStartup = true") && platforms == 0,
                "DNS selected save/show repairs the supplied field and prints preserved Startup from the committed profile");

            InvokePrivate(typeof(DNSAutoUpdate), "InitializeProfile", new object[] { first });
            string[] firstNames = new[] { "ProfileMutexName", "ReloadEventName", "ExitEventName", "RunNowEventName" }
                .Select(name => (string)InvokePrivate(typeof(DNSAutoUpdate), name, new object[0])).ToArray();
            var firstShortcut = (ManagedStartupShortcutSpec)fields[2].GetValue(null);
            Check(firstShortcut.IdentityPath == first && firstShortcut.Arguments == "--ini " + ManagedConfigurationStartup.QuoteArgument(first) &&
                String.IsNullOrEmpty(firstShortcut.LegacyFileName),
                "DNS custom Startup carries the exact quoted profile and cannot adopt the default legacy shortcut");
            Check(((ManagedIniFileSpec)fields[3].GetValue(null)).FilePath == first,
                "DNS selected INI publication and runtime profile identify the same file");
            InvokePrivate(typeof(DNSAutoUpdate), "InitializeProfile", new object[] { second });
            string[] secondNames = new[] { "ProfileMutexName", "ReloadEventName", "ExitEventName", "RunNowEventName" }
                .Select(name => (string)InvokePrivate(typeof(DNSAutoUpdate), name, new object[0])).ToArray();
            Check(firstNames.Zip(secondNames, (one, two) => one != two).All(different => different),
                "DNS resident mutex, reload, exit and run-now names are isolated between selected profiles");
            InvokePrivate(typeof(DNSAutoUpdate), "InitializeProfile", new object[] { null });
            var defaultShortcut = (ManagedStartupShortcutSpec)fields[2].GetValue(null);
            Check(defaultShortcut.Arguments == "" && !String.IsNullOrEmpty(defaultShortcut.LegacyFileName),
                "DNS default sidecar keeps the legacy empty-argument Startup adoption behavior");
            foreach (string option in new[] { "--once", "--reload", "--run-now", "--exit", "--startup" })
                Check(InvokeMainAndCapture(typeof(DNSAutoUpdate), new[] { "--ini", first, "--show-config", option }, out output) != 0 &&
                    original.SequenceEqual(File.ReadAllBytes(first)) && platforms == 0,
                    "DNS inspection rejects operational/Startup actions before creating controls or changing profile bytes");
            object savedSpec = fields[3].GetValue(null);
            Check(InvokeMainAndCapture(typeof(DNSAutoUpdate), new[] { "--help", "--ini", "" }, out output) == 0 &&
                Object.ReferenceEquals(savedSpec, fields[3].GetValue(null)) && platforms == 0,
                "DNS help short-circuits invalid profile arguments before selected-spec initialization");
            Check(InvokeMainAndCapture(typeof(DNSAutoUpdate), new[] { "--version", "--ini", root }, out output) == 0 &&
                Object.ReferenceEquals(savedSpec, fields[3].GetValue(null)) && platforms == 0,
                "DNS version leaves selected-profile specs and Startup untouched");
        }
        finally
        {
            Directory.SetCurrentDirectory(oldDirectory);
            ManagedConfigurationStartup.PlatformFactory = previousFactory;
            for (int index = 0; index < fields.Length; ++index) fields[index].SetValue(null, previous[index]);
            if (!String.Equals(Path.GetDirectoryName(Path.GetFullPath(root)), temporary, StringComparison.OrdinalIgnoreCase))
                throw new IOException("Refusing selected fixture cleanup outside its temporary parent.");
            Directory.Delete(root, true);
        }
    }

    static void TestConfigurationStartupIntegration()
    {
        string temporary = Path.GetFullPath(Path.GetTempPath()).TrimEnd(Path.DirectorySeparatorChar, Path.AltDirectorySeparatorChar);
        string root = Path.GetFullPath(Path.Combine(temporary, "AIProjects-StartupProfiles-" + Guid.NewGuid().ToString("N")));
        if (!String.Equals(Path.GetDirectoryName(root), temporary, StringComparison.OrdinalIgnoreCase))
            throw new IOException("Startup fixture must stay inside its temporary parent.");
        var previousFactory = ManagedConfigurationStartup.PlatformFactory;
        Directory.CreateDirectory(root);
        try
        {
            Check(ManagedConfigurationStartup.QuoteArgument("") == "\"\"", "Startup quoting preserves an empty argument");
            Check(ManagedConfigurationStartup.QuoteArgument("a\"b") == "\"a\\\"b\"", "Startup quoting escapes an embedded quote");
            Check(ManagedConfigurationStartup.QuoteArgument(@"C:\Profiles\") == "\"C:\\Profiles\\\\\"",
                "Startup quoting doubles a trailing backslash before the closing quote");
            CheckThrows<ArgumentException>(delegate { ManagedConfigurationStartup.QuoteArgument("bad\r\nargument"); },
                "Startup quoting rejects injected line breaks");

            foreach (Type product in new[] { typeof(PhotoCollage), typeof(TaskSchedulerMigration) })
            {
                var platform = new FixtureConfigurationStartupPlatform();
                int factories = 0;
                ManagedConfigurationStartup.PlatformFactory = delegate { ++factories; return platform; };
                string ini = Path.Combine(root, product.Name + " profile \u00e9.ini");
                string key = product == typeof(PhotoCollage) ? "Cols" : "WhatIf";
                string first = product == typeof(PhotoCollage) ? "3" : "0";
                string second = product == typeof(PhotoCollage) ? "4" : "1";
                string output;
                Check(InvokeMainAndCapture(product, new[] { "--help", "--startup", "--ini", ini }, out output) == 0 &&
                    !File.Exists(ini) && factories == 0, product.Name + " help ignores Startup without constructing a platform or profile");
                Check(InvokeMainAndCapture(product, new[] { "--version", "--no-startup" }, out output) == 0 && factories == 0,
                    product.Name + " version cannot perform Startup operations");
                Check(InvokeMainAndCapture(product, new[] { "--ini", ini, "--show-config" }, out output) == 0 &&
                    output.Contains("RunAtStartup = 0") && !File.Exists(ini) && factories == 0,
                    product.Name + " missing-profile inspection shows disabled Startup without creating it");
                foreach (string[] rejected in new[] {
                    new[] { "--ini", ini, "--configure-only", "--startup" },
                    new[] { "--ini", ini, "--configure-only", "--no-startup" },
                    new[] { "--ini", ini, "--configure-only", "--set", "Settings.RunAtStartup=1" },
                    new[] { "--ini", "--startup" },
                    new[] { "--set", "--no-startup" }
                })
                    Check(InvokeMainAndCapture(product, rejected, out output) != 0 && !File.Exists(ini) && factories == 0,
                        product.Name + " rejects unsafe or incomplete Startup/offline option combination");

                platform.RejectEnable = true;
                Check(InvokeMainAndCapture(product, new[] { "--ini", ini, "--startup" }, out output) != 0 &&
                    !File.Exists(ini) && !platform.LaunchExists &&
                    platform.Order.SequenceEqual(new[] { "shortcut=True", "shortcut=False" }),
                    product.Name + " failed installation neither creates an INI nor reaches utility work");
                platform.RejectEnable = false;
                platform.Order.Clear();
                bool checkedHeldScope = false;
                platform.BeforeMutation = delegate(bool desired)
                {
                    if (desired && !checkedHeldScope)
                    {
                        checkedHeldScope = true;
                        CheckStartupScope(ini, true, product.Name + " shortcut mutation retains the INI transaction lock");
                    }
                };

                // Required job inputs stay empty: even a Main fall-through
                // regression reaches usage, never real Task Scheduler/image work.
                if (product == typeof(TaskSchedulerMigration))
                {
                    Check(InvokeMainAndCapture(product, new[] { "--ini", ini, "--startup", "--set", key + "=" + first }, out output) != 0 &&
                        !platform.LaunchExists && !File.Exists(ini),
                        product.Name + " rejects non-Startup --set combined with --startup");
                    Check(InvokeMainAndCapture(product, new[] { "--ini", ini, "--tray", "--startup", "--set", key + "=" + first }, out output) != 0 &&
                        !platform.LaunchExists && !File.Exists(ini),
                        product.Name + " rejects non-Startup --set combined with --tray --startup");
                    Check(InvokeMainAndCapture(product, new[] { "--ini", ini, "--startup" }, out output) == 0 &&
                        output.Contains("Saved Startup configuration") && platform.LaunchExists && platform.ExactLaunch,
                        product.Name + " Startup CLI persists Startup and returns before its job path");
                    Check(InvokeMainAndCapture(product, new[] { "--ini", ini, "--configure-only", "--set", key + "=" + first }, out output) == 0,
                        product.Name + " configure-only persists non-Startup settings separately");
                }
                else
                {
                    Check(InvokeMainAndCapture(product, new[] { "--ini", ini, "--startup", "--set", key + "=" + first }, out output) == 0 &&
                        output.Contains("Saved Startup configuration") && platform.LaunchExists && platform.ExactLaunch,
                        product.Name + " Startup CLI persists a complete batch and returns before its job path");
                }
                platform.BeforeMutation = null;
                Check(checkedHeldScope, product.Name + " enable transaction reached the injected shortcut mutation");
                var spec = (ManagedConfigurationTraySpec)InvokePrivate(product, "BuildConfigurationTraySpec", new object[] { ini });
                Check(spec.ReadSettings()[ManagedConfigurationStartup.Key] == "1" && spec.ReadSettings()[key] == first,
                    product.Name + " CLI and tray share normalized saved preferences");
                string executable = Path.GetFullPath(product.Assembly.Location);
                var shortcut = platform.LastShortcut;
                Check(shortcut.ExecutablePath == executable && shortcut.WorkingDirectory == Path.GetDirectoryName(executable) &&
                    shortcut.IdentityPath == Path.GetFullPath(ini) &&
                    shortcut.Arguments == "--tray --ini \"" + Path.GetFullPath(ini) + "\"" &&
                    shortcut.LegacyFileName == null && shortcut.LegacyFileNames == null,
                    product.Name + " Startup launches only the tray with the exact spaced Unicode profile and no job arguments");
                Check(!Directory.Exists(Path.Combine(root, "TaskSchedulerMigrationBackup")) &&
                    !File.Exists(Path.Combine(root, "PhotoCollage.log")), product.Name + " Startup CLI creates no utility-job output");

                int beforeCommits = platform.Commits, beforeQueries = platform.Queries;
                byte[] before = File.ReadAllBytes(ini);
                Check(InvokeMainAndCapture(product, new[] { "--ini", ini, "--show-config" }, out output) == 0 &&
                    output.Contains("RunAtStartup = 1") && before.SequenceEqual(File.ReadAllBytes(ini)) &&
                    platform.Commits == beforeCommits && platform.Queries == beforeQueries,
                    product.Name + " profile inspection preserves both INI bytes and Startup state");
                Check(InvokeMainAndCapture(product, new[] { "--ini", ini, "--configure-only", "--set", key + "=" + second }, out output) == 0 &&
                    spec.ReadSettings()[ManagedConfigurationStartup.Key] == "1" && platform.Commits == beforeCommits && platform.Queries == beforeQueries,
                    product.Name + " ordinary configure-only edits preserve Startup without querying or mutating it");
                var editor = new ManagedConfigurationEditor(spec);
                var edited = editor.Values;
                edited[ManagedConfigurationStartup.Key] = "off";
                editor.Save(edited);
                Check(!platform.LaunchExists && editor.Values[ManagedConfigurationStartup.Key] == "0" &&
                    spec.ReadSettings()[ManagedConfigurationStartup.Key] == "0", product.Name + " tray editor shares CLI Startup boolean normalization and persistence");
                Check(InvokeMainAndCapture(product, new[] { "--ini", ini, "--show-config" }, out output) == 0 && output.Contains("RunAtStartup = 0"),
                    product.Name + " CLI prints the tray-saved disabled preference");

                platform.QueryError = "fixture Startup query unavailable";
                before = File.ReadAllBytes(ini);
                var unknown = spec.Startup.ReadState();
                Check(unknown.Error == platform.QueryError, product.Name + " Startup inspection distinguishes unknown from disabled");
                CheckThrows<IOException>(delegate { spec.Startup.Reconcile(); }, product.Name + " reconciliation reports an unavailable Startup query");
                CheckThrows<IOException>(delegate { spec.SaveSettings(new Dictionary<string, string> { { ManagedConfigurationStartup.Key, "1" } }); },
                    product.Name + " Startup write refuses an unknown launch state");
                Check(before.SequenceEqual(File.ReadAllBytes(ini)) && !platform.LaunchExists,
                    product.Name + " failed query preserves original INI and launch state");
                platform.QueryError = null;
                CheckStartupScopeReleased(ini, product.Name + " query failure disposes the INI scope");

                platform.RejectPersistence = true;
                platform.Order.Clear();
                CheckThrows<IOException>(delegate { spec.SaveSettings(new Dictionary<string, string> { { ManagedConfigurationStartup.Key, "1" } }); },
                    product.Name + " reports an enable transaction's persistence failure");
                Check(!platform.LaunchExists && before.SequenceEqual(File.ReadAllBytes(ini)) &&
                    platform.Order.SequenceEqual(new[] { "shortcut=True", "persist", "shortcut=False" }),
                    product.Name + " failed enable rolls the launch path back without changing INI bytes");
                platform.RejectPersistence = false;

                File.WriteAllText(ini, "; exact UTF-16 \u03a9\r\n[Settings]\r\nRunAtStartup = 1\r\n" + key + "=" + first + "\r\n", Encoding.Unicode);
                before = File.ReadAllBytes(ini);
                platform.LaunchExists = true; platform.ExactLaunch = true; platform.FailRemovals = 1;
                bool sawPersistedDisable = false;
                platform.BeforeMutation = delegate(bool desired)
                {
                    if (!desired) sawPersistedDisable = spec.ReadSettings()[ManagedConfigurationStartup.Key] == "0";
                };
                platform.Order.Clear();
                CheckThrows<IOException>(delegate { spec.SaveSettings(new Dictionary<string, string> {
                    { ManagedConfigurationStartup.Key, "0" }, { key, second }
                }); }, product.Name + " reports a partial shortcut removal failure");
                Check(sawPersistedDisable && platform.LaunchExists && platform.ExactLaunch && before.SequenceEqual(File.ReadAllBytes(ini)) &&
                    platform.Order.SequenceEqual(new[] { "persist", "shortcut=False", "shortcut=True", "restore" }),
                    product.Name + " disable rollback restores exact encoding, comments and all edited values after persistence");
                platform.BeforeMutation = null;
                CheckStartupScopeReleased(ini, product.Name + " rollback releases the INI scope");

                File.Delete(ini);
                platform.LaunchExists = false; platform.ExactLaunch = false; platform.FailRemovals = 1;
                platform.Order.Clear();
                CheckThrows<IOException>(delegate { spec.SaveSettings(new Dictionary<string, string> {
                    { ManagedConfigurationStartup.Key, "0" }, { key, first }
                }); }, product.Name + " missing-profile disable failure invokes exact rollback");
                Check(!File.Exists(ini) && !platform.LaunchExists &&
                    platform.Order.SequenceEqual(new[] { "persist", "shortcut=False", "restore", "shortcut=False" }),
                    product.Name + " rollback removes a newly created INI instead of materializing old defaults");

                File.WriteAllText(ini, "; invalid preference must be repairable\n[Settings]\nRunAtStartup=broken\n", Encoding.Unicode);
                before = File.ReadAllBytes(ini);
                platform.LaunchExists = true; platform.ExactLaunch = true; platform.FailRemovals = 1;
                editor = new ManagedConfigurationEditor(spec);
                edited = editor.Values;
                Check(edited[ManagedConfigurationStartup.Key] == "broken", product.Name + " editor retains a malformed Startup value for repair");
                edited[ManagedConfigurationStartup.Key] = "no";
                CheckThrows<IOException>(delegate { editor.Save(edited); }, product.Name + " invalid preference repair can report a platform failure");
                Check(before.SequenceEqual(File.ReadAllBytes(ini)) && platform.LaunchExists && editor.Values[ManagedConfigurationStartup.Key] == "broken",
                    product.Name + " failed repair restores the exact invalid profile and leaves editor state intact");
                editor.Save(edited);
                Check(spec.ReadSettings()[ManagedConfigurationStartup.Key] == "0" && !platform.LaunchExists,
                    product.Name + " retry repairs an invalid Startup preference through the same tray writer");

                File.WriteAllText(ini, "[Settings]\nRunAtStartup=1\n");
                platform.LaunchExists = false; platform.ExactLaunch = false; platform.RejectEnable = true;
                platform.Order.Clear();
                Check(InvokeMainAndCapture(product, new[] { "--ini", ini, "--no-startup" }, out output) == 0 &&
                    spec.ReadSettings()[ManagedConfigurationStartup.Key] == "0" && !platform.LaunchExists &&
                    platform.Order.SequenceEqual(new[] { "persist", "shortcut=False" }),
                    product.Name + " disabling an absent link never attempts prohibited installation of an old enabled preference");
                platform.RejectEnable = false;

                platform.LaunchExists = true; platform.ExactLaunch = false;
                platform.Order.Clear();
                before = File.ReadAllBytes(ini);
                spec.Startup.Reconcile();
                Check(!platform.LaunchExists && before.SequenceEqual(File.ReadAllBytes(ini)) && platform.Order.Contains("shortcut=False"),
                    product.Name + " disabled reconciliation removes stale owned launch arguments despite IsInstalled=false");
                int beforeDisabledNoOp = platform.Commits;
                spec.Startup.Reconcile();
                Check(platform.Commits == beforeDisabledNoOp,
                    product.Name + " disabled reconciliation is a no-op when no owned shortcut exists");
                File.WriteAllText(ini, "[Settings]\nRunAtStartup=yes\n");
                platform.LaunchExists = true; platform.ExactLaunch = false;
                spec.Startup.Reconcile();
                Check(platform.ExactLaunch && spec.ReadSettings()[ManagedConfigurationStartup.Key] == "yes",
                    product.Name + " enabled reconciliation repairs stale launch metadata without rewriting the INI");
                int committed = platform.Commits;
                spec.Startup.Reconcile();
                Check(platform.Commits == committed, product.Name + " exact enabled Startup reconciliation is a no-op");
            }
        }
        finally
        {
            ManagedConfigurationStartup.PlatformFactory = previousFactory;
            if (!String.Equals(Path.GetDirectoryName(Path.GetFullPath(root)), temporary, StringComparison.OrdinalIgnoreCase))
                throw new IOException("Refusing Startup fixture cleanup outside its temporary parent.");
            Directory.Delete(root, true);
        }
    }

    static void CheckStartupScopeReleased(string ini, string name)
    {
        CheckStartupScope(ini, false, name);
    }

    static void CheckStartupScope(string ini, bool expectHeld, string name)
    {
        Exception error = null;
        var contender = new Thread(new ThreadStart(delegate
        {
            try
            {
                using (ManagedIniFile.BeginTransaction(new ManagedIniFileSpec {
                    FilePath = ini, SectionName = "Settings", MutationWaitMilliseconds = 100
                })) { }
            }
            catch (Exception ex) { error = ex; }
        }));
        contender.IsBackground = true;
        contender.Start();
        Check(contender.Join(1500) && (expectHeld ? error is TimeoutException : error == null), name);
    }

    static void TestPhotoCollageAtomicOutput(string repositoryRoot)
    {
        string informationalOutput;
        int helpResult = InvokeMainAndCapture(
            typeof(PhotoCollage),
            new[] { "--help", "--definitely-invalid" },
            out informationalOutput);
        Check(
            helpResult == 0 && informationalOutput.Contains("Usage:"),
            "PhotoCollage help short-circuits invalid companion arguments");
        int versionResult = InvokeMainAndCapture(
            typeof(PhotoCollage),
            new[] { "--version", "--definitely-invalid" },
            out informationalOutput);
        Check(
            versionResult == 0 && informationalOutput.Contains("PhotoCollage"),
            "PhotoCollage version short-circuits invalid companion arguments");

        string root = Path.Combine(
            Path.GetTempPath(),
            "AIProjects-LegacyUtilitiesTests-" + Guid.NewGuid().ToString("N"));
        Directory.CreateDirectory(root);
        try
        {
            string corrupt = Path.Combine(root, "000-corrupt.png");
            string first = Path.Combine(root, "first.png");
            string second = Path.Combine(root, "second.png");
            File.WriteAllText(corrupt, "not an image");
            using (var bitmap = new Bitmap(8, 6))
            {
                bitmap.SetPixel(0, 0, Color.Red);
                bitmap.Save(first);
                bitmap.SetPixel(0, 0, Color.Blue);
                bitmap.Save(second);
            }

            string profile = Path.Combine(root, "PhotoCollage.ini");
            string profileOutput = Path.Combine(root, "profile-collage.png");
            int configureResult = InvokeMainAndCapture(
                typeof(PhotoCollage),
                new[]
                {
                    "--ini", profile,
                    "--set", "Settings.InputFolder=.",
                    "--set", "Settings.OutputFile=profile-collage.png",
                    "--set", "Settings.Cols=2",
                    "--set", "Settings.MaxImages=2",
                    "--set", "Settings.LogFile=profile.log",
                    "--configure-only"
                },
                out informationalOutput);
            Check(
                configureResult == 0 && File.Exists(profile) &&
                informationalOutput.Contains("Configuration is valid:"),
                "PhotoCollage creates and validates a shared managed INI profile without rendering");

            object profileOptions = InvokePrivate(
                typeof(PhotoCollage),
                "ParseArgs",
                new object[] { new[] { "--ini", profile } });
            Check(
                (string)GetField(profileOptions, "InputFolder") == Path.GetFullPath(root) &&
                (string)GetField(profileOptions, "OutputFile") == profileOutput &&
                (int)GetField(profileOptions, "Cols") == 2 &&
                (int)GetField(profileOptions, "MaxImages") == 2 &&
                (string)GetField(profileOptions, "LogFile") == Path.Combine(root, "profile.log"),
                "PhotoCollage resolves persistent profile paths relative to the profile directory");

            object oneRunOptions = InvokePrivate(
                typeof(PhotoCollage),
                "ParseArgs",
                new object[]
                {
                    new[] { "--ini", profile, "--cols", "3", "--log-file", "one-run.log" }
                });
            Check(
                (int)GetField(oneRunOptions, "Cols") == 3 &&
                (string)GetField(oneRunOptions, "LogFile") == Path.Combine(
                    Environment.CurrentDirectory,
                    "one-run.log") &&
                File.ReadAllText(profile).Contains("\"Cols\" = \"2\""),
                "PhotoCollage one-run switches override but do not mutate the persistent profile");

            int showResult = InvokeMainAndCapture(
                typeof(PhotoCollage),
                new[] { "--ini", profile, "--show-config" },
                out informationalOutput);
            Check(
                showResult == 0 && informationalOutput.Contains(profileOutput) &&
                informationalOutput.Contains("Cols = 2"),
                "PhotoCollage can inspect the effective profile without rendering");

            int unsafeSetResult = InvokeMainAndCapture(
                typeof(PhotoCollage),
                new[] { "--ini", profile, "--set", "Settings.Cols=3" },
                out informationalOutput);
            Check(
                unsafeSetResult == 1 && informationalOutput.Contains("requires --configure-only"),
                "PhotoCollage rejects persistent configuration commands that could also render");

            string profileBeforeInvalidUpdate = File.ReadAllText(profile);
            int invalidProfileResult = InvokeMainAndCapture(
                typeof(PhotoCollage),
                new[]
                {
                    "--ini", profile,
                    "--set", "Settings.OutputFile=not-an-image.txt",
                    "--configure-only"
                },
                out informationalOutput);
            Check(
                invalidProfileResult == 1 &&
                informationalOutput.Contains("Unsupported output extension") &&
                File.ReadAllText(profile) == profileBeforeInvalidUpdate,
                "PhotoCollage validates a complete persistent profile before saving an update");

            int directConfigureResult = InvokeMainAndCapture(
                typeof(PhotoCollage),
                new[] { "--ini", profile, "--input-folder", root, "--configure-only" },
                out informationalOutput);
            Check(
                directConfigureResult == 1 && informationalOutput.Contains("persistent --set values"),
                "PhotoCollage keeps one-run image options separate from persistent configuration");

            Type optionsType = typeof(PhotoCollage).GetNestedType(
                "Options",
                BindingFlags.NonPublic);
            object options = Activator.CreateInstance(optionsType, true);
            SetField(options, "InputFolder", root);
            string output = Path.Combine(root, "collage.png");
            SetField(options, "OutputFile", output);
            SetField(options, "Cols", 2);
            SetField(options, "MaxImages", 2);
            SetField(options, "JpegQuality", 80L);
            SetField(options, "MaxCanvasMegapixels", 10L);
            SetField(options, "LogFile", Path.Combine(root, "test.log"));

            InvokePrivate(typeof(PhotoCollage), "Run", new[] { options });
            using (Image image = Image.FromFile(output))
                Check(image.Width == 16 && image.Height == 6, "PhotoCollage writes the expected canvas");
            Check(
                File.ReadAllText(Path.Combine(root, "test.log")).Contains(
                    "Skipped unreadable image"),
                "PhotoCollage skips a corrupt supported-extension file and continues");

            File.WriteAllText(output, "old output");
            InvokePrivate(typeof(PhotoCollage), "Run", new[] { options });
            using (Image image = Image.FromFile(output))
                Check(image.Width == 16 && image.Height == 6, "PhotoCollage atomically replaces an existing output");

            bool temporaryFileLeftBehind = Directory
                .EnumerateFiles(root, ".*.tmp", SearchOption.TopDirectoryOnly)
                .Any();
            Check(!temporaryFileLeftBehind, "PhotoCollage removes temporary output files");

            string source = File.ReadAllText(Path.Combine(
                repositoryRoot,
                "dependencies",
                "PhotoCollage",
                "photo_collage_app.cs"));
            Check(
                source.Contains("ManagedLogFile.AppendLine(") &&
                !source.Contains("File.AppendAllText("),
                "PhotoCollage delegates sidecar logging to the shared managed logger");
            string buildSource = File.ReadAllText(Path.Combine(
                repositoryRoot,
                "legacy",
                "PhotoCollage",
                "BuildPhotoCollage.cmd"));
            Check(
                source.Contains("ManagedIniFile.LoadSection(iniFile, false)") &&
                source.Contains("ManagedIniFile.SaveSectionBatch(iniFile,") &&
                source.Contains("--set requires --configure-only") &&
                buildSource.Contains("dependencies\\managed_ini.cs"),
                "PhotoCollage profile configuration uses the shared managed INI implementation");
        }
        finally
        {
            try
            {
                Directory.Delete(root, true);
            }
            catch
            {
            }
        }
    }

    static void TestTaskXmlHardening(string repositoryRoot)
    {
        CheckThrows<System.Xml.XmlException>(
            delegate
            {
                InvokePrivate(
                    typeof(TaskSchedulerMigration),
                    "LoadTaskXml",
                    new object[] { "<!DOCTYPE Task [<!ENTITY x SYSTEM \"file:///missing\">]><Task>&x;</Task>" });
            },
            "TaskSchedulerMigration rejects task XML DTDs");

        string path = Path.Combine(
            repositoryRoot,
            "dependencies",
            "TaskSchedulerMigration",
            "task_scheduler_migration_app.cs");
        string source = File.ReadAllText(path);
        Check(
            source.Contains("taskCollection.Item(i)") &&
            source.Contains("folderCollection.Item(i)") &&
            source.Contains("ReleaseComObject(taskCollection)") &&
            source.Contains("ReleaseComObject(folderCollection)"),
            "TaskSchedulerMigration releases COM collections and avoids COM foreach enumerators");
        Check(
            source.Contains("foreach (object folder in folders)") &&
            !source.Contains("ReleaseComObject(taskRef.Folder)"),
            "TaskSchedulerMigration releases each retained task folder once");
        Check(
            source.Contains("Task folders/items that could not be enumerated") &&
            source.Contains("enumerationFailures == 0"),
            "TaskSchedulerMigration reports partial enumeration as a nonzero result");
    }

    static void TestManagedTrayTooltip()
    {
        Check(
            AIProjects.Dependencies.ManagedTrayBaseline.NormalizeTooltip(
                new string('x', 80), "fallback").Length == 63,
            "shared managed tray tooltip enforces the WinForms length limit at runtime");
        Check(
            AIProjects.Dependencies.ManagedTrayBaseline.NormalizeTooltip("\0 state", "Product") == "state" &&
            AIProjects.Dependencies.ManagedTrayBaseline.NormalizeTooltip("\0", " Product ") == "Product",
            "shared managed tooltip sanitizes embedded NULs and trims its fallback");
        Check(
            AIProjects.Dependencies.ManagedTrayBaseline.NormalizeTooltip(
                new string('x', 62) + "\uD83D\uDE00", "Product") == new string('x', 62),
            "shared managed tooltip truncation preserves complete Unicode pairs");
    }

    static void TestAlwaysUiAccessSource(string repositoryRoot)
    {
        string path = Path.Combine(
            repositoryRoot,
            "legacy",
            "WindhawkMods",
            "local@always-uiaccess.wh.cpp");
        string source = File.ReadAllText(path);
        Check(
            source.Contains("bytesRead != sizeof(*request)") &&
            source.Contains("ValidateUIAccessRequest(request.get(), &response)") &&
            source.Contains("RequestEnvironmentIsValid(request)"),
            "Always UIAccess validates the complete pipe request");
        Check(
            source.Contains("Requested path does not match the target process image.") &&
            source.Contains("Target process is not a child of the requesting process."),
            "Always UIAccess binds token patches to the real child image");
        Check(
            source.Contains("windowsDirectoryBuffer.resize(windowsDirectoryLength)") &&
            !source.Contains("WCHAR windowsDirectory[MAX_PATH]"),
            "Always UIAccess native System32 validation supports long Windows paths");
        Check(
            source.Contains("CopyEnvironmentToRequest(") &&
            source.Contains("pCreateEnvironmentBlock(&cleanEnv, token, FALSE)") &&
            source.Contains("callerElevated"),
            "Always UIAccess forwards elevated caller environments and isolates non-elevated callers with a clean user environment");
        Check(
            source.Contains("PipeReadWithStop(") &&
            source.Contains("PipeWriteWithStop(") &&
            source.Contains("CancelIoEx(pipe, overlapped)"),
            "Always UIAccess uses cancellable overlapped pipe I/O");
        Check(
            source.Contains("CloseDuplicatedHandleInClient(") &&
            source.Contains("response.processHandle"),
            "Always UIAccess cleans up duplicated client handles on failed delivery");
        Check(
            source.Contains("BrokerCanPreserveCreateProcessRequest(") &&
            source.Contains("actualCreationFlags |= CREATE_SUSPENDED") &&
            source.Contains("ResumeThread(lpProcessInformation->hThread)"),
            "Always UIAccess preserves unsupported CreateProcess semantics through suspended in-process creation");
        Check(
            source.Contains("WaitForSingleObject(g_pipeThread, 5000)") &&
            source.Contains("WaitForSingleObject(g_autoTopmostThread, 5000)") &&
            source.Contains("GET_MODULE_HANDLE_EX_FLAG_PIN"),
            "Always UIAccess drains worker threads before unload");
    }

    static void TestDnsSafetyDefaults(string repositoryRoot)
    {
        var defaults = (IDictionary)InvokePrivate(
            typeof(DNSAutoUpdate),
            "DefaultSettingValues",
            new object[0]);
        Check(
            defaults["Enabled"].ToString() == "false" &&
            defaults["WhatIf"].ToString() == "true" &&
            defaults["NoRootRecord"].ToString() == "true",
            "DNS first-run defaults are inert and do not implicitly own the zone root");

        object options = InvokePrivate(
            typeof(DNSAutoUpdate),
            "OptionsFromValues",
            new object[] { defaults });
        var managed = ((IEnumerable)InvokePrivate(
            typeof(DNSAutoUpdate),
            "BuildManagedRecordNames",
            new[] { options })).Cast<object>().ToArray();
        Check(
            managed.Length == 0,
            "DNS disabled default profile has no implicit managed owner names");

        string source = File.ReadAllText(Path.Combine(
            repositoryRoot,
            "dependencies",
            "DNSAutoUpdate",
            "dns_auto_update_app.cs"));
        Check(
            source.Contains("ManagedLogFile.AppendLine(") &&
            !source.Contains("RotateLogIfNeeded(") &&
            !source.Contains("File.AppendAllText("),
            "DNSAutoUpdate delegates locked rotation and append to the shared managed logger");

        CheckDnsIpNormalization("192.168.1.10", true, "192.168.1.10");
        CheckDnsIpNormalization("192.168.1", false, "");
        CheckDnsIpNormalization("0xC0A80101", false, "");
        CheckDnsIpNormalization("224.0.0.1", false, "");
        CheckDnsIpNormalization("127.0.0.1", false, "");
    }

    static void CheckDnsIpNormalization(string input, bool expected, string normalized)
    {
        object[] invocation = { input, null };
        bool actual = (bool)InvokePrivate(
            typeof(DNSAutoUpdate),
            "TryNormalizeUsableIPv4",
            invocation);
        Check(
            actual == expected && (invocation[1] ?? "").ToString() == normalized,
            "DNS IPv4 validation is strict for " + input);
    }

    static void TestManagedStartupShortcutLifecycle(string repositoryRoot)
    {
        // Retain the shared policy guard previously grouped with ASUS app
        // checks; it is independent of every retired donor entry point.
        string startupSource = File.ReadAllText(Path.Combine(repositoryRoot, "dependencies", "managed_startup_shortcut.cs"));
        Check(!startupSource.Contains("HKEY_CURRENT_USER") && !startupSource.Contains("TaskScheduler") &&
            startupSource.Contains("Environment.SpecialFolder.Startup"),
            "shared managed Startup lifecycle uses only the per-user Startup folder");
        var enableOrder = new List<string>();
        string coupledError;
        bool enabled = AIProjects.Dependencies.ManagedStartupShortcut
            .ExecuteCrashConsistentCoupledState(
                true,
                false,
                delegate(bool state, out string mutationError)
                {
                    mutationError = null;
                    enableOrder.Add("shortcut=" + state.ToString());
                    return true;
                },
                delegate(out string persistenceError)
                {
                    persistenceError = null;
                    enableOrder.Add("persist");
                    return true;
                },
                delegate(out string restoreError)
                {
                    restoreError = null;
                    enableOrder.Add("restore");
                    return true;
                },
                out coupledError);
        Check(
            enabled && String.IsNullOrEmpty(coupledError) &&
            enableOrder.SequenceEqual(new[] { "shortcut=True", "persist" }),
            "shared Startup/INI transaction installs before persisting enabled state");

        var disableOrder = new List<string>();
        bool disabled = AIProjects.Dependencies.ManagedStartupShortcut
            .ExecuteCrashConsistentCoupledState(
                false,
                true,
                delegate(bool state, out string mutationError)
                {
                    mutationError = null;
                    disableOrder.Add("shortcut=" + state.ToString());
                    return true;
                },
                delegate(out string persistenceError)
                {
                    persistenceError = null;
                    disableOrder.Add("persist");
                    return true;
                },
                delegate(out string restoreError)
                {
                    restoreError = null;
                    disableOrder.Add("restore");
                    return true;
                },
                out coupledError);
        Check(
            disabled && String.IsNullOrEmpty(coupledError) &&
            disableOrder.SequenceEqual(new[] { "persist", "shortcut=False" }),
            "shared Startup/INI transaction persists disabled state before removing its launch path");

        var enableFailureOrder = new List<string>();
        bool rejectedEnable = AIProjects.Dependencies.ManagedStartupShortcut
            .ExecuteCrashConsistentCoupledState(
                true,
                false,
                delegate(bool state, out string mutationError)
                {
                    mutationError = null;
                    enableFailureOrder.Add("shortcut=" + state.ToString());
                    return true;
                },
                delegate(out string persistenceError)
                {
                    persistenceError = "injected persistence failure";
                    enableFailureOrder.Add("persist");
                    return false;
                },
                delegate(out string restoreError)
                {
                    restoreError = null;
                    enableFailureOrder.Add("restore");
                    return true;
                },
                out coupledError);
        Check(
            !rejectedEnable && !String.IsNullOrEmpty(coupledError) &&
            enableFailureOrder.SequenceEqual(
                new[] { "shortcut=True", "persist", "shortcut=False" }),
            "shared Startup/INI transaction rolls back an enabled shortcut after an atomic INI failure");

        var disableFailureOrder = new List<string>();
        bool rejectedDisable = AIProjects.Dependencies.ManagedStartupShortcut
            .ExecuteCrashConsistentCoupledState(
                false,
                true,
                delegate(bool state, out string mutationError)
                {
                    disableFailureOrder.Add("shortcut=" + state.ToString());
                    if (!state)
                    {
                        mutationError = "injected shortcut failure";
                        return false;
                    }
                    mutationError = null;
                    return true;
                },
                delegate(out string persistenceError)
                {
                    persistenceError = null;
                    disableFailureOrder.Add("persist");
                    return true;
                },
                delegate(out string restoreError)
                {
                    restoreError = null;
                    disableFailureOrder.Add("restore");
                    return true;
                },
                out coupledError);
        Check(
            !rejectedDisable && !String.IsNullOrEmpty(coupledError) &&
            disableFailureOrder.SequenceEqual(
                new[] { "persist", "shortcut=False", "shortcut=True", "restore" }),
            "shared Startup/INI transaction recreates the launch path before restoring enabled configuration");

        Check(
            AIProjects.Dependencies.ManagedConfigurationStartup.NormalizeValue("enable") == "1" &&
            AIProjects.Dependencies.ManagedConfigurationStartup.NormalizeValue("enabled") == "1" &&
            AIProjects.Dependencies.ManagedConfigurationStartup.NormalizeValue("disable") == "0" &&
            AIProjects.Dependencies.ManagedConfigurationStartup.NormalizeValue("disabled") == "0",
            "ManagedConfigurationStartup.NormalizeValue accepts enable/enabled and disable/disabled");

        var alreadyInstalledOrder = new List<string>();
        bool enabledWhenAlreadyInstalled = AIProjects.Dependencies.ManagedStartupShortcut
            .CommitObservedCoupledState(
                true,
                false,
                true,
                delegate(bool state, out string mutationError)
                {
                    alreadyInstalledOrder.Add("shortcut=" + state.ToString());
                    mutationError = null;
                    return true;
                },
                delegate(out string persistenceError)
                {
                    alreadyInstalledOrder.Add("persist");
                    persistenceError = null;
                    return true;
                },
                delegate(out string restoreError)
                {
                    alreadyInstalledOrder.Add("restore");
                    restoreError = null;
                    return true;
                },
                out coupledError);
        Check(
            enabledWhenAlreadyInstalled && String.IsNullOrEmpty(coupledError) &&
            alreadyInstalledOrder.SequenceEqual(new[] { "shortcut=True", "persist" }),
            "CommitObservedCoupledState skips redundant pre-reconciliation delete when desired and installed are both true");

        if (!allowStartupIntegration)
        {
            Console.WriteLine("skip - real Startup-folder integration (explicit --allow-startup-integration only); injected transaction tests remain enabled");
            return;
        }
        string unique = "AIProjectsManagedStartupTest-" + Guid.NewGuid().ToString("N");
        string executable = Assembly.GetExecutingAssembly().Location;
        var spec = new AIProjects.Dependencies.ManagedStartupShortcutSpec
        {
            ProductName = unique,
            ExecutablePath = executable,
            WorkingDirectory = Path.GetDirectoryName(executable),
            Arguments = "--managed-startup-test",
            IdentityPath = Path.Combine(Path.GetTempPath(), unique + ".ini"),
            LegacyFileName = unique + "-legacy.lnk"
        };

        bool previous;
        string error;
        try
        {
            bool persistenceObservedInstalled = false;
            bool installed = AIProjects.Dependencies.ManagedStartupShortcut.CommitIniCoupledState(
                spec,
                true,
                delegate(out bool configuredStartup, out string snapshotError)
                {
                    configuredStartup = false;
                    snapshotError = null;
                    return true;
                },
                delegate(out string persistenceError)
                {
                    persistenceError = null;
                    persistenceObservedInstalled =
                        AIProjects.Dependencies.ManagedStartupShortcut.IsInstalled(spec);
                    return true;
                },
                delegate(out string restoreError)
                {
                    restoreError = null;
                    return true;
                },
                out error);
            Check(
                installed && persistenceObservedInstalled &&
                AIProjects.Dependencies.ManagedStartupShortcut.IsInstalled(spec),
                "shared managed Startup/INI transaction holds the profile lock and installs exact launch metadata first");

            var migratedSpec = new AIProjects.Dependencies.ManagedStartupShortcutSpec
            {
                ProductName = spec.ProductName,
                ExecutablePath = spec.ExecutablePath,
                WorkingDirectory = spec.WorkingDirectory,
                Arguments = "",
                IdentityPath = spec.IdentityPath,
                LegacyFileName = spec.LegacyFileName
            };
            string migrationQueryError;
            Check(
                !AIProjects.Dependencies.ManagedStartupShortcut.IsInstalled(migratedSpec) &&
                AIProjects.Dependencies.ManagedStartupShortcut.HasOwnedTarget(
                    migratedSpec,
                    out migrationQueryError) &&
                String.IsNullOrEmpty(migrationQueryError),
                "shared managed Startup migration recognizes an owned target with stale arguments");

            var foreignSpec = new AIProjects.Dependencies.ManagedStartupShortcutSpec
            {
                ProductName = spec.ProductName,
                ExecutablePath = Path.Combine(Environment.SystemDirectory, "cmd.exe"),
                WorkingDirectory = Environment.SystemDirectory,
                Arguments = "",
                IdentityPath = spec.IdentityPath,
                LegacyFileName = spec.LegacyFileName
            };
            bool foreignPrevious;
            string foreignError;
            bool replaced = AIProjects.Dependencies.ManagedStartupShortcut.SetDesiredState(
                foreignSpec,
                true,
                out foreignPrevious,
                out foreignError);
            Check(
                !replaced &&
                !String.IsNullOrEmpty(foreignError) &&
                AIProjects.Dependencies.ManagedStartupShortcut.IsInstalled(spec),
                "shared managed Startup shortcut refuses a same-name foreign target");

            var otherIdentitySpec = new AIProjects.Dependencies.ManagedStartupShortcutSpec
            {
                ProductName = unique + "-other",
                ExecutablePath = executable,
                WorkingDirectory = Path.GetDirectoryName(executable),
                Arguments = "",
                IdentityPath = Path.Combine(Path.GetTempPath(), unique + "-other.ini")
            };
            using (AIProjects.Dependencies.ManagedStartupShortcutMutationLock wrongLock =
                AIProjects.Dependencies.ManagedStartupShortcut.AcquireMutationLock(spec))
            {
                string wrongLockError;
                bool usedWrongLock = AIProjects.Dependencies.ManagedStartupShortcut.SetDesiredStateUnderLock(
                    otherIdentitySpec,
                    true,
                    wrongLock,
                    out wrongLockError);
                Check(
                    !usedWrongLock &&
                    !String.IsNullOrEmpty(wrongLockError) &&
                    !AIProjects.Dependencies.ManagedStartupShortcut.IsInstalled(otherIdentitySpec),
                    "shared managed Startup shortcut rejects a lock from another profile");
            }

            bool removed = AIProjects.Dependencies.ManagedStartupShortcut.SetDesiredState(
                spec,
                false,
                out previous,
                out error);
            Check(
                removed && previous &&
                !AIProjects.Dependencies.ManagedStartupShortcut.IsInstalled(spec),
                "shared managed Startup shortcut removes its owned entry");
        }
        finally
        {
            AIProjects.Dependencies.ManagedStartupShortcut.SetDesiredState(
                spec,
                false,
                out previous,
                out error);
        }
    }

    static void TestManagedIniLifecycle()
    {
        string root = Path.Combine(
            Path.GetTempPath(),
            "AIProjectsManagedIniTest-" + Guid.NewGuid().ToString("N"));
        Directory.CreateDirectory(root);
        string path = Path.Combine(root, "settings.ini");
        var spec = new AIProjects.Dependencies.ManagedIniFileSpec
        {
            FilePath = path,
            SectionName = "Options",
            DefaultContents =
                "[Options]" + Environment.NewLine +
                "; preserve this comment" + Environment.NewLine +
                "Value=old" + Environment.NewLine +
                "Value=stale" + Environment.NewLine +
                "Other=keep" + Environment.NewLine
        };
        try
        {
            AIProjects.Dependencies.ManagedIniFile.EnsureExists(spec);
            Dictionary<string, string> initial =
                AIProjects.Dependencies.ManagedIniFile.LoadSection(spec);
            Check(
                initial["Value"] == "stale" && initial["Other"] == "keep",
                "shared managed INI loader reads the effective section values");

            string error;
            bool saved = AIProjects.Dependencies.ManagedIniFile.SaveSectionBatch(
                spec,
                new Dictionary<string, string>(StringComparer.OrdinalIgnoreCase)
                {
                    { "Value", "new" },
                    { "Added", "yes" }
                },
                out error);
            Dictionary<string, string> updated =
                AIProjects.Dependencies.ManagedIniFile.LoadSection(spec);
            string text = File.ReadAllText(path);
            Check(
                saved && updated["Value"] == "new" && updated["Added"] == "yes" &&
                text.Contains("; preserve this comment") &&
                text.Split(new[] { "\"Value\" =" }, StringSplitOptions.None).Length == 2,
                "shared managed INI batch preserves comments and removes duplicate keys atomically");

            Exception concurrentFailure = null;
            Thread writer = new Thread(new ThreadStart(delegate
            {
                try
                {
                    for (int i = 0; i < 50; ++i)
                    {
                        string concurrentError;
                        if (!AIProjects.Dependencies.ManagedIniFile.SaveSectionBatch(
                            spec,
                            new Dictionary<string, string>
                            {
                                { "Concurrent", i.ToString() }
                            },
                            out concurrentError))
                            throw new IOException(concurrentError);
                    }
                }
                catch (Exception ex)
                {
                    concurrentFailure = ex;
                }
            }));
            writer.Start();
            try
            {
                for (int i = 0; i < 50; ++i)
                    AIProjects.Dependencies.ManagedIniFile.LoadSection(spec);
            }
            catch (Exception ex)
            {
                concurrentFailure = ex;
            }
            writer.Join();
            Check(
                concurrentFailure == null,
                "shared managed INI serializes readers with atomic replacement");

            string beforeInvalid = File.ReadAllText(path);
            bool invalidUnicodeSaved = AIProjects.Dependencies.ManagedIniFile.SaveSectionBatch(
                spec,
                new Dictionary<string, string> { { "Unicode", "\uD800" } },
                out error);
            Check(
                !invalidUnicodeSaved && !String.IsNullOrEmpty(error) &&
                    File.ReadAllText(path) == beforeInvalid,
                "shared managed INI rejects invalid Unicode without replacing existing settings");
            bool invalidSaved = AIProjects.Dependencies.ManagedIniFile.SaveSectionBatch(
                spec,
                new Dictionary<string, string> { { "Bad=Key", "value" } },
                out error);
            Check(
                !invalidSaved && File.ReadAllText(path) == beforeInvalid,
                "shared managed INI rejects an invalid batch before mutation");

            bool paddedSaved = AIProjects.Dependencies.ManagedIniFile.SaveSectionBatch(
                spec,
                new Dictionary<string, string> { { " Padded", "value" } },
                out error);
            bool commentSaved = AIProjects.Dependencies.ManagedIniFile.SaveSectionBatch(
                spec,
                new Dictionary<string, string> { { ";Comment", "value" } },
                out error);
            Check(
                !paddedSaved && !commentSaved && File.ReadAllText(path) == beforeInvalid,
                "shared managed INI rejects keys that cannot round-trip");

            File.AppendAllText(path, "broken target line" + Environment.NewLine);
            string malformed = File.ReadAllText(path);
            bool repairedSilently = AIProjects.Dependencies.ManagedIniFile.SaveSectionBatch(
                spec,
                new Dictionary<string, string> { { "Added", "again" } },
                out error);
            Check(
                !repairedSilently && File.ReadAllText(path) == malformed,
                "shared managed INI refuses to mutate a malformed target section");

            File.WriteAllText(path, beforeInvalid);
            spec.MaximumBytes = 1024;
            bool oversizedSaved = AIProjects.Dependencies.ManagedIniFile.SaveSectionBatch(
                spec,
                new Dictionary<string, string> { { "Large", new string('x', 2048) } },
                out error);
            Check(
                !oversizedSaved && File.ReadAllText(path) == beforeInvalid,
                "shared managed INI rejects a resulting file over its byte limit");

            byte[] invalidPrefix = Encoding.ASCII.GetBytes("[Options]\r\nValue=");
            byte[] invalidUtf8 = new byte[invalidPrefix.Length + 2];
            Buffer.BlockCopy(invalidPrefix, 0, invalidUtf8, 0, invalidPrefix.Length);
            invalidUtf8[invalidPrefix.Length] = 0xC3;
            invalidUtf8[invalidPrefix.Length + 1] = 0x28;
            File.WriteAllBytes(path, invalidUtf8);
            Check(
                AIProjects.Dependencies.ManagedIniFile.LoadSection(spec)["Value"] ==
                    Encoding.Default.GetString(new byte[] { 0xC3, 0x28 }),
                "shared managed INI falls back to Encoding.Default for BOM-less non-UTF-8 bytes");
            byte[] bomInvalidUtf8 = new byte[3 + invalidUtf8.Length];
            bomInvalidUtf8[0] = 0xEF;
            bomInvalidUtf8[1] = 0xBB;
            bomInvalidUtf8[2] = 0xBF;
            Buffer.BlockCopy(invalidUtf8, 0, bomInvalidUtf8, 3, invalidUtf8.Length);
            File.WriteAllBytes(path, bomInvalidUtf8);
            CheckThrows<DecoderFallbackException>(
                delegate { AIProjects.Dependencies.ManagedIniFile.LoadSection(spec); },
                "shared managed INI rejects malformed UTF-8 BOM bytes instead of replacing bytes");

            string invalidDefaultPath = Path.Combine(root, "invalid-default.ini");
            var invalidDefaultSpec = new AIProjects.Dependencies.ManagedIniFileSpec
            {
                FilePath = invalidDefaultPath,
                SectionName = " Options ",
                DefaultContents = "[ Options ]" + Environment.NewLine + "Value=x"
            };
            CheckThrows<ArgumentException>(
                delegate { AIProjects.Dependencies.ManagedIniFile.EnsureExists(invalidDefaultSpec); },
                "shared managed INI rejects a non-canonical section specification");
            Check(
                !File.Exists(invalidDefaultPath),
                "invalid managed INI specifications have no filesystem side effect");
            invalidDefaultSpec.SectionName = "Options";
            invalidDefaultSpec.DefaultContents = "[Options]\r\nValue=\uD800";
            CheckThrows<EncoderFallbackException>(
                delegate { AIProjects.Dependencies.ManagedIniFile.EnsureExists(invalidDefaultSpec); },
                "shared managed INI rejects default text that cannot be encoded losslessly");
            Check(
                !File.Exists(invalidDefaultPath) && Directory.GetFiles(root, "*.tmp").Length == 0,
                "failed managed INI creation removes its temporary file");
        }
        finally
        {
            try { Directory.Delete(root, true); } catch { }
        }
    }

    static void TestManagedIniDialect(string repositoryRoot)
    {
        string directory = Path.Combine(Path.GetTempPath(), "AIProjectsIniDialect-" + Guid.NewGuid().ToString("N"));
        Directory.CreateDirectory(directory);
        var spec = new AIProjects.Dependencies.ManagedIniFileSpec {
            FilePath = Path.Combine(directory, "settings.ini"),
            SectionName = "Options",
            DefaultContents = File.ReadAllText(Path.Combine(repositoryRoot, "tools", "fixtures", "ini-dialect.txt"))
        };
        try
        {
            var expected = new Dictionary<string, string>(StringComparer.OrdinalIgnoreCase);
            foreach (string line in File.ReadAllLines(Path.Combine(repositoryRoot, "tools", "fixtures", "ini-dialect.expected")))
            {
                int separator = line.IndexOf('\t');
                if (separator < 1) throw new InvalidDataException("Malformed INI dialect expectation.");
                expected.Add(line.Substring(0, separator), line.Substring(separator + 1));
            }
            var loaded = AIProjects.Dependencies.ManagedIniFile.LoadSection(spec);
            Check(loaded.Count == expected.Count && expected.All(pair =>
                loaded.ContainsKey(pair.Key) && loaded[pair.Key] == pair.Value),
                "managed INI reads the same quote/comment/Unicode/path fixture as the native DesktopStub parser");

            expected["Duplicate"] = "new value";
            string error;
            bool saved = AIProjects.Dependencies.ManagedIniFile.SaveSectionBatch(spec, expected, out error);
            loaded = AIProjects.Dependencies.ManagedIniFile.LoadSection(spec);
            string written = File.ReadAllText(spec.FilePath);
            Check(saved && loaded.Count == expected.Count && expected.All(pair =>
                loaded.ContainsKey(pair.Key) && loaded[pair.Key] == pair.Value),
                "managed quoted INI writes round-trip significant spaces, comment characters, escapes, and Unicode");
            Check(written.Contains("\"QuotedPath\" = \"C:\\\\Users\\\\User\\\\Desktop\\\\app.log\"") &&
                written.Contains("Value=unrelated") && written.Contains("; One input shared") &&
                written.Split(new[] { "\"Duplicate\" =" }, StringSplitOptions.None).Length == 2,
                "managed INI mutation matches native quoting and preserves unrelated sections while deduplicating quoted keys");

            // UTF-16 files remain readable and become canonical UTF-8 on edit.
            File.WriteAllText(spec.FilePath, written, Encoding.Unicode);
            loaded = AIProjects.Dependencies.ManagedIniFile.LoadSection(spec);
            Check(loaded["Unicode"] == expected["Unicode"] &&
                AIProjects.Dependencies.ManagedIniFile.SaveSectionBatch(spec,
                    new Dictionary<string, string> { { "Empty", "" } }, out error) &&
                File.ReadAllBytes(spec.FilePath).Take(3).SequenceEqual(new byte[] { 0xEF, 0xBB, 0xBF }),
                "managed INI migrates a UTF-16 quoted profile to UTF-8 BOM without data loss");
        }
        finally
        {
            try { Directory.Delete(directory, true); } catch { }
        }
    }

    static void TestManagedNamedObjectScoping()
    {
        string first = AIProjects.Dependencies.ManagedNamedObjects.CurrentUserScopedName(
            "Test.Profile",
            "identity-one");
        string second = AIProjects.Dependencies.ManagedNamedObjects.CurrentUserScopedName(
            "Test.Profile",
            "identity-one");
        string other = AIProjects.Dependencies.ManagedNamedObjects.CurrentUserScopedName(
            "Test.Profile",
            "identity-two");
        string machine = AIProjects.Dependencies.ManagedNamedObjects.MachineScopedName(
            "Test.Device",
            "device-zero");
        Check(
            first == second && first.StartsWith(@"Global\AIProjects.Test.Profile.", StringComparison.Ordinal) &&
            first != other && machine.StartsWith(@"Global\AIProjects.Test.Device.", StringComparison.Ordinal),
            "shared managed named objects are stable, identity-specific, and cross-session scoped");
        CheckThrows<ArgumentException>(
            delegate
            {
                AIProjects.Dependencies.ManagedNamedObjects.CurrentUserScopedName(
                    "bad\\component",
                    "identity");
            },
            "shared managed named objects reject namespace injection");
    }

    static void TestManagedLoggingLifecycle()
    {
        string root = Path.Combine(
            Path.GetTempPath(),
            "AIProjects-ManagedLoggingTests-" + Guid.NewGuid().ToString("N"));
        Directory.CreateDirectory(root);
        try
        {
            string path = Path.Combine(root, "shared.log");
            var spec = new AIProjects.Dependencies.ManagedLogFileSpec
            {
                FilePath = path,
                LockWaitMilliseconds = 5000,
                WriteUtf8Bom = true
            };
            string error;
            bool first = AIProjects.Dependencies.ManagedLogFile.AppendLine(
                spec,
                "alpha",
                out error);
            bool second = AIProjects.Dependencies.ManagedLogFile.AppendLine(
                spec,
                "unicode-\u03b2",
                out error);
            byte[] initialBytes = File.ReadAllBytes(path);
            int bomCount = 0;
            for (int i = 0; i + 2 < initialBytes.Length; ++i)
            {
                if (initialBytes[i] == 0xEF && initialBytes[i + 1] == 0xBB &&
                    initialBytes[i + 2] == 0xBF)
                    ++bomCount;
            }
            string initialText = new UTF8Encoding(true, true).GetString(initialBytes);
            Check(
                first && second && String.IsNullOrEmpty(error) && bomCount == 1 &&
                initialText.Contains("alpha") && initialText.Contains("unicode-\u03b2"),
                "shared managed logger writes strict UTF-8 with one BOM across appends");

            bool sharedReaderAppend;
            using (var reader = new FileStream(
                path,
                FileMode.Open,
                FileAccess.Read,
                FileShare.ReadWrite | FileShare.Delete))
            {
                sharedReaderAppend = AIProjects.Dependencies.ManagedLogFile.AppendLine(
                    spec,
                    "while-reader-open",
                    out error);
            }
            Check(
                sharedReaderAppend,
                "shared managed logger permits diagnostic readers while appending");

            Exception concurrentFailure = null;
            var writers = new List<Thread>();
            for (int writerIndex = 0; writerIndex < 4; ++writerIndex)
            {
                int capturedWriter = writerIndex;
                var writer = new Thread(new ThreadStart(delegate
                {
                    try
                    {
                        for (int lineIndex = 0; lineIndex < 25; ++lineIndex)
                        {
                            string appendError;
                            if (!AIProjects.Dependencies.ManagedLogFile.AppendLine(
                                spec,
                                "writer-" + capturedWriter + "-" + lineIndex,
                                out appendError))
                                throw new IOException(appendError);
                        }
                    }
                    catch (Exception ex)
                    {
                        concurrentFailure = ex;
                    }
                }));
                writers.Add(writer);
                writer.Start();
            }
            foreach (Thread writer in writers)
                writer.Join();
            int writerLines = File.ReadAllLines(path, Encoding.UTF8)
                .Count(line => line.StartsWith("writer-", StringComparison.Ordinal));
            Check(
                concurrentFailure == null && writerLines == 100,
                "shared managed logger serializes concurrent writers without losing lines");

            string rotatingPath = Path.Combine(root, "rotating.log");
            var rotating = new AIProjects.Dependencies.ManagedLogFileSpec
            {
                FilePath = rotatingPath,
                LockWaitMilliseconds = 5000,
                MaximumBytes = 50,
                RetentionCount = 2,
                WriteUtf8Bom = true
            };
            bool rotateFirst = AIProjects.Dependencies.ManagedLogFile.AppendLine(
                rotating,
                new string('a', 32),
                out error);
            bool rotateSecond = AIProjects.Dependencies.ManagedLogFile.AppendLine(
                rotating,
                new string('b', 32),
                out error);
            Check(
                rotateFirst && rotateSecond && File.Exists(rotatingPath + ".1") &&
                File.ReadAllText(rotatingPath + ".1", Encoding.UTF8).Contains(new string('a', 32)) &&
                File.ReadAllText(rotatingPath, Encoding.UTF8).Contains(new string('b', 32)),
                "shared managed logger rotates under the same path-scoped mutation lock");

            string lockedPath = Path.Combine(root, "locked.log");
            string lockName = AIProjects.Dependencies.ManagedNamedObjects.MachineScopedName(
                "ManagedLog",
                Path.GetFullPath(lockedPath).ToUpperInvariant());
            bool timedOut = false;
            string timeoutError = null;
            using (var held = new Mutex(true, lockName))
            {
                var contender = new Thread(new ThreadStart(delegate
                {
                    timedOut = !AIProjects.Dependencies.ManagedLogFile.AppendLine(
                        new AIProjects.Dependencies.ManagedLogFileSpec
                        {
                            FilePath = lockedPath,
                            LockWaitMilliseconds = 0
                        },
                        "blocked",
                        out timeoutError);
                }));
                contender.Start();
                contender.Join();
                held.ReleaseMutex();
            }
            Check(
                timedOut && timeoutError != null && timeoutError.Contains("Timed out") &&
                !File.Exists(lockedPath),
                "shared managed logger reports bounded lock contention without writing");
        }
        finally
        {
            try { Directory.Delete(root, true); } catch { }
        }
    }

    static MethodInfo PrivateMethod(Type type, string name)
    {
        MethodInfo method = type.GetMethod(
            name,
            BindingFlags.NonPublic | BindingFlags.Static);
        if (method == null)
            throw new MissingMethodException(type.FullName, name);
        return method;
    }

    static int InvokeMainAndCapture(Type type, string[] arguments, out string output)
    {
        TextWriter oldOut = Console.Out;
        TextWriter oldError = Console.Error;
        var captured = new StringWriter();
        try
        {
            Console.SetOut(captured);
            Console.SetError(captured);
            return (int)PrivateMethod(type, "Main").Invoke(
                null,
                new object[] { arguments });
        }
        finally
        {
            Console.SetOut(oldOut);
            Console.SetError(oldError);
            output = captured.ToString();
        }
    }

    static object InvokePrivate(Type type, string name, object[] arguments)
    {
        try
        {
            return PrivateMethod(type, name).Invoke(null, arguments);
        }
        catch (TargetInvocationException ex)
        {
            throw ex.InnerException ?? ex;
        }
    }

    static void SetField(object target, string name, object value)
    {
        FieldInfo field = target.GetType().GetField(
            name,
            BindingFlags.Public | BindingFlags.Instance);
        if (field == null)
            throw new MissingFieldException(target.GetType().FullName, name);
        field.SetValue(target, value);
    }

    static object GetField(object target, string name)
    {
        FieldInfo field = target.GetType().GetField(
            name,
            BindingFlags.Public | BindingFlags.Instance);
        if (field == null)
            throw new MissingFieldException(target.GetType().FullName, name);
        return field.GetValue(target);
    }

    static void CheckThrows<T>(Action action, string name) where T : Exception
    {
        try
        {
            action();
            Check(false, name);
        }
        catch (T)
        {
            Check(true, name);
        }
    }

    static void Check(bool condition, string name)
    {
        checks++;
        if (condition)
        {
            Console.WriteLine("ok - " + name);
            return;
        }

        Console.Error.WriteLine("not ok - " + name);
        failures++;
    }
}
