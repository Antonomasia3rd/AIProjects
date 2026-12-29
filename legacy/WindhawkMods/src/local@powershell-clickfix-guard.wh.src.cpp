// ==WindhawkMod==
// @id              powershell-clickfix-guard
// @name            PowerShell ClickFix & Remote-Exec Guard
// @description     Intercepts remote download-and-execute patterns (ClickFix / iex+irm) in PowerShell startup arguments and AMSI script buffers before execution.
// @version         0.1.0
// @author          Antonomasia
// @github          https://github.com/Antonomasia3rd
// @include         powershell.exe
// @include         pwsh.exe
// @compilerOptions -luser32 -lshell32
// ==/WindhawkMod==

// ==WindhawkModReadme==
/*
# PowerShell ClickFix & Remote-Exec Guard

Symbol-free guard for `powershell.exe` and `pwsh.exe` that intercepts remote
download-and-execute patterns (such as `iex (irm ("sfcsc{0}.s{1}" -f "an","bs"))`)
before they execute.

## How it works
1. **Startup command-line gate (`Wh_ModInit`):** Inspects `GetCommandLineW()`
   (including automatically decoding `-EncodedCommand` UTF-16LE Base64 payloads,
   both space-separated and colon-separated) and terminates the process with
   `ERROR_ACCESS_DENIED` if you reject it.
2. **AMSI runtime hook (`AmsiScanBuffer` / `AmsiScanString`):** Inspects script
   buffers right before PowerShell evaluates them. Rejecting a prompt returns
   `AMSI_RESULT_DETECTED` (`32768`), aborting the command cleanly through
   PowerShell's native AMSI path before any `irm`/`iwr` network request runs.

## Default behavior
Out of the box, normal PowerShell usage (including standalone `irm` API calls,
`Start-Process "https://..."`, or `-NoProfile -File` build scripts) runs
undisturbed. Prompts appear when a buffer combines execution with remote
fetching or obfuscation, or when `iex` runs within 15 seconds of a download
command in the same session. Stricter checks are opt-in.
*/
// ==/WindhawkModReadme==

// ==WindhawkModSettings==
/*
- blockStartupCli: true
  $name: Inspect startup command line
  $description: Inspect PowerShell startup arguments and decode -EncodedCommand before the shell runs.
- blockAmsi: true
  $name: Inspect AMSI script buffers
  $description: Hook AmsiScanBuffer and AmsiScanString to catch interactive and dynamically evaluated payloads.
- correlateSplitSession: true
  $name: Catch split-line download + iex
  $description: Prompt if Invoke-Expression runs within 15 seconds of a download command in the same session.
- promptOnHiddenCommand: false
  $name: "[Strict] Prompt on any hidden -Command startup"
  $description: Prompt whenever PowerShell starts with -WindowStyle Hidden and -Command/-EncodedCommand.
- promptOnAnyEncodedCommand: false
  $name: "[Strict] Prompt on any -EncodedCommand startup"
  $description: Prompt on every -EncodedCommand launch even if the decoded payload looks benign.
- promptOnAnyIex: false
  $name: "[Strict] Prompt on every Invoke-Expression"
  $description: Prompt on all iex / Invoke-Expression calls, even without a download or obfuscation indicator.
- blockInNonInteractive: false
  $name: Auto-block in non-interactive sessions
  $description: Block matched payloads without showing a dialog when running in Session 0 or a non-visible window station.
- diagnostics:
  - fileLogging: false
    $name: Enable file logging
    $description: Opt-in file logging for headless diagnostics (e.g. via tools/CollectWindhawkLogs.ps1).
  - fileLogPath: ""
    $name: File log path
    $description: Target .log file path (supports environment variables like %USERPROFILE%).
  $name: Diagnostics
*/
// ==/WindhawkModSettings==

#include <windows.h>

#include <algorithm>
#include <atomic>
#include <cstdint>
#include <cwctype>
#include <mutex>
#include <string>
#include <string_view>
#include <unordered_set>
#include <vector>

// @include-dep "dependencies/WindhawkCommon/wh_hook_drain.h"
// @include-dep "dependencies/WindhawkCommon/wh_file_log.h"

