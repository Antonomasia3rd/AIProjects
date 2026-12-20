using System;
using System.Collections.Generic;
using System.Globalization;
using System.IO;
using System.Security.Principal;
using System.Text;
using System.Threading;

namespace AIProjects.Dependencies
{
    public sealed class ManagedIniFileSpec
    {
        public string FilePath;
        public string SectionName;
        public string DefaultContents;
        public Action<string> Log;
        public int MutationWaitMilliseconds = 10000;
        public long MaximumBytes = 16L * 1024L * 1024L;
    }

    // A document specification has the same path, limits and lock identity as
    // a section specification, but does not pick one section to edit.
    public sealed class ManagedIniDocumentSpec
    {
        public string FilePath;
        public string DefaultContents;
        public Action<string> Log;
        public int MutationWaitMilliseconds = 10000;
        public long MaximumBytes = 16L * 1024L * 1024L;
    }

    // Section and key are separate so dots in either name remain unambiguous.
    public sealed class ManagedIniSetting
    {
        public string SectionName { get; private set; }
        public string Key { get; private set; }
        public string Value { get; private set; }

        public ManagedIniSetting(string sectionName, string key, string value)
        {
            SectionName = sectionName;
            Key = key;
            Value = value;
        }
    }

    // Effective values from all named sections. Repeated sections merge and
    // the last assignment wins, just as with LoadSection. Returned sections
    // are copies, so inspecting or validating a snapshot cannot mutate it.
    public sealed class ManagedIniDocumentSnapshot
    {
        readonly Dictionary<string, Dictionary<string, string>> sections;

        internal ManagedIniDocumentSnapshot(Dictionary<string, Dictionary<string, string>> values)
        {
            sections = values;
        }

        public IEnumerable<string> Sections
        {
            get { return new List<string>(sections.Keys); }
        }

        public bool ContainsSection(string sectionName)
        {
            if (sectionName == null) throw new ArgumentNullException("sectionName");
            return sections.ContainsKey(sectionName);
        }

        public Dictionary<string, string> GetSection(string sectionName)
        {
            if (sectionName == null) throw new ArgumentNullException("sectionName");
            Dictionary<string, string> values;
            return sections.TryGetValue(sectionName, out values)
                ? new Dictionary<string, string>(values, StringComparer.OrdinalIgnoreCase)
                : new Dictionary<string, string>(StringComparer.OrdinalIgnoreCase);
        }

        public bool TryGetValue(string sectionName, string key, out string value)
        {
            if (sectionName == null) throw new ArgumentNullException("sectionName");
            if (key == null) throw new ArgumentNullException("key");
            Dictionary<string, string> values;
            value = null;
            return sections.TryGetValue(sectionName, out values) && values.TryGetValue(key, out value);
        }

        // Apply edits to detached effective values without serialization, file
        // access or mutation of this snapshot. Later duplicate changes win.
        public ManagedIniDocumentSnapshot WithChanges(IEnumerable<ManagedIniSetting> settings)
        {
            List<ManagedIniSetting> changes = ManagedIniFile.ValidateDocumentChanges(settings);
            var updated = new Dictionary<string, Dictionary<string, string>>(StringComparer.OrdinalIgnoreCase);
            foreach (var section in sections)
                updated.Add(section.Key, new Dictionary<string, string>(section.Value, StringComparer.OrdinalIgnoreCase));
            foreach (ManagedIniSetting setting in changes)
            {
                Dictionary<string, string> values;
                if (!updated.TryGetValue(setting.SectionName, out values))
                {
                    values = new Dictionary<string, string>(StringComparer.OrdinalIgnoreCase);
                    updated.Add(setting.SectionName, values);
                }
                values[setting.Key] = setting.Value;
            }
            return new ManagedIniDocumentSnapshot(updated);
        }
    }

    public static class ManagedIniFile
    {
        // Coordinates cooperating users of this helper; it does not lock out
        // editors or other processes that do not acquire the same mutex. Hold
        // an outer Startup lock before entering this scope when coupling the
        // INI with Startup. The scope must be used and disposed on its creating
        // thread because Windows mutex ownership is thread-affine.
        public static Transaction BeginTransaction(ManagedIniFileSpec spec)
        {
            string error;
            if (!ValidateSpec(spec, out error))
                throw new ArgumentException(error, "spec");
            return new Transaction(spec);
        }

        public static Transaction BeginTransaction(ManagedIniDocumentSpec spec)
        {
            // The existing scope captures original bytes, including encoding,
            // or original absence. Both APIs deliberately use the same mutex.
            return BeginTransaction(FreezeDocumentSpec(spec));
        }

        public static ManagedIniDocumentSnapshot ParseDocumentText(string contents)
        {
            if (contents == null) throw new ArgumentNullException("contents");
            return ParseDocumentLines(SplitLines(contents));
        }

        // Returns defaults when absent; never creates a directory or file.
        // Matches native config_ini.inc by reading atomically published snapshots
        // without acquiring the mutation mutex.
        public static ManagedIniDocumentSnapshot LoadDocument(ManagedIniDocumentSpec source)
        {
            ManagedIniFileSpec spec = FreezeDocumentSpec(source);
            return ParseDocumentLines(ConfiguredFileExists(spec.FilePath)
                ? ReadLinesUnderLock(spec) : SplitLines(spec.DefaultContents ?? ""));
        }

