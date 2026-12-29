// ==WindhawkMod==
// @id              ep-camera-osd-fix
// @name            ExplorerPatcher camera notice fix
// @description     Fixes ExplorerPatcher taskbar crashes on camera toggle and restores the Windows 10 camera OSD
// @version         1.0.1
// @author          Antonomasia
// @github          https://github.com/Antonomasia3rd
// @include         explorer.exe
// @architecture    amd64
// @compilerOptions -luser32
// ==/WindhawkMod==

// ==WindhawkModReadme==
/*
# ExplorerPatcher camera notice fix

On a PC whose camera has no light of its own, Windows tells the shell
whenever an app opens the camera, starts it or stops it. Windows 10 then
showed "Camera on" or "Camera off" in the same flyout as the volume. PC makers
declare such a camera with the DWORD value `NoPhysicalCameraLED` = 1 under
`HKLM\SOFTWARE\Microsoft\OEM\Device\Capture`; you can set it yourself to get
the notice on any PC.

ExplorerPatcher's taskbar for Windows 11 24H2 and later (`ep_taskbar.*.dll`)
carries a copy of Windows 10's code for that notice, but its copy reads
Windows' report wrongly: it takes the process ID of each app that uses the
camera for a memory address. Explorer crashes as soon as an app opens the
camera, and again after every restart while the value is set.

This mod changes two things in that copy, nothing else:

- It hands the report to ExplorerPatcher's code in the form that code
  expects, so the crash is gone and the notice works: "Camera on" when an app
  starts the camera, "Camera off" once every app has stopped it, with Windows
  10's text, glyph, panel and timing.
- When the lock screen comes up, Windows 10 hid the flyout. ExplorerPatcher
  sends its flyout a different state there, which it shows as "Camera
  disabled". The mod makes it send Windows 10's state.

The mod looks for the exact code it changes. If your ExplorerPatcher version
differs (checked against 26100.8457.70.4, `ep_taskbar.ge.dll`), it changes
nothing and says so in its log. It only has optional diagnostics settings.
*/
// ==/WindhawkModReadme==

