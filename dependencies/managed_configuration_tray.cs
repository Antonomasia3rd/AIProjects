using System;
using System.Collections.Generic;
using System.IO;
using System.Linq;
using System.Threading;
using System.Windows.Forms;
using System.Drawing;
using System.Diagnostics;
using System.IO.Pipes;
using System.Security.AccessControl;
using System.Security.Principal;
using System.Threading.Tasks;
using System.Runtime.InteropServices;
using Microsoft.Win32;

namespace AIProjects.Dependencies
{
    // Products provide configuration data and their existing validated writer.
    // Utility products leave the resident callbacks unset, so opening their
    // configuration never runs a utility job. Resident products explicitly
    // declare a disposable session after the profile mutex has been acquired.
    public sealed class ManagedConfigurationTraySpec
    {
        public string ProductName;
        public string Version;
        public string IniPath;
        public Func<Dictionary<string, string>> ReadSettings;
        public Action<IDictionary<string, string>> SaveSettings;
        public ManagedConfigurationStartup Startup;
        public Func<IDisposable> OpenResidentSession;
        public Action ReloadResidentSession;
        // Set only for a non-offline invocation which saved live settings.
        // Ordinary --tray and utility configuration trays keep their behavior.
        public bool ReloadExistingInstance;
        public Func<string> ResidentStatus;
        public Func<string, bool> ReadOnlySetting;
        public IList<ManagedConfigurationCommand> Commands;
    }

    public sealed class ManagedConfigurationCommand
    {
        public string Text;
        public Action Execute;
    }

    // Shared [Strings] section support so managed tray utilities expose
    // translatable UI labels via .ini, CLI, and the tray icon.
    public static class ManagedConfigurationStrings
    {
        public static Dictionary<string, string> Defaults()
        {
            return new Dictionary<string, string>(StringComparer.OrdinalIgnoreCase)
            {
                { "MenuSettings", "Settings..." },
                { "MenuStrings", "Strings..." },
                { "MenuStartup", "Start tray at sign-in (Startup folder)" },
                { "MenuReload", "Reload configuration" },
                { "MenuExit", "Exit" },
                { "MenuProfilePrefix", "Profile: " },
                { "MenuVersionPrefix", "Version: " },
                { "EditorTitleFormat", "{0} settings" },
                { "StringsEditorTitleFormat", "{0} strings" },
                { "ButtonSave", "Save" },
                { "ButtonCancel", "Cancel" },
                { "ColumnSetting", "Setting" },
                { "ColumnValue", "Value" },
                { "ErrorSaveTitle", "Could not save configuration" },
                { "StartupUnavailable", "Startup status unavailable; use Settings or Reload" }
            };
        }

        public static string CanonicalKey(string key)
        {
            if (String.IsNullOrWhiteSpace(key)) return null;
            foreach (string known in Defaults().Keys)
                if (String.Equals(key.Trim(), known, StringComparison.OrdinalIgnoreCase))
                    return known;
            return null;
        }

        public static ManagedIniFileSpec IniSpec(string iniPath)
        {
            return new ManagedIniFileSpec
            {
                FilePath = iniPath,
                SectionName = "Strings",
                DefaultContents = ""
            };
        }

        public static Dictionary<string, string> Load(string iniPath)
        {
            var values = Defaults();
            if (String.IsNullOrWhiteSpace(iniPath) || !File.Exists(iniPath))
                return values;
            try
            {
                foreach (var entry in ManagedIniFile.LoadSection(IniSpec(iniPath), false))
                {
                    if (!String.IsNullOrEmpty(entry.Key))
                        values[entry.Key] = entry.Value ?? "";
                }
            }
            catch (Exception ex)
            {
                Console.Error.WriteLine("Strings: " + ex.Message);
            }
            return values;
        }

        public static string Get(IDictionary<string, string> strings, string key, string fallback)
        {
            string value;
            if (strings != null && strings.TryGetValue(key, out value) && value != null)
                return value;
            return fallback;
        }

        public static void Save(string iniPath, IDictionary<string, string> changes)
        {
            if (changes == null || changes.Count == 0) return;
            string error;
            if (!ManagedIniFile.SaveSectionBatch(IniSpec(iniPath), changes,
                values => new Dictionary<string, string>(values, StringComparer.OrdinalIgnoreCase), out error))
                throw new IOException(error);
        }
    }

    public sealed class ManagedConfigurationEditor
    {
        readonly ManagedConfigurationTraySpec spec;
        readonly Dictionary<string, string> original;

        public ManagedConfigurationEditor(ManagedConfigurationTraySpec spec)
        {
            if (spec == null || spec.ReadSettings == null || spec.SaveSettings == null)
                throw new ArgumentException("The configuration reader and writer are required.", "spec");
            this.spec = spec;
            original = new Dictionary<string, string>(spec.ReadSettings(), StringComparer.OrdinalIgnoreCase);
        }

        public Dictionary<string, string> Values
        {
            get { return new Dictionary<string, string>(original, StringComparer.OrdinalIgnoreCase); }
        }