namespace {

wh_common::FileLogger g_fileLogger;

void LoadFileLoggerSettings() {
    wh_common::LoadWindhawkFileLoggerSettings(g_fileLogger);
}

#define ModLog(...)                                                    \
    do {                                                               \
        Wh_Log(__VA_ARGS__);                                           \
        if (g_fileLogger.IsEnabled()) {                                \
            g_fileLogger.Logf(__LINE__, __func__, __VA_ARGS__);        \
        }                                                              \
    } while (0)

using HAMSICONTEXT = void*;
using HAMSISESSION = void*;
using AMSI_RESULT = unsigned int;

constexpr AMSI_RESULT kAmsiResultDetected = 32768;
constexpr ULONGLONG kSplitSessionWindowMs = 15000;
constexpr size_t kMaxPreviewChars = 1400;
constexpr size_t kMaxAllowedCacheEntries = 512;

struct Settings {
    std::atomic<bool> blockStartupCli{true};
    std::atomic<bool> blockAmsi{true};
    std::atomic<bool> correlateSplitSession{true};
    std::atomic<bool> promptOnHiddenCommand{false};
    std::atomic<bool> promptOnAnyEncodedCommand{false};
    std::atomic<bool> promptOnAnyIex{false};
    std::atomic<bool> blockInNonInteractive{false};
};

Settings g_settings;
wh_common::HookDrainState g_hookDrain;
HMODULE g_loadedAmsiModule = nullptr;
std::atomic<ULONGLONG> g_lastDownloadTick{0};

std::mutex g_cacheMutex;
std::unordered_set<uint64_t> g_allowedHashes;
std::mutex g_promptMutex;

thread_local bool t_inAmsiHook = false;

struct ScopedBoolGuard {
    bool& flag;
    explicit ScopedBoolGuard(bool& f) : flag(f) { flag = true; }
    ~ScopedBoolGuard() { flag = false; }
};

using AmsiScanBuffer_t = HRESULT(WINAPI*)(HAMSICONTEXT amsiContext,
                                          PVOID buffer,
                                          ULONG length,
                                          LPCWSTR contentName,
                                          HAMSISESSION amsiSession,
                                          AMSI_RESULT* result);

using AmsiScanString_t = HRESULT(WINAPI*)(HAMSICONTEXT amsiContext,
                                          LPCWSTR string,
                                          LPCWSTR contentName,
                                          HAMSISESSION amsiSession,
                                          AMSI_RESULT* result);

AmsiScanBuffer_t AmsiScanBuffer_Original = nullptr;
AmsiScanString_t AmsiScanString_Original = nullptr;

void LoadSettings() {
    g_settings.blockStartupCli.store(Wh_GetIntSetting(L"blockStartupCli") != 0,
                                     std::memory_order_relaxed);
    g_settings.blockAmsi.store(Wh_GetIntSetting(L"blockAmsi") != 0,
                               std::memory_order_relaxed);
    g_settings.correlateSplitSession.store(
        Wh_GetIntSetting(L"correlateSplitSession") != 0,
        std::memory_order_relaxed);
    g_settings.promptOnHiddenCommand.store(
        Wh_GetIntSetting(L"promptOnHiddenCommand") != 0,
        std::memory_order_relaxed);
    g_settings.promptOnAnyEncodedCommand.store(
        Wh_GetIntSetting(L"promptOnAnyEncodedCommand") != 0,
        std::memory_order_relaxed);
    g_settings.promptOnAnyIex.store(Wh_GetIntSetting(L"promptOnAnyIex") != 0,
                                    std::memory_order_relaxed);
    g_settings.blockInNonInteractive.store(
        Wh_GetIntSetting(L"blockInNonInteractive") != 0,
        std::memory_order_relaxed);
    LoadFileLoggerSettings();
}

uint64_t Fnv1aHash64(std::wstring_view text) {
    uint64_t hash = 14695981039346656037ULL;
    for (wchar_t ch : text) {
        hash ^= static_cast<uint64_t>(ch);
        hash *= 1099511628211ULL;
    }
    return hash;
}

bool IsIdentChar(wchar_t c) {
    return std::iswalnum(static_cast<wint_t>(c)) != 0 || c == L'_' ||
           c == L'-';
}

// Lowercases input and strips PowerShell escape backticks (defeats i`ex / i`rm).
std::wstring NormalizeScript(std::wstring_view input, size_t* backtickCount) {
    std::wstring out;
    out.reserve(input.size());
    size_t ticks = 0;
    for (wchar_t c : input) {
        if (c == L'\0') {
            continue;
        }
        if (c == L'`') {
            ++ticks;
            continue;
        }
        out.push_back(static_cast<wchar_t>(std::towlower(static_cast<wint_t>(c))));
    }
    if (backtickCount) {
        *backtickCount = ticks;
    }
    return out;
}

std::wstring ToLowerAscii(std::wstring_view input) {
    std::wstring out;
    out.reserve(input.size());
    for (wchar_t c : input) {
        out.push_back(static_cast<wchar_t>(std::towlower(static_cast<wint_t>(c))));
    }
    return out;
}

// Replaces embedded NUL bytes so MessageBoxW/Wh_Log cannot be truncated early.
std::wstring SanitizeForDisplay(std::wstring_view input, size_t maxChars) {
    const size_t limit = std::min(input.size(), maxChars);
    std::wstring out;
    out.reserve(limit);
    for (size_t i = 0; i < limit; ++i) {
        const wchar_t c = input[i];
        if (c == L'\0') {
            out += L"\\0";
        } else {
            out.push_back(c);
        }
    }
    return out;
}

bool ContainsWord(std::wstring_view haystack, std::wstring_view needle) {
    if (needle.empty() || haystack.size() < needle.size()) {
        return false;
    }
    size_t pos = 0;
    while ((pos = haystack.find(needle, pos)) != std::wstring_view::npos) {
        const bool leftOk = (pos == 0) || !IsIdentChar(haystack[pos - 1]);
        const size_t end = pos + needle.size();
        const bool rightOk = (end == haystack.size()) || !IsIdentChar(haystack[end]);
        if (leftOk && rightOk) {
            return true;
        }
        ++pos;
    }
    return false;
}

bool ContainsAnyWord(std::wstring_view haystack,
                     const std::initializer_list<std::wstring_view>& words) {
    for (std::wstring_view w : words) {
        if (ContainsWord(haystack, w)) {
            return true;
        }
    }
    return false;
}

bool ContainsAnySubstr(std::wstring_view haystack,
                       const std::initializer_list<std::wstring_view>& needles) {
    for (std::wstring_view n : needles) {
        if (haystack.find(n) != std::wstring_view::npos) {
            return true;
        }
    }
    return false;
}

std::wstring DecodeBase64Utf16Le(std::wstring_view b64) {
    std::vector<uint8_t> bytes;
    bytes.reserve((b64.size() * 3) / 4);

    int val = 0;
    int valBits = -8;
    for (wchar_t wc : b64) {
        if (wc == L' ' || wc == L'\t' || wc == L'\r' || wc == L'\n') {
            continue;
        }
        if (wc == L'=') {
            break;
        }
        int d = -1;
        if (wc >= L'A' && wc <= L'Z') {
            d = wc - L'A';
        } else if (wc >= L'a' && wc <= L'z') {
            d = wc - L'a' + 26;
        } else if (wc >= L'0' && wc <= L'9') {
            d = wc - L'0' + 52;
        } else if (wc == L'+') {
            d = 62;
        } else if (wc == L'/') {
            d = 63;
        } else {
            return {};
        }

        val = (val << 6) | d;
        valBits += 6;
        if (valBits >= 0) {
            bytes.push_back(static_cast<uint8_t>((val >> valBits) & 0xFF));
            valBits -= 8;
        }
    }

    if (bytes.size() < 2) {
        return {};
    }

    const size_t charCount = bytes.size() / 2;
    std::wstring decoded;
    decoded.reserve(charCount);
    for (size_t i = 0; i < charCount; ++i) {
        const wchar_t ch = static_cast<wchar_t>(
            static_cast<uint16_t>(bytes[i * 2]) |
            (static_cast<uint16_t>(bytes[i * 2 + 1]) << 8));
        if (ch != L'\0') {
            decoded.push_back(ch);
        }
    }
    return decoded;
}

bool IsInteractiveSession() {
    DWORD sessionId = 0;
    if (ProcessIdToSessionId(GetCurrentProcessId(), &sessionId) &&
        sessionId == 0) {
        return false;
    }

    HWINSTA hWinSta = GetProcessWindowStation();
    if (!hWinSta) {
        return false;
    }

    USEROBJECTFLAGS uof = {};
    DWORD needed = 0;
    if (GetUserObjectInformationW(hWinSta, UOI_FLAGS, &uof, sizeof(uof),
                                  &needed)) {
        return (uof.dwFlags & WSF_VISIBLE) != 0;
    }
    return false;
}

struct AnalysisResult {
    bool suspicious = false;
    bool hasDownload = false;
    std::wstring reason;
};

AnalysisResult AnalyzeScript(std::wstring_view rawText, bool updateSessionState) {
    AnalysisResult res;
    if (rawText.empty()) {
        return res;
    }

    size_t backtickCount = 0;
    const std::wstring norm = NormalizeScript(rawText, &backtickCount);

    const bool hasIex = ContainsAnyWord(norm, {L"iex", L"invoke-expression"}) ||
                        ContainsAnySubstr(norm, {L"scriptblock]::create"});

    const bool hasScriptExec =
        hasIex ||
        ContainsAnyWord(norm, {L"icm", L"invoke-command", L"mshta"}) ||
        ContainsAnySubstr(norm, {L"reflection.assembly", L"::load("});

    const bool hasShellLaunch =
        ContainsAnyWord(norm, {L"start-process", L"saps"});

    const bool hasDownloadCmd =
        ContainsAnyWord(norm, {L"irm", L"iwr", L"invoke-restmethod",
                               L"invoke-webrequest", L"downloadstring",
                               L"downloaddata", L"downloadfile",
                               L"start-bitstransfer", L"curl", L"wget"}) ||
        ContainsAnySubstr(norm, {L"net.webclient", L"system.net.http",
                                 L"msxml2.xmlhttp"});

    const bool hasUrlLiteral =
        ContainsAnySubstr(norm, {L"http://", L"https://"});

    const bool hasDownload = hasDownloadCmd || hasUrlLiteral;

    const bool hasFormatObfuscation =
        ContainsWord(norm, L"-f") && norm.find(L"{0}") != std::wstring::npos;

    const bool hasObfuscation =
        hasFormatObfuscation ||
        ContainsWord(norm, L"frombase64string") ||
        ContainsAnySubstr(norm, {L"[char]", L"char[]", L"-bxor"}) ||
        (backtickCount >= 3 && rawText.size() < 600);

    res.hasDownload = hasDownload;

    const ULONGLONG now = GetTickCount64();
    if (updateSessionState && hasDownloadCmd) {
        g_lastDownloadTick.store(now, std::memory_order_relaxed);
    }

    // Avoid false positives on benign `Start-Process "https://..."` browser launches
    // while still catching `Start-Process` combined with download cmdlets or obfuscation.
    const bool hasRemoteExecCombo =
        (hasScriptExec && hasDownload) ||
        (hasShellLaunch && hasDownloadCmd) ||
        (hasShellLaunch && hasUrlLiteral && hasObfuscation);

    if (hasRemoteExecCombo) {
        res.suspicious = true;
        res.reason = hasObfuscation
                         ? L"Obfuscated remote download + execution combo"
                         : L"Remote download + execution combo";
        return res;
    }

    if (hasDownloadCmd && hasObfuscation) {
        res.suspicious = true;
        res.reason = L"Obfuscated remote download expression";
        return res;
    }

    if (hasIex && hasObfuscation) {
        res.suspicious = true;
        res.reason = L"Obfuscated Invoke-Expression payload";
        return res;
    }

    if (hasIex && g_settings.correlateSplitSession.load(std::memory_order_relaxed)) {
        const ULONGLONG lastDl =
            g_lastDownloadTick.load(std::memory_order_relaxed);
        if (lastDl != 0 && (now - lastDl) <= kSplitSessionWindowMs) {
            res.suspicious = true;
            res.reason = L"Invoke-Expression shortly after a remote download";
            return res;
        }
    }

    if (hasIex && g_settings.promptOnAnyIex.load(std::memory_order_relaxed)) {
        res.suspicious = true;
        res.reason = L"Invoke-Expression (strict mode enabled)";
        return res;
    }

    return res;
}

bool ConfirmExecution(std::wstring_view stage,
                      std::wstring_view reason,
                      std::wstring_view payload) {
    const uint64_t hash = Fnv1aHash64(payload);
    {
        std::lock_guard<std::mutex> lock(g_cacheMutex);
        if (g_allowedHashes.find(hash) != g_allowedHashes.end()) {
            return true;
        }
    }

    const std::wstring logPreview = SanitizeForDisplay(payload, 200);
    ModLog(L"[%.*ls] Flagged (%.*ls): %ls",
           static_cast<int>(stage.size()), stage.data(),
           static_cast<int>(reason.size()), reason.data(),
           logPreview.c_str());

    if (!IsInteractiveSession()) {
        const bool block =
            g_settings.blockInNonInteractive.load(std::memory_order_relaxed);
        ModLog(L"Non-interactive session detected; %ls.",
               block ? L"auto-blocking" : L"allowing");
        return !block;
    }

    std::lock_guard<std::mutex> promptLock(g_promptMutex);
    {
        std::lock_guard<std::mutex> lock(g_cacheMutex);
        if (g_allowedHashes.find(hash) != g_allowedHashes.end()) {
            return true;
        }
    }

    std::wstring preview = SanitizeForDisplay(payload, kMaxPreviewChars);
    if (payload.size() > kMaxPreviewChars) {
        preview += L"\r\n... [truncated, total ";
        preview += std::to_wstring(payload.size());
        preview += L" chars]";
    }

    std::wstring msg;
    msg.reserve(preview.size() + 320);
    msg += L"Potentially malicious PowerShell execution intercepted.\r\n\r\n";
    msg += L"Stage: ";
    msg.append(stage);
    msg += L"\r\nReason: ";
    msg.append(reason);
    msg += L"\r\n\r\nPayload:\r\n";
    msg += preview;
    msg += L"\r\n\r\nAllow this to execute?\r\n";
    msg += L"Choose NO (default) to block it safely.";

    const int choice = MessageBoxW(
        nullptr, msg.c_str(), L"PowerShell ClickFix Guard",
        MB_YESNO | MB_ICONWARNING | MB_DEFBUTTON2 | MB_TOPMOST |
            MB_SETFOREGROUND);

    if (choice == IDYES) {
        std::lock_guard<std::mutex> lock(g_cacheMutex);
        if (g_allowedHashes.size() >= kMaxAllowedCacheEntries) {
            g_allowedHashes.clear();
        }
        g_allowedHashes.insert(hash);
        return true;
    }
    return false;
}

bool IsSwitchPrefix(std::wstring_view arg,
                    std::wstring_view fullSwitch,
                    size_t minLen) {
    if (arg.size() < 2 || (arg[0] != L'-' && arg[0] != L'/')) {
        return false;
    }
    const std::wstring_view name = arg.substr(1);
    if (name.size() < minLen || name.size() > fullSwitch.size()) {
        return false;
    }
    return fullSwitch.compare(0, name.size(), name) == 0;
}

bool CheckStartupCommandLine() {
    LPCWSTR rawCmdLine = GetCommandLineW();
    if (!rawCmdLine || !*rawCmdLine) {
        return true;
    }

    int argc = 0;
    LPWSTR* argv = CommandLineToArgvW(rawCmdLine, &argc);
    if (!argv) {
        return true;
    }

    bool hasHiddenWindow = false;
    bool hasCommandArg = false;
    bool hasEncodedArg = false;
    std::wstring decodedEncodedCmd;

    for (int i = 1; i < argc; ++i) {
        const std::wstring_view rawArg(argv[i]);
        const std::wstring argLower = ToLowerAscii(rawArg);
        std::wstring_view switchPart(argLower);
        std::wstring_view inlineValue;
        bool hasInlineValue = false;

        const size_t colonPos = rawArg.find(L':');
        if (colonPos != std::wstring_view::npos && colonPos >= 2) {
            switchPart = std::wstring_view(argLower).substr(0, colonPos);
            inlineValue = rawArg.substr(colonPos + 1);
            hasInlineValue = true;
        }

        if (IsSwitchPrefix(switchPart, L"windowstyle", 1)) {
            if (hasInlineValue) {
                const std::wstring val = ToLowerAscii(inlineValue);
                if (val == L"hidden" || val == L"h" || val == L"1") {
                    hasHiddenWindow = true;
                }
                continue;
            }
            if ((i + 1) < argc) {
                const std::wstring val = ToLowerAscii(argv[i + 1]);
                if (val == L"hidden" || val == L"h" || val == L"1") {
                    hasHiddenWindow = true;
                }
                ++i;
                continue;
            }
        }

        if (IsSwitchPrefix(switchPart, L"command", 1)) {
            hasCommandArg = true;
            continue;
        }

        const bool isEncSwitch =
            (switchPart == L"-e" || switchPart == L"/e" ||
             switchPart == L"-ec" || switchPart == L"/ec" ||
             IsSwitchPrefix(switchPart, L"encodedcommand", 2));
        if (isEncSwitch) {
            std::wstring decodedPart;
            if (hasInlineValue && !inlineValue.empty()) {
                hasEncodedArg = true;
                decodedPart = DecodeBase64Utf16Le(inlineValue);
            } else if ((i + 1) < argc) {
                hasEncodedArg = true;
                decodedPart = DecodeBase64Utf16Le(argv[i + 1]);
                ++i;
            }
            if (!decodedPart.empty()) {
                if (!decodedEncodedCmd.empty()) {
                    decodedEncodedCmd += L"\r\n";
                }
                decodedEncodedCmd += decodedPart;
            }
            continue;
        }
    }

    LocalFree(argv);

    std::wstring combined(rawCmdLine);
    if (!decodedEncodedCmd.empty()) {
        combined += L"\r\n\r\n[Decoded -EncodedCommand]:\r\n";
        combined += decodedEncodedCmd;
    }

    AnalysisResult res = AnalyzeScript(rawCmdLine, false);
    if (!res.suspicious && !decodedEncodedCmd.empty()) {
        res = AnalyzeScript(decodedEncodedCmd, false);
    }

    if (!res.suspicious && hasEncodedArg &&
        g_settings.promptOnAnyEncodedCommand.load(std::memory_order_relaxed)) {
        res.suspicious = true;
        res.reason = L"-EncodedCommand startup (strict mode enabled)";
    }

    if (!res.suspicious && hasHiddenWindow && (hasCommandArg || hasEncodedArg) &&
        g_settings.promptOnHiddenCommand.load(std::memory_order_relaxed)) {
        res.suspicious = true;
        res.reason = L"Hidden window with inline command (strict mode enabled)";
    }

    if (res.suspicious) {
        return ConfirmExecution(L"Startup Command Line", res.reason, combined);
    }

    return true;
}

HRESULT WINAPI AmsiScanBuffer_Hook(HAMSICONTEXT amsiContext,
                                   PVOID buffer,
                                   ULONG length,
                                   LPCWSTR contentName,
                                   HAMSISESSION amsiSession,
                                   AMSI_RESULT* result) {
    wh_common::ActiveHookGuard hookGuard(g_hookDrain);
    if (!hookGuard.IsUnloading() && !t_inAmsiHook &&
        g_settings.blockAmsi.load(std::memory_order_relaxed) &&
        buffer && result && length >= sizeof(wchar_t) &&
        (length % sizeof(wchar_t) == 0)) {
        ScopedBoolGuard guard(t_inAmsiHook);

        const std::wstring_view text(reinterpret_cast<const wchar_t*>(buffer),
                                     length / sizeof(wchar_t));
        const AnalysisResult res = AnalyzeScript(text, true);
        if (res.suspicious &&
            !ConfirmExecution(L"AMSI Script Buffer", res.reason, text)) {
            *result = kAmsiResultDetected;
            return S_OK;
        }
    }

    return AmsiScanBuffer_Original(amsiContext, buffer, length, contentName,
                                   amsiSession, result);
}

HRESULT WINAPI AmsiScanString_Hook(HAMSICONTEXT amsiContext,
                                   LPCWSTR string,
                                   LPCWSTR contentName,
                                   HAMSISESSION amsiSession,
                                   AMSI_RESULT* result) {
    wh_common::ActiveHookGuard hookGuard(g_hookDrain);
    if (!hookGuard.IsUnloading() && !t_inAmsiHook &&
        g_settings.blockAmsi.load(std::memory_order_relaxed) &&
        string && *string && result) {
        ScopedBoolGuard guard(t_inAmsiHook);

        const std::wstring_view text(string);
        const AnalysisResult res = AnalyzeScript(text, true);
        if (res.suspicious &&
            !ConfirmExecution(L"AMSI String Buffer", res.reason, text)) {
            *result = kAmsiResultDetected;
            return S_OK;
        }
    }

    return AmsiScanString_Original(amsiContext, string, contentName,
                                   amsiSession, result);
}

}  // namespace