// ==WindhawkModSettings==
/*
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

// How the pieces fit (checked offline on 2026-12-04):
//
// - ks.sys publishes WNF_KSV_STREAMSTATE only while NoPhysicalCameraLED is
//   set (CKsNotification::FireNotification). The data is one 16-byte entry
//   per process with a camera open: process ID, 0, state, 0. State 0 = open
//   but not streaming, 1 = streaming, 2 = streaming while the display is off
//   (CKsNotification::SetStreamMode, called on display power changes).
// - Windows 10's twinui (1809, 22H2) and Windows 11 23H2's subscribe in
//   CPrivacyUIController and walk the entries 16 bytes at a time
//   (_OnCameraStateChangeWithLock). Windows 11 24H2 removed the class.
// - ExplorerPatcher 26100.8457.70.4's ep_taskbar.ge.dll has a copy of that
//   class. Its _OnCameraStateChangeWithLock (RVA 0xA728) still counts the
//   entries as size / 16, but loads entry i with `mov r14, [rdx+rax*8]` and
//   reads the state at [r14+8]: each entry's process ID becomes a pointer.
//   All five crash dumps of 2026-12-04 fault there, reading pid + 8. The rest
//   of the copy matches twinui 22H2: per-app tracking (keyed by process ID
//   instead of app ID, which changes no notice), the notice lock of
//   max(SPI_GETMESSAGEDURATION, 5 s) - 3 s (at most 15 s) + 1 s, the strings
//   8833-8838 and font 8832 from twinui.dll, and the PrivacyUIRoot markup.
// - The mod calls ExplorerPatcher's function with an array of pointers to the
//   entries, which is what its loop reads, and leaves the size as it was.
// - _ShowCameraStateWithLock posts 0x423 to the flyout: 1 for on, 0 for off,
//   and a third value while the lock screen is active (WNF_SHEL_LOCKSCREEN_
//   ACTIVE, which the copy also subscribes to). Windows 10 1809-22H2 and
//   Windows 11 23H2 post 4 there; their ShowFlyout hides the flyout for 4 and
//   shows "Camera disabled" (string 8838) for 2. 1511 posted 2 but had no
//   8837/8838. ExplorerPatcher's copy posts 2 to a 22H2 ShowFlyout, so the
//   mod changes that immediate to 4.

// @include-dep "dependencies/WindhawkCommon/wh_hook_drain.h"
// @include-dep "dependencies/WindhawkCommon/wh_file_log.h"

static wh_common::FileLogger g_fileLogger;

static void LoadFileLoggerSettings() {
    wh_common::LoadWindhawkFileLoggerSettings(g_fileLogger);
}

#define ModLog(...)                                                    \
    do {                                                               \
        Wh_Log(__VA_ARGS__);                                           \
        if (g_fileLogger.IsEnabled()) {                                \
            g_fileLogger.Logf(__LINE__, __func__, __VA_ARGS__);        \
        }                                                              \
    } while (0)

// @include-dep "dependencies/WindhawkCommon/wh_pe_resolve.h"
#include <psapi.h>

#include <atomic>
#include <cstdint>
#include <cstring>
#include <cwchar>
#include <vector>

namespace {

// One WNF_KSV_STREAMSTATE entry as ks.sys writes it.
struct KsvStreamStateEntry {
    DWORD processId;
    DWORD reserved1;
    DWORD state;
    DWORD reserved2;
};
static_assert(sizeof(KsvStreamStateEntry) == 16);

// WNF state data is at most 4 KB: 256 entries.
constexpr ULONG kStackEntrySlots = 256;

constexpr UINT kPrivacyUiMessage = 0x423;
constexpr uint8_t kLockScreenStateEp = 2;
constexpr uint8_t kLockScreenStateWindows10 = 4;

// -1 matches any byte.
using Pattern = int16_t;

// ExplorerPatcher's _OnCameraStateChangeWithLock: the faulty entry load
// (mov r14, [rdx+rax*8]; test r15b, r15b; jne; cmp [r14+8], edi).
constexpr Pattern kEntryLoad[] = {
    0x4C, 0x8B, 0x34, 0xC2, 0x45, 0x84, 0xFF, 0x75, -1,
    0x41, 0x39, 0x7E, 0x08,
};

// Upstream-fixed entry load (26100.9711.71.3):
// mov r14d, eax; shl r14, 4; add r14, rdx; test r15b, r15b; jne; cmp [r14+8], edi.
constexpr Pattern kEntryLoadFixed[] = {
    0x44, 0x8B, 0xF0, 0x49, 0xC1, 0xE6, 0x04, 0x4C, 0x03, 0xF2,
    0x45, 0x84, 0xFF, 0x75, -1, 0x41, 0x39, 0x7E, 0x08,
};

// Its prologue, up to `mov r12d, r8d` (size), `mov [rbp-8], rdx` (data) and
// `mov rbx, rcx` (controller).
constexpr Pattern kCameraStatePrologue[] = {
    0x48, 0x89, 0x5C, 0x24, 0x18, 0x55, 0x56, 0x57, 0x41, 0x54, 0x41, 0x55,
    0x41, 0x56, 0x41, 0x57, 0x48, 0x8B, 0xEC, 0x48, 0x83, 0xEC, -1,
    0x45, 0x8B, 0xE0, 0x48, 0x89, 0x55, 0xF8, 0x48, 0x8B, 0xD9,
};

// cmp r12d, 10h; jb (size check), and shr r12d, 4 (entry count).
constexpr Pattern kSizeCheck[] = {0x41, 0x83, 0xFC, 0x10, 0x0F, 0x82};
constexpr Pattern kEntryCount[] = {0x41, 0xC1, 0xEC, 0x04};

// ExplorerPatcher's _ShowCameraStateWithLock up to `call [PostMessageW]`.
constexpr Pattern kShowCameraState[] = {
    0x48, 0x83, 0xEC, 0x28,              // sub rsp, 28h
    0x80, 0x79, 0x74, 0x00,              // cmp byte ptr [rcx+74h], 0
    0x74, 0x08,                          // je
    0x41, 0xB8, 0x02, 0x00, 0x00, 0x00,  // mov r8d, 2
    0xEB, 0x0B,                          // jmp
    0x45, 0x33, 0xC0,                    // xor r8d, r8d
    0x44, 0x38, 0x41, 0x68,              // cmp [rcx+68h], r8b
    0x41, 0x0F, 0x95, 0xC0,              // setne r8b
    0x48, 0x8B, 0x49, 0x40,              // mov rcx, [rcx+40h]
    0x45, 0x33, 0xC9,                    // xor r9d, r9d
    0xBA, 0x23, 0x04, 0x00, 0x00,        // mov edx, 423h
    0xFF, 0x15,                          // call qword ptr [rip+...]
};
constexpr size_t kShowCameraStateImmediate = 12;
constexpr size_t kShowCameraStateCallRel = 43;
static_assert(kShowCameraState[kShowCameraStateImmediate] == kLockScreenStateEp);
static_assert(kShowCameraState[37] == (kPrivacyUiMessage & 0xFF) &&
              kShowCameraState[38] == (kPrivacyUiMessage >> 8));

using OnCameraStateChange_t = void(WINAPI*)(void* controller,
                                            const void* data,
                                            ULONG size);
using LoadLibraryExW_t = HMODULE(WINAPI*)(LPCWSTR, HANDLE, DWORD);

OnCameraStateChange_t g_onCameraStateChangeOriginal;
LoadLibraryExW_t g_loadLibraryExWOriginal;

SRWLOCK g_epLock = SRWLOCK_INIT;
SRWLOCK g_applyLock = SRWLOCK_INIT;
std::atomic<bool> g_epHandled{false};
uint8_t* g_patchedImmediate;
HMODULE g_patchedModule;

std::atomic<bool> g_afterInit;
std::atomic<bool> g_applyPending;
std::atomic<bool> g_applyWorkQueued{false};
std::atomic<LONG> g_applyWorkInFlight{0};
wh_common::HookDrainState g_hookDrain;

struct ModuleImage {
    const uint8_t* base;
    size_t size;
    const IMAGE_NT_HEADERS64* nt;
};

struct Range {
    const uint8_t* begin;
    const uint8_t* end;
};

bool GetModuleImage(HMODULE module, ModuleImage* image) {
    wh_common::pe::PeImageView view;
    if (!view.Init(module) ||
        view.nt->FileHeader.Machine != IMAGE_FILE_MACHINE_AMD64) {
        return false;
    }
    image->base = view.base;
    image->size = view.imageSize;
    image->nt = view.nt;
    return true;
}

template <typename Callback>
void ForEachSection(const ModuleImage& image, bool executable, Callback cb) {
    auto* section = IMAGE_FIRST_SECTION(image.nt);
    for (WORD i = 0; i < image.nt->FileHeader.NumberOfSections;
         i++, section++) {
        bool isCode = (section->Characteristics & IMAGE_SCN_MEM_EXECUTE) != 0;
        if (isCode != executable) {
            continue;
        }
        size_t start = section->VirtualAddress;
        size_t length = section->Misc.VirtualSize;
        if (start >= image.size) {
            continue;
        }
        if (length > image.size - start) {
            length = image.size - start;
        }
        cb(Range{image.base + start, image.base + start + length});
    }
}

template <size_t N>
bool MatchAt(const uint8_t* p, const Range& range, const Pattern (&pattern)[N]) {
    if (static_cast<size_t>(range.end - p) < N) {
        return false;
    }
    for (size_t i = 0; i < N; i++) {
        if (pattern[i] >= 0 && p[i] != static_cast<uint8_t>(pattern[i])) {
            return false;
        }
    }
    return true;
}

template <size_t N, typename Callback>
void ForEachMatch(const Range& range,
                  const Pattern (&pattern)[N],
                  Callback cb) {
    static_assert(N > 0);
    const uint8_t* p = range.begin;
    if (pattern[0] >= 0) {
        const uint8_t first = static_cast<uint8_t>(pattern[0]);
        while (static_cast<size_t>(range.end - p) >= N) {
            p = static_cast<const uint8_t*>(
                memchr(p, first, static_cast<size_t>(range.end - p) - N + 1));
            if (!p) {
                return;
            }
            if (MatchAt(p, range, pattern) && !cb(p)) {
                return;
            }
            p++;
        }
    } else {
        while (static_cast<size_t>(range.end - p) >= N) {
            if (MatchAt(p, range, pattern) && !cb(p)) {
                return;
            }
            p++;
        }
    }
}

template <size_t N>
bool RangeContains(const Range& range, const Pattern (&pattern)[N]) {
    bool found = false;
    ForEachMatch(range, pattern, [&](const uint8_t*) {
        found = true;
        return false;
    });
    return found;
}

// The function containing `address`, from the module's exception directory.
bool LookupFunction(const ModuleImage& image,
                    const uint8_t* address,
                    Range* function) {
    const auto& dir =
        image.nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_EXCEPTION];
    if (!dir.VirtualAddress || dir.Size < 12 ||
        dir.VirtualAddress >= image.size ||
        dir.Size > image.size - dir.VirtualAddress) {
        return false;
    }
    struct RuntimeFunction {
        DWORD begin;
        DWORD end;
        DWORD unwind;
    };
    auto* table =
        reinterpret_cast<const RuntimeFunction*>(image.base + dir.VirtualAddress);
    size_t count = dir.Size / sizeof(RuntimeFunction);
    DWORD rva = static_cast<DWORD>(address - image.base);
    size_t lo = 0;
    size_t hi = count;
    while (lo < hi) {
        size_t mid = lo + (hi - lo) / 2;
        if (table[mid].begin <= rva) {
            lo = mid + 1;
        } else {
            hi = mid;
        }
    }
    if (lo == 0) {
        return false;
    }
    const RuntimeFunction& entry = table[lo - 1];
    if (rva >= entry.end || entry.end > image.size) {
        return false;
    }
    function->begin = image.base + entry.begin;
    function->end = image.base + entry.end;
    return true;
}

// Does the function load L"%lu" with `lea rdx, [rip+...]`, as the copy does to
// key its per-app state by process ID?
bool LoadsProcessIdFormat(const ModuleImage& image, const Range& function) {
    static const wchar_t kFormat[] = L"%lu";
    constexpr Pattern kLeaRdx[] = {0x48, 0x8D, 0x15};
    bool found = false;
    ForEachMatch(function, kLeaRdx, [&](const uint8_t* p) {
        if (function.end < p || static_cast<size_t>(function.end - p) < 7) {
            return true;
        }
        int32_t rel;
        memcpy(&rel, p + 3, sizeof(rel));
        const intptr_t curOffset = static_cast<intptr_t>(p - image.base) + 7;
        const intptr_t targetOffset = curOffset + static_cast<intptr_t>(rel);
        if (targetOffset >= 0 &&
            static_cast<size_t>(targetOffset) <= image.size &&
            image.size - static_cast<size_t>(targetOffset) >= sizeof(kFormat)) {
            const uint8_t* target = image.base + targetOffset;
            if (memcmp(target, kFormat, sizeof(kFormat)) == 0) {
                found = true;
                return false;
            }
        }
        return true;
    });
    return found;
}

void* FindCameraStateHandler(const ModuleImage& image,
                             bool* alreadyFixedUpstream) {
    if (alreadyFixedUpstream) {
        *alreadyFixedUpstream = false;
    }
    void* result = nullptr;
    int candidates = 0;
    int fixedCandidates = 0;
    auto checkMatch = [&](const uint8_t* p, bool fixed) {
        Range function;
        if (!LookupFunction(image, p, &function)) {
            ModLog(L"Entry load at RVA 0x%X has no function entry",
                   static_cast<unsigned>(p - image.base));
            return;
        }
        unsigned rva = static_cast<unsigned>(function.begin - image.base);
        if (!MatchAt(function.begin, function, kCameraStatePrologue) ||
            !RangeContains(function, kSizeCheck) ||
            !RangeContains(function, kEntryCount) ||
            !LoadsProcessIdFormat(image, function)) {
            ModLog(L"Function at RVA 0x%X has the entry load but not "
                   L"the rest of the camera state handler",
                   rva);
            return;
        }
        if (fixed) {
            fixedCandidates++;
            ModLog(L"Camera state handler at RVA 0x%X already uses 16-byte "
                   L"entry stride (fixed upstream); hook not needed",
                   rva);
        } else {
            candidates++;
            result = const_cast<uint8_t*>(function.begin);
            ModLog(L"Camera state handler at RVA 0x%X", rva);
        }
    };
    ForEachSection(image, true, [&](const Range& code) {
        ForEachMatch(code, kEntryLoad, [&](const uint8_t* p) {
            checkMatch(p, false);
            return true;
        });
        ForEachMatch(code, kEntryLoadFixed, [&](const uint8_t* p) {
            checkMatch(p, true);
            return true;
        });
    });
    if (candidates == 0 && fixedCandidates == 1 && alreadyFixedUpstream) {
        *alreadyFixedUpstream = true;
    }
    return candidates == 1 ? result : nullptr;
}

bool IsImportSlotFor(const ModuleImage& image,
                     size_t slotRva,
                     const char* targetFuncName) {
    const auto& dir =
        image.nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT];
    if (!dir.VirtualAddress || dir.Size < sizeof(IMAGE_IMPORT_DESCRIPTOR) ||
        dir.VirtualAddress >= image.size ||
        dir.Size > image.size - dir.VirtualAddress) {
        return false;
    }
    const size_t targetLen = strlen(targetFuncName);
    const size_t maxDescriptors = dir.Size / sizeof(IMAGE_IMPORT_DESCRIPTOR);
    const auto* desc = reinterpret_cast<const IMAGE_IMPORT_DESCRIPTOR*>(
        image.base + dir.VirtualAddress);
    for (size_t i = 0; i < maxDescriptors; ++i, ++desc) {
        if (desc->Name == 0 && desc->FirstThunk == 0 &&
            desc->OriginalFirstThunk == 0) {
            break;
        }
        if (desc->FirstThunk == 0 || desc->OriginalFirstThunk == 0 ||
            desc->FirstThunk >= image.size ||
            desc->OriginalFirstThunk >= image.size) {
            continue;
        }
        size_t iatRva = desc->FirstThunk;
        size_t intRva = desc->OriginalFirstThunk;
        while (iatRva <= image.size - sizeof(IMAGE_THUNK_DATA64) &&
               intRva <= image.size - sizeof(IMAGE_THUNK_DATA64)) {
            IMAGE_THUNK_DATA64 intThunk;
            memcpy(&intThunk, image.base + intRva, sizeof(intThunk));
            if (intThunk.u1.AddressOfData == 0) {
                break;
            }
            if (iatRva == slotRva) {
                if (IMAGE_SNAP_BY_ORDINAL64(intThunk.u1.Ordinal)) {
                    return false;
                }
                const ULONGLONG nameEntryRva = intThunk.u1.AddressOfData;
                if (nameEntryRva > image.size ||
                    image.size - static_cast<size_t>(nameEntryRva) <
                        sizeof(WORD) + targetLen + 1) {
                    return false;
                }
                const char* importedName = reinterpret_cast<const char*>(
                    image.base + static_cast<size_t>(nameEntryRva) +
                    sizeof(WORD));
                return memcmp(importedName, targetFuncName, targetLen + 1) == 0;
            }
            iatRva += sizeof(IMAGE_THUNK_DATA64);
            intRva += sizeof(IMAGE_THUNK_DATA64);
        }
    }
    return false;
}

uint8_t* FindLockScreenStateImmediate(const ModuleImage& image) {
    uint8_t* result = nullptr;
    int candidates = 0;
    HMODULE user32 = GetModuleHandleW(L"user32.dll");
    void* postMessageW =
        user32 ? reinterpret_cast<void*>(GetProcAddress(user32, "PostMessageW"))
               : nullptr;
    ForEachSection(image, true, [&](const Range& code) {
        ForEachMatch(code, kShowCameraState, [&](const uint8_t* p) {
            unsigned rva = static_cast<unsigned>(p - image.base);
            Range function;
            if (!LookupFunction(image, p, &function) || function.begin != p ||
                function.end < p ||
                static_cast<size_t>(function.end - p) <
                    kShowCameraStateCallRel + 4) {
                ModLog(L"Show camera state match at RVA 0x%X is not a "
                       L"function start",
                       rva);
                return true;
            }
            int32_t rel;
            memcpy(&rel, p + kShowCameraStateCallRel, sizeof(rel));
            const intptr_t curOffset =
                static_cast<intptr_t>(p - image.base) +
                static_cast<intptr_t>(kShowCameraStateCallRel + 4);
            const intptr_t slotOffset = curOffset + static_cast<intptr_t>(rel);
            bool callsPostMessageW = false;
            if (slotOffset >= 0 &&
                static_cast<size_t>(slotOffset) <= image.size &&
                image.size - static_cast<size_t>(slotOffset) >= sizeof(void*)) {
                // Check PE import table name first so another mod/overlay
                // IAT-hooking PostMessageW does not defeat detection.
                callsPostMessageW = IsImportSlotFor(
                    image, static_cast<size_t>(slotOffset), "PostMessageW");
                if (!callsPostMessageW && postMessageW) {
                    void* callee = nullptr;
                    const uint8_t* slot = image.base + slotOffset;
                    memcpy(&callee, slot, sizeof(callee));
                    callsPostMessageW = (callee == postMessageW);
                }
            }
            if (!callsPostMessageW) {
                ModLog(L"Show camera state match at RVA 0x%X does not call "
                       L"PostMessageW",
                       rva);
                return true;
            }
            candidates++;
            result = const_cast<uint8_t*>(p) + kShowCameraStateImmediate;
            ModLog(L"Show camera state at RVA 0x%X", rva);
            return true;
        });
    });
    return candidates == 1 ? result : nullptr;
}

bool WriteCodeByte(uint8_t* address, uint8_t value) {
    DWORD oldProtect;
    if (!VirtualProtect(address, 1, PAGE_EXECUTE_READWRITE, &oldProtect)) {
        ModLog(L"VirtualProtect failed: %u", GetLastError());
        return false;
    }
    *reinterpret_cast<volatile uint8_t*>(address) = value;
    DWORD ignored;
    VirtualProtect(address, 1, oldProtect, &ignored);
    FlushInstructionCache(GetCurrentProcess(), address, 1);
    return true;
}

void WINAPI OnCameraStateChange_Hook(void* controller,
                                     const void* data,
                                     ULONG size) {
    wh_common::ActiveHookGuard activeGuard(g_hookDrain);
    if (!data || size < sizeof(KsvStreamStateEntry)) {
        g_onCameraStateChangeOriginal(controller, data, size);
        return;
    }

    ULONG count = size / sizeof(KsvStreamStateEntry);
    auto* entries = static_cast<const KsvStreamStateEntry*>(data);

    WCHAR summary[160] = L"";
    size_t used = 0;
    for (ULONG i = 0; i < count && i < 4 && used + 1 < ARRAYSIZE(summary); i++) {
        const size_t remaining = ARRAYSIZE(summary) - used;
        int written = swprintf(summary + used, remaining,
                               L" %u:%u", static_cast<unsigned>(entries[i].processId),
                               static_cast<unsigned>(entries[i].state));
        if (written < 0) {
            break;
        }
        const size_t advance = static_cast<size_t>(written);
        if (advance >= remaining) {
            used = ARRAYSIZE(summary) - 1;
            break;
        }
        used += advance;
    }
    ModLog(L"Camera state, %u entries (process:state)%s%s", count, summary,
           count > 4 ? L" ..." : L"");

    // The copy reads entry i as ((const KsvStreamStateEntry**)data)[i] and
    // takes the count from the size, so give it the pointers it expects.
    const KsvStreamStateEntry* stackSlots[kStackEntrySlots];
    const KsvStreamStateEntry** slots = stackSlots;
    void* heap = nullptr;
    if (count > kStackEntrySlots) {
        heap = HeapAlloc(GetProcessHeap(), 0, count * sizeof(*slots));
        if (!heap) {
            ModLog(L"Out of memory for %u entries; notification skipped",
                   count);
            return;
        }
        slots = static_cast<const KsvStreamStateEntry**>(heap);
    }
    for (ULONG i = 0; i < count; i++) {
        slots[i] = &entries[i];
    }

    g_onCameraStateChangeOriginal(controller, slots, size);

    if (heap) {
        HeapFree(GetProcessHeap(), 0, heap);
    }
}

bool IsEpTaskbarFileName(const WCHAR* path) {
    const WCHAR* name = wcsrchr(path, L'\\');
    name = name ? name + 1 : path;
    constexpr WCHAR kPrefix[] = L"ep_taskbar.";
    constexpr size_t kPrefixLength = ARRAYSIZE(kPrefix) - 1;
    size_t length = wcslen(name);
    return length > kPrefixLength + 4 &&
           _wcsnicmp(name, kPrefix, kPrefixLength) == 0 &&
           _wcsicmp(name + length - 4, L".dll") == 0;
}

// Cheap test on the name passed to LoadLibraryExW: does it mention
// "ep_taskbar." anywhere? The module's own path decides.
bool MentionsEpTaskbar(const WCHAR* name) {
    constexpr WCHAR kPrefix[] = L"ep_taskbar.";
    constexpr size_t kPrefixLength = ARRAYSIZE(kPrefix) - 1;
    for (const WCHAR* p = name; *p; p++) {
        if (_wcsnicmp(p, kPrefix, kPrefixLength) == 0) {
            return true;
        }
    }
    return false;
}

bool IsEpTaskbarModule(HMODULE module) {
    WCHAR path[MAX_PATH];
    DWORD length = GetModuleFileNameW(module, path, ARRAYSIZE(path));
    return length > 0 && length < ARRAYSIZE(path) && IsEpTaskbarFileName(path);
}

HMODULE FindLoadedEpTaskbar() {
    std::vector<HMODULE> modules(256);
    DWORD needed = 0;
    for (int attempt = 0; attempt < 4; ++attempt) {
        DWORD bufBytes = static_cast<DWORD>(modules.size() * sizeof(HMODULE));
        if (!K32EnumProcessModules(GetCurrentProcess(), modules.data(),
                                   bufBytes, &needed)) {
            return nullptr;
        }
        if (needed <= bufBytes) {
            break;
        }
        modules.resize(needed / sizeof(HMODULE) + 64);
    }
    DWORD count = needed / sizeof(HMODULE);
    if (count > modules.size()) {
        count = static_cast<DWORD>(modules.size());
    }
    for (DWORD i = 0; i < count; i++) {
        if (IsEpTaskbarModule(modules[i])) {
            return modules[i];
        }
    }
    return nullptr;
}

// Sets up both changes for the module once. Returns true if a function hook
// was queued and still needs Wh_ApplyHookOperations (after init).
bool HandleEpTaskbar(HMODULE module) {
    AcquireSRWLockExclusive(&g_epLock);
    if (g_epHandled.load() || g_hookDrain.IsUnloading()) {
        ReleaseSRWLockExclusive(&g_epLock);
        return false;
    }
    WCHAR path[MAX_PATH] = L"";
    GetModuleFileNameW(module, path, ARRAYSIZE(path));
    ModLog(L"ExplorerPatcher taskbar: %s", path);

    bool hookQueued = false;
    bool patched = false;
    ModuleImage image;
    if (!GetModuleImage(module, &image)) {
        ModLog(L"Not a 64-bit image; left alone");
        ReleaseSRWLockExclusive(&g_epLock);
        return false;
    }

    bool handlerFixedUpstream = false;
    void* handler = FindCameraStateHandler(image, &handlerFixedUpstream);
    if (!handler && !handlerFixedUpstream) {
        ModLog(L"Camera state handler not found (none or several matches); "
               L"its crash is not fixed in this version");
    }

    uint8_t* immediate = FindLockScreenStateImmediate(image);
    const bool canPatchImmediate =
        (immediate != nullptr && *immediate == kLockScreenStateEp);
    if (!immediate) {
        ModLog(L"Show camera state not found (none or several matches); "
               L"lock screen state left as it is");
    }

    if (!handler && !canPatchImmediate) {
        ReleaseSRWLockExclusive(&g_epLock);
        return false;
    }

    // Keep the module for the life of the process, so the hook and the patch
    // never outlive it.
    HMODULE pinned = nullptr;
    if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS |
                                GET_MODULE_HANDLE_EX_FLAG_PIN,
                            reinterpret_cast<LPCWSTR>(module), &pinned)) {
        ModLog(L"Pinning ExplorerPatcher taskbar failed (%lu); left alone",
               GetLastError());
        ReleaseSRWLockExclusive(&g_epLock);
        return false;
    }

    if (handler) {
        if (Wh_SetFunctionHook(
                handler, reinterpret_cast<void*>(OnCameraStateChange_Hook),
                reinterpret_cast<void**>(&g_onCameraStateChangeOriginal))) {
            hookQueued = true;
        } else {
            ModLog(L"Hooking the camera state handler failed");
        }
    }

    if (canPatchImmediate &&
        WriteCodeByte(immediate, kLockScreenStateWindows10)) {
        g_patchedImmediate = immediate;
        g_patchedModule = module;
        patched = true;
        ModLog(L"Lock screen state now %u, as in Windows 10",
               kLockScreenStateWindows10);
    }

    if (hookQueued || patched) {
        g_epHandled.store(true);
    }

    ReleaseSRWLockExclusive(&g_epLock);
    return hookQueued;
}

void ApplyPendingHooksNow() {
    // Release g_applyLock before calling Wh_ApplyHookOperations to avoid
    // lock-order inversion deadlocks with Wh_ModBeforeUninit.
    bool shouldApply = false;
    AcquireSRWLockExclusive(&g_applyLock);
    if (!g_hookDrain.IsUnloading() &&
        g_afterInit.load(std::memory_order_acquire) &&
        g_applyPending.exchange(false, std::memory_order_acq_rel)) {
        shouldApply = true;
    }
    ReleaseSRWLockExclusive(&g_applyLock);

    if (shouldApply && !g_hookDrain.IsUnloading()) {
        if (!Wh_ApplyHookOperations()) {
            ModLog(L"Wh_ApplyHookOperations failed in ApplyPendingHooksNow");
        }
    }
}

DWORD WINAPI DeferredHookApplyWorkItem(LPVOID /*param*/) {
    struct Guard {
        ~Guard() {
            g_applyWorkQueued.store(false, std::memory_order_release);
            g_applyWorkInFlight.fetch_sub(1, std::memory_order_acq_rel);
        }
    } guard;
    if (!g_hookDrain.IsUnloading()) {
        ApplyPendingHooksNow();
    }
    return 0;
}

