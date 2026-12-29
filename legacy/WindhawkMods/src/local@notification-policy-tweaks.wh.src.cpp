// ==WindhawkMod==
// @id              notification-policy-tweaks
// @name            Notification Policy Tweaks
// @description     Overrides Windows notification lock-screen, banner, and sound policies in-memory without modifying the registry
// @version         0.2.0
// @author          Antonomasia
// @github          https://github.com/Antonomasia3rd
// @include         svchost.exe
// @include         explorer.exe
// @compilerOptions -lole32
// ==/WindhawkMod==

// ==WindhawkModReadme==
/*
# Notification Policy Tweaks

Replaces both **AllowContentAboveLock** and **YourPhoneHideBanner** with a single,
in-memory Windhawk mod that hooks `NotificationController.dll` directly inside
Windows' Push Notifications User Service (`WpnUserService` / `svchost.exe`, plus
`explorer.exe` on older Windows 10 builds).

## Why in-memory hooks instead of a registry watcher?

- **Zero registry writes or polling**: Your Windows notification registry stays untouched.
- **Instant toggle & clean revert**: Changing any rule or disabling the mod takes effect
  immediately on the next notification, restoring 100% native Windows behavior.
- **Zero first-toast race**: Newly created Phone Link notification collections
  (`Microsoft.YourPhone_8wekyb3d8bbwe!YourPhoneNotifications_*`) and newly installed apps
  are handled on their very first toast.

## Unified Rules (`rules`)

Every policy override is configured as a row in the ordered **Notification policy rules**
list. Each row has its own **Enabled** toggle, a case-insensitive **App AUMID prefix**
(`*` matches all apps), and independent overrides for lock-screen content, toast banner
visibility, and notification sound. Rules are evaluated top-to-bottom, so later enabled
matching rules override earlier ones (e.g., exempt a specific app from a `*` rule).

Pre-populated default rules:

1. **`*`** *(Enabled)* — Force-allow notification content above the lock screen
   (replaces `AllowContentAboveLock`).
2. **`Microsoft.YourPhone_8wekyb3d8bbwe!YourPhoneNotifications_`** *(Enabled)* —
   Hide toast banners and mute sounds for mirrored Android app notifications via Phone Link
   (replaces `YourPhoneHideBanner`).
3. **`Microsoft.YourPhone_8wekyb3d8bbwe!YourPhoneMessages_`** *(Disabled by default)* —
   Optional rule to hide banners and mute sounds for Phone Link SMS/Messages notifications;
   toggle **Enabled** on whenever you want it active.

## Notes

- Uses `WindhawkUtils::HookSymbols` on `NotificationController.dll` (public Microsoft
  symbols across Windows 10 and Windows 11, x64 and ARM64).
- If `WpnUserService` was already running before installing the mod, Windhawk injects
  automatically; you can verify live overrides by enabling Windhawk mod logging.
*/
// ==/WindhawkModReadme==

