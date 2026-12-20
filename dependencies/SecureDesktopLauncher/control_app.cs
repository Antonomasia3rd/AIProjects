using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.IO;
using System.Linq;
using System.Reflection;
using System.Runtime.InteropServices;
using System.Security.AccessControl;
using System.Security.Principal;
using System.Text;
using Microsoft.Win32;
using Microsoft.Win32.SafeHandles;
using AIProjects.Dependencies;

internal static class SecureDesktopLauncherControl
{
    internal static Func<ManagedConfigurationTraySpec, int> TrayRunner = ManagedConfigurationTray.Run;
    internal static Action<ManagedConfigurationTraySpec> EditorRunner = ManagedConfigurationTray.ShowEditor;
    internal static Func<string, string, string, int> NativeCommand = ExecuteNative;
    internal static Func<string> InstalledImagePath = ReadInstalledImagePath;
    internal static Func<string, string, string, int> ElevatedCommand = LaunchElevated;
    static Dictionary<string, string> Empty() { return new Dictionary<string, string>(StringComparer.OrdinalIgnoreCase); }
    static bool Is(string value, string other) { return String.Equals(value, other, StringComparison.OrdinalIgnoreCase); }
    static string ResolvePath(string ini, string value)
    { return ManagedProfile.ResolvePath(Path.GetDirectoryName(ini), Environment.ExpandEnvironmentVariables(value)); }