void QueueDeferredHookApply() {
    if (g_hookDrain.IsUnloading()) {
        return;
    }
    if (g_applyWorkQueued.exchange(true, std::memory_order_acq_rel)) {
        return;
    }
    g_applyWorkInFlight.fetch_add(1, std::memory_order_acq_rel);
    if (g_hookDrain.IsUnloading()) {
        g_applyWorkQueued.store(false, std::memory_order_release);
        g_applyWorkInFlight.fetch_sub(1, std::memory_order_acq_rel);
        return;
    }
    if (!QueueUserWorkItem(DeferredHookApplyWorkItem, nullptr, WT_EXECUTEDEFAULT)) {
        g_applyWorkQueued.store(false, std::memory_order_release);
        g_applyWorkInFlight.fetch_sub(1, std::memory_order_acq_rel);
        ModLog(L"QueueUserWorkItem failed for deferred hook apply (%lu)",
               GetLastError());
    }
}

void ApplyHooksWhenAllowed() {
    // Wh_ApplyHookOperations may only run after Wh_ModInit has returned;
    // Wh_ModAfterInit applies what was queued before it. Avoid calling
    // Wh_ApplyHookOperations synchronously inside LoadLibraryExW_Hook; queue a
    // refcounted worker item instead.
    bool shouldQueue = false;
    AcquireSRWLockExclusive(&g_applyLock);
    if (!g_hookDrain.IsUnloading()) {
        g_applyPending.store(true, std::memory_order_release);
        if (g_afterInit.load(std::memory_order_acquire)) {
            shouldQueue = true;
        }
    }
    ReleaseSRWLockExclusive(&g_applyLock);

    if (shouldQueue && !g_hookDrain.IsUnloading()) {
        QueueDeferredHookApply();
    }
}

