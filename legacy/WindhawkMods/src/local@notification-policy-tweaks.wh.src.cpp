// ==WindhawkMod==
// @id              notification-policy-tweaks
// @name            Notification Policy Tweaks
// @description     Overrides Windows notification lock-screen, banner, and sound policies in-memory without modifying the registry
// @version         0.1.0
// @author          Antonomasia
// @github          https://github.com/Antonomasia3rd
// @include         svchost.exe
// @include         explorer.exe
// @compilerOptions -lole32 -std=c++17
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
- **Instant toggle & clean revert**: Changing any setting or disabling the mod takes effect
  immediately on the next notification, restoring 100% native Windows behavior.
- **Zero first-toast race**: Newly created Phone Link notification collections
  (`Microsoft.YourPhone_8wekyb3d8bbwe!YourPhoneNotifications_*`) and newly installed apps
  are handled on their very first toast.

## Features

- **Allow content above the lock screen** (`allowContentAboveLock`, on by default):
  Overrides `AumidNotificationSettings::get_AllowContentAboveLock` to return `TRUE`.
- **Hide Phone Link notification banners** (`hidePhoneLinkBanner`, on by default):
  Overrides `AumidNotificationSettings::get_ShowBanner` to return `FALSE` for
  `Microsoft.YourPhone_8wekyb3d8bbwe!YourPhoneNotifications_*`.
- **Mute Phone Link notification sounds** (`mutePhoneLinkSound`, on by default):
  Overrides `AumidNotificationSettings::get_SoundFile` to return an empty sound string
  for `Microsoft.YourPhone_8wekyb3d8bbwe!YourPhoneNotifications_*`.
- **Custom per-app prefix rules** (`customRules`):
  Optional list of AUMID prefix overrides (`*` matches all apps) for lock-screen content,
  banner visibility, and sound muting.

## Notes

- Uses `WindhawkUtils::HookSymbols` on `NotificationController.dll` (public Microsoft
  symbols across Windows 10 and Windows 11, x64 and ARM64).
- If `WpnUserService` was already running before installing the mod, Windhawk injects
  automatically; you can verify live overrides by enabling Windhawk mod logging.
*/
// ==/WindhawkModReadme==