    [STAThread]
    static int Main(string[] args)
    {
        if (Console.IsOutputRedirected) Console.OutputEncoding = new UTF8Encoding(false);
        return Run(args);
    }
    internal static int Run(string[] args)
    {
        args = args ?? new string[0];
        if (args.Any(arg => Is(arg, "--help") || Is(arg, "-h") || Is(arg, "/?"))) { Help(); return 0; }
        if (args.Any(arg => Is(arg, "--version"))) { Console.WriteLine("SecureDesktopLauncher Control 1.0.0.0"); return 0; }
        try
        {
            string path = null, passwordPath = null, nativeAction = null, addProgram = null;
            bool password = false, configure = false, show = false, showStrings = false, tray = false, startup = false;
            var changes = Empty(); var stringChanges = Empty();
            for (int index = 0; index < args.Length; ++index)
            {
                string arg = args[index];
                if (Is(arg, "--ini")) path = Next(args, ref index, arg);
                else if (Is(arg, "--password-profile")) password = true;
                else if (Is(arg, "--password-ini")) { passwordPath = Next(args, ref index, arg); password = true; }
                else if (Is(arg, "--set"))
                {
                    string assignment = Next(args, ref index, arg);
                    int equals = assignment.IndexOf('=');
                    if (equals <= 0) throw new ArgumentException("--set requires Section.Key=Value.");
                    string key = assignment.Substring(0, equals).Trim();
                    string val = assignment.Substring(equals + 1);
                    if (key.StartsWith("Strings.", StringComparison.OrdinalIgnoreCase))
                    {
                        string skey = key.Substring("Strings.".Length).Trim();
                        if (String.IsNullOrEmpty(skey) || skey.IndexOfAny(new[] { '=', '[', ']', '\r', '\n', '\0' }) >= 0)
                            throw new ArgumentException("Invalid [Strings] key: " + skey);
                        if (val.IndexOfAny(new[] { '\r', '\n', '\0' }) >= 0)
                            throw new ArgumentException("[Strings] values must be single-line.");
                        stringChanges[ManagedConfigurationStrings.CanonicalKey(skey) ?? skey] = val;
                    }
                    else
                    {
                        if (Is(key, "Control.RunAtStartup")) key = "RunAtStartup";
                        changes[key] = val;
                    }
                }
                else if (Is(arg, "--configure-only")) configure = true;
                else if (Is(arg, "--show-config") || Is(arg, "--print-config")) show = true;
                else if (Is(arg, "--show-strings") || Is(arg, "--print-strings")) showStrings = true;
                else if (Is(arg, "--tray")) tray = true;
                else if (Is(arg, "--startup") || Is(arg, "--no-startup"))
                {
                    if (startup) throw new ArgumentException("Choose one Startup management option.");
                    startup = true; changes["RunAtStartup"] = Is(arg, "--startup") ? "1" : "0";
                }
                else if (Is(arg, "--add-program"))
                {
                    if (addProgram != null) throw new ArgumentException("Add one program per command.");
                    addProgram = Next(args, ref index, arg);
                }
                else if (new[] { "--install-service", "--uninstall-service", "--start-service", "--stop-service", "--set-password" }.Any(option => Is(arg, option)))
                {
                    if (nativeAction != null) throw new ArgumentException("Choose one explicit native action.");
                    nativeAction = arg.Substring(2).ToLowerInvariant();
                }
                else throw new ArgumentException("Unknown option: " + arg);
            }
            if (nativeAction != null && (configure || show || showStrings || tray || startup || addProgram != null || changes.Count != 0 || stringChanges.Count != 0))
                throw new ArgumentException("Native actions are separate from configuration, tray and Startup changes.");
            if (nativeAction != null && nativeAction != "set-password" && password)
                throw new ArgumentException("Password profile selection applies only to password configuration and the set-password action.");
            if (password && (startup || tray || addProgram != null)) throw new ArgumentException("Startup and tray belong to the service configuration profile; choose --password-profile only for editing.");
            if (startup && (configure || show || showStrings || stringChanges.Count != 0)) throw new ArgumentException("Offline configuration and inspection do not change Startup integration.");
            if (changes.ContainsKey("RunAtStartup") && !startup) throw new ArgumentException("Use --startup or --no-startup to change Startup integration.");
            if (tray && (configure || show || showStrings || addProgram != null || stringChanges.Count != 0 || (changes.Count != 0 && !startup)))
                throw new ArgumentException("Tray mode accepts --ini and optional explicit Startup management.");
            if ((changes.Count != 0 || stringChanges.Count != 0) && !configure && !startup) throw new ArgumentException("--set requires --configure-only or explicit Startup management.");
            if (addProgram != null && !configure) throw new ArgumentException("Use --configure-only when adding a program from the CLI.");
            string serviceIni = ManagedProfile.ResolveIniPath(path, AppDomain.CurrentDomain.BaseDirectory, "SecureDesktopLauncher.ini");
            string selected = passwordPath == null ? serviceIni : ManagedProfile.ResolveIniPath(passwordPath, AppDomain.CurrentDomain.BaseDirectory, "SecureDesktopPasswordLauncher.ini");
            if (password && passwordPath == null) selected = PasswordIni(serviceIni);
            var profile = new SecureDesktopControlProfile(selected, password);
            if (nativeAction != null) return RunNative(serviceIni, nativeAction, nativeAction == "set-password" && password ? selected : null);
            var spec = BuildSpec(profile);
            if (startup)
            {
                spec.SaveSettings(changes);
                Console.WriteLine("Saved Startup configuration: " + serviceIni);
                return tray ? TrayRunner(spec) : 0;
            }
            if (configure)
            {
                if (addProgram != null) profile.AddProgram(addProgram, changes);
                else if (changes.Count != 0 || stringChanges.Count == 0) spec.SaveSettings(changes);
                if (stringChanges.Count != 0) ManagedConfigurationStrings.Save(selected, stringChanges);
                Console.WriteLine("Saved configuration: " + selected);
            }
            if (show)
                foreach (var field in profile.Read().OrderBy(field => field.Key))
                    Console.WriteLine(field.Key + "=" + field.Value);
            if (showStrings)
                foreach (var entry in ManagedConfigurationStrings.Load(selected).OrderBy(field => field.Key, StringComparer.OrdinalIgnoreCase))
                    Console.WriteLine("Strings." + entry.Key + "=" + entry.Value);
            if (configure || show || showStrings) return 0;
            if (password) { EditorRunner(spec); return 0; }
            return TrayRunner(spec);
        }
        catch (Exception ex) { Console.Error.WriteLine("SecureDesktopLauncher Control: " + ex.Message); return 1; }
    }
    static string Next(string[] args, ref int index, string option)
    { if (++index == args.Length) throw new ArgumentException(option + " requires a value."); return args[index]; }
    static string PasswordIni(string serviceIni)
    {
        var values = new SecureDesktopControlProfile(serviceIni, false).Read();
        return ResolvePath(serviceIni, values["Control.PasswordIniPath"]);
    }
    internal static ManagedConfigurationTraySpec BuildSpec(SecureDesktopControlProfile profile)
    {
        var spec = new ManagedConfigurationTraySpec {
            ProductName = profile.Password ? "SecureDesktop password launcher" : "SecureDesktopLauncher Control",
            Version = "1.0.0.0", IniPath = profile.IniPath,
            ReadSettings = profile.Read, ReadOnlySetting = SecureDesktopControlProfile.ReadOnly
        };
        if (profile.Password) spec.SaveSettings = profile.Save;
        else
        {
            var preference = new ManagedIniFileSpec { FilePath = profile.IniPath, SectionName = "Control", DefaultContents = "" };
            spec.Startup = new ManagedConfigurationStartup(preference,
                ManagedConfigurationStartup.BuildShortcut("SecureDesktopLauncher Control", Assembly.GetExecutingAssembly().Location, profile.IniPath),
                () => ManagedIniFile.LoadSection(preference, false), profile.Save, profile.ValidateChanges);
            spec.SaveSettings = spec.Startup.Save;
            var strings = ManagedConfigurationStrings.Load(profile.IniPath);
            spec.Commands = new List<ManagedConfigurationCommand> {
                new ManagedConfigurationCommand { Text = ManagedConfigurationStrings.Get(strings, "CommandPasswordSettings", "Password launcher settings..."), Execute = () => EditorRunner(BuildSpec(new SecureDesktopControlProfile(PasswordIni(profile.IniPath), true))) },
                new ManagedConfigurationCommand { Text = ManagedConfigurationStrings.Get(strings, "CommandAddProgram", "Add program..."), Execute = () => AddProgram(profile, spec) },
                Command(ManagedConfigurationStrings.Get(strings, "CommandInstallService", "Install/update manual service..."), profile, "install-service"),
                Command(ManagedConfigurationStrings.Get(strings, "CommandStartService", "Start service (runs configured programs)..."), profile, "start-service"),
                Command(ManagedConfigurationStrings.Get(strings, "CommandStopService", "Stop service..."), profile, "stop-service"),
                Command(ManagedConfigurationStrings.Get(strings, "CommandUninstallService", "Uninstall service..."), profile, "uninstall-service"),
                Command(ManagedConfigurationStrings.Get(strings, "CommandSetPassword", "Set password..."), profile, "set-password")
            };
        }
        return spec;
    }
    static ManagedConfigurationCommand Command(string label, SecureDesktopControlProfile profile, string action)
    {
        return new ManagedConfigurationCommand { Text = label, Execute = delegate
        {
            int code = RunNative(profile.IniPath, action, null);
            if (code != 0) throw new IOException("The native action failed with exit code " + code + ". Check its native diagnostics; the configuration was not automatically changed.");
        } };
    }
    static void AddProgram(SecureDesktopControlProfile profile, ManagedConfigurationTraySpec spec)
    {
        var strings = ManagedConfigurationStrings.Load(profile.IniPath);
        string name;
        if (!ManagedTrayBaseline.TryPromptText(spec.ProductName, ManagedConfigurationStrings.Get(strings, "PromptProgramName", "Program name"), ManagedConfigurationStrings.Get(strings, "DefaultNewProgram", "New program"), out name)) return;
        SecureDesktopControlProfile.ValidateProgramName(name);
        profile.AddProgram(name, Empty());
        EditorRunner(spec);
    }
    static string ExpectedNativeExecutableName(string action)
    {
        return action == "set-password" ? "SecureDesktopPasswordLauncher.exe" : "SecureDesktopLauncher.exe";
    }
    static void ValidateNativeExecutable(string action, string executable, string nativeIni)
    {
        if (String.IsNullOrWhiteSpace(executable) || !Is(Path.GetExtension(executable), ".exe"))
            throw new ArgumentException("Elevated native commands require an .exe executable.");
        string fullExecutable = Path.GetFullPath(executable);
        string expectedName = ExpectedNativeExecutableName(action);
        if (!Is(Path.GetFileName(fullExecutable), expectedName))
            throw new ArgumentException("The selected native helper must be " + expectedName + ".");
        if (!String.IsNullOrWhiteSpace(nativeIni))
        {
            string fullIni = Path.GetFullPath(nativeIni);
            if (!Is(Path.GetDirectoryName(fullExecutable), Path.GetDirectoryName(fullIni)))
                throw new ArgumentException("The native helper must reside in the same directory as its sibling INI.");
        }
        if (Is(fullExecutable, Assembly.GetExecutingAssembly().Location))
            throw new ArgumentException("Choose the native helper, not this configuration companion.");
    }
    static readonly Guid FolderIdProgramFilesX64 = new Guid("6D809377-6AF0-444B-8957-A3773F02200E");