HMODULE WINAPI LoadLibraryExW_Hook(LPCWSTR fileName,
                                   HANDLE file,
                                   DWORD flags) {
    wh_common::ActiveHookGuard activeGuard(g_hookDrain);
    HMODULE module = g_loadLibraryExWOriginal(fileName, file, flags);
    const DWORD lastError = GetLastError();
    if (!g_hookDrain.IsUnloading() && module && fileName &&
        !g_epHandled.load(std::memory_order_acquire) &&
        (reinterpret_cast<ULONG_PTR>(module) & 3) == 0 &&
        MentionsEpTaskbar(fileName) && IsEpTaskbarModule(module)) {
        if (HandleEpTaskbar(module)) {
            ApplyHooksWhenAllowed();
        }
    }
    SetLastError(lastError);
    return module;
}

}  // namespace

// ---------------------------------------------------------------------------
// Windhawk Lifecycle
// ---------------------------------------------------------------------------

BOOL Wh_ModInit() {
    LoadFileLoggerSettings();
    g_fileLogger.Logf(__LINE__, __func__, L"Wh_ModInit: file logging active");
    ModLog(L"Init");
    g_hookDrain.Reset();
    g_epHandled.store(false, std::memory_order_release);
    g_afterInit.store(false, std::memory_order_release);
    g_applyPending.store(false, std::memory_order_release);
    g_applyWorkQueued.store(false, std::memory_order_release);
    g_applyWorkInFlight.store(0, std::memory_order_release);

    HMODULE kernelBase = GetModuleHandleW(L"kernelbase.dll");
    auto loadLibraryExW =
        kernelBase ? reinterpret_cast<LoadLibraryExW_t>(
                         GetProcAddress(kernelBase, "LoadLibraryExW"))
                   : nullptr;
    if (!loadLibraryExW ||
        !Wh_SetFunctionHook(reinterpret_cast<void*>(loadLibraryExW),
                            reinterpret_cast<void*>(LoadLibraryExW_Hook),
                            reinterpret_cast<void**>(&g_loadLibraryExWOriginal))) {
        ModLog(L"Hooking LoadLibraryExW failed");
        return FALSE;
    }

    // Hooks queued here are applied when Wh_ModInit returns.
    if (HMODULE module = FindLoadedEpTaskbar()) {
        HandleEpTaskbar(module);
    } else {
        ModLog(L"Waiting for ExplorerPatcher's taskbar to load");
    }
    return TRUE;
}