        public static bool SaveDocumentBatch(
            ManagedIniDocumentSpec spec,
            IEnumerable<ManagedIniSetting> settings,
            out string error)
        {
            return SaveDocumentBatch(spec, settings, null, out error);
        }

        // Build and validate one prospective whole document under the path
        // mutex, then publish it once. No section is published separately and
        // no filesystem mutation occurs before the validator accepts it.
        public static bool SaveDocumentBatch(
            ManagedIniDocumentSpec source,
            IEnumerable<ManagedIniSetting> settings,
            Action<ManagedIniDocumentSnapshot> validateProspective,
            out string error)
        {
            error = null;
            ManagedIniFileSpec spec = null;
            try
            {
                spec = FreezeDocumentSpec(source);
                List<ManagedIniSetting> changes = ValidateDocumentChanges(settings);

                using (Mutex mutationMutex = CreateMutationMutex(spec))
                {
                    bool ownsMutex = WaitForMutex(mutationMutex, spec.MutationWaitMilliseconds);
                    try
                    {
                        bool existed = ConfiguredFileExists(spec.FilePath);
                        var lines = existed ? ReadLinesUnderLock(spec) : SplitLines(spec.DefaultContents ?? "");
                        // Preserve the existing refusal to silently repair
                        // malformed assignments before performing edits.
                        ParseDocumentLines(lines);
                        foreach (ManagedIniSetting setting in changes)
                            ApplySettingToLines(lines, setting.SectionName, setting.Key, setting.Value);
                        ManagedIniDocumentSnapshot prospective = ParseDocumentLines(lines);
                        if (validateProspective != null) validateProspective(prospective);

                        if (changes.Count == 0 && existed) return true;
                        string contents = changes.Count == 0 ? spec.DefaultContents ?? ""
                            : String.Join(Environment.NewLine, lines.ToArray()) + Environment.NewLine;
                        byte[] bytes = EncodeDocument(spec, contents);
                        PublishBytesUnderLock(spec, bytes, existed);
                        return true;
                    }
                    finally
                    {
                        if (ownsMutex) mutationMutex.ReleaseMutex();
                    }
                }
            }
            catch (Exception ex)
            {
                error = "Could not save INI settings: " + ex.Message;
                SafeLog(spec, error);
                return false;
            }
        }

        public sealed class Transaction : IDisposable
        {
            readonly ManagedIniFileSpec spec;
            readonly Mutex mutationMutex;
            readonly int ownerThread;
            readonly bool originallyExisted;
            readonly byte[] originalBytes;
            bool ownsMutex;
            bool disposed;

            internal Transaction(ManagedIniFileSpec source)
            {
                // Freeze the path and limits: changing the caller's mutable
                // specification must not redirect a later rollback.
                spec = new ManagedIniFileSpec
                {
                    FilePath = Path.GetFullPath(source.FilePath),
                    SectionName = source.SectionName,
                    DefaultContents = source.DefaultContents,
                    Log = source.Log,
                    MutationWaitMilliseconds = source.MutationWaitMilliseconds,
                    MaximumBytes = source.MaximumBytes
                };
                ownerThread = Thread.CurrentThread.ManagedThreadId;
                mutationMutex = CreateMutationMutex(spec);
                try
                {
                    ownsMutex = WaitForMutex(mutationMutex, spec.MutationWaitMilliseconds);
                    originallyExisted = ConfiguredFileExists(spec.FilePath);
                    originalBytes = originallyExisted ? ReadBytesUnderLock(spec) : null;
                }
                catch
                {
                    try { if (ownsMutex) mutationMutex.ReleaseMutex(); }
                    finally { mutationMutex.Dispose(); }
                    throw;
                }
            }

            // Explicit rollback only. Disposing a successful transaction keeps
            // the committed file; disposing a failed one releases the mutex.
            public bool TryRestoreOriginal(out string error)
            {
                error = null;
                try
                {
                    RequireOwner();
                    bool currentlyExists = ConfiguredFileExists(spec.FilePath);
                    if (!originallyExisted)
                    {
                        if (currentlyExists) File.Delete(spec.FilePath);
                        return true;
                    }

                    string directory = Path.GetDirectoryName(spec.FilePath);
                    Directory.CreateDirectory(directory);
                    string temporaryPath = Path.Combine(directory, ".AIProjects-" + Guid.NewGuid().ToString("N") + ".tmp");
                    try
                    {
                        using (var stream = new FileStream(temporaryPath, FileMode.CreateNew, FileAccess.Write, FileShare.None))
                        {
                            stream.Write(originalBytes, 0, originalBytes.Length);
                            stream.Flush(true);
                        }
                        if (currentlyExists) ReplaceFileWithRetry(temporaryPath, spec);
                        else File.Move(temporaryPath, spec.FilePath);
                    }
                    finally
                    {
                        try { if (File.Exists(temporaryPath)) File.Delete(temporaryPath); }
                        catch { }
                    }
                    return true;
                }
                catch (Exception ex)
                {
                    error = "Could not restore the original INI: " + ex.Message;
                    SafeLog(spec, error);
                    return false;
                }
            }

            void RequireOwner()
            {
                if (disposed) throw new ObjectDisposedException("ManagedIniFile.Transaction");
                if (Thread.CurrentThread.ManagedThreadId != ownerThread)
                    throw new InvalidOperationException("An INI transaction must be used and disposed on its creating thread.");
            }