// ==WindhawkModSettings==
/*
- rules:
  - - enabled: true
      $name: Enabled
      $description: Toggle this rule on or off without deleting it.
    - aumidPrefix: "*"
      $name: App AUMID prefix
      $description: >-
        Case-insensitive notification settings subkey / AUMID prefix to match,
        or "*" for all apps.
    - allowContentAboveLock: allow
      $name: Allow content above lock screen
      $options:
        - unchanged: Unchanged
        - allow: Force allow
        - block: Force block
    - showBanner: unchanged
      $name: Notification banner
      $options:
        - unchanged: Unchanged
        - show: Force show
        - hide: Force hide
    - muteSound: unchanged
      $name: Notification sound
      $options:
        - unchanged: Unchanged
        - mute: Force mute
        - keep: Keep original sound
  - - enabled: true
      $name: Enabled
    - aumidPrefix: "Microsoft.YourPhone_8wekyb3d8bbwe!YourPhoneNotifications_"
      $name: App AUMID prefix
    - allowContentAboveLock: unchanged
      $name: Allow content above lock screen
      $options:
        - unchanged: Unchanged
        - allow: Force allow
        - block: Force block
    - showBanner: hide
      $name: Notification banner
      $options:
        - unchanged: Unchanged
        - show: Force show
        - hide: Force hide
    - muteSound: mute
      $name: Notification sound
      $options:
        - unchanged: Unchanged
        - mute: Force mute
        - keep: Keep original sound
  - - enabled: false
      $name: Enabled
    - aumidPrefix: "Microsoft.YourPhone_8wekyb3d8bbwe!YourPhoneMessages_"
      $name: App AUMID prefix
    - allowContentAboveLock: unchanged
      $name: Allow content above lock screen
      $options:
        - unchanged: Unchanged
        - allow: Force allow
        - block: Force block
    - showBanner: hide
      $name: Notification banner
      $options:
        - unchanged: Unchanged
        - show: Force show
        - hide: Force hide
    - muteSound: mute
      $name: Notification sound
      $options:
        - unchanged: Unchanged
        - mute: Force mute
        - keep: Keep original sound
  $name: Notification policy rules
  $description: >-
    Ordered list of per-app notification overrides (evaluated top-to-bottom;
    later enabled matching rules override earlier ones). Ships with the
    default AllowContentAboveLock and Phone Link rules pre-configured.
- diagnostics:
  - fileLogging: false
    $name: Enable persistent file logging
    $description: Write timestamped log lines to the configured log file path.
  - fileLogPath: ""
    $name: Log file path
    $description: Optional custom log file path. Leave empty to use Windhawk's default mod log path.
  $name: Diagnostics
*/
// ==/WindhawkModSettings==

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <objbase.h>
#include <windhawk_utils.h>

#include <atomic>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <cwchar>
#include <string>
#include <vector>

// @include-dep "dependencies/WindhawkCommon/wh_hook_drain.h"
// @include-dep "dependencies/WindhawkCommon/wh_file_log.h"