    const uint FileWriteData = 0x00000002;
    const uint FileAppendData = 0x00000004;
    const uint FileWriteEa = 0x00000010;
    const uint FileAddSubdirectory = 0x00000004;
    const uint FileDeleteChild = 0x00000040;
    const uint FileReadAttributes = 0x00000080;
    const uint FileWriteAttributes = 0x00000100;
    const uint DeleteAccess = 0x00010000;
    const uint ReadControl = 0x00020000;
    const uint WriteDac = 0x00040000;
    const uint WriteOwner = 0x00080000;
    const uint GenericWrite = 0x40000000;
    const uint GenericAll = 0x10000000;
    const uint FileShareRead = 0x00000001;
    const uint FileShareWrite = 0x00000002;
    const uint FileShareDelete = 0x00000004;
    const uint OpenExisting = 3;
    const uint FileAttributeDirectory = 0x00000010;
    const uint FileAttributeReparsePoint = 0x00000400;
    const uint FileFlagOpenReparsePoint = 0x00200000;
    const uint FileFlagBackupSemantics = 0x02000000;
    const uint FileNameNormalized = 0x0;
    const uint VolumeNameDos = 0x0;
    const uint OwnerSecurityInformation = 0x00000001;
    const uint DaclSecurityInformation = 0x00000004;
    const uint ErrorSuccess = 0;
    const int SeFileObject = 1;