        public void Save(IDictionary<string, string> edited)
        {
            if (edited == null || edited.Count != original.Count || edited.Keys.Any(key => !original.ContainsKey(key)))
                throw new ArgumentException("The edited configuration must keep its setting keys.", "edited");
            var changes = new Dictionary<string, string>(StringComparer.OrdinalIgnoreCase);
            foreach (var entry in edited)
                if (!String.Equals(entry.Value, original[entry.Key], StringComparison.Ordinal))
                {
                    if (spec.ReadOnlySetting != null && spec.ReadOnlySetting(entry.Key))
                        throw new ArgumentException("This value is managed by the application: " + entry.Key);
                    changes[entry.Key] = entry.Value ?? "";
                }
            // Save only actual edits. The product validates the prospective
            // profile under its existing INI lock; unrelated external edits
            // are preserved, and rejected edits never update this snapshot.
            spec.SaveSettings(changes);
            Dictionary<string, string> fresh;
            try { fresh = spec.ReadSettings(); }
            catch (Exception ex) { throw new IOException("The configuration was saved, but could not be reloaded: " + ex.Message, ex); }
            original.Clear();
            foreach (var entry in fresh) original.Add(entry.Key, entry.Value);
        }
    }

    // One private connection carries one reload and one acknowledgment, so a
    // delayed reply cannot satisfy a later caller. No settings or credentials
    // cross the pipe: the owner reloads its already-selected profile from disk.
    internal sealed class ManagedConfigurationReload : IDisposable
    {
        const int Protocol = 0x41505231;
        const int MaximumWait = 5000;
        readonly string pipeName;
        readonly Action<Action> dispatch;
        readonly Action reload;
        readonly CancellationTokenSource stopped = new CancellationTokenSource();
        readonly object pipeLock = new object();
        readonly Thread worker;
        NamedPipeServerStream current;
        int disposed;
        int stoppedOwners = 2;

        internal static string PipeName(string identity)
        {
            // Pipe namespaces are machine-wide. Reuse the user/SID and exact
            // executable/profile identity of the shared tray mutex.
            return ManagedNamedObjects.CurrentUserScopedName("ConfigurationReload", identity).Replace('\\', '.');
        }

        internal ManagedConfigurationReload(string identity, Action<Action> dispatch, Action reload)
        {
            if (dispatch == null || reload == null) throw new ArgumentNullException("reload");
            pipeName = PipeName(identity); this.dispatch = dispatch; this.reload = reload;
            current = NewPipe(); // Fail before the tray loop if IPC cannot open.
            worker = new Thread(Listen) { IsBackground = true, Name = "Configuration reload" };
            try { worker.Start(); }
            catch { current.Dispose(); stopped.Dispose(); throw; }
        }

        static PipeSecurity BuildPipeSecurity()
        {
            var security = new PipeSecurity();
            using (WindowsIdentity identity = WindowsIdentity.GetCurrent())
            {
                if (identity == null || identity.User == null)
                    throw new InvalidOperationException("Could not resolve the current user SID for named pipe security.");
                security.AddAccessRule(new PipeAccessRule(
                    identity.User,
                    PipeAccessRights.FullControl,
                    AccessControlType.Allow));
            }
            security.AddAccessRule(new PipeAccessRule(
                new SecurityIdentifier(WellKnownSidType.LocalSystemSid, null),
                PipeAccessRights.FullControl,
                AccessControlType.Allow));
            security.AddAccessRule(new PipeAccessRule(
                new SecurityIdentifier(WellKnownSidType.BuiltinAdministratorsSid, null),
                PipeAccessRights.FullControl,
                AccessControlType.Allow));
            return security;
        }

        NamedPipeServerStream NewPipe()
        {
            PipeSecurity security = BuildPipeSecurity();
            return new NamedPipeServerStream(pipeName, PipeDirection.InOut, 1,
                PipeTransmissionMode.Byte, PipeOptions.Asynchronous, 256, 256, security);
        }

        static void ObserveFailure(Task task)
        {
            task.ContinueWith(failed => { GC.KeepAlive(failed.Exception); },
                CancellationToken.None, TaskContinuationOptions.OnlyOnFaulted | TaskContinuationOptions.ExecuteSynchronously,
                TaskScheduler.Default);
        }

        static void Complete(Task task, int milliseconds, CancellationToken cancel)
        {
            ObserveFailure(task);
            if (!task.Wait(milliseconds, cancel)) throw new TimeoutException("The resident reload acknowledgment timed out.");
        }

        static int Remaining(Stopwatch clock, int maximum)
        { return Math.Max(0, maximum - (int)Math.Min(Int32.MaxValue, clock.ElapsedMilliseconds)); }

        static void Write(PipeStream pipe, byte[] bytes, int timeout, CancellationToken cancel)
        {
            Task task = Task.Factory.FromAsync(
                (callback, state) => pipe.BeginWrite(bytes, 0, bytes.Length, callback, state), pipe.EndWrite, null);
            Complete(task, timeout, cancel);
        }

        static void Read(PipeStream pipe, byte[] bytes, int timeout, CancellationToken cancel)
        {
            var clock = Stopwatch.StartNew();
            int offset = 0;
            while (offset < bytes.Length)
            {
                int begin = offset;
                Task<int> task = Task<int>.Factory.FromAsync(
                    (callback, state) => pipe.BeginRead(bytes, begin, bytes.Length - begin, callback, state), pipe.EndRead, null);
                Complete(task, Remaining(clock, timeout), cancel);
                int count = task.Result;
                if (count == 0) throw new EndOfStreamException("The resident closed the reload connection.");
                offset += count;
            }
        }

        sealed class Work
        {
            readonly object gate = new object();
            readonly DateTime expires;
            readonly CancellationToken stopped;
            readonly Action reload;
            bool canceled;
            public readonly TaskCompletionSource<byte> Completion = new TaskCompletionSource<byte>();
            public Work(DateTime expires, CancellationToken stopped, Action reload)
            { this.expires = expires; this.stopped = stopped; this.reload = reload; }
            public void Cancel() { lock (gate) canceled = true; }
            public void Execute()
            {
                lock (gate)
                {
                    if (canceled || stopped.IsCancellationRequested || DateTime.UtcNow >= expires)
                    { Completion.TrySetResult(3); return; }
                }
                try { reload(); Completion.TrySetResult(1); }
                catch { Completion.TrySetResult(2); }
            }
        }