namespace {

constexpr wchar_t kModTag[] = L"[NotificationPolicyTweaks]";

enum class TriState : int {
    Unchanged = 0,
    Enable = 1,
    Disable = 2,
};

struct PolicyRule {
    std::wstring aumidPrefix;
    TriState allowContentAboveLock = TriState::Unchanged;
    TriState showBanner = TriState::Unchanged;
    TriState muteSound = TriState::Unchanged;  // Enable = mute, Disable = keep original
};

struct ModSettings {
    std::vector<PolicyRule> rules;
    bool hasLockRules = false;
    bool hasBannerRules = false;
    bool hasSoundRules = false;
};

using GetBoolPropFn = HRESULT(STDMETHODCALLTYPE*)(void* pThis, int* value);
using GetStringPropFn = HRESULT(STDMETHODCALLTYPE*)(void* pThis, LPWSTR* value);

SRWLOCK g_settingsLock = SRWLOCK_INIT;
ModSettings g_settings;
wh_common::HookDrainState g_hookDrain;
wh_common::FileLogger g_fileLogger;

std::atomic<bool> g_stopping{false};
std::atomic<bool> g_hooksInstalled{false};
HANDLE g_waitThread = nullptr;
HANDLE g_waitStopEvent = nullptr;

GetBoolPropFn g_origGetAllowContentAboveLock = nullptr;
GetBoolPropFn g_origGetShowBanner = nullptr;
GetStringPropFn g_origGetSoundFile = nullptr;
GetStringPropFn g_origGetAumid = nullptr;

void ModLog(const wchar_t* fmt, ...) {
    wchar_t body[1024];
    va_list args;
    va_start(args, fmt);
    _vsnwprintf_s(body, _countof(body), _TRUNCATE, fmt, args);
    va_end(args);

    Wh_Log(L"%ls %ls", kModTag, body);
    if (g_fileLogger.IsEnabled()) {
        g_fileLogger.WriteMessage(__LINE__, __func__, body);
    }
}

bool StartsWithInsensitive(const wchar_t* text, const wchar_t* prefix) {
    if (!text || !prefix) {
        return false;
    }
    const size_t prefixLen = wcslen(prefix);
    if (prefixLen == 0) {
        return false;
    }
    return _wcsnicmp(text, prefix, prefixLen) == 0;
}

bool MatchesRulePrefix(const wchar_t* aumid, const std::wstring& prefix) {
    if (prefix.empty()) {
        return false;
    }
    if (prefix == L"*") {
        return true;
    }
    return StartsWithInsensitive(aumid, prefix.c_str());
}

TriState ParseTriState(PCWSTR val, const wchar_t* enableToken, const wchar_t* disableToken) {
    if (!val) {
        return TriState::Unchanged;
    }
    if (_wcsicmp(val, enableToken) == 0) {
        return TriState::Enable;
    }
    if (_wcsicmp(val, disableToken) == 0) {
        return TriState::Disable;
    }
    return TriState::Unchanged;
}

void LoadSettings() {
    ModSettings s;

    for (int i = 0; i < 64; ++i) {
        PCWSTR prefixRaw = Wh_GetStringSetting(L"rules[%d].aumidPrefix", i);
        if (!prefixRaw) {
            break;
        }
        std::wstring prefix(prefixRaw);
        Wh_FreeStringSetting(prefixRaw);

        if (prefix.empty()) {
            // Check whether this row exists at all by probing a sibling key; stop if none.
            PCWSTR probe = Wh_GetStringSetting(L"rules[%d].showBanner", i);
            bool hasRow = (probe != nullptr && probe[0] != L'\0');
            if (probe) {
                Wh_FreeStringSetting(probe);
            }
            if (!hasRow) {
                break;
            }
            continue;
        }

        const bool enabled = Wh_GetIntSetting(L"rules[%d].enabled", i) != 0;
        if (!enabled) {
            continue;
        }

        PolicyRule rule;
        rule.aumidPrefix = std::move(prefix);

        PCWSTR lockRaw = Wh_GetStringSetting(L"rules[%d].allowContentAboveLock", i);
        rule.allowContentAboveLock = ParseTriState(lockRaw, L"allow", L"block");
        if (lockRaw) {
            Wh_FreeStringSetting(lockRaw);
        }

        PCWSTR bannerRaw = Wh_GetStringSetting(L"rules[%d].showBanner", i);
        rule.showBanner = ParseTriState(bannerRaw, L"show", L"hide");
        if (bannerRaw) {
            Wh_FreeStringSetting(bannerRaw);
        }

        PCWSTR soundRaw = Wh_GetStringSetting(L"rules[%d].muteSound", i);
        rule.muteSound = ParseTriState(soundRaw, L"mute", L"keep");
        if (soundRaw) {
            Wh_FreeStringSetting(soundRaw);
        }

        if (rule.allowContentAboveLock != TriState::Unchanged) {
            s.hasLockRules = true;
        }
        if (rule.showBanner != TriState::Unchanged) {
            s.hasBannerRules = true;
        }
        if (rule.muteSound != TriState::Unchanged) {
            s.hasSoundRules = true;
        }

        s.rules.push_back(std::move(rule));
    }

    AcquireSRWLockExclusive(&g_settingsLock);
    g_settings = std::move(s);
    ReleaseSRWLockExclusive(&g_settingsLock);

    wh_common::LoadWindhawkFileLoggerSettings(g_fileLogger);
}

ModSettings GetSettingsSnapshot() {
    AcquireSRWLockShared(&g_settingsLock);
    ModSettings copy = g_settings;
    ReleaseSRWLockShared(&g_settingsLock);
    return copy;
}

#if defined(_M_X64) || defined(__x86_64__)
constexpr wchar_t kSettingsRegPrefix[] = L"Software\\Microsoft\\Windows\\CurrentVersion\\Notifications\\Settings\\";
std::atomic<size_t> g_settingsKeyOffset{0};
std::atomic<bool> g_settingsKeyOffsetProbed{false};
SRWLOCK g_settingsKeyOffsetLock = SRWLOCK_INIT;
// Resolves the MSVC std::wstring settings-subkey member offset inside AumidNotificationSettings
// directly from get_SoundFile's prologue:
//   lea rbx, [rdi + disp8]    (48 8D 5F <off>)
//   ...
//   cmp qword ptr [rbx + 18h], 7  (48 83 7B 18 07)
size_t DiscoverSettingsKeyOffset(const void* getSoundFileAddr) {
    if (!getSoundFileAddr) {
        return 0;
    }
    const auto* code = static_cast<const BYTE*>(getSoundFileAddr);
    // Scan the first 160 bytes of get_SoundFile for `cmp qword ptr [reg + 0x18], 7`
    for (size_t i = 8; i + 5 < 160; ++i) {
        // 48 83 (78..7F) 18 07  -> cmp qword ptr [rAX..rDI + 0x18], 7
        if (code[i] == 0x48 && code[i + 1] == 0x83 &&
            (code[i + 2] >= 0x78 && code[i + 2] <= 0x7F) &&
            code[i + 3] == 0x18 && code[i + 4] == 0x07) {
            const BYTE targetReg = static_cast<BYTE>(code[i + 2] - 0x78);
            // Look backwards up to 24 bytes for `48 8D <modrm> <disp8>` writing targetReg
            const size_t start = (i > 24) ? (i - 24) : 0;
            for (size_t j = i; j-- > start;) {
                if (code[j] == 0x48 && code[j + 1] == 0x8D && j + 3 < i) {
                    const BYTE modrm = code[j + 2];
                    const BYTE mod = static_cast<BYTE>((modrm >> 6) & 3);
                    const BYTE reg = static_cast<BYTE>((modrm >> 3) & 7);
                    const BYTE rm = static_cast<BYTE>(modrm & 7);
                    // Reject SIB (rm == 4) and RIP-relative/disp32 (rm == 5)
                    if (mod == 1 && reg == targetReg && rm != 4 && rm != 5) {
                        const int8_t disp = static_cast<int8_t>(code[j + 3]);
                        if (disp >= 0x18 && disp <= 0x78 && (disp % 8) == 0) {
                            return static_cast<size_t>(disp);
                        }
                    }
                }
            }
        }
    }
    return 0;
}

bool TryReadMsvcWstring(const void* objPtr, size_t offset, std::wstring& out) {
    if (!objPtr || offset == 0) {
        return false;
    }
    // MSVC x64 std::wstring layout:
    //   +0x00: union { wchar_t buf[8]; const wchar_t* ptr; }
    //   +0x10: size_t size
    //   +0x18: size_t res (>= 7; heap allocated if > 7)
    const auto* base = static_cast<const BYTE*>(objPtr) + offset;
    size_t len = 0;
    size_t cap = 0;
    memcpy(&len, base + 0x10, sizeof(len));
    memcpy(&cap, base + 0x18, sizeof(cap));
    if (len == 0 || len > 512 || cap < 7 || cap > 2048 || len > cap) {
        return false;
    }
    const wchar_t* strPtr = nullptr;
    if (cap > 7) {
        memcpy(&strPtr, base, sizeof(strPtr));
        if (!strPtr || reinterpret_cast<uintptr_t>(strPtr) < 0x10000u) {
            return false;
        }
    } else {
        strPtr = reinterpret_cast<const wchar_t*>(base);
    }
    if (strPtr[len] != L'\0') {
        return false;
    }
    // Sanity check first character is printable ASCII/Unicode
    if (strPtr[0] < 0x20 || strPtr[0] == 0xFFFF) {
        return false;
    }
    out.assign(strPtr, len);
    return true;
}

const void* FollowTrampolineJump(const void* trampoline) {
    if (!trampoline) {
        return nullptr;
    }
    const auto* t = static_cast<const BYTE*>(trampoline);
    for (size_t k = 0; k < 48; ++k) {
        // jmp qword ptr [rip + disp32] (covers both disp32 == 0 inline ptr and indirect table)
        if (t[k] == 0xFF && t[k + 1] == 0x25) {
            int32_t disp = 0;
            memcpy(&disp, t + k + 2, sizeof(disp));
            const auto* slot = reinterpret_cast<const uintptr_t*>(t + k + 6 + disp);
            uintptr_t dest = 0;
            memcpy(&dest, slot, sizeof(dest));
            if (dest >= 0x10000u) {
                return reinterpret_cast<const void*>(dest);
            }
        }
        // mov rax, imm64; jmp rax
        if (t[k] == 0x48 && t[k + 1] == 0xB8 && t[k + 10] == 0xFF && t[k + 11] == 0xE0) {
            uintptr_t dest = 0;
            memcpy(&dest, t + k + 2, sizeof(dest));
            if (dest >= 0x10000u) {
                return reinterpret_cast<const void*>(dest);
            }
        }
        // mov r11, imm64; jmp r11
        if (t[k] == 0x49 && t[k + 1] == 0xBB && t[k + 10] == 0x41 && t[k + 11] == 0xFF && t[k + 12] == 0xE3) {
            uintptr_t dest = 0;
            memcpy(&dest, t + k + 2, sizeof(dest));
            if (dest >= 0x10000u) {
                return reinterpret_cast<const void*>(dest);
            }
        }
        // jmp rel32 (skip only if outside the trampoline itself)
        if (t[k] == 0xE9) {
            int32_t rel = 0;
            memcpy(&rel, t + k + 1, sizeof(rel));
            const BYTE* dest = t + k + 5 + rel;
            if (dest < t || dest >= t + 64) {
                return dest;
            }
        }
    }
    return nullptr;
}

size_t EnsureSettingsKeyOffset() {
    if (!g_settingsKeyOffsetProbed.load(std::memory_order_acquire)) {
        AcquireSRWLockExclusive(&g_settingsKeyOffsetLock);
        if (!g_settingsKeyOffsetProbed.load(std::memory_order_relaxed) && g_origGetSoundFile) {
            const void* scanAddr = FollowTrampolineJump(reinterpret_cast<const void*>(g_origGetSoundFile));
            const size_t keyOff = DiscoverSettingsKeyOffset(scanAddr);
            g_settingsKeyOffset.store(keyOff, std::memory_order_release);
            g_settingsKeyOffsetProbed.store(true, std::memory_order_release);
            if (keyOff == 0) {
                const auto* t = reinterpret_cast<const BYTE*>(g_origGetSoundFile);
                ModLog(L"Subkey offset unresolved (scanAddr=%p, tramp=%02X %02X %02X %02X %02X %02X %02X %02X %02X %02X %02X %02X)",
                       scanAddr,
                       t[0], t[1], t[2], t[3], t[4], t[5],
                       t[6], t[7], t[8], t[9], t[10], t[11]);
            } else {
                ModLog(L"Resolved AumidNotificationSettings subkey offset: 0x%lX (scanAddr=%p)",
                       static_cast<unsigned long>(keyOff), scanAddr);
            }
        }
        ReleaseSRWLockExclusive(&g_settingsKeyOffsetLock);
    }
    return g_settingsKeyOffset.load(std::memory_order_acquire);
}
#endif

std::wstring QueryAumid(void* pThis) {
    if (!pThis) {
        return {};
    }
#if defined(_M_X64) || defined(__x86_64__)
    // Prefer the exact NotificationController settings subkey (e.g.
    // "Microsoft.YourPhone_8wekyb3d8bbwe!YourPhoneNotifications_<pkg>") because
    // get_Aumid() collapses Phone Link collections to the parent "!App" AUMID.
    const size_t keyOff = EnsureSettingsKeyOffset();
    std::wstring subkey;
    if (keyOff != 0 && TryReadMsvcWstring(pThis, keyOff, subkey)) {
        if (StartsWithInsensitive(subkey.c_str(), kSettingsRegPrefix)) {
            return subkey.substr(_countof(kSettingsRegPrefix) - 1);
        }
        return subkey;
    }
#endif
    if (!g_origGetAumid) {
        return {};
    }
    LPWSTR raw = nullptr;
    HRESULT hr = g_origGetAumid(pThis, &raw);
    if (FAILED(hr) || !raw) {
        if (raw) {
            CoTaskMemFree(raw);
        }
        return {};
    }
    std::wstring result(raw);
    CoTaskMemFree(raw);
    return result;
}

bool IsCurrentProcessName(const wchar_t* expected) {
    wchar_t path[MAX_PATH] = {};
    DWORD len = GetModuleFileNameW(nullptr, path, _countof(path));
    if (len == 0 || len >= _countof(path)) {
        return false;
    }
    const wchar_t* base = wcsrchr(path, L'\\');
    base = base ? (base + 1) : path;
    return _wcsicmp(base, expected) == 0;
}

// ============================================================================
// NotificationController.dll Hooks
// ============================================================================

HRESULT STDMETHODCALLTYPE Hook_GetAllowContentAboveLock(void* pThis, int* value) {
    wh_common::ActiveHookGuard guard(g_hookDrain);
    if (guard.IsUnloading() || !value) {
        return g_origGetAllowContentAboveLock(pThis, value);
    }

    const ModSettings s = GetSettingsSnapshot();
    if (!s.hasLockRules) {
        return g_origGetAllowContentAboveLock(pThis, value);
    }

    const std::wstring aumid = QueryAumid(pThis);
    TriState overrideState = TriState::Unchanged;

    for (const auto& rule : s.rules) {
        if (rule.allowContentAboveLock != TriState::Unchanged &&
            MatchesRulePrefix(aumid.c_str(), rule.aumidPrefix)) {
            overrideState = rule.allowContentAboveLock;
        }
    }

    if (overrideState != TriState::Unchanged) {
        const int forced = (overrideState == TriState::Enable) ? 1 : 0;
        *value = forced;
        ModLog(L"get_AllowContentAboveLock(%ls) -> forced %d",
               aumid.empty() ? L"<all>" : aumid.c_str(), forced);
        return S_OK;
    }

    return g_origGetAllowContentAboveLock(pThis, value);
}

HRESULT STDMETHODCALLTYPE Hook_GetShowBanner(void* pThis, int* value) {
    wh_common::ActiveHookGuard guard(g_hookDrain);
    if (guard.IsUnloading() || !value) {
        return g_origGetShowBanner(pThis, value);
    }

    const ModSettings s = GetSettingsSnapshot();
    if (!s.hasBannerRules) {
        return g_origGetShowBanner(pThis, value);
    }

    const std::wstring aumid = QueryAumid(pThis);
    TriState overrideState = TriState::Unchanged;

    for (const auto& rule : s.rules) {
        if (rule.showBanner != TriState::Unchanged &&
            MatchesRulePrefix(aumid.c_str(), rule.aumidPrefix)) {
            overrideState = rule.showBanner;
        }
    }

    if (overrideState != TriState::Unchanged) {
        const int forced = (overrideState == TriState::Enable) ? 1 : 0;
        *value = forced;
        ModLog(L"get_ShowBanner(%ls) -> forced %d", aumid.c_str(), forced);
        return S_OK;
    }

    return g_origGetShowBanner(pThis, value);
}

HRESULT STDMETHODCALLTYPE Hook_GetSoundFile(void* pThis, LPWSTR* value) {
    wh_common::ActiveHookGuard guard(g_hookDrain);
    if (guard.IsUnloading() || !value) {
        return g_origGetSoundFile(pThis, value);
    }

    const ModSettings s = GetSettingsSnapshot();
    if (!s.hasSoundRules) {
        return g_origGetSoundFile(pThis, value);
    }

    const std::wstring aumid = QueryAumid(pThis);
    TriState overrideState = TriState::Unchanged;

    for (const auto& rule : s.rules) {
        if (rule.muteSound != TriState::Unchanged &&
            MatchesRulePrefix(aumid.c_str(), rule.aumidPrefix)) {
            overrideState = rule.muteSound;
        }
    }

    if (overrideState == TriState::Enable) {
        auto* empty = static_cast<LPWSTR>(CoTaskMemAlloc(sizeof(wchar_t)));
        if (!empty) {
            return E_OUTOFMEMORY;
        }
        empty[0] = L'\0';
        *value = empty;
        ModLog(L"get_SoundFile(%ls) -> forced silent (\"\")", aumid.c_str());
        return S_OK;
    }

    return g_origGetSoundFile(pThis, value);
}

bool InstallNotificationControllerHooks(HMODULE hMod) {
    if (!hMod) {
        return false;
    }
    if (g_hooksInstalled.exchange(true, std::memory_order_acq_rel)) {
        return true;
    }

    const WindhawkUtils::SYMBOL_HOOK hooks[] = {
        {
            {
                LR"(public: virtual long __cdecl AumidNotificationSettings::get_AllowContentAboveLock(int *))",
                LR"(public: virtual long __cdecl AumidNotificationSettings::get_AllowContentAboveLock(int * __ptr64) __ptr64)",
                LR"(public: virtual long __stdcall AumidNotificationSettings::get_AllowContentAboveLock(int *))",
            },
            &g_origGetAllowContentAboveLock,
            Hook_GetAllowContentAboveLock,
            false,
        },
        {
            {
                LR"(public: virtual long __cdecl AumidNotificationSettings::get_ShowBanner(int *))",
                LR"(public: virtual long __cdecl AumidNotificationSettings::get_ShowBanner(int * __ptr64) __ptr64)",
                LR"(public: virtual long __stdcall AumidNotificationSettings::get_ShowBanner(int *))",
            },
            &g_origGetShowBanner,
            Hook_GetShowBanner,
            false,
        },
        {
            {
                LR"(public: virtual long __cdecl AumidNotificationSettings::get_SoundFile(unsigned short * *))",
                LR"(public: virtual long __cdecl AumidNotificationSettings::get_SoundFile(unsigned short * __ptr64 * __ptr64) __ptr64)",
                LR"(public: virtual long __stdcall AumidNotificationSettings::get_SoundFile(unsigned short * *))",
            },
            &g_origGetSoundFile,
            Hook_GetSoundFile,
            false,
        },
        {
            {
                LR"(public: virtual long __cdecl AumidNotificationSettings::get_Aumid(unsigned short * *))",
                LR"(public: virtual long __cdecl AumidNotificationSettings::get_Aumid(unsigned short * __ptr64 * __ptr64) __ptr64)",
                LR"(public: virtual long __stdcall AumidNotificationSettings::get_Aumid(unsigned short * *))",
            },
            &g_origGetAumid,
            nullptr,
            false,
        },
    };

#if defined(_M_X64) || defined(__x86_64__)
    // Discover the subkey offset from the original unpatched get_SoundFile prologue
    // before hooks are applied so we do not depend on MinHook trampoline decoding.
    {
        WH_FIND_SYMBOL sym{};
        HANDLE hFind = Wh_FindFirstSymbol(hMod, nullptr, &sym);
        if (hFind) {
            do {
                if (sym.symbol &&
                    (wcscmp(sym.symbol, LR"(public: virtual long __cdecl AumidNotificationSettings::get_SoundFile(unsigned short * *))") == 0 ||
                     wcscmp(sym.symbol, LR"(public: virtual long __cdecl AumidNotificationSettings::get_SoundFile(unsigned short * __ptr64 * __ptr64) __ptr64)") == 0)) {
                    const size_t keyOff = DiscoverSettingsKeyOffset(sym.address);
                    if (keyOff != 0) {
                        AcquireSRWLockExclusive(&g_settingsKeyOffsetLock);
                        g_settingsKeyOffset.store(keyOff, std::memory_order_release);
                        g_settingsKeyOffsetProbed.store(true, std::memory_order_release);
                        ReleaseSRWLockExclusive(&g_settingsKeyOffsetLock);
                        ModLog(L"Pre-resolved AumidNotificationSettings subkey offset: 0x%lX (addr=%p)",
                               static_cast<unsigned long>(keyOff), sym.address);
                    }
                    break;
                }
            } while (Wh_FindNextSymbol(hFind, &sym));
            Wh_FindCloseSymbol(hFind);
        }
    }
#endif

    if (!WindhawkUtils::HookSymbols(hMod, hooks, ARRAYSIZE(hooks))) {
        ModLog(L"WindhawkUtils::HookSymbols failed for NotificationController.dll");
        g_hooksInstalled.store(false, std::memory_order_release);
        return false;
    }

    ModLog(L"Hooked NotificationController.dll (AllowContentAboveLock, ShowBanner, SoundFile, get_Aumid)");
    return true;
}

DWORD WINAPI WaitForNotificationControllerThreadProc(LPVOID) {
    for (int i = 0; i < 120 && !g_stopping.load(std::memory_order_acquire); ++i) {
        HMODULE hMod = GetModuleHandleW(L"NotificationController.dll");
        if (hMod) {
            if (InstallNotificationControllerHooks(hMod) &&
                !g_stopping.load(std::memory_order_acquire)) {
                Wh_ApplyHookOperations();
            }
            return 0;
        }
        if (g_waitStopEvent && WaitForSingleObject(g_waitStopEvent, 250) == WAIT_OBJECT_0) {
            return 0;
        }
    }
    if (!g_stopping.load(std::memory_order_acquire)) {
        ModLog(L"Timed out waiting for NotificationController.dll to load in WpnUserService");
    }
    return 0;
}

}  // namespace

