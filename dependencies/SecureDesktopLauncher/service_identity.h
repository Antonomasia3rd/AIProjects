#pragma once
#include <string>
#include <cwctype>
#include <algorithm>

namespace aip::secure_desktop {
inline std::wstring IdentityText(std::wstring value)
{
    const auto first = value.find_first_not_of(L" \t\r\n");
    if (first == std::wstring::npos) return {};
    value = value.substr(first, value.find_last_not_of(L" \t\r\n") - first + 1);
    std::transform(value.begin(), value.end(), value.begin(), [](wchar_t c) { return static_cast<wchar_t>(std::towlower(c)); });
    return value;
}
// Identity, not deployment validation: an explicit uninstall must affect the
// installation represented by this native executable, including after UAC.
inline bool OwnsService(const std::wstring& command, const std::wstring& account, const std::wstring& executable)
{
    if (executable.empty()) return false;
    const auto actual = IdentityText(command);
    const auto expected = IdentityText(executable);
    const bool launchMatches = actual == L"\"" + expected + L"\"" ||
        (expected.find_first_of(L" \t\"") == std::wstring::npos && actual == expected);
    const auto identity = IdentityText(account);
    return launchMatches && (identity == L"localsystem" || identity == L"nt authority\\system");
}
inline std::wstring FileNameOf(const std::wstring& path)
{
    const auto sep = path.find_last_of(L"\\/");
    return sep == std::wstring::npos ? path : path.substr(sep + 1);
}
inline bool IsSafeAbsoluteExecutablePath(const std::wstring& path)
{
    if (path.size() < 3) return false;
    const wchar_t drive = path[0];
    if (!((drive >= L'a' && drive <= L'z') || (drive >= L'A' && drive <= L'Z'))) return false;
    if (path[1] != L':' || (path[2] != L'\\' && path[2] != L'/')) return false;
    if (path.find(L':', 2) != std::wstring::npos) return false;
    size_t start = 3;
    while (start < path.size())
    {
        const size_t next = path.find_first_of(L"\\/", start);
        const size_t len = (next == std::wstring::npos) ? (path.size() - start) : (next - start);
        if (len == 2 && path[start] == L'.' && path[start + 1] == L'.') return false;
        if (next == std::wstring::npos) break;
        start = next + 1;
    }
    return true;
}
// Allows updating or uninstalling our own LocalSystem service after its binary
// moved to a new path, while still rejecting unrelated executables, arguments,
// relative/traversal paths, or non-LocalSystem accounts.
inline bool MatchesServiceIdentity(const std::wstring& command, const std::wstring& account, const std::wstring& executable)
{
    if (OwnsService(command, account, executable)) return true;
    if (executable.empty()) return false;
    const auto identity = IdentityText(account);
    if (identity != L"localsystem" && identity != L"nt authority\\system") return false;
    const auto actual = IdentityText(command);
    if (actual.empty()) return false;
    std::wstring registeredPath;
    if (actual.size() >= 2 && actual.front() == L'"' && actual.back() == L'"')
    {
        registeredPath = actual.substr(1, actual.size() - 2);
        if (registeredPath.empty() || registeredPath.find(L'"') != std::wstring::npos) return false;
    }
    else
    {
        if (actual.find_first_of(L" \t\"") != std::wstring::npos) return false;
        registeredPath = actual;
    }
    if (!IsSafeAbsoluteExecutablePath(registeredPath)) return false;
    const auto expectedName = FileNameOf(IdentityText(executable));
    const auto actualName = FileNameOf(registeredPath);
    if (expectedName.size() <= 4 || expectedName.compare(expectedName.size() - 4, 4, L".exe") != 0) return false;
    return actualName == expectedName;
}
}