        void Listen()
        {
            try
            {
                while (!stopped.IsCancellationRequested)
                {
                    NamedPipeServerStream pipe;
                    lock (pipeLock) pipe = current;
                    if (pipe == null) break;
                    try
                    {
                        Task accepted = Task.Factory.FromAsync(pipe.BeginWaitForConnection, pipe.EndWaitForConnection, null);
                        Complete(accepted, Timeout.Infinite, stopped.Token);
                        var request = new byte[12];
                        Read(pipe, request, MaximumWait, stopped.Token);
                        DateTime expires = new DateTime(BitConverter.ToInt64(request, 4), DateTimeKind.Utc);
                        int remaining = (int)Math.Max(0, Math.Min(MaximumWait, (expires - DateTime.UtcNow).TotalMilliseconds));
                        if (BitConverter.ToInt32(request, 0) != Protocol || remaining == 0)
                            Write(pipe, new byte[] { 3 }, 250, stopped.Token);
                        else
                        {
                            var work = new Work(expires, stopped.Token, reload);
                            try
                            {
                                dispatch(work.Execute);
                                Complete(work.Completion.Task, remaining, stopped.Token);
                                Write(pipe, new[] { work.Completion.Task.Result }, Math.Max(1, Math.Min(250, remaining)), stopped.Token);
                            }
                            finally { work.Cancel(); }
                        }
                    }
                    catch (Exception ex)
                    {
                        if (!(ex is IOException || ex is TimeoutException || ex is OperationCanceledException ||
                            ex is AggregateException || ex is ObjectDisposedException || ex is ArgumentException ||
                            ex is InvalidOperationException)) throw;
                        // A client timeout/disconnect must not stop the owner.
                    }
                    finally { pipe.Dispose(); }
                    lock (pipeLock)
                    {
                        current = null;
                        if (!stopped.IsCancellationRequested) current = NewPipe();
                    }
                }
            }
            catch (Exception ex) { Console.Error.WriteLine("Configuration reload receiver stopped: " + ex.Message); }
            finally
            {
                lock (pipeLock) { if (current != null) current.Dispose(); current = null; }
                ReleaseStopped();
            }
        }

        void ReleaseStopped()
        {
            if (Interlocked.Decrement(ref stoppedOwners) == 0)
                stopped.Dispose();
        }

        internal static bool Request(string identity, int timeoutMilliseconds, out string error)
        {
            error = null;
            if (timeoutMilliseconds < 1 || timeoutMilliseconds > MaximumWait)
            { error = "The reload deadline must be between 1 and 5000 milliseconds."; return false; }
            var clock = Stopwatch.StartNew();
            try
            {
                using (var pipe = new NamedPipeClientStream(".", PipeName(identity), PipeDirection.InOut, PipeOptions.Asynchronous))
                {
                    pipe.Connect(timeoutMilliseconds);
                    byte[] request = new byte[12];
                    Buffer.BlockCopy(BitConverter.GetBytes(Protocol), 0, request, 0, 4);
                    Buffer.BlockCopy(BitConverter.GetBytes(DateTime.UtcNow.AddMilliseconds(Remaining(clock, timeoutMilliseconds)).Ticks), 0, request, 4, 8);
                    Write(pipe, request, Remaining(clock, timeoutMilliseconds), CancellationToken.None);
                    var response = new byte[1];
                    Read(pipe, response, Remaining(clock, timeoutMilliseconds), CancellationToken.None);
                    if (response[0] == 1) return true;
                    error = response[0] == 2 ? "The resident could not reload the saved profile; see its status." :
                        "The resident did not apply the request before its deadline.";
                }
            }
            catch (Exception ex)
            {
                error = ex is TimeoutException ? "The resident reload acknowledgment timed out." :
                    "The resident reload connection failed or closed before acknowledgment.";
            }
            return false;
        }

        public void Dispose()
        {
            if (Interlocked.Exchange(ref disposed, 1) != 0) return;
            stopped.Cancel();
            lock (pipeLock) { if (current != null) current.Dispose(); }
            worker.Join(1500);
            ReleaseStopped();
        }
    }

    public static class ManagedConfigurationTray
    {
        internal static string InstanceIdentity(ManagedConfigurationTraySpec spec)
        {
            return Path.GetFullPath(Application.ExecutablePath).ToUpperInvariant() + "|" +
                Path.GetFullPath(spec.IniPath).ToUpperInvariant();
        }

        internal static string InstanceMutexName(ManagedConfigurationTraySpec spec)
        { return ManagedNamedObjects.CurrentUserScopedName("ConfigurationTray", InstanceIdentity(spec)); }

        internal static int ReloadExisting(ManagedConfigurationTraySpec spec, int timeoutMilliseconds = 5000)
        {
            string error;
            if (ManagedConfigurationReload.Request(InstanceIdentity(spec), timeoutMilliseconds, out error))
            {
                Console.WriteLine("Saved settings were applied by the running " + spec.ProductName + " tray.");
                return 0;
            }
            Console.Error.WriteLine("Settings were saved, but the running " + spec.ProductName +
                " tray did not confirm applying them: " + error + " Use Reload configuration or restart that tray.");
            return 1;
        }