            public void Dispose()
            {
                if (disposed) return;
                disposed = true;
                try
                {
                    if (ownsMutex && Thread.CurrentThread.ManagedThreadId == ownerThread)
                        mutationMutex.ReleaseMutex();
                }
                catch (ApplicationException)
                {
                }
                finally
                {
                    ownsMutex = false;
                    mutationMutex.Dispose();
                }
            }
        }

        static bool ConfiguredFileExists(string path)
        {
            try
            {
                if ((File.GetAttributes(path) & FileAttributes.Directory) != 0)
                    throw new IOException("The configured INI path is a directory: " + path);
                return true;
            }
            catch (FileNotFoundException) { return false; }
            catch (DirectoryNotFoundException) { return false; }
        }

        public static void EnsureExists(ManagedIniFileSpec spec)
        {
            string error;
            if (!ValidateSpec(spec, out error))
                throw new ArgumentException(error, "spec");
            if (ConfiguredFileExists(spec.FilePath))
                return;

            using (Mutex mutationMutex = CreateMutationMutex(spec))
            {
                bool ownsMutex = WaitForMutex(mutationMutex, spec.MutationWaitMilliseconds);
                try
                {
                    EnsureExistsUnderLock(spec);
                }
                finally
                {
                    if (ownsMutex)
                        mutationMutex.ReleaseMutex();
                }
            }
        }

        public static Dictionary<string, string> LoadSection(ManagedIniFileSpec spec)
        {
            return LoadSection(spec, true);
        }

        // Parse already-read configuration (for example a retained service
        // file handle) with exactly the same dialect as the desktop editor.
        public static Dictionary<string, string> ParseSectionText(string contents, string section)
        {
            if (contents == null) throw new ArgumentNullException("contents");
            if (String.IsNullOrWhiteSpace(section) || section.IndexOfAny(new[] { '\r', '\n', '\0', '[', ']' }) >= 0)
                throw new ArgumentException("A valid INI section is required.", "section");
            return ParseTargetSection(new ManagedIniFileSpec { SectionName = section }, SplitLines(contents));
        }

        // Inspection and one-shot commands can read defaults without requiring
        // a writable install directory or creating an INI as a side effect.
        public static Dictionary<string, string> LoadSection(ManagedIniFileSpec spec, bool createIfMissing)
        {
            string error;
            if (!ValidateSpec(spec, out error))
                throw new ArgumentException(error, "spec");
            if (!createIfMissing)
            {
                List<string> lines = ConfiguredFileExists(spec.FilePath)
                    ? ReadLinesUnderLock(spec)
                    : SplitLines(spec.DefaultContents ?? "");
                return ParseTargetSection(spec, lines);
            }
            using (Mutex mutationMutex = CreateMutationMutex(spec))
            {
                bool ownsMutex = WaitForMutex(mutationMutex, spec.MutationWaitMilliseconds);
                try
                {
                    EnsureExistsUnderLock(spec);
                    List<string> lines = ConfiguredFileExists(spec.FilePath)
                        ? ReadLinesUnderLock(spec)
                        : SplitLines(spec.DefaultContents ?? "");
                    return ParseTargetSection(spec, lines);
                }
                finally
                {
                    if (ownsMutex)
                        mutationMutex.ReleaseMutex();
                }
            }
        }

        public static bool SaveSectionBatch(
            ManagedIniFileSpec spec,
            IDictionary<string, string> settings,
            out string error)
        {
            return SaveSectionBatch(spec, settings, null, out error);
        }

        public static bool SaveSectionBatch(
            ManagedIniFileSpec spec,
            IDictionary<string, string> settings,
            Action<IDictionary<string, string>> validateProspective,
            out string error)
        {
            error = null;
            string validationError;
            if (!ValidateSpec(spec, out validationError))
            {
                error = validationError;
                return false;
            }
            if ((settings == null || settings.Count == 0) && validateProspective == null)
            {
                try
                {
                    EnsureExists(spec);
                    return true;
                }
                catch (Exception ex)
                {
                    error = "Could not create the INI: " + ex.Message;
                    SafeLog(spec, error);
                    return false;
                }
            }
            foreach (KeyValuePair<string, string> setting in settings ?? new Dictionary<string, string>())
            {
                if (!IsValidKey(setting.Key) || setting.Value == null ||
                    setting.Value.IndexOfAny(new[] { '\r', '\n', '\0' }) >= 0)
                {
                    error = "The INI setting batch contains an invalid key or value.";
                    return false;
                }
            }

            try
            {
                using (Mutex mutationMutex = CreateMutationMutex(spec))
                {
                    bool ownsMutex = WaitForMutex(mutationMutex, spec.MutationWaitMilliseconds);
                    try
                    {
                        if (validateProspective != null)
                        {
                            var prospective = ParseTargetSection(spec, ConfiguredFileExists(spec.FilePath)
                                ? ReadLinesUnderLock(spec) : SplitLines(spec.DefaultContents ?? ""));
                            foreach (var setting in settings ?? new Dictionary<string, string>())
                                prospective[setting.Key] = setting.Value;
                            validateProspective(prospective);
                        }
                        GuardFileSize(spec);
                        if (settings != null && settings.Count != 0)
                            SaveSectionBatchUnderLock(spec, settings);
                        else
                            EnsureExistsUnderLock(spec);
                        return true;
                    }
                    finally
                    {
                        if (ownsMutex)
                            mutationMutex.ReleaseMutex();
                    }
                }
            }
            catch (Exception ex)
            {
                error = "Could not save INI settings: " + ex.Message;
                SafeLog(spec, error);
                return false;
            }
        }