    [StructLayout(LayoutKind.Sequential)]
    struct ByHandleFileInformation
    {
        internal uint FileAttributes;
        internal System.Runtime.InteropServices.ComTypes.FILETIME CreationTime;
        internal System.Runtime.InteropServices.ComTypes.FILETIME LastAccessTime;
        internal System.Runtime.InteropServices.ComTypes.FILETIME LastWriteTime;
        internal uint VolumeSerialNumber;
        internal uint FileSizeHigh;
        internal uint FileSizeLow;
        internal uint NumberOfLinks;
        internal uint FileIndexHigh;
        internal uint FileIndexLow;
    }

    [DllImport("shell32.dll", CharSet = CharSet.Unicode)]
    static extern int SHGetKnownFolderPath(
        [MarshalAs(UnmanagedType.LPStruct)] Guid rfid,
        uint dwFlags,
        IntPtr hToken,
        out IntPtr ppszPath);

    [DllImport("kernel32.dll", CharSet = CharSet.Unicode, SetLastError = true)]
    static extern SafeFileHandle CreateFileW(
        string fileName,
        uint desiredAccess,
        uint shareMode,
        IntPtr securityAttributes,
        uint creationDisposition,
        uint flagsAndAttributes,
        IntPtr templateFile);

    [DllImport("kernel32.dll", SetLastError = true)]
    [return: MarshalAs(UnmanagedType.Bool)]
    static extern bool GetFileInformationByHandle(
        SafeFileHandle file,
        out ByHandleFileInformation information);

    [DllImport("kernel32.dll", CharSet = CharSet.Unicode, SetLastError = true)]
    static extern uint GetFinalPathNameByHandleW(
        SafeFileHandle file,
        StringBuilder path,
        uint pathLength,
        uint flags);

    [DllImport("advapi32.dll", SetLastError = true)]
    static extern uint GetSecurityInfo(
        IntPtr handle,
        int objectType,
        uint securityInformation,
        out IntPtr owner,
        out IntPtr group,
        out IntPtr dacl,
        out IntPtr sacl,
        out IntPtr securityDescriptor);

    [DllImport("advapi32.dll")]
    static extern uint GetSecurityDescriptorLength(
        IntPtr securityDescriptor);

    [DllImport("kernel32.dll")]
    static extern IntPtr LocalFree(IntPtr memory);