        public static int ReloadExistingIfRunning(ManagedConfigurationTraySpec spec)
        {
            if (!spec.ReloadExistingInstance || spec.ReloadResidentSession == null) return 0;
            try
            {
                using (Mutex existing = Mutex.OpenExisting(InstanceMutexName(spec)))
                    return ReloadExisting(spec);
            }
            catch (WaitHandleCannotBeOpenedException) { return 0; }
            catch (Exception ex)
            {
                Console.Error.WriteLine("Settings were saved, but the running tray could not be inspected: " + ex.Message);
                return 1;
            }
        }

        public static Dictionary<string, string> ReadForEditing(
            IDictionary<string, string> defaults, ManagedIniFileSpec file)
        {
            var values = new Dictionary<string, string>(defaults, StringComparer.OrdinalIgnoreCase);
            foreach (var entry in ManagedIniFile.LoadSection(file, false)) values[entry.Key] = entry.Value;
            // Keep invalid saved values visible so a single batch can repair
            // interdependent settings instead of failing before the editor opens.
            return values;
        }

        static bool IsMutexCurrentlyUnowned(Mutex mutex)
        {
            // Probing from a separate thread distinguishes an unowned/abandoned
            // mutex from same-thread re-entrancy (where the calling thread
            // already owns the mutex).
            bool unowned = false;
            var probe = new Thread(delegate()
            {
                bool acquiredByProbe = false;
                try
                {
                    acquiredByProbe = mutex.WaitOne(0);
                    unowned = acquiredByProbe;
                }
                catch (AbandonedMutexException)
                {
                    acquiredByProbe = true;
                    unowned = true;
                }
                finally
                {
                    if (acquiredByProbe)
                        mutex.ReleaseMutex();
                }
            }) { IsBackground = true, Name = "Configuration tray mutex probe" };
            probe.Start();
            probe.Join();
            return unowned;
        }

