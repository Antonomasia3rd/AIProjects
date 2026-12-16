#ifndef AIP_DEPENDENCIES_NAMED_OBJECTS_INC
#define AIP_DEPENDENCIES_NAMED_OBJECTS_INC

// Shared kernel-object names. INI coordination is scoped to one normalized
// file across accounts/sessions; interactive Startup coordination is per user.
// This changes naming only. Standard object ACLs and access errors remain.
#include <windows.h>
#include <aclapi.h>
#include <sddl.h>
#include <wincrypt.h>
#include <algorithm>
#include <string>
#include <vector>
#pragma comment(lib, "advapi32.lib")

namespace aip { namespace named_objects {
inline bool UpperInvariant(const std::wstring& value, std::wstring& result) {
    if (value.empty()) { result.clear(); return true; }
    const int size = LCMapStringEx(LOCALE_NAME_INVARIANT, LCMAP_UPPERCASE, value.data(), static_cast<int>(value.size()), nullptr, 0, nullptr, nullptr, 0);
    if (!size) return false;
    std::wstring upper(static_cast<std::size_t>(size), L'\0');
    if (LCMapStringEx(LOCALE_NAME_INVARIANT, LCMAP_UPPERCASE, value.data(), static_cast<int>(value.size()), &upper[0], size, nullptr, nullptr, 0) != size) return false;
    result = std::move(upper); return true;
}
inline void StripExtendedPathPrefix(std::wstring& value) {
    if (value.size() >= 8 && _wcsnicmp(value.c_str(), L"\\\\?\\UNC\\", 8) == 0) {
        value = L"\\\\" + value.substr(8);
    } else if (value.size() >= 6 && value.compare(0, 4, L"\\\\?\\") == 0 &&
               ((value[4] >= L'A' && value[4] <= L'Z') || (value[4] >= L'a' && value[4] <= L'z')) &&
               value[5] == L':') {
        value.erase(0, 4);
    }
}
inline bool NormalizeFileIdentity(const std::wstring& path, std::wstring& result) {
    if (path.empty() || path.find(L'\0') != std::wstring::npos) { SetLastError(ERROR_INVALID_NAME); return false; }
    auto input = path;
    std::replace(input.begin(), input.end(), L'/', L'\\');
    StripExtendedPathPrefix(input);
    DWORD size = GetFullPathNameW(input.c_str(), 0, nullptr, nullptr);
    if (!size) return false;
    std::vector<wchar_t> buffer(size);
    DWORD length = GetFullPathNameW(input.c_str(), size, buffer.data(), nullptr);
    if (!length || length >= size) { if (length >= size) SetLastError(ERROR_INSUFFICIENT_BUFFER); return false; }
    std::wstring full(buffer.data(), length);
    StripExtendedPathPrefix(full);
    while (!full.empty() && (full.back() == L'\\' || full.back() == L'/')) full.pop_back();
    return UpperInvariant(full, result);
}
inline bool StableIdentityHash(const std::wstring& value, std::wstring& result) {
    std::string bytes;
    if (!value.empty()) {
        int size = WideCharToMultiByte(CP_UTF8, 0, value.data(), static_cast<int>(value.size()), nullptr, 0, nullptr, nullptr);
        if (!size) return false;
        bytes.resize(static_cast<std::size_t>(size));
        if (WideCharToMultiByte(CP_UTF8, 0, value.data(), static_cast<int>(value.size()), &bytes[0], size, nullptr, nullptr) != size) return false;
    }
    HCRYPTPROV provider = 0; HCRYPTHASH hash = 0;
    BYTE digest[32]{}; DWORD length = sizeof(digest);
    if (!CryptAcquireContextW(&provider, nullptr, nullptr, PROV_RSA_AES, CRYPT_VERIFYCONTEXT)) return false;
    bool success = CryptCreateHash(provider, CALG_SHA_256, 0, 0, &hash) != FALSE;
    if (success && !bytes.empty()) success = CryptHashData(hash, reinterpret_cast<const BYTE*>(bytes.data()), static_cast<DWORD>(bytes.size()), 0) != FALSE;
    if (success) success = CryptGetHashParam(hash, HP_HASHVAL, digest, &length, 0) != FALSE && length == sizeof(digest);
    DWORD error = success ? ERROR_SUCCESS : GetLastError();
    if (hash) CryptDestroyHash(hash);
    CryptReleaseContext(provider, 0);
    if (!success) { SetLastError(error == ERROR_SUCCESS ? ERROR_GEN_FAILURE : error); return false; }
    static constexpr wchar_t digits[] = L"0123456789ABCDEF";
    std::wstring text;
    for (int index = 0; index < 8; ++index) { text += digits[digest[index] >> 4]; text += digits[digest[index] & 15]; }
    result = std::move(text); return true;
}
inline bool ValidComponent(const std::wstring& component) {
    return !component.empty() && std::all_of(component.begin(), component.end(), [](wchar_t character) {
        return (character >= L'A' && character <= L'Z') || (character >= L'a' && character <= L'z') ||
            (character >= L'0' && character <= L'9') || character == L'.' || character == L'-' || character == L'_';
    });
}
inline bool MachineScopedName(const std::wstring& component, const std::wstring& identity, std::wstring& result) {
    if (!ValidComponent(component)) { SetLastError(ERROR_INVALID_NAME); return false; }
    std::wstring hash;
    if (!StableIdentityHash(identity, hash)) return false;
    result = L"Global\\AIProjects." + component + L"." + hash; return true;
}
inline bool CurrentUserIdentity(std::wstring& result) {
    HANDLE token = nullptr;
    if (!OpenThreadToken(GetCurrentThread(), TOKEN_QUERY, TRUE, &token)) {
        if (GetLastError() != ERROR_NO_TOKEN || !OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &token)) return false;
    }
    DWORD size = 0;
    GetTokenInformation(token, TokenUser, nullptr, 0, &size);
    if (!size) { DWORD error = GetLastError(); CloseHandle(token); SetLastError(error); return false; }
    std::vector<BYTE> buffer(size);
    if (!GetTokenInformation(token, TokenUser, buffer.data(), size, &size)) {
        DWORD error = GetLastError(); CloseHandle(token); SetLastError(error); return false;
    }
    LPWSTR sid = nullptr;
    bool success = ConvertSidToStringSidW(reinterpret_cast<TOKEN_USER*>(buffer.data())->User.Sid, &sid) != FALSE;
    DWORD error = success ? ERROR_SUCCESS : GetLastError();
    CloseHandle(token);
    if (!success) { SetLastError(error); return false; }
    std::wstring upper;
    success = UpperInvariant(sid, upper);
    error = success ? ERROR_SUCCESS : GetLastError();
    LocalFree(sid);
    if (!success) { SetLastError(error); return false; }
    result = L"SID:" + upper; return true;
}
inline bool CurrentUserScopedName(const std::wstring& component, const std::wstring& identity, std::wstring& result) {
    if (!ValidComponent(component)) { SetLastError(ERROR_INVALID_NAME); return false; }
    std::wstring user, userHash, identityHash;
    if (!CurrentUserIdentity(user) || !StableIdentityHash(user, userHash) || !StableIdentityHash(identity, identityHash)) return false;
    result = L"Global\\AIProjects." + component + L"." + userHash + L"." + identityHash; return true;
}
inline bool IsCurrentProcessElevated() {
    std::wstring identity;
    if (CurrentUserIdentity(identity) && identity == L"SID:S-1-5-18") return true;
    BYTE sidBuffer[SECURITY_MAX_SID_SIZE]{};
    DWORD sidSize = sizeof(sidBuffer);
    if (!CreateWellKnownSid(WinBuiltinAdministratorsSid, nullptr, sidBuffer, &sidSize)) return false;
    BOOL isMember = FALSE;
    return CheckTokenMembership(nullptr, sidBuffer, &isMember) != FALSE && isMember != FALSE;
}
inline bool IsPrivilegedKernelObjectOwner(HANDLE handle) {
    if (handle == nullptr || handle == INVALID_HANDLE_VALUE) return false;
    PSID owner = nullptr;
    PSECURITY_DESCRIPTOR sd = nullptr;
    DWORD status = GetSecurityInfo(
        handle,
        SE_KERNEL_OBJECT,
        OWNER_SECURITY_INFORMATION,
        &owner,
        nullptr,
        nullptr,
        nullptr,
        &sd);
    if (status != ERROR_SUCCESS || owner == nullptr) {
        if (sd != nullptr) LocalFree(sd);
        return false;
    }
    bool trusted =
        IsWellKnownSid(owner, WinBuiltinAdministratorsSid) != FALSE ||
        IsWellKnownSid(owner, WinLocalSystemSid) != FALSE;
    if (!trusted && IsCurrentProcessElevated()) {
        LPWSTR ownerSidText = nullptr;
        std::wstring currentIdentity;
        if (ConvertSidToStringSidW(owner, &ownerSidText) && ownerSidText != nullptr) {
            std::wstring upperOwner;
            if (UpperInvariant(ownerSidText, upperOwner) && CurrentUserIdentity(currentIdentity)) {
                trusted = currentIdentity == (L"SID:" + upperOwner);
            }
            LocalFree(ownerSidText);
        }
    }
    if (sd != nullptr) LocalFree(sd);
    return trusted;
}
inline bool IsCurrentUserOrPrivilegedKernelObjectOwner(HANDLE handle) {
    if (handle == nullptr || handle == INVALID_HANDLE_VALUE) return false;
    PSID owner = nullptr;
    PSECURITY_DESCRIPTOR sd = nullptr;
    DWORD status = GetSecurityInfo(
        handle,
        SE_KERNEL_OBJECT,
        OWNER_SECURITY_INFORMATION,
        &owner,
        nullptr,
        nullptr,
        nullptr,
        &sd);
    if (status != ERROR_SUCCESS || owner == nullptr) {
        if (sd != nullptr) LocalFree(sd);
        return false;
    }
    bool trusted =
        IsWellKnownSid(owner, WinBuiltinAdministratorsSid) != FALSE ||
        IsWellKnownSid(owner, WinLocalSystemSid) != FALSE;
    if (!trusted) {
        LPWSTR ownerSidText = nullptr;
        std::wstring currentIdentity;
        if (ConvertSidToStringSidW(owner, &ownerSidText) && ownerSidText != nullptr) {
            std::wstring upperOwner;
            if (UpperInvariant(ownerSidText, upperOwner) && CurrentUserIdentity(currentIdentity)) {
                trusted = currentIdentity == (L"SID:" + upperOwner);
            }
            LocalFree(ownerSidText);
        }
    }
    if (sd != nullptr) LocalFree(sd);
    return trusted;
}
inline HANDLE CreateCurrentUserScopedMutex(const std::wstring& name, BOOL initialOwner = FALSE, bool* alreadyExists = nullptr) {
    if (alreadyExists != nullptr) *alreadyExists = false;
    std::wstring currentIdentity;
    if (!CurrentUserIdentity(currentIdentity) || currentIdentity.rfind(L"SID:", 0) != 0) {
        return nullptr;
    }
    std::wstring sddl = L"D:(A;;GA;;;" + currentIdentity.substr(4) + L")(A;;GA;;;SY)(A;;GA;;;BA)";
    PSECURITY_DESCRIPTOR sd = nullptr;
    if (!ConvertStringSecurityDescriptorToSecurityDescriptorW(sddl.c_str(), SDDL_REVISION_1, &sd, nullptr)) {
        return nullptr;
    }
    SECURITY_ATTRIBUTES sa{};
    sa.nLength = sizeof(sa);
    sa.lpSecurityDescriptor = sd;
    sa.bInheritHandle = FALSE;

    HANDLE handle = CreateMutexW(&sa, initialOwner, name.c_str());
    DWORD createErr = GetLastError();
    LocalFree(sd);

    bool existed = (handle != nullptr && createErr == ERROR_ALREADY_EXISTS);
    if (handle == nullptr && createErr == ERROR_ACCESS_DENIED) {
        handle = OpenMutexW(SYNCHRONIZE | MUTEX_MODIFY_STATE | READ_CONTROL, FALSE, name.c_str());
        if (handle == nullptr) {
            return nullptr;
        }
        existed = true;
    }
    if (handle == nullptr) {
        SetLastError(createErr);
        return nullptr;
    }
    if (existed && !IsCurrentUserOrPrivilegedKernelObjectOwner(handle)) {
        CloseHandle(handle);
        SetLastError(ERROR_ACCESS_DENIED);
        return nullptr;
    }
    if (alreadyExists != nullptr) *alreadyExists = existed;
    SetLastError(existed ? ERROR_ALREADY_EXISTS : ERROR_SUCCESS);
    return handle;
}
inline bool IniMutationName(const std::wstring& path, std::wstring& result) {
    std::wstring identity;
    return NormalizeFileIdentity(path, identity) && MachineScopedName(L"ConfigIni", identity, result);
}
} }
#endif