    static string GetSystemDriveProgramW6432()
    {
        string candidate = null;
        IntPtr pathPtr = IntPtr.Zero;
        try
        {
            if (SHGetKnownFolderPath(FolderIdProgramFilesX64, 0, IntPtr.Zero, out pathPtr) == 0 && pathPtr != IntPtr.Zero)
                candidate = Marshal.PtrToStringUni(pathPtr);
        }
        catch (Exception)
        {
            candidate = null;
        }
        finally
        {
            if (pathPtr != IntPtr.Zero) Marshal.FreeCoTaskMem(pathPtr);
        }
        if (String.IsNullOrWhiteSpace(candidate) && Environment.Is64BitProcess)
            candidate = Environment.GetFolderPath(Environment.SpecialFolder.ProgramFiles);
        if (String.IsNullOrWhiteSpace(candidate)) return null;
        string windowsDir = Environment.GetFolderPath(Environment.SpecialFolder.Windows);
        if (String.IsNullOrWhiteSpace(windowsDir)) windowsDir = Environment.SystemDirectory;
        if (String.IsNullOrWhiteSpace(windowsDir)) return null;
        try
        {
            string systemDriveRoot = Path.GetPathRoot(Path.GetFullPath(windowsDir));
            if (String.IsNullOrWhiteSpace(systemDriveRoot) || systemDriveRoot.Length < 3 ||
                systemDriveRoot[1] != ':' || systemDriveRoot[2] != '\\')
                return null;
            string fullCandidate = Path.GetFullPath(candidate).TrimEnd(Path.DirectorySeparatorChar, Path.AltDirectorySeparatorChar);
            if (fullCandidate.Length <= systemDriveRoot.Length ||
                !fullCandidate.StartsWith(systemDriveRoot, StringComparison.OrdinalIgnoreCase))
                return null;
            return fullCandidate;
        }
        catch (Exception)
        {
            return null;
        }
    }
    static bool IsTrustedPrivilegedPrincipal(IdentityReference reference)
    {
        if (reference == null) return false;
        SecurityIdentifier sid = reference as SecurityIdentifier;
        if (sid == null)
        {
            try { sid = reference.Translate(typeof(SecurityIdentifier)) as SecurityIdentifier; }
            catch (Exception) { return false; }
        }
        if (sid == null) return false;
        return sid.IsWellKnown(WellKnownSidType.BuiltinAdministratorsSid) ||
            sid.IsWellKnown(WellKnownSidType.LocalSystemSid) ||
            String.Equals(sid.Value, "S-1-5-80-956008885-3418522649-1831038044-1853292631-2271478464", StringComparison.OrdinalIgnoreCase);
    }
    internal static bool HasTrustedOwnerAndDacl(FileSystemSecurity security)
    {
        if (security == null) return false;
        try
        {
            if (!IsTrustedPrivilegedPrincipal(security.GetOwner(typeof(SecurityIdentifier))))
                return false;
            byte[] descriptorBytes = security.GetSecurityDescriptorBinaryForm();
            if (descriptorBytes == null || descriptorBytes.Length == 0)
                return false;
            RawSecurityDescriptor raw = new RawSecurityDescriptor(descriptorBytes, 0);
            if (raw.DiscretionaryAcl == null || raw.DiscretionaryAcl.Count == 0)
                return false;
            const FileSystemRights dangerousRights =
                FileSystemRights.WriteData |
                FileSystemRights.AppendData |
                FileSystemRights.WriteExtendedAttributes |
                FileSystemRights.WriteAttributes |
                FileSystemRights.Delete |
                FileSystemRights.DeleteSubdirectoriesAndFiles |
                FileSystemRights.ChangePermissions |
                FileSystemRights.TakeOwnership |
                (FileSystemRights)0x40000000 |
                (FileSystemRights)0x10000000;
            AuthorizationRuleCollection rules = security.GetAccessRules(true, true, typeof(SecurityIdentifier));
            foreach (AuthorizationRule rawRule in rules)
            {
                FileSystemAccessRule rule = rawRule as FileSystemAccessRule;
                if (rule == null) return false;
                if (rule.AccessControlType != AccessControlType.Allow) continue;
                if ((rule.PropagationFlags & PropagationFlags.InheritOnly) != 0) continue;
                if ((rule.FileSystemRights & dangerousRights) == 0) continue;
                if (!IsTrustedPrivilegedPrincipal(rule.IdentityReference)) return false;
            }
            return true;
        }
        catch (Exception)
        {
            return false;
        }
    }
    static bool CanGrantAccess(AceType type)
    {
        return type == AceType.AccessAllowed ||
            type == AceType.AccessAllowedObject ||
            type == AceType.AccessAllowedCallback ||
            type == AceType.AccessAllowedCallbackObject ||
            type == AceType.AccessAllowedCompound;
    }
    static bool HasTrustedOwnerAndDacl(SafeFileHandle handle, bool isDirectory, bool isAtOrBelowTrustedRoot)
    {
        if (handle == null || handle.IsInvalid) return false;
        IntPtr owner;
        IntPtr group;
        IntPtr dacl;
        IntPtr sacl;
        IntPtr descriptor = IntPtr.Zero;
        bool handleRefAdded = false;
        uint status;
        try
        {
            handle.DangerousAddRef(ref handleRefAdded);
            status = GetSecurityInfo(
                handle.DangerousGetHandle(),
                SeFileObject,
                OwnerSecurityInformation | DaclSecurityInformation,
                out owner,
                out group,
                out dacl,
                out sacl,
                out descriptor);
        }
        finally
        {
            if (handleRefAdded)
                handle.DangerousRelease();
        }
        if (status != ErrorSuccess || descriptor == IntPtr.Zero)
            return false;
        try
        {
            uint length = GetSecurityDescriptorLength(descriptor);
            if (length == 0 || length > 1024 * 1024)
                return false;
            byte[] bytes = new byte[length];
            Marshal.Copy(descriptor, bytes, 0, (int)length);
            RawSecurityDescriptor raw = new RawSecurityDescriptor(bytes, 0);
            if (!IsTrustedPrivilegedPrincipal(raw.Owner))
                return false;
            if (raw.DiscretionaryAcl == null || raw.DiscretionaryAcl.Count == 0)
                return false;
            uint dangerous = DeleteAccess | WriteDac | WriteOwner |
                FileWriteEa | FileWriteAttributes;
            if (isDirectory)
            {
                dangerous |= FileDeleteChild;
                if (isAtOrBelowTrustedRoot)
                    dangerous |= FileWriteData | FileAddSubdirectory;
            }
            else
            {
                dangerous |= FileWriteData | FileAppendData;
            }
            foreach (GenericAce ace in raw.DiscretionaryAcl)
            {
                if ((ace.AceFlags & AceFlags.InheritOnly) != 0 || !CanGrantAccess(ace.AceType))
                    continue;
                KnownAce known = ace as KnownAce;
                if (known == null) return false;
                uint mask = unchecked((uint)known.AccessMask);
                if ((mask & (GenericWrite | GenericAll | dangerous)) == 0)
                    continue;
                if (!IsTrustedPrivilegedPrincipal(known.SecurityIdentifier))
                    return false;
            }
            return true;
        }
        catch (Exception)
        {
            return false;
        }
        finally
        {
            LocalFree(descriptor);
        }
    }
    static string TrimTrailingSeparators(string path)
    {
        if (String.IsNullOrEmpty(path)) return path;
        while (path.Length > 3 && path[path.Length - 1] == '\\')
            path = path.Substring(0, path.Length - 1);
        return path;
    }
    static bool TryGetFinalPath(SafeFileHandle handle, out string finalPath)
    {
        finalPath = null;
        uint needed = GetFinalPathNameByHandleW(handle, null, 0, FileNameNormalized | VolumeNameDos);
        if (needed == 0 || needed > 32768) return false;
        StringBuilder buffer = new StringBuilder((int)needed + 1);
        uint written = GetFinalPathNameByHandleW(handle, buffer, (uint)buffer.Capacity, FileNameNormalized | VolumeNameDos);
        if (written == 0 || written >= buffer.Capacity) return false;
        string value = buffer.ToString().Replace('/', '\\');
        if (value.StartsWith(@"\\?\", StringComparison.Ordinal))
            value = value.Substring(4);
        if (value.Length < 3 || !Char.IsLetter(value[0]) || value[1] != ':' || value[2] != '\\' || value.IndexOf(':', 2) >= 0)
            return false;
        finalPath = value;
        return true;
    }
    static bool TryPinCanonicalComponent(string path, bool isDirectory, out SafeFileHandle handle, out string finalPath)
    {
        handle = null;
        finalPath = null;
        uint shareMode = isDirectory
            ? (FileShareRead | FileShareWrite | FileShareDelete)
            : FileShareRead;
        uint flags = FileFlagOpenReparsePoint | (isDirectory ? FileFlagBackupSemantics : 0);
        SafeFileHandle opened = CreateFileW(path, FileReadAttributes | ReadControl, shareMode, IntPtr.Zero, OpenExisting, flags, IntPtr.Zero);
        if (opened.IsInvalid)
        {
            opened.Dispose();
            return false;
        }
        ByHandleFileInformation info;
        if (!GetFileInformationByHandle(opened, out info) ||
            (((info.FileAttributes & FileAttributeDirectory) != 0) != isDirectory) ||
            (info.FileAttributes & FileAttributeReparsePoint) != 0 ||
            !TryGetFinalPath(opened, out finalPath) ||
            !Is(TrimTrailingSeparators(finalPath), TrimTrailingSeparators(path)))
        {
            opened.Dispose();
            finalPath = null;
            return false;
        }
        handle = opened;
        return true;
    }
    static void DisposeHandles(List<SafeFileHandle> handles)
    {
        if (handles == null) return;
        for (int index = handles.Count - 1; index >= 0; --index)
            handles[index].Dispose();
        handles.Clear();
    }
    static bool IsUnderTrustedRootWithoutReparse(string fullPath, string root, out List<SafeFileHandle> pinnedHandles, out string verifiedFinalPath)
    {
        pinnedHandles = null;
        verifiedFinalPath = null;
        if (String.IsNullOrWhiteSpace(root)) return false;
        if (fullPath.Length < 3 || !Char.IsLetter(fullPath[0]) || fullPath[1] != ':' || fullPath[2] != '\\' || fullPath.IndexOf(':', 2) >= 0)
            return false;
        string fullRoot = TrimTrailingSeparators(Path.GetFullPath(root).Replace('/', '\\'));
        string prefix = fullRoot + "\\";
        if (!fullPath.StartsWith(prefix, StringComparison.OrdinalIgnoreCase)) return false;
        var handles = new List<SafeFileHandle>();
        try
        {
            string current = fullPath.Substring(0, 3);
            int cursor = 3;
            bool reachedTrustedRoot = false;
            for (;;)
            {
                bool isLeaf = Is(current, fullPath);
                if (Is(TrimTrailingSeparators(current), fullRoot))
                    reachedTrustedRoot = true;
                SafeFileHandle handle;
                string componentFinal;
                if (!TryPinCanonicalComponent(current, !isLeaf, out handle, out componentFinal))
                    return false;
                handles.Add(handle);
                if (!HasTrustedOwnerAndDacl(handle, !isLeaf, reachedTrustedRoot))
                    return false;
                if (isLeaf)
                {
                    if (!reachedTrustedRoot || !componentFinal.StartsWith(prefix, StringComparison.OrdinalIgnoreCase))
                        return false;
                    verifiedFinalPath = componentFinal;
                    pinnedHandles = handles;
                    handles = null;
                    return true;
                }
                while (cursor < fullPath.Length && fullPath[cursor] == '\\')
                    ++cursor;
                int separator = fullPath.IndexOf('\\', cursor);
                cursor = separator < 0 ? fullPath.Length : separator;
                current = fullPath.Substring(0, cursor);
            }
        }
        finally
        {
            DisposeHandles(handles);
        }
    }
    static string ValidateElevatedToolTrust(string tool, out List<SafeFileHandle> pinnedHandles)
    {
        pinnedHandles = null;
        string fullTool = Path.GetFullPath(tool).Replace('/', '\\');
        if (!Is(Path.GetExtension(fullTool), ".exe"))
            throw new ArgumentException("Elevated native commands require an .exe executable.");
        string systemDir = Environment.GetFolderPath(Environment.SpecialFolder.System);
        string systemSc = Path.GetFullPath(Path.Combine(systemDir, "sc.exe")).Replace('/', '\\');
        if (Is(fullTool, systemSc))
        {
            string scFinal;
            if (!IsUnderTrustedRootWithoutReparse(fullTool, systemDir, out pinnedHandles, out scFinal))
                throw new UnauthorizedAccessException("Refusing to elevate system sc.exe through a reparse point or untrusted ACL: " + fullTool);
            return scFinal;
        }
        string fileName = Path.GetFileName(fullTool);
        if (!Is(fileName, "SecureDesktopLauncher.exe") && !Is(fileName, "SecureDesktopPasswordLauncher.exe"))
            throw new UnauthorizedAccessException("Refusing to elevate an unrecognized executable: " + fullTool);
        string verifiedFinal;
        bool trustedRoot =
            IsUnderTrustedRootWithoutReparse(fullTool, Environment.GetFolderPath(Environment.SpecialFolder.ProgramFiles), out pinnedHandles, out verifiedFinal) ||
            IsUnderTrustedRootWithoutReparse(fullTool, Environment.GetFolderPath(Environment.SpecialFolder.ProgramFilesX86), out pinnedHandles, out verifiedFinal) ||
            IsUnderTrustedRootWithoutReparse(fullTool, GetSystemDriveProgramW6432(), out pinnedHandles, out verifiedFinal);
        if (!trustedRoot)
            throw new UnauthorizedAccessException("Refusing to elevate native helper outside trusted Program Files, through a reparse point, or with untrusted owner/ACL: " + fullTool);
        return verifiedFinal;
    }
    internal static int RunNative(string ini, string action, string passwordOverride)
    {
        var values = new SecureDesktopControlProfile(ini, false).Read();
        bool password = action == "set-password";
        string executable = ResolvePath(ini, values[password ? "Control.PasswordExecutable" : "Control.ServiceExecutable"]);
        string nativeIni = password ? (passwordOverride == null ? ResolvePath(ini, values["Control.PasswordIniPath"]) : Path.GetFullPath(passwordOverride)) : Path.GetFullPath(ini);
        if (!Is(Path.ChangeExtension(executable, ".ini"), nativeIni))
            throw new ArgumentException("The native helper reads only its sibling INI. Choose the profile beside " + executable + "; alternate profiles are editable drafts and are not deployed automatically.");
        ValidateNativeExecutable(action, executable, nativeIni);
        return NativeCommand(action, executable, nativeIni);
    }
    internal static bool OwnsInstalledImage(string image, string executable)
    {
        if (image == null) return false;
        string expanded = Environment.ExpandEnvironmentVariables(image).Trim();
        return Is(expanded, ManagedConfigurationStartup.QuoteArgument(executable)) ||
            (executable.IndexOfAny(new[] { ' ', '\t', '"' }) < 0 && Is(expanded, executable));
    }
    static string ReadInstalledImagePath()
    {
        using (var key = Registry.LocalMachine.OpenSubKey(@"SYSTEM\CurrentControlSet\Services\SecureDesktopLauncher"))
            return key == null ? null : key.GetValue("ImagePath") as string;
    }
    internal static int ExecuteNative(string action, string executable, string ini)
    {
        if (!new[] { "install-service", "uninstall-service", "start-service", "stop-service", "set-password" }.Contains(action))
            throw new ArgumentException("Unknown explicit native action: " + action);
        string tool = executable;
        string arguments;
        if (action == "start-service" || action == "stop-service" || action == "uninstall-service")
        {
            // Verify which binary the fixed service name actually targets. The
            // controller must not start an unrelated installation or a draft.
            string image = InstalledImagePath();
            if (image == null && action == "uninstall-service") return 0;
            if (!OwnsInstalledImage(image, executable))
                throw new IOException("The installed service does not target the selected native executable. Select its actual sibling profile or explicitly install/update it first.");
            if (action == "uninstall-service") arguments = "uninstall";
            else
            {
                tool = Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.System), "sc.exe");
                arguments = (action == "start-service" ? "start" : "stop") + " SecureDesktopLauncher";
            }
        }
        else arguments = action == "install-service" ? "install" : "set-password";
        ValidateNativeExecutable(action, executable, ini);
        if (!Is(Path.GetExtension(tool), ".exe"))
            throw new ArgumentException("Elevated native commands require an .exe executable.");
        if (action != "stop-service" && !File.Exists(executable)) throw new FileNotFoundException("The explicitly selected native helper must already exist.", executable);
        if ((action == "install-service" || action == "start-service") && !File.Exists(ini))
            throw new FileNotFoundException("Save the native helper's sibling configuration before installing or starting its service.", ini);
        return ElevatedCommand(tool, arguments, action == "set-password" ? "password" : "service");
    }
    static int LaunchElevated(string tool, string arguments, string mode)
    {
        List<SafeFileHandle> pinnedHandles;
        string verifiedTool = ValidateElevatedToolTrust(tool, out pinnedHandles);
        Process process;
        try
        {
            var info = new ProcessStartInfo(verifiedTool, arguments) { UseShellExecute = true, Verb = "runas",
                WorkingDirectory = Path.GetDirectoryName(verifiedTool), WindowStyle = mode == "password" ? ProcessWindowStyle.Normal : ProcessWindowStyle.Hidden };
            process = Process.Start(info);
        }
        finally
        {
            DisposeHandles(pinnedHandles);
        }
        using (process)
        { if (process == null) throw new IOException("The native action did not start."); process.WaitForExit(); return process.ExitCode; }
    }
    static void Help()
    {
        Console.WriteLine("SecureDesktopLauncher Control: default / --tray opens configuration only.");
        Console.WriteLine("--ini FILE --show-config | --configure-only --set Section.Key=Value");
        Console.WriteLine("--password-profile [--password-ini FILE] selects the password-launcher editor.");
        Console.WriteLine("--add-program NAME --configure-only creates a disabled Program:NAME entry.");
        Console.WriteLine("--startup | --no-startup controls this profile's tray in the per-user Startup folder.");
        Console.WriteLine("Explicit actions: --install-service --start-service --stop-service --uninstall-service --set-password.");
        Console.WriteLine("Native actions use their executable's sibling INI and Windows elevation; drafts are never deployed automatically.");
        Console.WriteLine("Password hashes, salt, KDF settings and attempt counters use the native set-password lifecycle and are read-only here.");
    }
}