// ==WindhawkModSettings==
/*
- allowContentAboveLock: true
  $name: Allow notification content above the lock screen
  $description: >-
    Forces NotificationController to allow notification content on the lock screen
    for all apps without writing to the registry (replaces AllowContentAboveLock).
- hidePhoneLinkBanner: true
  $name: Hide Phone Link notification banners
  $description: >-
    Suppresses toast banners for Microsoft.YourPhone_8wekyb3d8bbwe!YourPhoneNotifications_*
    entries (replaces YourPhoneHideBanner).
- mutePhoneLinkSound: true
  $name: Mute Phone Link notification sounds
  $description: >-
    Silences toast sounds for Microsoft.YourPhone_8wekyb3d8bbwe!YourPhoneNotifications_*
    entries (replaces YourPhoneHideBanner).
- customRules:
  - - aumidPrefix: ""
      $name: App AUMID prefix
      $description: Case-insensitive AUMID prefix to match, or "*" for all apps. Leave empty to ignore this row.
    - allowContentAboveLock: unchanged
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
  $name: Custom per-app rules
  $description: >-
    Optional per-AUMID prefix overrides evaluated after the built-in toggles above.
    Later matching rules override earlier ones.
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
#include <cstdio>
#include <cwchar>
#include <string>
#include <vector>

// @include-dep "dependencies/WindhawkCommon/wh_hook_drain.h"
// @include-dep "dependencies/WindhawkCommon/wh_file_log.h"

namespace {

constexpr wchar_t kModTag[] = L"[NotificationPolicyTweaks]";
constexpr wchar_t kPhoneLinkPrefix[] = L"Microsoft.YourPhone_8wekyb3d8bbwe!YourPhoneNotifications_";

enum class TriState : int {
    Unchanged = 0,
    Enable = 1,
    Disable = 2,
};

struct CustomRule {
    std::wstring aumidPrefix;
    TriState allowContentAboveLock = TriState::Unchanged;
    TriState showBanner = TriState::Unchanged;
    bool muteSound = false;
};

struct ModSettings {
    bool allowContentAboveLock = true;
    bool hidePhoneLinkBanner = true;
    bool mutePhoneLinkSound = true;
    std::vector<CustomRule> customRules;
};

using GetBoolPropFn = HRESULT(__cdecl*)(void* pThis, int* value);
using GetStringPropFn = HRESULT(__cdecl*)(void* pThis, LPWSTR* value);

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
    s.allowContentAboveLock = Wh_GetIntSetting(L"allowContentAboveLock") != 0;
    s.hidePhoneLinkBanner = Wh_GetIntSetting(L"hidePhoneLinkBanner") != 0;
    s.mutePhoneLinkSound = Wh_GetIntSetting(L"mutePhoneLinkSound") != 0;

    for (int i = 0; i < 64; ++i) {
        PCWSTR prefixRaw = Wh_GetStringSetting(L"customRules[%d].aumidPrefix", i);
        if (!prefixRaw) {
            break;
        }
        std::wstring prefix(prefixRaw);
        Wh_FreeStringSetting(prefixRaw);

        if (prefix.empty()) {
            // Check whether this row exists at all by probing a sibling key; stop if none
            PCWSTR probe = Wh_GetStringSetting(L"customRules[%d].showBanner", i);
            bool hasRow = (probe != nullptr && probe[0] != L'\0');
            if (probe) {
                Wh_FreeStringSetting(probe);
            }
            if (!hasRow) {
                break;
            }
            continue;
        }

        CustomRule rule;
        rule.aumidPrefix = std::move(prefix);

        PCWSTR lockRaw = Wh_GetStringSetting(L"customRules[%d].allowContentAboveLock", i);
        rule.allowContentAboveLock = ParseTriState(lockRaw, L"allow", L"block");
        if (lockRaw) {
            Wh_FreeStringSetting(lockRaw);
        }

        PCWSTR bannerRaw = Wh_GetStringSetting(L"customRules[%d].showBanner", i);
        rule.showBanner = ParseTriState(bannerRaw, L"show", L"hide");
        if (bannerRaw) {
            Wh_FreeStringSetting(bannerRaw);
        }

        PCWSTR soundRaw = Wh_GetStringSetting(L"customRules[%d].muteSound", i);
        rule.muteSound = (soundRaw != nullptr && _wcsicmp(soundRaw, L"mute") == 0);
        if (soundRaw) {
            Wh_FreeStringSetting(soundRaw);
        }

        s.customRules.push_back(std::move(rule));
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

std::wstring QueryAumid(void* pThis) {
    if (!pThis || !g_origGetAumid) {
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

HRESULT __cdecl Hook_GetAllowContentAboveLock(void* pThis, int* value) {
    wh_common::ActiveHookGuard guard(g_hookDrain);
    if (guard.IsUnloading() || !value) {
        return g_origGetAllowContentAboveLock(pThis, value);
    }

    const ModSettings s = GetSettingsSnapshot();
    TriState overrideState = s.allowContentAboveLock ? TriState::Enable : TriState::Unchanged;

    std::wstring aumid;
    if (!s.customRules.empty()) {
        aumid = QueryAumid(pThis);
        for (const auto& rule : s.customRules) {
            if (rule.allowContentAboveLock != TriState::Unchanged &&
                MatchesRulePrefix(aumid.c_str(), rule.aumidPrefix)) {
                overrideState = rule.allowContentAboveLock;
            }
        }
    }

    if (overrideState != TriState::Unchanged) {
        const int forced = (overrideState == TriState::Enable) ? 1 : 0;
        *value = forced;
        if (aumid.empty() && g_fileLogger.IsEnabled()) {
            aumid = QueryAumid(pThis);
        }
        ModLog(L"get_AllowContentAboveLock(%ls) -> forced %d",
               aumid.empty() ? L"<all>" : aumid.c_str(), forced);
        return S_OK;
    }

    return g_origGetAllowContentAboveLock(pThis, value);
}

HRESULT __cdecl Hook_GetShowBanner(void* pThis, int* value) {
    wh_common::ActiveHookGuard guard(g_hookDrain);
    if (guard.IsUnloading() || !value) {
        return g_origGetShowBanner(pThis, value);
    }

    const ModSettings s = GetSettingsSnapshot();
    if (!s.hidePhoneLinkBanner && s.customRules.empty()) {
        return g_origGetShowBanner(pThis, value);
    }

    const std::wstring aumid = QueryAumid(pThis);
    TriState overrideState = TriState::Unchanged;

    if (s.hidePhoneLinkBanner && StartsWithInsensitive(aumid.c_str(), kPhoneLinkPrefix)) {
        overrideState = TriState::Disable;
    }

    for (const auto& rule : s.customRules) {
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

HRESULT __cdecl Hook_GetSoundFile(void* pThis, LPWSTR* value) {
    wh_common::ActiveHookGuard guard(g_hookDrain);
    if (guard.IsUnloading() || !value) {
        return g_origGetSoundFile(pThis, value);
    }

    const ModSettings s = GetSettingsSnapshot();
    if (!s.mutePhoneLinkSound && s.customRules.empty()) {
        return g_origGetSoundFile(pThis, value);
    }

    const std::wstring aumid = QueryAumid(pThis);
    bool shouldMute = false;

    if (s.mutePhoneLinkSound && StartsWithInsensitive(aumid.c_str(), kPhoneLinkPrefix)) {
        shouldMute = true;
    }

    for (const auto& rule : s.customRules) {
        if (rule.muteSound && MatchesRulePrefix(aumid.c_str(), rule.aumidPrefix)) {
            shouldMute = true;
        }
    }

    if (shouldMute) {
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
            },
            &g_origGetAllowContentAboveLock,
            reinterpret_cast<void*>(Hook_GetAllowContentAboveLock),
            false,
        },
        {
            {
                LR"(public: virtual long __cdecl AumidNotificationSettings::get_ShowBanner(int *))",
                LR"(public: virtual long __cdecl AumidNotificationSettings::get_ShowBanner(int * __ptr64) __ptr64)",
            },
            &g_origGetShowBanner,
            reinterpret_cast<void*>(Hook_GetShowBanner),
            false,
        },
        {
            {
                LR"(public: virtual long __cdecl AumidNotificationSettings::get_SoundFile(unsigned short * *))",
                LR"(public: virtual long __cdecl AumidNotificationSettings::get_SoundFile(unsigned short * __ptr64 * __ptr64) __ptr64)",
            },
            &g_origGetSoundFile,
            reinterpret_cast<void*>(Hook_GetSoundFile),
            false,
        },
        {
            {
                LR"(public: virtual long __cdecl AumidNotificationSettings::get_Aumid(unsigned short * *))",
                LR"(public: virtual long __cdecl AumidNotificationSettings::get_Aumid(unsigned short * __ptr64 * __ptr64) __ptr64)",
            },
            &g_origGetAumid,
            nullptr,
            false,
        },
    };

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
            if (InstallNotificationControllerHooks(hMod)) {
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
        ModLog(L"Notification Policy Tweaks v0.1.0 initializing (NotificationController.dll already loaded)");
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
