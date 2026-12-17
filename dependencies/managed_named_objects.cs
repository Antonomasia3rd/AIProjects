using System;
using System.Globalization;
using System.IO;
using System.Runtime.InteropServices;
using System.Security.AccessControl;
using System.Security.Cryptography;
using System.Security.Principal;
using System.Text;
using System.Threading;

namespace AIProjects.Dependencies
{
    // Named kernel objects use the Global namespace so one user's copies of an
    // app coordinate across Remote Desktop and fast-user-switching sessions.
    // User-scoped names include a one-way SID-derived suffix so unrelated users
    // neither block nor signal one another.
    public static class ManagedNamedObjects
    {
        public static string CurrentUserScopedName(string component, string identity)
        {
            return @"Global\AIProjects." + NormalizeComponent(component) + "." +
                StableIdentityHash(CurrentUserIdentity()) + "." +
                StableIdentityHash(identity ?? "");
        }

        public static string MachineScopedName(string component, string identity)
        {
            return @"Global\AIProjects." + NormalizeComponent(component) + "." +
                StableIdentityHash(identity ?? "");
        }

        public static Mutex CreateMutex(bool initiallyOwned, string name)
        {
            bool createdNew;
            return CreateMutex(initiallyOwned, name, out createdNew);
        }

        public static Mutex CreateMutex(bool initiallyOwned, string name, out bool createdNew)
        {
            bool machineScoped = !IsCurrentUserScopedName(name);
            return CreateMutex(initiallyOwned, name, machineScoped, out createdNew);
        }

        public static Mutex CreateMutex(bool initiallyOwned, string name, bool machineScoped, out bool createdNew)
        {
            return CreateMutex(initiallyOwned, name, machineScoped, false, out createdNew);
        }

        static bool IsCurrentProcessElevated()
        {
            try
            {
                using (WindowsIdentity identity = WindowsIdentity.GetCurrent())
                {
                    if (identity == null) return false;
                    if (identity.User != null && identity.User.IsWellKnown(WellKnownSidType.LocalSystemSid))
                        return true;
                    return new WindowsPrincipal(identity).IsInRole(WindowsBuiltInRole.Administrator);
                }
            }
            catch (Exception)
            {
                return false;
            }
        }

        public static bool IsPrivilegedMutexOwner(Mutex mutex)
        {
            if (mutex == null) return false;
            try
            {
                MutexSecurity security = mutex.GetAccessControl();
                SecurityIdentifier owner = security.GetOwner(typeof(SecurityIdentifier)) as SecurityIdentifier;
                if (owner == null) return false;
                if (owner.IsWellKnown(WellKnownSidType.BuiltinAdministratorsSid) ||
                    owner.IsWellKnown(WellKnownSidType.LocalSystemSid))
                {
                    return true;
                }
                if (IsCurrentProcessElevated())
                {
                    using (WindowsIdentity identity = WindowsIdentity.GetCurrent())
                    {
                        if (identity != null && identity.User != null && owner.Equals(identity.User))
                            return true;
                    }
                }
                return false;
            }
            catch (Exception)
            {
                return false;
            }
        }

        public static bool IsCurrentUserOrPrivilegedMutexOwner(Mutex mutex)
        {
            if (mutex == null) return false;
            try
            {
                MutexSecurity security = mutex.GetAccessControl();
                SecurityIdentifier owner = security.GetOwner(typeof(SecurityIdentifier)) as SecurityIdentifier;
                if (owner == null) return false;
                if (owner.IsWellKnown(WellKnownSidType.BuiltinAdministratorsSid) ||
                    owner.IsWellKnown(WellKnownSidType.LocalSystemSid))
                {
                    return true;
                }
                using (WindowsIdentity identity = WindowsIdentity.GetCurrent())
                {
                    return identity != null && identity.User != null && owner.Equals(identity.User);
                }
            }
            catch (Exception)
            {
                return false;
            }
        }