// ============================================================================
// Windhawk Lifecycle
// ============================================================================

BOOL Wh_ModInit() {
    g_hookDrain.Reset();
    g_stopping.store(false, std::memory_order_release);
    g_hooksInstalled.store(false, std::memory_order_release);
    LoadSettings();

    HMODULE hNotif = GetModuleHandleW(L"NotificationController.dll");
    if (hNotif) {
        ModLog(L"Notification Policy Tweaks v0.2.0 initializing (NotificationController.dll already loaded)");
        return InstallNotificationControllerHooks(hNotif) ? TRUE : FALSE;
    }

    // In svchost.exe, stay loaded only in the WpnUserService host so other svchost processes have zero overhead.
    if (IsCurrentProcessName(L"svchost.exe") && GetModuleHandleW(L"wpnuserservice.dll") != nullptr) {
        ModLog(L"WpnUserService detected; waiting for NotificationController.dll to load");
        g_waitStopEvent = CreateEventW(nullptr, TRUE, FALSE, nullptr);
        if (!g_waitStopEvent) {
            return FALSE;
        }
        g_waitThread = CreateThread(nullptr, 0, WaitForNotificationControllerThreadProc, nullptr, 0, nullptr);
        if (!g_waitThread) {
            CloseHandle(g_waitStopEvent);
            g_waitStopEvent = nullptr;
            return FALSE;
        }
        return TRUE;
    }

    return FALSE;
}