        public static int Run(ManagedConfigurationTraySpec spec)
        {
            if (spec == null || String.IsNullOrWhiteSpace(spec.ProductName) ||
                String.IsNullOrWhiteSpace(spec.IniPath) || spec.ReadSettings == null || spec.SaveSettings == null)
                throw new ArgumentException("A complete tray configuration specification is required.", "spec");
            string identity = InstanceIdentity(spec);
            bool created;
            using (var mutex = ManagedNamedObjects.CreateMutex(true, ManagedNamedObjects.CurrentUserScopedName("ConfigurationTray", identity), false, out created))
            {
                bool acquired = created;
                if (!created && IsMutexCurrentlyUnowned(mutex))
                {
                    try
                    {
                        acquired = mutex.WaitOne(0);
                    }
                    catch (AbandonedMutexException)
                    {
                        acquired = true;
                    }
                }
                if (!acquired)
                {
                    if (spec.ReloadExistingInstance && spec.ReloadResidentSession != null)
                        return ReloadExisting(spec);
                    Console.WriteLine(spec.ProductName + " configuration tray is already running for this profile.");
                    return 0;
                }
                try
                {
                    Application.EnableVisualStyles();
                    using (IDisposable resident = spec.OpenResidentSession == null ? null : spec.OpenResidentSession())
                    using (var context = new ApplicationContext())
                    using (var menu = new ContextMenu())
                    using (var dispatcher = new Control())
                    {
                        // The receiver applies settings on the same UI thread
                        // as tray edits. Only real resident hosts open an IPC
                        // endpoint; utility trays have no listener at all.
                        if (dispatcher.Handle == IntPtr.Zero) throw new InvalidOperationException("Could not create the reload dispatcher.");
                        using (var reload = spec.ReloadResidentSession == null ? null :
                            new ManagedConfigurationReload(identity,
                                action => dispatcher.BeginInvoke(action), spec.ReloadResidentSession))
                        {
                            var uiStrings = ManagedConfigurationStrings.Load(spec.IniPath);
                            bool editorOpen = false;
                            NotifyIcon tray = null;
                            MenuItem versionItem = null;
                            MenuItem settingsItem = null;
                            MenuItem stringsItem = null;
                            MenuItem startup = null;
                            MenuItem status = null;
                            MenuItem reloadItem = null;
                            MenuItem profileItem = null;
                            MenuItem exitItem = null;
                            Action refreshUiStrings = delegate
                            {
                                uiStrings = ManagedConfigurationStrings.Load(spec.IniPath);
                                if (versionItem != null)
                                    versionItem.Text = ManagedConfigurationStrings.Get(uiStrings, "MenuVersionPrefix", "Version: ") + spec.Version;
                                if (settingsItem != null)
                                    settingsItem.Text = ManagedConfigurationStrings.Get(uiStrings, "MenuSettings", "Settings...");
                                if (stringsItem != null)
                                    stringsItem.Text = ManagedConfigurationStrings.Get(uiStrings, "MenuStrings", "Strings...");
                                if (startup != null)
                                    startup.Text = ManagedConfigurationStrings.Get(uiStrings, "MenuStartup", "Start tray at sign-in (Startup folder)");
                                if (status != null && status.Visible)
                                    status.Text = ManagedConfigurationStrings.Get(uiStrings, "StartupUnavailable", "Startup status unavailable; use Settings or Reload");
                                if (reloadItem != null)
                                    reloadItem.Text = ManagedConfigurationStrings.Get(uiStrings, "MenuReload", "Reload configuration");
                                if (profileItem != null)
                                    profileItem.Text = ManagedConfigurationStrings.Get(uiStrings, "MenuProfilePrefix", "Profile: ") + Path.GetFileName(spec.IniPath).Replace("&", "&&");
                                if (exitItem != null)
                                    exitItem.Text = ManagedConfigurationStrings.Get(uiStrings, "MenuExit", "Exit");
                                if (tray != null && spec.ResidentStatus == null)
                                {
                                    string defaultTip = spec.ProductName + " - " + Path.GetFileName(spec.IniPath);
                                    string tip = ManagedConfigurationStrings.Get(uiStrings, "TrayTooltip", defaultTip);
                                    tray.Text = ManagedTrayBaseline.NormalizeTooltip(String.IsNullOrEmpty(tip) ? defaultTip : tip, spec.ProductName);
                                }
                            };
                            Action edit = delegate
                            {
                                if (editorOpen) return;
                                editorOpen = true;
                                try
                                {
                                    ShowEditor(spec);
                                    refreshUiStrings();
                                }
                                finally { editorOpen = false; }
                            };
                            Action editStrings = delegate
                            {
                                if (editorOpen) return;
                                editorOpen = true;
                                try
                                {
                                    ShowStringsEditor(spec);
                                    refreshUiStrings();
                                }
                                finally { editorOpen = false; }
                            };
                            ManagedTrayBaseline.AppendHeader(menu, spec.ProductName,
                                ManagedConfigurationStrings.Get(uiStrings, "MenuVersionPrefix", "Version: ") + spec.Version);
                            versionItem = menu.MenuItems.Count >= 3 ? menu.MenuItems[1] : null;
                            settingsItem = new MenuItem(
                                ManagedConfigurationStrings.Get(uiStrings, "MenuSettings", "Settings..."),
                                delegate { edit(); }) { DefaultItem = true };
                            menu.MenuItems.Add(settingsItem);
                            stringsItem = new MenuItem(
                                ManagedConfigurationStrings.Get(uiStrings, "MenuStrings", "Strings..."),
                                delegate { editStrings(); });
                            menu.MenuItems.Add(stringsItem);
                            if (spec.Commands != null)
                                foreach (var command in spec.Commands)
                                {
                                    if (command == null || String.IsNullOrWhiteSpace(command.Text) || command.Execute == null)
                                        throw new ArgumentException("Configuration commands require a label and handler.");
                                    var selected = command;
                                    menu.MenuItems.Add(new MenuItem(selected.Text, delegate
                                    {
                                        try { selected.Execute(); }
                                        catch (Exception ex) { MessageBox.Show(ex.Message, spec.ProductName, MessageBoxButtons.OK, MessageBoxIcon.Error); }
                                    }));
                                }
                            if (spec.Startup != null || spec.ReloadResidentSession != null)
                            {
                                startup = spec.Startup == null ? null : new MenuItem(
                                    ManagedConfigurationStrings.Get(uiStrings, "MenuStartup", "Start tray at sign-in (Startup folder)"));
                                status = spec.Startup == null ? null : new MenuItem { Enabled = false, Visible = false };
                                Action<bool> refresh = delegate(bool showError)
                                {
                                    try
                                    {
                                        if (showError) refreshUiStrings();
                                        if (showError && spec.ReloadResidentSession != null) spec.ReloadResidentSession();
                                        if (spec.Startup != null)
                                        {
                                            spec.Startup.Reconcile();
                                            var state = spec.Startup.ReadState();
                                            if (!String.IsNullOrEmpty(state.Error)) throw new IOException(state.Error);
                                            startup.Checked = state.Installed;
                                            startup.Enabled = true;
                                            status.Visible = false;
                                        }
                                    }
                                    catch (Exception ex)
                                    {
                                        if (startup != null)
                                        {
                                            startup.Checked = false;
                                            startup.Enabled = false;
                                        }
                                        if (status != null)
                                        {
                                            status.Text = ManagedConfigurationStrings.Get(uiStrings, "StartupUnavailable", "Startup status unavailable; use Settings or Reload");
                                            status.Visible = true;
                                        }
                                        if (showError) MessageBox.Show(ex.Message, spec.ProductName, MessageBoxButtons.OK, MessageBoxIcon.Error);
                                        else Console.Error.WriteLine("Startup: " + ex.Message);
                                    }
                                };
                                if (spec.Startup != null)
                                {
                                    startup.Click += delegate
                                    {
                                        try
                                        {
                                            var state = spec.Startup.ReadState();
                                            if (!String.IsNullOrEmpty(state.Error)) throw new IOException(state.Error);
                                            spec.SaveSettings(new Dictionary<string, string> {
                                                { ManagedConfigurationStartup.Key, state.Configured ? "0" : "1" }
                                            });
                                        }
                                        catch (Exception ex) { MessageBox.Show(ex.Message, spec.ProductName, MessageBoxButtons.OK, MessageBoxIcon.Error); }
                                        refresh(false);
                                    };
                                    menu.MenuItems.Add(startup);
                                    menu.MenuItems.Add(status);
                                }
                                reloadItem = new MenuItem(
                                    ManagedConfigurationStrings.Get(uiStrings, "MenuReload", "Reload configuration"),
                                    delegate { refresh(true); });
                                menu.MenuItems.Add(reloadItem);
                                if (spec.Startup != null)
                                {
                                    menu.Popup += delegate { refresh(false); };
                                    refresh(false);
                                }
                            }
                            profileItem = new MenuItem(
                                ManagedConfigurationStrings.Get(uiStrings, "MenuProfilePrefix", "Profile: ") + Path.GetFileName(spec.IniPath).Replace("&", "&&")) { Enabled = false };
                            menu.MenuItems.Add(profileItem);
                            menu.MenuItems.Add("-");
                            exitItem = new MenuItem(
                                ManagedConfigurationStrings.Get(uiStrings, "MenuExit", "Exit"),
                                delegate { context.ExitThread(); });
                            menu.MenuItems.Add(exitItem);
                            tray = ManagedTrayBaseline.CreateNotifyIcon(
                                SystemIcons.Application, spec.ProductName + " - " + Path.GetFileName(spec.IniPath), spec.ProductName, menu);
                            using (var statusTimer = new System.Windows.Forms.Timer { Interval = 1000 })
                            try
                            {
                                tray.DoubleClick += delegate { edit(); };
                                if (spec.ResidentStatus != null)
                                {
                                    Action updateStatus = delegate
                                    {
                                        try { tray.Text = ManagedTrayBaseline.NormalizeTooltip(spec.ProductName + " - " + spec.ResidentStatus(), spec.ProductName); }
                                        catch (Exception ex) { Console.Error.WriteLine("Tray status: " + ex.Message); }
                                    };
                                    statusTimer.Tick += delegate { updateStatus(); };
                                    updateStatus();
                                    statusTimer.Start();
                                }
                                Application.Run(context);
                            }
                            finally { ManagedTrayBaseline.DisposeNotifyIcon(ref tray); }
                        }
                    }
                }
                finally
                {
                    try { mutex.ReleaseMutex(); }
                    catch (ApplicationException) { }
                }
            }
            return 0;
        }