// ===========================================================================
// Windhawk Lifecycle
// ===========================================================================

BOOL Wh_ModInit() {
    g_hookDrain.Reset();
    LoadSettings();

    if (g_settings.blockStartupCli.load(std::memory_order_relaxed)) {
        if (!CheckStartupCommandLine()) {
            TerminateProcess(GetCurrentProcess(), ERROR_ACCESS_DENIED);
            return FALSE;
        }
    }

    HMODULE hAmsi = GetModuleHandleW(L"amsi.dll");
    if (!hAmsi) {
        hAmsi = LoadLibraryExW(L"amsi.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
        g_loadedAmsiModule = hAmsi;
    }

    bool hookedBuffer = false;
    bool hookedString = false;
    if (hAmsi) {
        void* pScanBuffer =
            reinterpret_cast<void*>(GetProcAddress(hAmsi, "AmsiScanBuffer"));
        void* pScanString =
            reinterpret_cast<void*>(GetProcAddress(hAmsi, "AmsiScanString"));

        if (pScanBuffer) {
            hookedBuffer = Wh_SetFunctionHook(
                               pScanBuffer,
                               reinterpret_cast<void*>(AmsiScanBuffer_Hook),
                               reinterpret_cast<void**>(&AmsiScanBuffer_Original)) != FALSE;
        }
        if (pScanString) {
            hookedString = Wh_SetFunctionHook(
                               pScanString,
                               reinterpret_cast<void*>(AmsiScanString_Hook),
                               reinterpret_cast<void**>(&AmsiScanString_Original)) != FALSE;
        }
        if (!hookedBuffer && !hookedString) {
            ModLog(L"Failed to hook both AmsiScanBuffer and AmsiScanString; unloading.");
            if (g_loadedAmsiModule) {
                FreeLibrary(g_loadedAmsiModule);
                g_loadedAmsiModule = nullptr;
            }
            g_fileLogger.SetEnabled(false);
            g_fileLogger.ClearPath();
            return FALSE;
        }
        ModLog(L"PowerShell ClickFix Guard v0.1.0 initialized (amsiBuffer=%d, amsiString=%d).",
               hookedBuffer ? 1 : 0, hookedString ? 1 : 0);
    } else {
        ModLog(L"amsi.dll unavailable (err=%lu); startup CLI guard still active.",
               GetLastError());
    }

    return TRUE;
}

void Wh_ModSettingsChanged() {
    LoadSettings();
    ModLog(L"PowerShell ClickFix Guard settings reloaded.");
}

void Wh_ModBeforeUninit() {
    g_hookDrain.BeginUnloading();
    g_hookDrain.DrainAndPin(
        L"Wh_ModBeforeUninit",
        2000,
        reinterpret_cast<const void*>(&Wh_ModBeforeUninit));
}

void Wh_ModUninit() {
    g_hookDrain.BeginUnloading();
    const bool drained = g_hookDrain.DrainAndPin(
        L"Wh_ModUninit",
        2000,
        reinterpret_cast<const void*>(&Wh_ModUninit));
    if (drained && !g_hookDrain.IsModulePinned() && g_loadedAmsiModule) {
        FreeLibrary(g_loadedAmsiModule);
        g_loadedAmsiModule = nullptr;
    }
    g_fileLogger.SetEnabled(false);
    g_fileLogger.ClearPath();
}