        static void EnsureExistsUnderLock(ManagedIniFileSpec spec)
        {
            if (ConfiguredFileExists(spec.FilePath))
                return;
            // Refuse to create a default that this same helper cannot load.
            ParseTargetSection(spec, SplitLines(spec.DefaultContents ?? ""));
            string directory = Path.GetDirectoryName(spec.FilePath);
            Directory.CreateDirectory(directory);
            string temporaryPath = Path.Combine(
                directory,
                ".AIProjects-" + Guid.NewGuid().ToString("N") + ".tmp");
            try
            {
                File.WriteAllText(
                    temporaryPath,
                    spec.DefaultContents ?? "",
                    new UTF8Encoding(true, true));
                GuardFileSize(spec, temporaryPath);
                try
                {
                    File.Move(temporaryPath, spec.FilePath);
                }
                catch (IOException)
                {
                    if (!ConfiguredFileExists(spec.FilePath))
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
                catch { }
            }
        }

        static void SaveSectionBatchUnderLock(
            ManagedIniFileSpec spec,
            IDictionary<string, string> settings)
        {
            var lines = ConfiguredFileExists(spec.FilePath)
                ? ReadLinesUnderLock(spec) : SplitLines(spec.DefaultContents ?? "");
            // A managed save never papers over a malformed target section. The
            // caller must repair invalid configuration before mutation.
            ParseTargetSection(spec, lines);
            foreach (KeyValuePair<string, string> setting in settings)
            {
                ApplySettingToLines(lines, spec.SectionName, setting.Key, setting.Value);
            }

            string directory = Path.GetDirectoryName(spec.FilePath);
            Directory.CreateDirectory(directory);
            string temporaryPath = Path.Combine(
                directory,
                ".AIProjects-" + Guid.NewGuid().ToString("N") + ".tmp");
            try
            {
                using (var stream = new FileStream(temporaryPath, FileMode.CreateNew, FileAccess.Write, FileShare.None))
                using (var writer = new StreamWriter(stream, new UTF8Encoding(true, true)))
                {
                    foreach (string line in lines)
                        writer.WriteLine(line);
                    writer.Flush();
                    stream.Flush(true);
                }
                GuardFileSize(spec, temporaryPath);
                if (ConfiguredFileExists(spec.FilePath))
                    ReplaceFileWithRetry(temporaryPath, spec);
                else
                    File.Move(temporaryPath, spec.FilePath);
            }
            finally
            {
                try
                {
                    if (File.Exists(temporaryPath))
                        File.Delete(temporaryPath);
                }
                catch { }
            }
        }

        static void ApplySettingToLines(List<string> lines, string sectionName, string key, string value)
        {
            var matches = new List<int>();
            int firstSectionHeader = -1;
            int firstSectionEnd = lines.Count;
            bool inTargetSection = false;
            for (int i = 0; i < lines.Count; ++i)
            {
                string lineText = lines[i] ?? "";
                if (i == 0 && lineText.Length > 0 && lineText[0] == '\uFEFF')
                    lineText = lineText.Substring(1);
                string trimmed = lineText.Trim();
                string section;
                if (TryParseSectionHeader(trimmed, out section))
                {
                    if (inTargetSection && firstSectionHeader >= 0 && firstSectionEnd == lines.Count)
                        firstSectionEnd = i;
                    inTargetSection = section.Equals(sectionName, StringComparison.OrdinalIgnoreCase);
                    if (inTargetSection && firstSectionHeader < 0) firstSectionHeader = i;
                    continue;
                }
                if (!inTargetSection || trimmed.Length == 0 || trimmed.StartsWith(";") || trimmed.StartsWith("#") || trimmed.StartsWith("["))
                    continue;
                int equals = trimmed.IndexOf('=');
                if (equals > 0 && UnquoteIniString(trimmed.Substring(0, equals)).Equals(key, StringComparison.OrdinalIgnoreCase))
                    matches.Add(i);
            }

            // Native names unescape quotes only; values also unescape doubled
            // backslashes. Keep their serializers distinct for named keys.
            string assignment = QuoteIniName(key) + " = " + QuoteIniString(value);
            if (matches.Count != 0)
            {
                string comment = AssignmentComment(lines[matches[0]]);
                lines[matches[0]] = assignment + (comment.Length == 0 ? "" : " " + comment);
                for (int i = matches.Count - 1; i >= 1; --i)
                {
                    comment = AssignmentComment(lines[matches[i]]);
                    if (comment.Length != 0) lines[matches[i]] = comment;
                    else lines.RemoveAt(matches[i]);
                }
            }
            else if (firstSectionHeader >= 0)
            {
                lines.Insert(firstSectionEnd, assignment);
            }
            else
            {
                string header = "[" + sectionName + "]";
                string parsed;
                if (!TryParseSectionHeader(header, out parsed) || !parsed.Equals(sectionName, StringComparison.Ordinal))
                    header = "[" + QuoteIniName(sectionName) + "]";
                if (!TryParseSectionHeader(header, out parsed) || !parsed.Equals(sectionName, StringComparison.Ordinal))
                    throw new ArgumentException("The INI section name cannot round-trip in the native INI dialect.", "sectionName");
                if (lines.Count != 0 && lines[lines.Count - 1].Length != 0) lines.Add("");
                lines.Add(header);
                lines.Add(assignment);
            }
        }

        static string QuoteIniName(string value)
        {
            return "\"" + value.Replace("\"", "\\\"") + "\"";
        }

        static string AssignmentComment(string assignment)
        {
            int equals = assignment.IndexOf('=');
            if (equals < 0) return "";
            string value = assignment.Substring(equals + 1).Trim();
            if (value.Length == 0) return "";
            char quote = value[0];
            if (quote == '"' || quote == '\'')
            {
                // Follow ParseIniValue's treatment of quoted Windows paths,
                // including a literal trailing backslash before the end quote.
                for (int i = 1; i < value.Length; ++i)
                {
                    if (value[i] == '\\' && i + 1 < value.Length && (value[i + 1] == quote || value[i + 1] == '\\'))
                    {
                        if (value[i + 1] == quote && !HasLaterQuote(value, i + 2, quote)) continue;
                        ++i;
                        continue;
                    }
                    if (value[i] == quote)
                    {
                        string remainder = value.Substring(i + 1).TrimStart();
                        return remainder.StartsWith(";") || remainder.StartsWith("#") ? remainder : "";
                    }
                }
            }
            string stripped = StripInlineComment(value, quote == '"' || quote == '\'');
            string suffix = value.Substring(stripped.Length).TrimStart();
            return suffix.StartsWith(";") || suffix.StartsWith("#") ? suffix : "";
        }

        static ManagedIniDocumentSnapshot ParseDocumentLines(IEnumerable<string> lines)
        {
            var sections = new Dictionary<string, Dictionary<string, string>>(StringComparer.OrdinalIgnoreCase);
            Dictionary<string, string> current = null;
            string currentSection = null;
            bool firstLine = true;
            foreach (string rawLine in lines)
            {
                string text = rawLine ?? "";
                if (firstLine)
                {
                    firstLine = false;
                    if (text.Length > 0 && text[0] == '\uFEFF')
                        text = text.Substring(1);
                    if (text.Length > 0 && text[0] == '\uFEFF')
                        throw new InvalidDataException("Unexpected duplicate leading UTF-8 BOM.");
                }
                string line = text.Trim();
                if (line.Length == 0 || line.StartsWith(";") || line.StartsWith("#")) continue;
                string section;
                if (TryParseSectionHeader(line, out section))
                {
                    currentSection = section;
                    if (!sections.TryGetValue(section, out current))
                    {
                        current = new Dictionary<string, string>(StringComparer.OrdinalIgnoreCase);
                        sections.Add(section, current);
                    }
                    continue;
                }
                if (line[0] == '[')
                    throw new InvalidDataException("Malformed section header: " + line);
                if (current == null) continue;
                int equals = line.IndexOf('=');
                if (equals <= 0) throw new InvalidDataException("Malformed assignment in [" + currentSection + "]: " + line);
                string key = UnquoteIniString(line.Substring(0, equals));
                if (!IsValidKey(key)) throw new InvalidDataException("Invalid key in [" + currentSection + "]: " + key);
                current[key] = ParseIniValue(line.Substring(equals + 1));
            }
            return new ManagedIniDocumentSnapshot(sections);
        }

        static ManagedIniFileSpec FreezeDocumentSpec(ManagedIniDocumentSpec source)
        {
            if (source == null) throw new ArgumentNullException("spec");
            var spec = new ManagedIniFileSpec
            {
                FilePath = source.FilePath,
                SectionName = "Document",
                DefaultContents = source.DefaultContents,
                Log = source.Log,
                MutationWaitMilliseconds = source.MutationWaitMilliseconds,
                MaximumBytes = source.MaximumBytes
            };
            string error;
            if (!ValidateSpec(spec, out error)) throw new ArgumentException(error, "spec");
            spec.FilePath = Path.GetFullPath(spec.FilePath);
            return spec;
        }

        internal static List<ManagedIniSetting> ValidateDocumentChanges(IEnumerable<ManagedIniSetting> settings)
        {
            var changes = new List<ManagedIniSetting>();
            foreach (ManagedIniSetting setting in settings ?? new ManagedIniSetting[0])
            {
                if (setting == null || !IsValidSectionName(setting.SectionName) ||
                    !IsValidKey(setting.Key) || setting.Value == null ||
                    setting.Value.IndexOfAny(new[] { '\r', '\n', '\0' }) >= 0)
                    throw new ArgumentException("The INI document batch contains an invalid section, key or value.", "settings");
                changes.Add(setting);
            }
            return changes;
        }

        static byte[] EncodeDocument(ManagedIniFileSpec spec, string contents)
        {
            var encoding = new UTF8Encoding(true, true);
            byte[] encoded = encoding.GetBytes(contents);
            byte[] preamble = encoding.GetPreamble();
            if ((long)encoded.Length + preamble.Length > spec.MaximumBytes) throw OversizedFile(spec.MaximumBytes);
            byte[] bytes = new byte[preamble.Length + encoded.Length];
            Buffer.BlockCopy(preamble, 0, bytes, 0, preamble.Length);
            Buffer.BlockCopy(encoded, 0, bytes, preamble.Length, encoded.Length);
            return bytes;
        }

        static void PublishBytesUnderLock(ManagedIniFileSpec spec, byte[] bytes, bool existed)
        {
            string directory = Path.GetDirectoryName(spec.FilePath);
            Directory.CreateDirectory(directory);
            string temporaryPath = Path.Combine(directory, ".AIProjects-" + Guid.NewGuid().ToString("N") + ".tmp");
            try
            {
                using (var stream = new FileStream(temporaryPath, FileMode.CreateNew, FileAccess.Write, FileShare.None))
                {
                    stream.Write(bytes, 0, bytes.Length);
                    stream.Flush(true);
                }
                if (existed) ReplaceFileWithRetry(temporaryPath, spec);
                else File.Move(temporaryPath, spec.FilePath);
            }
            finally
            {
                try { if (File.Exists(temporaryPath)) File.Delete(temporaryPath); }
                catch { }
            }
        }

        static void ReplaceFileByMoveFallback(string temporaryPath, string destinationPath)
        {
            string backupPath = destinationPath + ".AIProjects-" + Guid.NewGuid().ToString("N") + ".bak";
            bool movedOriginal = false;
            System.Security.AccessControl.FileSecurity originalSecurity = null;
            try
            {
                if (File.Exists(destinationPath))
                {
                    try
                    {
                        originalSecurity = File.GetAccessControl(
                            destinationPath,
                            System.Security.AccessControl.AccessControlSections.Access);
                    }
                    catch { }
                    File.Move(destinationPath, backupPath);
                    movedOriginal = true;
                }
                File.Move(temporaryPath, destinationPath);
                if (originalSecurity != null)
                {
                    try { File.SetAccessControl(destinationPath, originalSecurity); }
                    catch { }
                }
                if (movedOriginal)
                {
                    try { File.Delete(backupPath); }
                    catch { }
                }
            }
            catch
            {
                if (movedOriginal && !File.Exists(destinationPath) && File.Exists(backupPath))
                {
                    try { File.Move(backupPath, destinationPath); }
                    catch { }
                }
                throw;
            }
        }

        static void ReplaceFileWithRetry(string temporaryPath, ManagedIniFileSpec spec)
        {
            const int maxAttempts = 10;
            for (int attempt = 0; ; ++attempt)
            {
                try
                {
                    File.Replace(temporaryPath, spec.FilePath, null);
                    return;
                }
                catch (PlatformNotSupportedException)
                {
                    ReplaceFileByMoveFallback(temporaryPath, spec.FilePath);
                    return;
                }
                catch (IOException)
                {
                    if (attempt + 1 >= maxAttempts)
                    {
                        ReplaceFileByMoveFallback(temporaryPath, spec.FilePath);
                        return;
                    }
                    Thread.Sleep(25 * (attempt + 1));
                }
                catch (UnauthorizedAccessException)
                {
                    if (attempt + 1 >= maxAttempts) throw;
                    Thread.Sleep(25 * (attempt + 1));
                }
            }
        }

        static bool IsLocalSystemCaller()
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

        static Mutex CreateMutationMutex(ManagedIniFileSpec spec)
        {
            bool createdNew;
            bool privilegedOnly = IsLocalSystemCaller() ||
                ManagedNamedObjects.IsProtectedProgramFilesPath(spec.FilePath);
            return ManagedNamedObjects.CreateMutex(
                false,
                ManagedNamedObjects.MachineScopedName(
                    "ConfigIni",
                    NormalizePath(spec.FilePath)),
                true,
                privilegedOnly,
                out createdNew);
        }

        static bool WaitForMutex(Mutex mutex, int waitMilliseconds)
        {
            try
            {
                if (mutex.WaitOne(Math.Max(0, waitMilliseconds)))
                    return true;
            }
            catch (AbandonedMutexException)
            {
                return true;
            }
            throw new TimeoutException("Timed out waiting for the INI mutation lock.");
        }

        static List<string> ReadLinesUnderLock(ManagedIniFileSpec spec)
        {
            return SplitLines(DecodeIniBytes(ReadBytesUnderLock(spec)));
        }

        static byte[] ReadBytesUnderLock(ManagedIniFileSpec spec)
        {
            GuardFileSize(spec, spec.FilePath);
            using (var stream = new FileStream(
                spec.FilePath,
                FileMode.Open,
                FileAccess.Read,
                FileShare.ReadWrite | FileShare.Delete))
            {
                long limit = Math.Max(1024L, spec.MaximumBytes);
                if (stream.Length > limit)
                    throw OversizedFile(limit);
                using (var bytes = new MemoryStream())
                {
                    var buffer = new byte[8192];
                    long total = 0;
                    int read;
                    while ((read = stream.Read(buffer, 0, buffer.Length)) != 0)
                    {
                        if (read > limit - total)
                            throw OversizedFile(limit);
                        bytes.Write(buffer, 0, read);
                        total += read;
                    }
                    return bytes.ToArray();
                }
            }
        }

        static string DecodeIniBytes(byte[] bytes)
        {
            if (bytes == null || bytes.Length == 0)
                return "";

            Encoding encoding;
            int offset;
            if (bytes.Length >= 4 && bytes[0] == 0xFF && bytes[1] == 0xFE &&
                bytes[2] == 0x00 && bytes[3] == 0x00)
            {
                encoding = new UTF32Encoding(false, true, true);
                offset = 4;
            }
            else if (bytes.Length >= 4 && bytes[0] == 0x00 && bytes[1] == 0x00 &&
                bytes[2] == 0xFE && bytes[3] == 0xFF)
            {
                encoding = new UTF32Encoding(true, true, true);
                offset = 4;
            }
            else if (bytes.Length >= 3 && bytes[0] == 0xEF && bytes[1] == 0xBB &&
                bytes[2] == 0xBF)
            {
                encoding = new UTF8Encoding(false, true);
                offset = 3;
            }
            else if (bytes.Length >= 2 && bytes[0] == 0xFF && bytes[1] == 0xFE)
            {
                encoding = new UnicodeEncoding(false, true, true);
                offset = 2;
            }
            else if (bytes.Length >= 2 && bytes[0] == 0xFE && bytes[1] == 0xFF)
            {
                encoding = new UnicodeEncoding(true, true, true);
                offset = 2;
            }
            else
            {
                try
                {
                    return new UTF8Encoding(false, true).GetString(bytes, 0, bytes.Length);
                }
                catch (DecoderFallbackException)
                {
                    // Match native config_ini.inc's CP_ACP fallback for BOM-less
                    // INI files edited with the system ANSI code page.
                    return Encoding.Default.GetString(bytes, 0, bytes.Length);
                }
            }
            return encoding.GetString(bytes, offset, bytes.Length - offset);
        }

        static Dictionary<string, string> ParseTargetSection(
            ManagedIniFileSpec spec,
            IEnumerable<string> lines)
        {
            var values = new Dictionary<string, string>(StringComparer.OrdinalIgnoreCase);
            string currentSection = "";
            bool firstLine = true;
            foreach (string rawLine in lines)
            {
                string candidate = rawLine ?? "";
                if (firstLine)
                {
                    if (candidate.Length > 0 && candidate[0] == '\uFEFF')
                        candidate = candidate.Substring(1);
                    if (candidate.Length > 0 && candidate[0] == '\uFEFF')
                        throw new InvalidDataException("Unexpected duplicate leading UTF-8 BOM.");
                    firstLine = false;
                }
                string line = candidate.Trim();
                if (line.Length == 0 || line.StartsWith(";") || line.StartsWith("#"))
                    continue;
                string section;
                if (TryParseSectionHeader(line, out section))
                {
                    currentSection = section;
                    continue;
                }
                if (line[0] == '[')
                    throw new InvalidDataException("Malformed section header: " + line);
                if (!currentSection.Equals(spec.SectionName, StringComparison.OrdinalIgnoreCase))
                    continue;
                int equals = line.IndexOf('=');
                if (equals <= 0)
                    throw new InvalidDataException(
                        "Malformed assignment in [" + spec.SectionName + "]: " + line);
                string key = UnquoteIniString(line.Substring(0, equals));
                if (!IsValidKey(key))
                    throw new InvalidDataException(
                        "Invalid key in [" + spec.SectionName + "]: " + key);
                values[key] = ParseIniValue(line.Substring(equals + 1));
            }
            return values;
        }

        // Keep this dialect aligned with config_ini.inc. Both readers accept
        // existing bare assignments and DesktopStub's quoted UTF-8 format.
        // Only quotes/backslashes are unescaped here; template \n/\r/\t
        // decoding remains an application decision.
        static bool IsBackslashEscaped(string text, int position)
        {
            int count = 0;
            for (int i = position; i > 0 && text[i - 1] == '\\'; --i)
                ++count;
            return count % 2 != 0;
        }

        static string UnquoteIniString(string text)
        {
            string value = (text ?? "").Trim();
            if (value.Length < 2 || (value[0] != '"' && value[0] != '\'') ||
                value[value.Length - 1] != value[0])
                return value;
            char quote = value[0];
            var result = new StringBuilder(value.Length - 2);
            for (int i = 1; i + 1 < value.Length; ++i)
            {
                if (value[i] == '\\' && i + 2 < value.Length && value[i + 1] == quote)
                    ++i;
                result.Append(value[i]);
            }
            return result.ToString();
        }

        static bool TryParseSectionHeader(string text, out string name)
        {
            name = null;
            string value = (text ?? "").Trim();
            if (value.Length == 0 || value[0] != '[')
                return false;
            char quote = '\0';
            for (int i = 1; i < value.Length; ++i)
            {
                char character = value[i];
                if ((character == '"' || character == '\'') && !IsBackslashEscaped(value, i))
                {
                    if (quote == '\0') quote = character;
                    else if (quote == character) quote = '\0';
                    continue;
                }
                if (quote == '\0' && character == ']')
                {
                    string remainder = value.Substring(i + 1).Trim();
                    if (remainder.Length != 0 && remainder[0] != ';' && remainder[0] != '#')
                        return false;
                    name = UnquoteIniString(value.Substring(1, i - 1));
                    return true;
                }
            }
            return false;
        }

        static string StripInlineComment(string value, bool requireLeadingWhitespace)
        {
            char quote = '\0';
            for (int i = 0; i < value.Length; ++i)
            {
                char character = value[i];
                if ((character == '"' || character == '\'') && !IsBackslashEscaped(value, i))
                {
                    if (quote == '\0') quote = character;
                    else if (quote == character) quote = '\0';
                    continue;
                }
                if (quote == '\0' && (character == ';' || character == '#') &&
                    (!requireLeadingWhitespace || i == 0 || Char.IsWhiteSpace(value[i - 1])))
                    return value.Substring(0, i).TrimEnd();
            }
            return value.TrimEnd();
        }

        static bool HasLaterQuote(string value, int start, char quote)
        {
            // Scan inside the still-open quoted string (skipping escaped quotes/backslashes
            // and ignoring ';'/'#' inside the value) to find the first unescaped closing
            // quote. It is only a valid closing quote if optional whitespace and either
            // end-of-line or an inline comment (';'/'#') follow it; otherwise a quote
            // appearing inside a trailing comment after a trailing-backslash path is ignored.
            for (int i = start; i < value.Length; ++i)
            {
                if (value[i] == '\\' && i + 1 < value.Length &&
                    (value[i + 1] == quote || value[i + 1] == '\\'))
                {
                    ++i;
                    continue;
                }
                if (value[i] == quote)
                {
                    int after = i + 1;
                    while (after < value.Length && Char.IsWhiteSpace(value[after]))
                        ++after;
                    return after >= value.Length || value[after] == ';' || value[after] == '#';
                }
            }
            return false;
        }

        static string ParseIniValue(string text)
        {
            string value = text.Trim();
            if (value.Length == 0) return value;
            char quote = value[0];
            if (quote != '"' && quote != '\'')
                return UnquoteIniString(StripInlineComment(text, false));
            var result = new StringBuilder(value.Length);
            for (int i = 1; i < value.Length; ++i)
            {
                char character = value[i];
                if (character == '\\' && i + 1 < value.Length &&
                    (value[i + 1] == quote || value[i + 1] == '\\'))
                {
                    // Native compatibility: a raw quoted C:\path\ remains
                    // usable when the last backslash precedes the end quote.
                    if (value[i + 1] == quote && !HasLaterQuote(value, i + 2, quote))
                    {
                        result.Append(character);
                        continue;
                    }
                    result.Append(value[++i]);
                    continue;
                }
                if (character == quote) return result.ToString();
                result.Append(character);
            }
            return UnquoteIniString(StripInlineComment(text, true));
        }

        static string QuoteIniString(string value)
        {
            return "\"" + value.Replace("\\", "\\\\").Replace("\"", "\\\"") + "\"";
        }

        static List<string> SplitLines(string text)
        {
            var lines = new List<string>();
            using (var reader = new StringReader(text ?? ""))
            {
                string line;
                while ((line = reader.ReadLine()) != null)
                    lines.Add(line);
            }
            return lines;
        }

        static void GuardFileSize(ManagedIniFileSpec spec)
        {
            GuardFileSize(spec, spec.FilePath);
        }

        static void GuardFileSize(ManagedIniFileSpec spec, string path)
        {
            long limit = Math.Max(1024L, spec.MaximumBytes);
            var info = new FileInfo(path);
            if (info.Exists && info.Length > limit)
                throw OversizedFile(limit);
        }

        static InvalidDataException OversizedFile(long limit)
        {
            return new InvalidDataException(
                "INI file exceeds the " + limit.ToString(CultureInfo.InvariantCulture) +
                " byte safety limit.");
        }

        static bool ValidateSpec(ManagedIniFileSpec spec, out string error)
        {
            error = null;
            if (spec == null)
            {
                error = "The managed INI specification is missing.";
                return false;
            }
            if (String.IsNullOrWhiteSpace(spec.FilePath) ||
                String.IsNullOrWhiteSpace(spec.SectionName))
            {
                error = "The managed INI specification is incomplete.";
                return false;
            }
            if (!Path.IsPathRooted(spec.FilePath) ||
                String.IsNullOrWhiteSpace(Path.GetDirectoryName(spec.FilePath)))
            {
                error = "The managed INI path must be absolute and have a parent directory.";
                return false;
            }
            if (!IsValidSectionName(spec.SectionName))
            {
                error = "The managed INI section name is invalid.";
                return false;
            }
            if (spec.MutationWaitMilliseconds < 0 || spec.MaximumBytes < 1024)
            {
                error = "The managed INI wait or size limit is invalid.";
                return false;
            }
            return true;
        }

        static bool IsValidSectionName(string sectionName)
        {
            return !String.IsNullOrWhiteSpace(sectionName) &&
                sectionName.Equals(sectionName.Trim(), StringComparison.Ordinal) &&
                !sectionName.StartsWith(";") && !sectionName.StartsWith("#") &&
                sectionName.IndexOfAny(new[] { '\r', '\n', '\0', '[', ']' }) < 0;
        }

        static bool IsValidKey(string key)
        {
            return !String.IsNullOrWhiteSpace(key) &&
                key.Equals(key.Trim(), StringComparison.Ordinal) &&
                !key.StartsWith(";") && !key.StartsWith("#") &&
                key.IndexOfAny(new[] { '\r', '\n', '\0', '=', '[', ']' }) < 0;
        }

        static string NormalizePath(string path)
        {
            return ManagedNamedObjects.NormalizeFileIdentity(path);
        }

        static void SafeLog(ManagedIniFileSpec spec, string message)
        {
            if (spec == null || spec.Log == null)
                return;
            try { spec.Log(message); }
            catch { }
        }
    }
}