        public static int RunSettingsDialog(ManagedConfigurationTraySpec spec)
        {
            if (spec == null || String.IsNullOrWhiteSpace(spec.ProductName) ||
                String.IsNullOrWhiteSpace(spec.IniPath) || spec.ReadSettings == null || spec.SaveSettings == null)
                throw new ArgumentException("A complete tray configuration specification is required.", "spec");
            Application.EnableVisualStyles();
            ShowEditor(spec);
            return 0;
        }

        public static void ShowEditor(ManagedConfigurationTraySpec spec)
        {
            try
            {
                var uiStrings = ManagedConfigurationStrings.Load(spec.IniPath);
                string errorTitle = ManagedConfigurationStrings.Get(uiStrings, "ErrorSaveTitle", "Could not save configuration");
                using (var form = CreateEditor(spec, delegate(Form owner, string message)
                {
                    MessageBox.Show(owner, message, errorTitle, MessageBoxButtons.OK, MessageBoxIcon.Error);
                }))
                    form.ShowDialog();
            }
            catch (Exception ex) { MessageBox.Show(ex.Message, spec.ProductName, MessageBoxButtons.OK, MessageBoxIcon.Error); }
        }

        static string FormatTitle(string format, string defaultFormat, string productName)
        {
            try { return String.Format(format, productName); }
            catch (FormatException) { return String.Format(defaultFormat, productName); }
        }

        public static void ShowStringsEditor(ManagedConfigurationTraySpec spec)
        {
            try
            {
                var uiStrings = ManagedConfigurationStrings.Load(spec.IniPath);
                string errorTitle = ManagedConfigurationStrings.Get(uiStrings, "ErrorSaveTitle", "Could not save configuration");
                var stringsSpec = new ManagedConfigurationTraySpec
                {
                    ProductName = spec.ProductName,
                    Version = spec.Version,
                    IniPath = spec.IniPath,
                    ReadSettings = () => ManagedConfigurationStrings.Load(spec.IniPath),
                    SaveSettings = changes => ManagedConfigurationStrings.Save(spec.IniPath, changes)
                };
                using (var form = CreateEditor(stringsSpec, delegate(Form owner, string message)
                {
                    MessageBox.Show(owner, message, errorTitle, MessageBoxButtons.OK, MessageBoxIcon.Error);
                }))
                {
                    string titleFormat = ManagedConfigurationStrings.Get(uiStrings, "StringsEditorTitleFormat", "{0} strings");
                    form.Text = FormatTitle(titleFormat, "{0} strings", spec.ProductName);
                    form.ShowDialog();
                }
            }
            catch (Exception ex) { MessageBox.Show(ex.Message, spec.ProductName, MessageBoxButtons.OK, MessageBoxIcon.Error); }
        }

        // Construction is separate from display so the real layout and button
        // handlers can be tested without a window, tray icon, or message loop.
        // The caller owns the returned form and all its child controls.
        [DllImport("dwmapi.dll")]
        static extern int DwmSetWindowAttribute(IntPtr hwnd, int attr, ref int attrValue, int attrSize);

        static bool IsAppsDarkThemeEnabled()
        {
            try
            {
                using (RegistryKey key = Registry.CurrentUser.OpenSubKey(
                    @"Software\Microsoft\Windows\CurrentVersion\Themes\Personalize", false))
                {
                    if (key != null)
                    {
                        object raw = key.GetValue("AppsUseLightTheme");
                        if (raw is int)
                            return ((int)raw) == 0;
                    }
                }
            }
            catch { }
            return false;
        }

        static void TryApplyImmersiveDarkTitleBar(IntPtr hwnd, bool dark)
        {
            if (hwnd == IntPtr.Zero || !dark) return;
            try
            {
                int value = 1;
                // DWMWA_USE_IMMERSIVE_DARK_MODE: 20 on Win10 20H1+/Win11, 19 on Win10 1903/1909
                if (DwmSetWindowAttribute(hwnd, 20, ref value, sizeof(int)) != 0)
                    DwmSetWindowAttribute(hwnd, 19, ref value, sizeof(int));
            }
            catch { }
        }