        public static Mutex CreateMutex(bool initiallyOwned, string name, bool machineScoped, bool privilegedOnly, out bool createdNew)
        {
            MutexSecurity security = BuildMutexSecurity(machineScoped, privilegedOnly);
            bool verifyUserOwner = !machineScoped && !privilegedOnly;

            try
            {
                Mutex mutex = new Mutex(initiallyOwned, name, out createdNew, security);
                if (!createdNew)
                {
                    if (privilegedOnly && !IsPrivilegedMutexOwner(mutex))
                    {
                        mutex.Dispose();
                        throw new UnauthorizedAccessException(
                            "Refusing to use a privileged mutex owned by an untrusted principal: " + name);
                    }
                    if (verifyUserOwner && !IsCurrentUserOrPrivilegedMutexOwner(mutex))
                    {
                        mutex.Dispose();
                        throw new UnauthorizedAccessException(
                            "Refusing to use a user-scoped mutex owned by an untrusted principal: " + name);
                    }
                }
                return mutex;
            }
            catch (UnauthorizedAccessException)
            {
                // Match new Mutex(initiallyOwned, name, out createdNew): when an
                // existing mutex is opened (createdNew == false), ownership is
                // never implicitly acquired here.
                MutexRights openRights = (privilegedOnly || verifyUserOwner)
                    ? (MutexRights.Synchronize | MutexRights.Modify | MutexRights.ReadPermissions)
                    : (MutexRights.Synchronize | MutexRights.Modify);
                Mutex existing = Mutex.OpenExisting(name, openRights);
                if (privilegedOnly && !IsPrivilegedMutexOwner(existing))
                {
                    existing.Dispose();
                    throw new UnauthorizedAccessException(
                        "Refusing to use a privileged mutex owned by an untrusted principal: " + name);
                }
                if (verifyUserOwner && !IsCurrentUserOrPrivilegedMutexOwner(existing))
                {
                    existing.Dispose();
                    throw new UnauthorizedAccessException(
                        "Refusing to use a user-scoped mutex owned by an untrusted principal: " + name);
                }
                createdNew = false;
                return existing;
            }
        }

        public static bool IsProtectedProgramFilesPath(string path)
        {
            if (String.IsNullOrWhiteSpace(path)) return false;
            string normalized;
            try { normalized = NormalizeFileIdentity(path); }
            catch (Exception) { return false; }
            string[] roots = new[]
            {
                SafeGetFolderPath(Environment.SpecialFolder.ProgramFiles),
                SafeGetFolderPath(Environment.SpecialFolder.ProgramFilesX86),
                GetSystemDriveProgramW6432()
            };
            for (int i = 0; i < roots.Length; ++i)
            {
                if (String.IsNullOrWhiteSpace(roots[i])) continue;
                string root;
                try { root = NormalizeFileIdentity(roots[i]); }
                catch (Exception) { continue; }
                if (normalized.Length >= root.Length &&
                    normalized.StartsWith(root, StringComparison.Ordinal) &&
                    (normalized.Length == root.Length || normalized[root.Length] == '\\'))
                    return true;
            }
            return false;
        }

        static string SafeGetFolderPath(Environment.SpecialFolder folder)
        {
            try { return Environment.GetFolderPath(folder); }
            catch (Exception) { return null; }
        }

        static readonly Guid FolderIdProgramFilesX64 = new Guid("6D809377-6AF0-444B-8957-A3773F02200E");

        [DllImport("shell32.dll", CharSet = CharSet.Unicode)]
        static extern int SHGetKnownFolderPath(
            [MarshalAs(UnmanagedType.LPStruct)] Guid rfid,
            uint dwFlags,
            IntPtr hToken,
            out IntPtr ppszPath);

        static string GetSystemDriveProgramW6432()
        {
            string candidate = null;
            IntPtr pathPtr = IntPtr.Zero;
            try
            {
                if (SHGetKnownFolderPath(FolderIdProgramFilesX64, 0, IntPtr.Zero, out pathPtr) == 0 &&
                    pathPtr != IntPtr.Zero)
                {
                    candidate = Marshal.PtrToStringUni(pathPtr);
                }
            }
            catch (Exception)
            {
                candidate = null;
            }
            finally
            {
                if (pathPtr != IntPtr.Zero)
                    Marshal.FreeCoTaskMem(pathPtr);
            }
            if (String.IsNullOrWhiteSpace(candidate) && Environment.Is64BitProcess)
                candidate = SafeGetFolderPath(Environment.SpecialFolder.ProgramFiles);
            if (String.IsNullOrWhiteSpace(candidate))
            {
                try { candidate = Environment.GetEnvironmentVariable("ProgramW6432"); }
                catch (Exception) { candidate = null; }
            }
            if (String.IsNullOrWhiteSpace(candidate)) return null;
            string windowsDir = SafeGetFolderPath(Environment.SpecialFolder.Windows);
            if (String.IsNullOrWhiteSpace(windowsDir))
                windowsDir = Environment.SystemDirectory;
            if (String.IsNullOrWhiteSpace(windowsDir)) return null;
            try
            {
                string systemDriveRoot = Path.GetPathRoot(Path.GetFullPath(windowsDir));
                if (String.IsNullOrWhiteSpace(systemDriveRoot) || systemDriveRoot.Length < 3 ||
                    systemDriveRoot[1] != ':' || systemDriveRoot[2] != '\\')
                    return null;
                string normalizedCandidate = NormalizeFileIdentity(candidate);
                string normalizedDrivePrefix = systemDriveRoot.ToUpperInvariant();
                if (normalizedCandidate.Length <= normalizedDrivePrefix.Length ||
                    !normalizedCandidate.StartsWith(normalizedDrivePrefix, StringComparison.Ordinal))
                    return null;
                return normalizedCandidate;
            }
            catch (Exception)
            {
                return null;
            }
        }