void Wh_ModAfterInit() {
    AcquireSRWLockExclusive(&g_applyLock);
    g_afterInit.store(true, std::memory_order_release);
    ReleaseSRWLockExclusive(&g_applyLock);

    ApplyPendingHooksNow();
}

void Wh_ModBeforeUninit() {
    AcquireSRWLockExclusive(&g_applyLock);
    g_hookDrain.BeginUnloading();
    g_applyPending.store(false, std::memory_order_release);
    ReleaseSRWLockExclusive(&g_applyLock);

    g_hookDrain.DrainAndPin(L"BeforeUninit", 2000, reinterpret_cast<const void*>(&Wh_ModBeforeUninit));
}

void Wh_ModSettingsChanged() {
    LoadFileLoggerSettings();
    g_fileLogger.Logf(__LINE__, __func__, L"Wh_ModSettingsChanged: reloaded file logger settings");
}

void Wh_ModUninit() {
    g_fileLogger.Logf(__LINE__, __func__, L"Wh_ModUninit");
    AcquireSRWLockExclusive(&g_applyLock);
    g_hookDrain.BeginUnloading();
    g_applyPending.store(false, std::memory_order_release);
    ReleaseSRWLockExclusive(&g_applyLock);

    g_hookDrain.DrainAndPin(L"Uninit", 2000, reinterpret_cast<const void*>(&Wh_ModUninit));

    // Drain deferred Wh_ApplyHookOperations worker items only in Wh_ModUninit
    // (after Windhawk releases its internal hook lock) to avoid AB-BA deadlocks
    // with Wh_ModBeforeUninit.
    const ULONGLONG applyDeadline = GetTickCount64() + 2000;
    while (g_applyWorkInFlight.load(std::memory_order_acquire) > 0 &&
           GetTickCount64() < applyDeadline) {
        Sleep(1);
    }
    if (g_applyWorkInFlight.load(std::memory_order_acquire) > 0) {
        g_hookDrain.PinCurrentModule(reinterpret_cast<const void*>(&Wh_ModUninit));
        ModLog(L"Timed out in Uninit waiting for deferred hook apply worker; pinning module");
    }

    AcquireSRWLockExclusive(&g_epLock);
    if (g_patchedImmediate && g_patchedModule) {
        HMODULE currentModule = nullptr;
        if (GetModuleHandleExW(
                GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS |
                    GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                reinterpret_cast<LPCWSTR>(g_patchedImmediate),
                &currentModule) &&
            currentModule == g_patchedModule &&
            *g_patchedImmediate == kLockScreenStateWindows10) {
            WriteCodeByte(g_patchedImmediate, kLockScreenStateEp);
        }
    }
    g_patchedImmediate = nullptr;
    g_patchedModule = nullptr;
    ReleaseSRWLockExclusive(&g_epLock);
    ModLog(L"Uninit");
}