        internal static Form CreateEditor(ManagedConfigurationTraySpec spec, Action<Form, string> reportError)
        {
            if (reportError == null) throw new ArgumentNullException("reportError");
            var editor = new ManagedConfigurationEditor(spec);
            var form = new Form();
            Font bodyFont = null;
            Font headerFont = null;
            Font pathFont = null;
            try
            {
                bool dark = IsAppsDarkThemeEnabled();
                Color formBg = dark ? Color.FromArgb(32, 32, 32) : Color.FromArgb(243, 243, 243);
                Color surfaceBg = dark ? Color.FromArgb(43, 43, 43) : Color.White;
                Color altRowBg = dark ? Color.FromArgb(49, 49, 49) : Color.FromArgb(249, 249, 249);
                Color headerBg = dark ? Color.FromArgb(38, 38, 38) : Color.FromArgb(240, 240, 240);
                Color gridLine = dark ? Color.FromArgb(61, 61, 61) : Color.FromArgb(229, 229, 229);
                Color textPrimary = dark ? Color.FromArgb(243, 243, 243) : Color.FromArgb(26, 26, 26);
                Color textMuted = dark ? Color.FromArgb(168, 168, 168) : Color.FromArgb(92, 92, 92);
                Color selBg = dark ? Color.FromArgb(0, 78, 140) : Color.FromArgb(229, 241, 251);
                Color selFg = dark ? Color.White : Color.FromArgb(26, 26, 26);
                Color accentBg = dark ? Color.FromArgb(0, 120, 212) : Color.FromArgb(0, 103, 192);
                Color accentHover = dark ? Color.FromArgb(26, 134, 217) : Color.FromArgb(25, 117, 197);
                Color accentDown = dark ? Color.FromArgb(0, 102, 184) : Color.FromArgb(0, 90, 158);
                Color secondaryBg = dark ? Color.FromArgb(51, 51, 51) : Color.White;
                Color secondaryHover = dark ? Color.FromArgb(62, 62, 62) : Color.FromArgb(246, 246, 246);
                Color secondaryDown = dark ? Color.FromArgb(42, 42, 42) : Color.FromArgb(237, 237, 237);
                Color secondaryBorder = dark ? Color.FromArgb(74, 74, 74) : Color.FromArgb(209, 209, 209);

                bodyFont = new Font("Segoe UI", 9.5f, FontStyle.Regular);
                headerFont = new Font("Segoe UI", 9.0f, FontStyle.Bold);
                pathFont = new Font("Segoe UI", 8.5f, FontStyle.Regular);

                var grid = new DataGridView { Name = "ConfigurationSettingsGrid" };
                var path = new Label { Name = "ConfigurationProfilePath" };
                var buttons = new FlowLayoutPanel { Name = "ConfigurationButtons" };
                var save = new Button { Name = "ConfigurationSaveButton" };
                var cancel = new Button { Name = "ConfigurationCancelButton" };
                buttons.Controls.Add(cancel);
                buttons.Controls.Add(save);
                form.Controls.Add(grid);
                form.Controls.Add(path);
                form.Controls.Add(buttons);

                form.SuspendLayout();
                var uiStrings = ManagedConfigurationStrings.Load(spec.IniPath);
                form.Name = "ConfigurationEditor";
                form.Text = FormatTitle(
                    ManagedConfigurationStrings.Get(uiStrings, "EditorTitleFormat", "{0} settings"),
                    "{0} settings",
                    spec.ProductName);
                form.StartPosition = FormStartPosition.CenterScreen;
                form.AutoScaleMode = AutoScaleMode.Dpi;
                form.Font = bodyFont;
                form.BackColor = formBg;
                form.ForeColor = textPrimary;
                form.Padding = new Padding(16, 12, 16, 14);
                form.ClientSize = new Size(760, 440);
                form.MinimumSize = new Size(520, 300);
                form.MinimizeBox = false;
                form.ShowIcon = false;
                form.HandleCreated += delegate { TryApplyImmersiveDarkTitleBar(form.Handle, dark); };
                form.Disposed += delegate
                {
                    if (bodyFont != null) { bodyFont.Dispose(); bodyFont = null; }
                    if (headerFont != null) { headerFont.Dispose(); headerFont = null; }
                    if (pathFont != null) { pathFont.Dispose(); pathFont = null; }
                };

                path.Text = spec.IniPath;
                path.Font = pathFont;
                path.ForeColor = textMuted;
                path.BackColor = formBg;
                path.AutoEllipsis = true;
                path.TextAlign = ContentAlignment.MiddleLeft;
                path.Dock = DockStyle.Top;
                path.Height = 32;
                path.Padding = new Padding(2, 0, 2, 6);

                grid.Dock = DockStyle.Fill;
                grid.AllowUserToAddRows = false;
                grid.AllowUserToDeleteRows = false;
                grid.AllowUserToResizeRows = false;
                grid.RowHeadersVisible = false;
                grid.MultiSelect = false;
                grid.SelectionMode = DataGridViewSelectionMode.FullRowSelect;
                grid.EditMode = DataGridViewEditMode.EditOnEnter;
                grid.AutoSizeColumnsMode = DataGridViewAutoSizeColumnsMode.Fill;
                grid.BackgroundColor = surfaceBg;
                grid.GridColor = gridLine;
                grid.BorderStyle = BorderStyle.FixedSingle;
                grid.CellBorderStyle = DataGridViewCellBorderStyle.SingleHorizontal;
                grid.EnableHeadersVisualStyles = false;
                grid.ColumnHeadersBorderStyle = DataGridViewHeaderBorderStyle.Single;
                grid.ColumnHeadersHeightSizeMode = DataGridViewColumnHeadersHeightSizeMode.DisableResizing;
                grid.ColumnHeadersHeight = 34;
                grid.RowTemplate.Height = 30;
                grid.ColumnHeadersDefaultCellStyle.BackColor = headerBg;
                grid.ColumnHeadersDefaultCellStyle.ForeColor = textMuted;
                grid.ColumnHeadersDefaultCellStyle.SelectionBackColor = headerBg;
                grid.ColumnHeadersDefaultCellStyle.SelectionForeColor = textMuted;
                grid.ColumnHeadersDefaultCellStyle.Font = headerFont;
                grid.ColumnHeadersDefaultCellStyle.Padding = new Padding(8, 0, 8, 0);
                grid.DefaultCellStyle.BackColor = surfaceBg;
                grid.DefaultCellStyle.ForeColor = textPrimary;
                grid.DefaultCellStyle.SelectionBackColor = selBg;
                grid.DefaultCellStyle.SelectionForeColor = selFg;
                grid.DefaultCellStyle.Padding = new Padding(8, 3, 8, 3);
                grid.AlternatingRowsDefaultCellStyle.BackColor = altRowBg;
                grid.AlternatingRowsDefaultCellStyle.ForeColor = textPrimary;
                grid.AlternatingRowsDefaultCellStyle.SelectionBackColor = selBg;
                grid.AlternatingRowsDefaultCellStyle.SelectionForeColor = selFg;
                grid.Columns.Add(new DataGridViewTextBoxColumn
                {
                    Name = "Setting",
                    HeaderText = ManagedConfigurationStrings.Get(uiStrings, "ColumnSetting", "Setting"),
                    ReadOnly = true,
                    FillWeight = 38
                });
                grid.Columns.Add(new DataGridViewTextBoxColumn
                {
                    Name = "Value",
                    HeaderText = ManagedConfigurationStrings.Get(uiStrings, "ColumnValue", "Value"),
                    FillWeight = 62
                });
                foreach (var entry in editor.Values.OrderBy(entry => entry.Key, StringComparer.OrdinalIgnoreCase))
                {
                    int row = grid.Rows.Add(entry.Key, entry.Value);
                    grid.Rows[row].Cells[0].Style.ForeColor = textMuted;
                    if (spec.ReadOnlySetting != null && spec.ReadOnlySetting(entry.Key))
                    {
                        grid.Rows[row].Cells[1].ReadOnly = true;
                        grid.Rows[row].Cells[1].Style.ForeColor = textMuted;
                        grid.Rows[row].Cells[1].ToolTipText = "Managed by the application; use its dedicated action to change this value.";
                    }
                }

                buttons.Dock = DockStyle.Bottom;
                buttons.Height = 46;
                buttons.BackColor = formBg;
                buttons.Padding = new Padding(0, 12, 0, 0);
                buttons.FlowDirection = FlowDirection.RightToLeft;
                buttons.WrapContents = false;

                save.Text = ManagedConfigurationStrings.Get(uiStrings, "ButtonSave", "Save");
                save.Size = new Size(96, 32);
                save.Margin = new Padding(8, 0, 0, 0);
                save.FlatStyle = FlatStyle.Flat;
                save.FlatAppearance.BorderSize = 0;
                save.FlatAppearance.MouseOverBackColor = accentHover;
                save.FlatAppearance.MouseDownBackColor = accentDown;
                save.BackColor = accentBg;
                save.ForeColor = Color.White;
                save.Cursor = Cursors.Hand;

                cancel.Text = ManagedConfigurationStrings.Get(uiStrings, "ButtonCancel", "Cancel");
                cancel.Size = new Size(96, 32);
                cancel.Margin = new Padding(0);
                cancel.FlatStyle = FlatStyle.Flat;
                cancel.FlatAppearance.BorderSize = 1;
                cancel.FlatAppearance.BorderColor = secondaryBorder;
                cancel.FlatAppearance.MouseOverBackColor = secondaryHover;
                cancel.FlatAppearance.MouseDownBackColor = secondaryDown;
                cancel.BackColor = secondaryBg;
                cancel.ForeColor = textPrimary;
                cancel.Cursor = Cursors.Hand;
                cancel.DialogResult = DialogResult.Cancel;
                cancel.CausesValidation = false;

                save.Click += delegate
                {
                    try
                    {
                        if (!grid.EndEdit())
                            throw new InvalidOperationException("Finish editing the current setting before saving.");
                        var edited = new Dictionary<string, string>(StringComparer.OrdinalIgnoreCase);
                        foreach (DataGridViewRow row in grid.Rows)
                            edited.Add((string)row.Cells[0].Value, Convert.ToString(row.Cells[1].Value));
                        editor.Save(edited);
                        form.DialogResult = DialogResult.OK;
                        form.Close();
                    }
                    catch (Exception ex) { reportError(form, ex.Message); }
                };
                cancel.Click += delegate
                {
                    form.DialogResult = DialogResult.Cancel;
                    form.Close();
                };
                form.AcceptButton = save;
                form.CancelButton = cancel;
                form.ResumeLayout(true);
                return form;
            }
            catch
            {
                if (bodyFont != null) bodyFont.Dispose();
                if (headerFont != null) headerFont.Dispose();
                if (pathFont != null) pathFont.Dispose();
                form.Dispose();
                throw;
            }
        }
    }
}
