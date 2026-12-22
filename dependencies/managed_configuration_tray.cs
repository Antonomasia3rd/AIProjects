using System;
using System.Collections.Generic;
using System.IO;
using System.Linq;
using System.Threading;
using System.Windows.Forms;
using System.Drawing;
using System.Drawing.Drawing2D;
using System.Globalization;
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
        public string StringKey;
        public Func<string> GetText;
        public Action Execute;
    }

    // Shared [Strings] section support so managed tray utilities expose
    // translatable UI labels via .ini, CLI, and the tray icon.
    public static class ManagedConfigurationStrings
    {
        public static Dictionary<string, string> Defaults()
        {
            return DefaultsForLanguage("en");
        }

        public static Dictionary<string, string> DefaultsForLanguage(string language)
        {
            if (IsIndonesian(language))
            {
                return new Dictionary<string, string>(StringComparer.OrdinalIgnoreCase)
                {
                    { "Language", "id" },
                    { "MenuSettings", "Pengaturan..." },
                    { "MenuStrings", "Teks UI..." },
                    { "MenuStartup", "Jalankan ikon baki saat masuk (folder Startup)" },
                    { "MenuReload", "Muat ulang konfigurasi" },
                    { "MenuExit", "Keluar" },
                    { "MenuProfilePrefix", "Profil: " },
                    { "MenuVersionPrefix", "Versi: " },
                    { "EditorTitleFormat", "{0} pengaturan" },
                    { "StringsEditorTitleFormat", "{0} teks UI" },
                    { "EditorSubtitle", "Ubah pengaturan profil. Perubahan divalidasi sebelum disimpan." },
                    { "SearchPlaceholder", "Cari pengaturan..." },
                    { "ButtonSave", "Simpan" },
                    { "ButtonCancel", "Batal" },
                    { "ButtonBrowse", "Telusuri..." },
                    { "ButtonToggle", "Ubah" },
                    { "ButtonOpenFolder", "Buka folder" },
                    { "ColumnSetting", "Pengaturan" },
                    { "ColumnValue", "Nilai" },
                    { "ErrorSaveTitle", "Gagal menyimpan konfigurasi" },
                    { "StartupUnavailable", "Status Startup tidak tersedia; gunakan Pengaturan atau Muat ulang" },
                    { "ReadOnlyHint", "Dikelola oleh aplikasi; gunakan tindakan khusus untuk mengubah nilai ini." },
                    { "UnsavedChangesFormat", "{0} perubahan belum disimpan" },
                    { "SettingCountFormat", "{0} pengaturan" },
                    { "FilteredCountFormat", "{0} dari {1} pengaturan" },
                    { "NoSelectionHint", "Pilih pengaturan untuk melihat detail atau mengubah nilainya." }
                };
            }

            return new Dictionary<string, string>(StringComparer.OrdinalIgnoreCase)
            {
                { "Language", "en" },
                { "MenuSettings", "Settings..." },
                { "MenuStrings", "Strings..." },
                { "MenuStartup", "Start tray at sign-in (Startup folder)" },
                { "MenuReload", "Reload configuration" },
                { "MenuExit", "Exit" },
                { "MenuProfilePrefix", "Profile: " },
                { "MenuVersionPrefix", "Version: " },
                { "EditorTitleFormat", "{0} settings" },
                { "StringsEditorTitleFormat", "{0} strings" },
                { "EditorSubtitle", "Edit profile settings. Changes are validated before saving." },
                { "SearchPlaceholder", "Filter settings..." },
                { "ButtonSave", "Save" },
                { "ButtonCancel", "Cancel" },
                { "ButtonBrowse", "Browse..." },
                { "ButtonToggle", "Toggle" },
                { "ButtonOpenFolder", "Open folder" },
                { "ColumnSetting", "Setting" },
                { "ColumnValue", "Value" },
                { "ErrorSaveTitle", "Could not save configuration" },
                { "StartupUnavailable", "Startup status unavailable; use Settings or Reload" },
                { "ReadOnlyHint", "Managed by the application; use its dedicated action to change this value." },
                { "UnsavedChangesFormat", "{0} unsaved change(s)" },
                { "SettingCountFormat", "{0} settings" },
                { "FilteredCountFormat", "{0} of {1} settings" },
                { "NoSelectionHint", "Select a setting to see details or edit its value." }
            };
        }

        internal static bool IsIndonesian(string language)
        {
            if (String.IsNullOrWhiteSpace(language)) return false;
            string trimmed = language.Trim();
            if (String.Equals(trimmed, "auto", StringComparison.OrdinalIgnoreCase))
                return String.Equals(CultureInfo.CurrentUICulture.TwoLetterISOLanguageName, "id", StringComparison.OrdinalIgnoreCase);
            return String.Equals(trimmed, "id", StringComparison.OrdinalIgnoreCase) ||
                trimmed.StartsWith("id-", StringComparison.OrdinalIgnoreCase) ||
                String.Equals(trimmed, "indonesian", StringComparison.OrdinalIgnoreCase) ||
                String.Equals(trimmed, "bahasa", StringComparison.OrdinalIgnoreCase);
        }

        public static string FriendlyLabel(IDictionary<string, string> strings, string key)
        {
            if (String.IsNullOrWhiteSpace(key)) return "";
            string overrideLabel;
            if (strings != null && strings.TryGetValue("Label." + key, out overrideLabel) && !String.IsNullOrWhiteSpace(overrideLabel))
                return overrideLabel.Trim();

            var sb = new System.Text.StringBuilder(key.Length + 8);
            for (int i = 0; i < key.Length; ++i)
            {
                char c = key[i];
                if (c == '_' || c == '-')
                {
                    if (sb.Length > 0 && sb[sb.Length - 1] != ' ') sb.Append(' ');
                    continue;
                }
                if (i > 0 && Char.IsUpper(c))
                {
                    char prev = key[i - 1];
                    bool nextLower = (i + 1 < key.Length) && Char.IsLower(key[i + 1]);
                    if ((Char.IsLower(prev) || Char.IsDigit(prev)) || (Char.IsUpper(prev) && nextLower))
                    {
                        if (sb.Length > 0 && sb[sb.Length - 1] != ' ') sb.Append(' ');
                    }
                }
                sb.Append(c);
            }
            return sb.ToString().Trim();
        }

        public static string FriendlyDescription(IDictionary<string, string> strings, string key, string currentValue, bool isReadOnly)
        {
            if (String.IsNullOrWhiteSpace(key))
                return Get(strings, "NoSelectionHint", "Select a setting to see details or edit its value.");
            if (isReadOnly)
                return Get(strings, "ReadOnlyHint", "Managed by the application; use its dedicated action to change this value.");

            string overrideDesc;
            if (strings != null && strings.TryGetValue("Desc." + key, out overrideDesc) && !String.IsNullOrWhiteSpace(overrideDesc))
                return overrideDesc.Trim();

            bool id = IsIndonesian(Get(strings, "Language", "en"));
            if (String.Equals(key, ManagedConfigurationStartup.Key, StringComparison.OrdinalIgnoreCase))
            {
                return id
                    ? "Menjalankan baki konfigurasi otomatis saat Anda masuk ke Windows (0 = Nonaktif, 1 = Aktif)."
                    : "Starts the configuration tray automatically when you sign in to Windows (0 = Off, 1 = On).";
            }
            if (IsDirectoryKey(key))
            {
                return id
                    ? "Jalur folder untuk profil ini. Mendukung jalur relatif dan variabel lingkungan seperti %LOCALAPPDATA%."
                    : "Folder path for this profile. Relative paths and environment variables (such as %LOCALAPPDATA%) are supported.";
            }
            if (IsFilePathKey(key))
            {
                return id
                    ? "Jalur berkas untuk profil ini. Jalur relatif mengikuti folder profil atau akar data."
                    : "File path for this profile. Relative paths resolve against the profile or data root.";
            }
            if (IsBooleanValue(currentValue))
            {
                return id
                    ? "Pengaturan sakelar (0 = Nonaktif, 1 = Aktif). Klik Ubah atau ketik nilainya langsung."
                    : "Toggle setting (0 = Off, 1 = On). Click Toggle or edit the value directly.";
            }
            if (key.EndsWith("Seconds", StringComparison.OrdinalIgnoreCase) ||
                key.EndsWith("Minutes", StringComparison.OrdinalIgnoreCase) ||
                key.IndexOf("Delay", StringComparison.OrdinalIgnoreCase) >= 0 ||
                key.IndexOf("Timeout", StringComparison.OrdinalIgnoreCase) >= 0)
            {
                return id
                    ? "Durasi waktu untuk mengatur jeda, batas waktu, atau percobaan ulang."
                    : "Time duration controlling pacing, timeouts, or retry intervals.";
            }
            if (key.EndsWith("Limit", StringComparison.OrdinalIgnoreCase) ||
                key.EndsWith("Count", StringComparison.OrdinalIgnoreCase) ||
                key.EndsWith("Size", StringComparison.OrdinalIgnoreCase) ||
                key.StartsWith("Max", StringComparison.OrdinalIgnoreCase))
            {
                return id
                    ? "Batas numerik atau ukuran batch untuk memproses item."
                    : "Numeric limit or batch size controlling how many items are processed.";
            }
            return id
                ? "Pengaturan profil pada bagian [Settings]. Ubah nilainya lalu klik Simpan untuk menerapkan."
                : "Profile setting stored in [Settings]. Edit the value and click Save to apply.";
        }

        internal static bool IsDirectoryKey(string key)
        {
            if (String.IsNullOrWhiteSpace(key)) return false;
            return key.EndsWith("Directory", StringComparison.OrdinalIgnoreCase) ||
                key.EndsWith("Dir", StringComparison.OrdinalIgnoreCase) ||
                key.EndsWith("Folder", StringComparison.OrdinalIgnoreCase) ||
                key.EndsWith("Root", StringComparison.OrdinalIgnoreCase);
        }

        internal static bool IsFilePathKey(string key)
        {
            if (String.IsNullOrWhiteSpace(key)) return false;
            return key.EndsWith("Path", StringComparison.OrdinalIgnoreCase) ||
                key.EndsWith("File", StringComparison.OrdinalIgnoreCase);
        }

        internal static bool IsBooleanValue(string value)
        {
            if (value == null) return false;
            string t = value.Trim();
            return t == "0" || t == "1" ||
                String.Equals(t, "true", StringComparison.OrdinalIgnoreCase) ||
                String.Equals(t, "false", StringComparison.OrdinalIgnoreCase) ||
                String.Equals(t, "yes", StringComparison.OrdinalIgnoreCase) ||
                String.Equals(t, "no", StringComparison.OrdinalIgnoreCase);
        }

        internal static string ToggleBooleanValue(string value)
        {
            string t = (value ?? "").Trim();
            if (t == "1") return "0";
            if (t == "0") return "1";
            if (String.Equals(t, "true", StringComparison.OrdinalIgnoreCase)) return "false";
            if (String.Equals(t, "false", StringComparison.OrdinalIgnoreCase)) return "true";
            if (String.Equals(t, "yes", StringComparison.OrdinalIgnoreCase)) return "no";
            if (String.Equals(t, "no", StringComparison.OrdinalIgnoreCase)) return "yes";
            return "1";
        }

        public static string CanonicalKey(string key)
        {
            if (String.IsNullOrWhiteSpace(key)) return null;
            string trimmed = key.Trim();
            foreach (string known in Defaults().Keys)
                if (String.Equals(trimmed, known, StringComparison.OrdinalIgnoreCase))
                    return known;
            if (String.Equals(trimmed, "TrayTooltip", StringComparison.OrdinalIgnoreCase))
                return "TrayTooltip";
            if (trimmed.StartsWith("Label.", StringComparison.OrdinalIgnoreCase) && trimmed.Length > 6)
                return "Label." + trimmed.Substring(6);
            if (trimmed.StartsWith("Desc.", StringComparison.OrdinalIgnoreCase) && trimmed.Length > 5)
                return "Desc." + trimmed.Substring(5);
            if (trimmed.StartsWith("Command", StringComparison.OrdinalIgnoreCase) && trimmed.Length > 7)
                return trimmed;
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
            var rawEntries = new Dictionary<string, string>(StringComparer.OrdinalIgnoreCase);
            if (!String.IsNullOrWhiteSpace(iniPath) && File.Exists(iniPath))
            {
                try
                {
                    foreach (var entry in ManagedIniFile.LoadSection(IniSpec(iniPath), false))
                    {
                        if (!String.IsNullOrEmpty(entry.Key))
                            rawEntries[entry.Key] = entry.Value ?? "";
                    }
                }
                catch (Exception ex)
                {
                    Console.Error.WriteLine("Strings: " + ex.Message);
                }
            }

            string lang;
            if (!rawEntries.TryGetValue("Language", out lang))
                lang = "en";
            var values = DefaultsForLanguage(lang);
            foreach (var entry in rawEntries)
                values[entry.Key] = entry.Value;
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
                            var commandItems = new List<KeyValuePair<ManagedConfigurationCommand, MenuItem>>();
                            Action refreshUiStrings = delegate
                            {
                                uiStrings = ManagedConfigurationStrings.Load(spec.IniPath);
                                foreach (var pair in commandItems)
                                {
                                    string label = pair.Key.GetText != null
                                        ? pair.Key.GetText()
                                        : (!String.IsNullOrWhiteSpace(pair.Key.StringKey)
                                            ? ManagedConfigurationStrings.Get(uiStrings, pair.Key.StringKey, pair.Key.Text)
                                            : pair.Key.Text);
                                    if (!String.IsNullOrWhiteSpace(label))
                                        pair.Value.Text = label;
                                }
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
                                    if (command == null || (String.IsNullOrWhiteSpace(command.Text) && command.GetText == null) || command.Execute == null)
                                        throw new ArgumentException("Configuration commands require a label and handler.");
                                    var selected = command;
                                    string initialText = selected.GetText != null
                                        ? selected.GetText()
                                        : (!String.IsNullOrWhiteSpace(selected.StringKey)
                                            ? ManagedConfigurationStrings.Get(uiStrings, selected.StringKey, selected.Text)
                                            : selected.Text);
                                    var commandItem = new MenuItem(initialText, delegate
                                    {
                                        try { selected.Execute(); }
                                        catch (Exception ex) { MessageBox.Show(ex.Message, spec.ProductName, MessageBoxButtons.OK, MessageBoxIcon.Error); }
                                    });
                                    commandItems.Add(new KeyValuePair<ManagedConfigurationCommand, MenuItem>(selected, commandItem));
                                    menu.MenuItems.Add(commandItem);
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
                            string initialTooltip = ManagedConfigurationStrings.Get(uiStrings, "TrayTooltip", spec.ProductName + " - " + Path.GetFileName(spec.IniPath));
                            tray = ManagedTrayBaseline.CreateNotifyIcon(
                                SystemIcons.Application, initialTooltip, spec.ProductName, menu);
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

        [DllImport("uxtheme.dll", CharSet = CharSet.Unicode)]
        static extern int SetWindowTheme(IntPtr hwnd, string subAppName, string subIdList);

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

        static Color ResolveSystemAccentColor(bool dark)
        {
            Color fallback = dark ? Color.FromArgb(0, 120, 212) : Color.FromArgb(0, 103, 192);
            try
            {
                using (RegistryKey key = Registry.CurrentUser.OpenSubKey(@"Software\Microsoft\Windows\DWM", false))
                {
                    if (key != null)
                    {
                        object raw = key.GetValue("AccentColor");
                        if (raw is int)
                        {
                            uint abgr = unchecked((uint)(int)raw);
                            int r = (int)(abgr & 0xFF);
                            int g = (int)((abgr >> 8) & 0xFF);
                            int b = (int)((abgr >> 16) & 0xFF);
                            double lum = (0.299 * r + 0.587 * g + 0.114 * b) / 255.0;
                            if (dark && lum < 0.35)
                            {
                                r = Math.Min(255, r + 45);
                                g = Math.Min(255, g + 45);
                                b = Math.Min(255, b + 45);
                            }
                            else if (!dark && lum > 0.62)
                            {
                                r = Math.Max(0, (int)(r * 0.72));
                                g = Math.Max(0, (int)(g * 0.72));
                                b = Math.Max(0, (int)(b * 0.72));
                            }
                            return Color.FromArgb(r, g, b);
                        }
                    }
                }
            }
            catch { }
            return fallback;
        }

        static Color BlendColor(Color first, Color second, int secondPercent)
        {
            int firstPercent = 100 - secondPercent;
            return Color.FromArgb(
                (first.R * firstPercent + second.R * secondPercent) / 100,
                (first.G * firstPercent + second.G * secondPercent) / 100,
                (first.B * firstPercent + second.B * secondPercent) / 100);
        }

        static Font CreateFluentFont(string preferredFamily, float size, FontStyle style)
        {
            try
            {
                var candidate = new Font(preferredFamily, size, style);
                if (String.Equals(candidate.FontFamily.Name, preferredFamily, StringComparison.OrdinalIgnoreCase))
                    return candidate;
                candidate.Dispose();
            }
            catch { }
            return new Font("Segoe UI", size, style);
        }

        static string BuildMonogram(string productName)
        {
            if (String.IsNullOrWhiteSpace(productName)) return "CF";
            string trimmed = productName.Trim();
            var capitals = new List<char>();
            for (int i = 0; i < trimmed.Length; ++i)
            {
                if (Char.IsUpper(trimmed[i]) && (i == 0 || !Char.IsUpper(trimmed[i - 1])))
                    capitals.Add(trimmed[i]);
            }
            if (capitals.Count >= 2)
                return new string(new[] { capitals[0], capitals[1] });
            string letters = new string(trimmed.Where(Char.IsLetterOrDigit).Take(2).ToArray()).ToUpperInvariant();
            return letters.Length > 0 ? letters : "CF";
        }

        static void TryApplyFluentWindowChrome(IntPtr hwnd, bool dark)
        {
            if (hwnd == IntPtr.Zero) return;
            try
            {
                if (dark)
                {
                    int darkValue = 1;
                    // DWMWA_USE_IMMERSIVE_DARK_MODE: 20 on Win10 20H1+/Win11, 19 on Win10 1903/1909
                    if (DwmSetWindowAttribute(hwnd, 20, ref darkValue, sizeof(int)) != 0)
                        DwmSetWindowAttribute(hwnd, 19, ref darkValue, sizeof(int));
                }
                // DWMWA_WINDOW_CORNER_PREFERENCE = 33, DWMWCP_ROUND = 2 (Windows 11)
                int cornerPref = 2;
                DwmSetWindowAttribute(hwnd, 33, ref cornerPref, sizeof(int));
            }
            catch { }
        }

        static void TryApplyDarkControlTheme(IntPtr hwnd, bool dark)
        {
            if (hwnd == IntPtr.Zero || !dark) return;
            try { SetWindowTheme(hwnd, "DarkMode_Explorer", null); }
            catch { }
        }

        static GraphicsPath CreateRoundedRectPath(Rectangle bounds, int radius)
        {
            var path = new GraphicsPath();
            int diameter = Math.Max(2, radius * 2);
            if (bounds.Width < diameter) diameter = Math.Max(2, bounds.Width);
            if (bounds.Height < diameter) diameter = Math.Max(2, bounds.Height);
            Rectangle arc = new Rectangle(bounds.Location, new Size(diameter, diameter));
            path.AddArc(arc, 180, 90);
            arc.X = bounds.Right - diameter;
            path.AddArc(arc, 270, 90);
            arc.Y = bounds.Bottom - diameter;
            path.AddArc(arc, 0, 90);
            arc.X = bounds.Left;
            path.AddArc(arc, 90, 90);
            path.CloseFigure();
            return path;
        }

        sealed class FluentRoundedPanel : Panel
        {
            public Color SurfaceColor;
            public Color BorderColor;
            public int CornerRadius;

            public FluentRoundedPanel()
            {
                DoubleBuffered = true;
                ResizeRedraw = true;
                CornerRadius = 6;
            }

            protected override void OnPaint(PaintEventArgs e)
            {
                base.OnPaint(e);
                e.Graphics.SmoothingMode = SmoothingMode.AntiAlias;
                Rectangle rect = new Rectangle(0, 0, Width - 1, Height - 1);
                if (rect.Width <= 1 || rect.Height <= 1) return;
                using (GraphicsPath gp = CreateRoundedRectPath(rect, CornerRadius))
                using (Brush fill = new SolidBrush(SurfaceColor))
                using (Pen border = new Pen(BorderColor, 1f))
                {
                    e.Graphics.FillPath(fill, gp);
                    e.Graphics.DrawPath(border, gp);
                }
            }
        }

        sealed class FluentRoundedButton : Button
        {
            public Color FillNormal;
            public Color FillHover;
            public Color FillDown;
            public Color BorderColor;
            public bool DrawBorder;
            public int CornerRadius;
            bool hovered;
            bool pressed;

            public FluentRoundedButton()
            {
                DoubleBuffered = true;
                ResizeRedraw = true;
                FlatStyle = FlatStyle.Flat;
                FlatAppearance.BorderSize = 0;
                Cursor = Cursors.Hand;
                CornerRadius = 6;
            }

            protected override void OnMouseEnter(EventArgs e) { hovered = true; Invalidate(); base.OnMouseEnter(e); }
            protected override void OnMouseLeave(EventArgs e) { hovered = false; pressed = false; Invalidate(); base.OnMouseLeave(e); }
            protected override void OnMouseDown(MouseEventArgs mevent) { pressed = true; Invalidate(); base.OnMouseDown(mevent); }
            protected override void OnMouseUp(MouseEventArgs mevent) { pressed = false; Invalidate(); base.OnMouseUp(mevent); }

            protected override void OnPaint(PaintEventArgs pevent)
            {
                Color parentBg = Parent != null ? Parent.BackColor : BackColor;
                using (Brush clear = new SolidBrush(parentBg))
                    pevent.Graphics.FillRectangle(clear, ClientRectangle);

                pevent.Graphics.SmoothingMode = SmoothingMode.AntiAlias;
                Color fillColor = !Enabled
                    ? BlendColor(FillNormal, parentBg, 45)
                    : (pressed ? FillDown : (hovered ? FillHover : FillNormal));
                Rectangle rect = new Rectangle(0, 0, Width - 1, Height - 1);
                if (rect.Width > 1 && rect.Height > 1)
                {
                    using (GraphicsPath gp = CreateRoundedRectPath(rect, CornerRadius))
                    using (Brush fill = new SolidBrush(fillColor))
                    {
                        pevent.Graphics.FillPath(fill, gp);
                        if (DrawBorder)
                        {
                            using (Pen pen = new Pen(BorderColor, 1f))
                                pevent.Graphics.DrawPath(pen, gp);
                        }
                    }
                }
                TextFormatFlags flags = TextFormatFlags.HorizontalCenter | TextFormatFlags.VerticalCenter | TextFormatFlags.EndEllipsis | TextFormatFlags.SingleLine;
                Color fg = Enabled ? ForeColor : BlendColor(ForeColor, fillColor, 50);
                TextRenderer.DrawText(pevent.Graphics, Text, Font, ClientRectangle, fg, flags);
            }
        }

        internal static Form CreateEditor(ManagedConfigurationTraySpec spec, Action<Form, string> reportError)
        {
            if (reportError == null) throw new ArgumentNullException("reportError");
            var editor = new ManagedConfigurationEditor(spec);
            var originalValues = editor.Values;
            var form = new Form();
            Font titleFont = null;
            Font bodyFont = null;
            Font bodyBoldFont = null;
            Font headerFont = null;
            Font smallFont = null;
            Font badgeFont = null;
            try
            {
                bool dark = IsAppsDarkThemeEnabled();
                Color accentBg = ResolveSystemAccentColor(dark);
                Color accentHover = BlendColor(accentBg, dark ? Color.White : Color.Black, dark ? 14 : 10);
                Color accentDown = BlendColor(accentBg, Color.Black, 18);
                Color accentText = (0.299 * accentBg.R + 0.587 * accentBg.G + 0.114 * accentBg.B) > 165 ? Color.FromArgb(20, 20, 20) : Color.White;

                Color formBg = dark ? Color.FromArgb(32, 32, 32) : Color.FromArgb(243, 243, 243);
                Color surfaceBg = dark ? Color.FromArgb(43, 43, 43) : Color.White;
                Color altRowBg = dark ? Color.FromArgb(48, 48, 48) : Color.FromArgb(249, 249, 250);
                Color headerBg = dark ? Color.FromArgb(39, 39, 39) : Color.FromArgb(246, 246, 247);
                Color borderSubtle = dark ? Color.FromArgb(62, 62, 62) : Color.FromArgb(224, 224, 224);
                Color textPrimary = dark ? Color.FromArgb(245, 245, 245) : Color.FromArgb(26, 26, 26);
                Color textMuted = dark ? Color.FromArgb(170, 170, 170) : Color.FromArgb(95, 95, 95);
                Color selBg = BlendColor(surfaceBg, accentBg, dark ? 35 : 16);
                Color selFg = textPrimary;
                Color secondaryBg = dark ? Color.FromArgb(51, 51, 51) : Color.White;
                Color secondaryHover = dark ? Color.FromArgb(60, 60, 60) : Color.FromArgb(246, 246, 246);
                Color secondaryDown = dark ? Color.FromArgb(43, 43, 43) : Color.FromArgb(236, 236, 236);
                Color secondaryBorder = dark ? Color.FromArgb(74, 74, 74) : Color.FromArgb(208, 208, 208);

                titleFont = CreateFluentFont("Segoe UI Variable Display", 13.0f, FontStyle.Bold);
                bodyFont = CreateFluentFont("Segoe UI Variable Text", 9.5f, FontStyle.Regular);
                bodyBoldFont = CreateFluentFont("Segoe UI Variable Text", 9.5f, FontStyle.Bold);
                headerFont = CreateFluentFont("Segoe UI Variable Text", 8.75f, FontStyle.Bold);
                smallFont = CreateFluentFont("Segoe UI Variable Text", 8.5f, FontStyle.Regular);
                badgeFont = CreateFluentFont("Segoe UI Variable Display", 10.5f, FontStyle.Bold);

                var uiStrings = ManagedConfigurationStrings.Load(spec.IniPath);
                string searchPlaceholder = ManagedConfigurationStrings.Get(uiStrings, "SearchPlaceholder", "Filter settings...");
                string browseText = ManagedConfigurationStrings.Get(uiStrings, "ButtonBrowse", "Browse...");
                string toggleText = ManagedConfigurationStrings.Get(uiStrings, "ButtonToggle", "Toggle");
                string openFolderText = ManagedConfigurationStrings.Get(uiStrings, "ButtonOpenFolder", "Open folder");
                string settingCountFmt = ManagedConfigurationStrings.Get(uiStrings, "SettingCountFormat", "{0} settings");
                string filteredCountFmt = ManagedConfigurationStrings.Get(uiStrings, "FilteredCountFormat", "{0} of {1} settings");
                string unsavedFmt = ManagedConfigurationStrings.Get(uiStrings, "UnsavedChangesFormat", "{0} unsaved change(s)");

                var grid = new DataGridView { Name = "ConfigurationSettingsGrid" };
                var searchBar = new Panel { Name = "ConfigurationSearchBar" };
                var path = new Label { Name = "ConfigurationProfilePath" };
                var header = new Panel { Name = "ConfigurationHeader" };
                var inspectorHost = new Panel { Name = "ConfigurationInspectorHost" };
                var inspector = new FluentRoundedPanel
                {
                    Name = "ConfigurationInspector",
                    SurfaceColor = surfaceBg,
                    BorderColor = borderSubtle,
                    CornerRadius = 6
                };
                inspectorHost.Controls.Add(inspector);
                var buttons = new FlowLayoutPanel { Name = "ConfigurationButtons" };
                var save = new FluentRoundedButton
                {
                    Name = "ConfigurationSaveButton",
                    FillNormal = accentBg,
                    FillHover = accentHover,
                    FillDown = accentDown,
                    DrawBorder = false
                };
                var cancel = new FluentRoundedButton
                {
                    Name = "ConfigurationCancelButton",
                    FillNormal = secondaryBg,
                    FillHover = secondaryHover,
                    FillDown = secondaryDown,
                    BorderColor = secondaryBorder,
                    DrawBorder = true
                };
                var dirtyLabel = new Label { Name = "ConfigurationDirtyLabel" };

                buttons.Controls.Add(cancel);
                buttons.Controls.Add(save);
                buttons.Controls.Add(dirtyLabel);

                // Dock Z-order: Fill first, then innermost-to-outermost Top and Bottom.
                // Ensures path.Bottom <= grid.Top <= inspector.Top <= buttons.Top.
                form.Controls.Add(grid);
                form.Controls.Add(searchBar);
                form.Controls.Add(path);
                form.Controls.Add(header);
                form.Controls.Add(inspectorHost);
                form.Controls.Add(buttons);

                form.SuspendLayout();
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
                form.Padding = new Padding(16, 12, 16, 12);
                form.ClientSize = new Size(800, 520);
                form.MinimumSize = new Size(560, 400);
                form.MinimizeBox = false;
                form.ShowIcon = false;
                form.HandleCreated += delegate
                {
                    TryApplyFluentWindowChrome(form.Handle, dark);
                    TryApplyDarkControlTheme(form.Handle, dark);
                    TryApplyDarkControlTheme(grid.Handle, dark);
                };
                form.Disposed += delegate
                {
                    if (titleFont != null) { titleFont.Dispose(); titleFont = null; }
                    if (bodyFont != null) { bodyFont.Dispose(); bodyFont = null; }
                    if (bodyBoldFont != null) { bodyBoldFont.Dispose(); bodyBoldFont = null; }
                    if (headerFont != null) { headerFont.Dispose(); headerFont = null; }
                    if (smallFont != null) { smallFont.Dispose(); smallFont = null; }
                    if (badgeFont != null) { badgeFont.Dispose(); badgeFont = null; }
                };

                // Header Banner (ADBController-inspired monogram badge + title + subtitle + Open Folder)
                header.Dock = DockStyle.Top;
                header.Height = 56;
                header.BackColor = formBg;
                header.Padding = new Padding(0, 0, 0, 6);

                string monogram = BuildMonogram(spec.ProductName);
                var badge = new Panel { Name = "ConfigurationBadge", Size = new Size(38, 38), Location = new Point(0, 5), BackColor = formBg };
                badge.Paint += delegate(object sender, PaintEventArgs pe)
                {
                    pe.Graphics.SmoothingMode = SmoothingMode.AntiAlias;
                    Rectangle r = new Rectangle(0, 0, badge.Width - 1, badge.Height - 1);
                    using (GraphicsPath gp = CreateRoundedRectPath(r, 8))
                    using (Brush br = new SolidBrush(accentBg))
                        pe.Graphics.FillPath(br, gp);
                    TextRenderer.DrawText(pe.Graphics, monogram, badgeFont, badge.ClientRectangle, accentText,
                        TextFormatFlags.HorizontalCenter | TextFormatFlags.VerticalCenter | TextFormatFlags.SingleLine);
                };

                var openFolderBtn = new FluentRoundedButton
                {
                    Name = "ConfigurationOpenFolderButton",
                    Text = openFolderText,
                    Font = smallFont,
                    Size = new Size(98, 30),
                    Dock = DockStyle.Right,
                    FillNormal = secondaryBg,
                    FillHover = secondaryHover,
                    FillDown = secondaryDown,
                    BorderColor = secondaryBorder,
                    DrawBorder = true,
                    ForeColor = textPrimary,
                    TabStop = false
                };
                openFolderBtn.Click += delegate
                {
                    try
                    {
                        string dir = String.IsNullOrWhiteSpace(spec.IniPath) ? null : Path.GetDirectoryName(Path.GetFullPath(spec.IniPath));
                        if (!String.IsNullOrWhiteSpace(dir) && Directory.Exists(dir))
                        {
                            string explorerPath = Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.Windows), "explorer.exe");
                            using (Process p = Process.Start(new ProcessStartInfo(explorerPath, ManagedConfigurationStartup.QuoteArgument(dir)) { UseShellExecute = true })) { }
                        }
                    }
                    catch { }
                };

                var headerTextHost = new Panel { Dock = DockStyle.Fill, BackColor = formBg, Padding = new Padding(50, 0, 10, 0) };
                string versionSuffix = String.IsNullOrWhiteSpace(spec.Version) ? "" : ("  v" + spec.Version);
                var titleLabel = new Label
                {
                    Name = "ConfigurationHeaderTitle",
                    Text = (spec.ProductName ?? "Configuration") + versionSuffix,
                    Font = titleFont,
                    ForeColor = textPrimary,
                    BackColor = formBg,
                    AutoEllipsis = true,
                    Dock = DockStyle.Top,
                    Height = 27,
                    TextAlign = ContentAlignment.BottomLeft
                };
                var subtitleLabel = new Label
                {
                    Name = "ConfigurationHeaderSubtitle",
                    Text = ManagedConfigurationStrings.Get(uiStrings, "EditorSubtitle", "Edit profile settings. Changes are validated before saving."),
                    Font = smallFont,
                    ForeColor = textMuted,
                    BackColor = formBg,
                    AutoEllipsis = true,
                    Dock = DockStyle.Top,
                    Height = 20,
                    TextAlign = ContentAlignment.TopLeft
                };
                headerTextHost.Controls.Add(subtitleLabel);
                headerTextHost.Controls.Add(titleLabel);

                var openFolderHost = new Panel { Dock = DockStyle.Right, Width = 104, BackColor = formBg, Padding = new Padding(6, 9, 0, 11) };
                openFolderHost.Controls.Add(openFolderBtn);

                header.Controls.Add(headerTextHost);
                header.Controls.Add(openFolderHost);
                header.Controls.Add(badge);
                badge.BringToFront();

                // Profile path label (direct child of form for layout tests)
                path.Text = spec.IniPath;
                path.Font = smallFont;
                path.ForeColor = textMuted;
                path.BackColor = formBg;
                path.AutoEllipsis = true;
                path.TextAlign = ContentAlignment.MiddleLeft;
                path.Dock = DockStyle.Top;
                path.Height = 24;
                path.Padding = new Padding(2, 0, 2, 4);

                // Fluent Search / Filter bar
                searchBar.Dock = DockStyle.Top;
                searchBar.Height = 38;
                searchBar.BackColor = formBg;
                searchBar.Padding = new Padding(0, 2, 0, 6);

                var searchBoxCard = new FluentRoundedPanel
                {
                    Dock = DockStyle.Fill,
                    SurfaceColor = surfaceBg,
                    BorderColor = borderSubtle,
                    CornerRadius = 6,
                    Padding = new Padding(10, 5, 10, 4)
                };
                var searchBox = new TextBox
                {
                    Name = "ConfigurationSearchBox",
                    BorderStyle = BorderStyle.None,
                    Dock = DockStyle.Fill,
                    BackColor = surfaceBg,
                    ForeColor = textMuted,
                    Font = bodyFont,
                    Text = searchPlaceholder
                };
                bool searchIsPlaceholder = true;
                searchBoxCard.Controls.Add(searchBox);

                var countLabel = new Label
                {
                    Name = "ConfigurationCountLabel",
                    Dock = DockStyle.Right,
                    Width = 140,
                    Font = smallFont,
                    ForeColor = textMuted,
                    BackColor = formBg,
                    TextAlign = ContentAlignment.MiddleRight
                };
                searchBar.Controls.Add(searchBoxCard);
                searchBar.Controls.Add(countLabel);

                // Settings Grid (direct child of form)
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
                grid.GridColor = borderSubtle;
                grid.BorderStyle = BorderStyle.FixedSingle;
                grid.CellBorderStyle = DataGridViewCellBorderStyle.SingleHorizontal;
                grid.EnableHeadersVisualStyles = false;
                grid.ColumnHeadersBorderStyle = DataGridViewHeaderBorderStyle.Single;
                grid.ColumnHeadersHeightSizeMode = DataGridViewColumnHeadersHeightSizeMode.DisableResizing;
                grid.ColumnHeadersHeight = 36;
                grid.RowTemplate.Height = 34;
                grid.ColumnHeadersDefaultCellStyle.BackColor = headerBg;
                grid.ColumnHeadersDefaultCellStyle.ForeColor = textMuted;
                grid.ColumnHeadersDefaultCellStyle.SelectionBackColor = headerBg;
                grid.ColumnHeadersDefaultCellStyle.SelectionForeColor = textMuted;
                grid.ColumnHeadersDefaultCellStyle.Font = headerFont;
                grid.ColumnHeadersDefaultCellStyle.Padding = new Padding(10, 0, 10, 0);
                grid.DefaultCellStyle.BackColor = surfaceBg;
                grid.DefaultCellStyle.ForeColor = textPrimary;
                grid.DefaultCellStyle.SelectionBackColor = selBg;
                grid.DefaultCellStyle.SelectionForeColor = selFg;
                grid.DefaultCellStyle.Padding = new Padding(10, 4, 10, 4);
                grid.AlternatingRowsDefaultCellStyle.BackColor = altRowBg;
                grid.AlternatingRowsDefaultCellStyle.ForeColor = textPrimary;
                grid.AlternatingRowsDefaultCellStyle.SelectionBackColor = selBg;
                grid.AlternatingRowsDefaultCellStyle.SelectionForeColor = selFg;

                grid.Columns.Add(new DataGridViewTextBoxColumn
                {
                    Name = "Setting",
                    HeaderText = ManagedConfigurationStrings.Get(uiStrings, "ColumnSetting", "Setting"),
                    ReadOnly = true,
                    FillWeight = 40
                });
                grid.Columns.Add(new DataGridViewTextBoxColumn
                {
                    Name = "Value",
                    HeaderText = ManagedConfigurationStrings.Get(uiStrings, "ColumnValue", "Value"),
                    FillWeight = 60
                });
                foreach (var entry in originalValues.OrderBy(entry => entry.Key, StringComparer.OrdinalIgnoreCase))
                {
                    int rowIdx = grid.Rows.Add(entry.Key, entry.Value);
                    grid.Rows[rowIdx].Cells[0].Style.ForeColor = textPrimary;
                    if (spec.ReadOnlySetting != null && spec.ReadOnlySetting(entry.Key))
                    {
                        grid.Rows[rowIdx].Cells[1].ReadOnly = true;
                        grid.Rows[rowIdx].Cells[1].Style.ForeColor = textMuted;
                        grid.Rows[rowIdx].Cells[1].ToolTipText = ManagedConfigurationStrings.Get(
                            uiStrings, "ReadOnlyHint", "Managed by the application; use its dedicated action to change this value.");
                    }
                }

                // Render friendly human-readable labels in Column 0 while preserving exact INI keys in Cells[0].Value
                grid.CellFormatting += delegate(object sender, DataGridViewCellFormattingEventArgs e)
                {
                    if (e.ColumnIndex == 0 && e.RowIndex >= 0 && e.Value is string)
                    {
                        e.Value = ManagedConfigurationStrings.FriendlyLabel(uiStrings, (string)e.Value);
                        e.FormattingApplied = true;
                    }
                };

                // Contextual Inspector Card (below grid, above buttons, with subtle breathing room)
                inspectorHost.Dock = DockStyle.Bottom;
                inspectorHost.Height = 66;
                inspectorHost.BackColor = formBg;
                inspectorHost.Padding = new Padding(0, 8, 0, 0);
                inspector.Dock = DockStyle.Fill;
                inspector.Padding = new Padding(12, 8, 12, 8);

                var quickActionBtn = new FluentRoundedButton
                {
                    Name = "ConfigurationQuickActionButton",
                    Text = toggleText,
                    Font = smallFont,
                    Size = new Size(92, 30),
                    Dock = DockStyle.Right,
                    FillNormal = secondaryBg,
                    FillHover = secondaryHover,
                    FillDown = secondaryDown,
                    BorderColor = secondaryBorder,
                    DrawBorder = true,
                    ForeColor = textPrimary,
                    Visible = false,
                    Enabled = false,
                    TabStop = false
                };
                var quickActionHost = new Panel { Dock = DockStyle.Right, Width = 100, BackColor = surfaceBg, Padding = new Padding(8, 6, 0, 6), Visible = false };
                quickActionHost.Controls.Add(quickActionBtn);

                var inspectorTextHost = new Panel { Dock = DockStyle.Fill, BackColor = surfaceBg };
                var inspectorKeyLabel = new Label
                {
                    Name = "ConfigurationInspectorTitle",
                    Dock = DockStyle.Top,
                    Height = 20,
                    Font = bodyBoldFont,
                    ForeColor = textPrimary,
                    BackColor = surfaceBg,
                    AutoEllipsis = true
                };
                var inspectorDescLabel = new Label
                {
                    Name = "ConfigurationInspectorDescription",
                    Dock = DockStyle.Fill,
                    Font = smallFont,
                    ForeColor = textMuted,
                    BackColor = surfaceBg,
                    AutoEllipsis = true
                };
                inspectorTextHost.Controls.Add(inspectorDescLabel);
                inspectorTextHost.Controls.Add(inspectorKeyLabel);
                inspector.Controls.Add(inspectorTextHost);
                inspector.Controls.Add(quickActionHost);

                // Spacer between grid and inspector is handled by Padding; keep buttons clean
                buttons.Dock = DockStyle.Bottom;
                buttons.Height = 46;
                buttons.BackColor = formBg;
                buttons.Padding = new Padding(0, 12, 0, 0);
                buttons.FlowDirection = FlowDirection.RightToLeft;
                buttons.WrapContents = false;

                save.Text = ManagedConfigurationStrings.Get(uiStrings, "ButtonSave", "Save");
                save.Font = bodyBoldFont;
                save.Size = new Size(98, 32);
                save.Margin = new Padding(8, 0, 0, 0);
                save.ForeColor = accentText;

                cancel.Text = ManagedConfigurationStrings.Get(uiStrings, "ButtonCancel", "Cancel");
                cancel.Font = bodyFont;
                cancel.Size = new Size(98, 32);
                cancel.Margin = new Padding(0);
                cancel.ForeColor = textPrimary;
                cancel.DialogResult = DialogResult.Cancel;
                cancel.CausesValidation = false;

                dirtyLabel.Text = "";
                dirtyLabel.Font = smallFont;
                dirtyLabel.ForeColor = accentBg;
                dirtyLabel.BackColor = formBg;
                dirtyLabel.AutoSize = true;
                dirtyLabel.Margin = new Padding(0, 8, 12, 0);

                Action updateDirtyAndCounts = delegate
                {
                    int dirty = 0;
                    int visible = 0;
                    foreach (DataGridViewRow r in grid.Rows)
                    {
                        if (r.Visible) ++visible;
                        string key = (string)r.Cells[0].Value;
                        string val = Convert.ToString(r.Cells[1].Value) ?? "";
                        string orig;
                        bool changed = originalValues.TryGetValue(key, out orig) && !String.Equals(val, orig ?? "", StringComparison.Ordinal);
                        if (changed) ++dirty;
                        r.Cells[1].Style.Font = changed ? bodyBoldFont : bodyFont;
                    }
                    dirtyLabel.Text = dirty > 0 ? FormatTitle(unsavedFmt, "{0} unsaved change(s)", dirty.ToString(CultureInfo.InvariantCulture)) : "";
                    if (visible == grid.Rows.Count)
                        countLabel.Text = FormatTitle(settingCountFmt, "{0} settings", grid.Rows.Count.ToString(CultureInfo.InvariantCulture));
                    else
                    {
                        try { countLabel.Text = String.Format(filteredCountFmt, visible, grid.Rows.Count); }
                        catch (FormatException) { countLabel.Text = visible + " / " + grid.Rows.Count; }
                    }
                };

                Action updateInspector = delegate
                {
                    DataGridViewRow current = grid.CurrentRow;
                    if (current == null || !current.Visible)
                    {
                        inspectorKeyLabel.Text = "";
                        inspectorDescLabel.Text = ManagedConfigurationStrings.Get(uiStrings, "NoSelectionHint", "Select a setting to see details or edit its value.");
                        quickActionHost.Visible = false;
                        quickActionBtn.Visible = false;
                        quickActionBtn.Enabled = false;
                        quickActionBtn.Tag = null;
                        return;
                    }
                    string key = (string)current.Cells[0].Value;
                    string val = Convert.ToString(current.Cells[1].Value) ?? "";
                    bool ro = spec.ReadOnlySetting != null && spec.ReadOnlySetting(key);
                    string friendly = ManagedConfigurationStrings.FriendlyLabel(uiStrings, key);
                    inspectorKeyLabel.Text = String.Equals(friendly, key, StringComparison.Ordinal)
                        ? key
                        : (friendly + "  (" + key + ")");
                    inspectorDescLabel.Text = ManagedConfigurationStrings.FriendlyDescription(uiStrings, key, val, ro);

                    if (ro)
                    {
                        quickActionHost.Visible = false;
                        quickActionBtn.Visible = false;
                        quickActionBtn.Enabled = false;
                        quickActionBtn.Tag = null;
                    }
                    else if (ManagedConfigurationStrings.IsBooleanValue(val) || String.Equals(key, ManagedConfigurationStartup.Key, StringComparison.OrdinalIgnoreCase))
                    {
                        quickActionBtn.Text = toggleText;
                        quickActionBtn.Tag = "toggle";
                        quickActionBtn.Enabled = true;
                        quickActionHost.Visible = true;
                        quickActionBtn.Visible = true;
                    }
                    else if (ManagedConfigurationStrings.IsDirectoryKey(key))
                    {
                        quickActionBtn.Text = browseText;
                        quickActionBtn.Tag = "folder";
                        quickActionBtn.Enabled = true;
                        quickActionHost.Visible = true;
                        quickActionBtn.Visible = true;
                    }
                    else if (ManagedConfigurationStrings.IsFilePathKey(key))
                    {
                        quickActionBtn.Text = browseText;
                        quickActionBtn.Tag = "file";
                        quickActionBtn.Enabled = true;
                        quickActionHost.Visible = true;
                        quickActionBtn.Visible = true;
                    }
                    else
                    {
                        quickActionHost.Visible = false;
                        quickActionBtn.Visible = false;
                        quickActionBtn.Enabled = false;
                        quickActionBtn.Tag = null;
                    }
                };

                quickActionBtn.Click += delegate
                {
                    DataGridViewRow current = grid.CurrentRow;
                    if (current == null || current.Cells[1].ReadOnly) return;
                    string mode = quickActionBtn.Tag as string;
                    string currentVal = Convert.ToString(current.Cells[1].Value) ?? "";
                    if (mode == "toggle")
                    {
                        current.Cells[1].Value = ManagedConfigurationStrings.ToggleBooleanValue(currentVal);
                        updateDirtyAndCounts();
                        updateInspector();
                    }
                    else if (mode == "folder")
                    {
                        using (var dlg = new FolderBrowserDialog())
                        {
                            string expanded = Environment.ExpandEnvironmentVariables(currentVal);
                            if (!String.IsNullOrWhiteSpace(expanded) && Directory.Exists(expanded))
                                dlg.SelectedPath = expanded;
                            if (dlg.ShowDialog(form) == DialogResult.OK && !String.IsNullOrWhiteSpace(dlg.SelectedPath))
                            {
                                current.Cells[1].Value = dlg.SelectedPath;
                                updateDirtyAndCounts();
                                updateInspector();
                            }
                        }
                    }
                    else if (mode == "file")
                    {
                        using (var dlg = new OpenFileDialog { CheckFileExists = false })
                        {
                            string expanded = Environment.ExpandEnvironmentVariables(currentVal);
                            if (!String.IsNullOrWhiteSpace(expanded))
                            {
                                string dir = Path.GetDirectoryName(expanded);
                                if (!String.IsNullOrWhiteSpace(dir) && Directory.Exists(dir))
                                    dlg.InitialDirectory = dir;
                                dlg.FileName = Path.GetFileName(expanded);
                            }
                            if (dlg.ShowDialog(form) == DialogResult.OK && !String.IsNullOrWhiteSpace(dlg.FileName))
                            {
                                current.Cells[1].Value = dlg.FileName;
                                updateDirtyAndCounts();
                                updateInspector();
                            }
                        }
                    }
                };

                Action applyFilter = delegate
                {
                    grid.EndEdit();
                    string query = searchIsPlaceholder ? "" : (searchBox.Text ?? "").Trim();
                    DataGridViewRow firstVisible = null;
                    foreach (DataGridViewRow r in grid.Rows)
                    {
                        string key = (string)r.Cells[0].Value ?? "";
                        string friendly = ManagedConfigurationStrings.FriendlyLabel(uiStrings, key);
                        bool match = String.IsNullOrEmpty(query) ||
                            key.IndexOf(query, StringComparison.OrdinalIgnoreCase) >= 0 ||
                            friendly.IndexOf(query, StringComparison.OrdinalIgnoreCase) >= 0;
                        if (r.Visible != match)
                        {
                            if (!match && grid.CurrentRow == r)
                                grid.CurrentCell = null;
                            r.Visible = match;
                        }
                        if (match && firstVisible == null)
                            firstVisible = r;
                    }
                    if (grid.CurrentRow == null && firstVisible != null)
                        grid.CurrentCell = firstVisible.Cells[1];
                    updateDirtyAndCounts();
                    updateInspector();
                };

                searchBox.Enter += delegate
                {
                    if (searchIsPlaceholder)
                    {
                        searchIsPlaceholder = false;
                        searchBox.Text = "";
                        searchBox.ForeColor = textPrimary;
                    }
                    searchBoxCard.BorderColor = accentBg;
                    searchBoxCard.Invalidate();
                };
                searchBox.Leave += delegate
                {
                    if (String.IsNullOrWhiteSpace(searchBox.Text))
                    {
                        searchIsPlaceholder = true;
                        searchBox.Text = searchPlaceholder;
                        searchBox.ForeColor = textMuted;
                    }
                    searchBoxCard.BorderColor = borderSubtle;
                    searchBoxCard.Invalidate();
                };
                searchBox.TextChanged += delegate
                {
                    if (searchIsPlaceholder)
                    {
                        if (!String.Equals(searchBox.Text, searchPlaceholder, StringComparison.Ordinal))
                        {
                            searchIsPlaceholder = false;
                            searchBox.ForeColor = textPrimary;
                            applyFilter();
                        }
                        return;
                    }
                    applyFilter();
                };

                grid.SelectionChanged += delegate { updateInspector(); };
                grid.CellValueChanged += delegate { updateDirtyAndCounts(); updateInspector(); };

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
                if (grid.Rows.Count > 0)
                    grid.CurrentCell = grid.Rows[0].Cells[1];
                updateDirtyAndCounts();
                updateInspector();
                return form;
            }
            catch
            {
                if (titleFont != null) titleFont.Dispose();
                if (bodyFont != null) bodyFont.Dispose();
                if (bodyBoldFont != null) bodyBoldFont.Dispose();
                if (headerFont != null) headerFont.Dispose();
                if (smallFont != null) smallFont.Dispose();
                if (badgeFont != null) badgeFont.Dispose();
                form.Dispose();
                throw;
            }
        }
    }
}