void Wh_ModSettingsChanged() {
    LoadSettings();
    ModLog(L"Settings reloaded");
}

void Wh_ModBeforeUninit() {
    g_stopping.store(true, std::memory_order_release);
    g_hookDrain.BeginUnloading();
    if (g_waitStopEvent) {
        SetEvent(g_waitStopEvent);
    }
}

void Wh_ModUninit() {
    g_stopping.store(true, std::memory_order_release);
    g_hookDrain.BeginUnloading();

    if (g_waitStopEvent) {
        SetEvent(g_waitStopEvent);
    }
    bool workerExited = true;
    if (g_waitThread) {
        workerExited = g_hookDrain.WaitWorkerOrPin(
            g_waitThread,
            3000,
            L"WaitForNotificationControllerThread",
            reinterpret_cast<const void*>(&Wh_ModUninit));
        CloseHandle(g_waitThread);
        g_waitThread = nullptr;
    }
    if (workerExited && g_waitStopEvent) {
        CloseHandle(g_waitStopEvent);
        g_waitStopEvent = nullptr;
    }

    const bool drained = g_hookDrain.DrainAndPin(
        L"Wh_ModUninit",
        2000,
        reinterpret_cast<const void*>(&Wh_ModUninit));
    ModLog(L"Notification Policy Tweaks uninitialized (workerExited=%d, drained=%d)",
           workerExited ? 1 : 0, drained ? 1 : 0);

    if (workerExited && drained && !g_hookDrain.IsModulePinned()) {
        g_fileLogger.SetEnabled(false);
        g_fileLogger.ClearPath();
    }
}