        static bool IsCurrentUserScopedName(string name)
        {
            if (String.IsNullOrEmpty(name)) return false;
            string userMarker = "." + StableIdentityHash(CurrentUserIdentity()) + ".";
            return name.IndexOf(userMarker, StringComparison.OrdinalIgnoreCase) >= 0;
        }

        static MutexSecurity BuildMutexSecurity(bool machineScoped, bool privilegedOnly)
        {
            if (!machineScoped && privilegedOnly)
                throw new ArgumentException("Privileged-only mutexes must be machine-scoped.", "privilegedOnly");
            var security = new MutexSecurity();
            bool callerIsLocalSystem = false;
            bool callerIsAdministrator = false;
            using (WindowsIdentity identity = WindowsIdentity.GetCurrent())
            {
                if (identity == null || identity.User == null)
                    throw new InvalidOperationException("Could not resolve the current user SID for mutex security.");
                callerIsLocalSystem = identity.User.IsWellKnown(WellKnownSidType.LocalSystemSid);
                try
                {
                    callerIsAdministrator = new WindowsPrincipal(identity).IsInRole(WindowsBuiltInRole.Administrator);
                }
                catch (Exception)
                {
                    callerIsAdministrator = false;
                }
                if (!privilegedOnly)
                {
                    security.AddAccessRule(new MutexAccessRule(
                        identity.User,
                        MutexRights.FullControl,
                        AccessControlType.Allow));
                }
            }
            if (machineScoped)
            {
                if (callerIsAdministrator && !callerIsLocalSystem)
                {
                    try
                    {
                        security.SetOwner(new SecurityIdentifier(WellKnownSidType.BuiltinAdministratorsSid, null));
                    }
                    catch (Exception)
                    {
                    }
                }
                if (!privilegedOnly && !callerIsLocalSystem)
                {
                    security.AddAccessRule(new MutexAccessRule(
                        new SecurityIdentifier(WellKnownSidType.AuthenticatedUserSid, null),
                        MutexRights.Synchronize | MutexRights.Modify,
                        AccessControlType.Allow));
                }
                security.AddAccessRule(new MutexAccessRule(
                    new SecurityIdentifier(WellKnownSidType.BuiltinAdministratorsSid, null),
                    MutexRights.FullControl,
                    AccessControlType.Allow));
                security.AddAccessRule(new MutexAccessRule(
                    new SecurityIdentifier(WellKnownSidType.LocalSystemSid, null),
                    MutexRights.FullControl,
                    AccessControlType.Allow));
            }
            return security;
        }

        // Keep aligned with native named_objects::NormalizeFileIdentity. The
        // mutex follows a file across language, account and session boundaries.
        public static string NormalizeFileIdentity(string path)
        {
            if (String.IsNullOrWhiteSpace(path)) throw new ArgumentException("A file path is required.", "path");
            string normalized = path.Replace(Path.AltDirectorySeparatorChar, Path.DirectorySeparatorChar);
            if (normalized.StartsWith(@"\\?\UNC\", StringComparison.OrdinalIgnoreCase))
                normalized = @"\\" + normalized.Substring(8);
            else if (normalized.StartsWith(@"\\?\", StringComparison.Ordinal))
                normalized = normalized.Substring(4);
            return Path.GetFullPath(normalized).TrimEnd(
                Path.DirectorySeparatorChar, Path.AltDirectorySeparatorChar).ToUpperInvariant();
        }

        public static string StableIdentityHash(string value)
        {
            using (SHA256 sha = SHA256.Create())
            {
                byte[] hash = sha.ComputeHash(Encoding.UTF8.GetBytes(value ?? ""));
                var text = new StringBuilder(16);
                for (int i = 0; i < 8; ++i)
                    text.Append(hash[i].ToString("X2", CultureInfo.InvariantCulture));
                return text.ToString();
            }
        }

        static string CurrentUserIdentity()
        {
            try
            {
                using (WindowsIdentity identity = WindowsIdentity.GetCurrent())
                {
                    if (identity != null && identity.User != null &&
                        !String.IsNullOrWhiteSpace(identity.User.Value))
                        return "SID:" + identity.User.Value.ToUpperInvariant();
                }
            }
            catch
            {
                // Non-Windows test hosts and unusually restricted tokens can
                // lack a Windows SID. The fallback remains user-specific.
            }
            return "ACCOUNT:" +
                (Environment.UserDomainName ?? "").ToUpperInvariant() + "\\" +
                (Environment.UserName ?? "").ToUpperInvariant();
        }

        static string NormalizeComponent(string value)
        {
            if (String.IsNullOrWhiteSpace(value))
                throw new ArgumentException("A named-object component is required.", "component");
            string component = value.Trim();
            for (int i = 0; i < component.Length; ++i)
            {
                char character = component[i];
                if (!Char.IsLetterOrDigit(character) && character != '.' &&
                    character != '-' && character != '_')
                    throw new ArgumentException("The named-object component contains an invalid character.", "component");
            }
            return component;
        }
    }
}
