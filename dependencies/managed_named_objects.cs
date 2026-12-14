using System;
using System.Globalization;
using System.IO;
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
            MutexSecurity security = null;
            try { security = BuildMutexSecurity(machineScoped); }
            catch { security = null; }

            try
            {
                if (security != null)
                    return new Mutex(initiallyOwned, name, out createdNew, security);
                return new Mutex(initiallyOwned, name, out createdNew);
            }
            catch (UnauthorizedAccessException)
            {
                // Match new Mutex(initiallyOwned, name, out createdNew): when an
                // existing mutex is opened (createdNew == false), ownership is
                // never implicitly acquired here.
                Mutex existing = Mutex.OpenExisting(name, MutexRights.Synchronize | MutexRights.Modify);
                createdNew = false;
                return existing;
            }
        }

        static bool IsCurrentUserScopedName(string name)
        {
            if (String.IsNullOrEmpty(name)) return false;
            string userMarker = "." + StableIdentityHash(CurrentUserIdentity()) + ".";
            return name.IndexOf(userMarker, StringComparison.OrdinalIgnoreCase) >= 0;
        }

        static MutexSecurity BuildMutexSecurity(bool machineScoped)
        {
            var security = new MutexSecurity();
            try
            {
                using (WindowsIdentity identity = WindowsIdentity.GetCurrent())
                {
                    if (identity != null && identity.User != null)
                    {
                        security.AddAccessRule(new MutexAccessRule(
                            identity.User,
                            MutexRights.FullControl,
                            AccessControlType.Allow));
                    }
                }
            }
            catch
            {
            }
            if (machineScoped)
            {
                security.AddAccessRule(new MutexAccessRule(
                    new SecurityIdentifier(WellKnownSidType.AuthenticatedUserSid, null),
                    MutexRights.Synchronize | MutexRights.Modify,
                    AccessControlType.Allow));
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
            return Path.GetFullPath(path.Replace(Path.AltDirectorySeparatorChar, Path.DirectorySeparatorChar)).TrimEnd(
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
