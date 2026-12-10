// Inert tests of generated excerpts from the actual candidate source.
// Windows images are copied into ordinary data buffers, never loaded/executed.
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <cwchar>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <stdexcept>
#include <string>
#include <vector>

void ModLog(const wchar_t*, ...) {}
#include "logonui-resolver-excerpt.inc"

namespace RollbackTest {
enum class Resource : uintptr_t { Stop = 1, Battery, BatteryResolver, ClockResolver, Hook };
HANDLE handle(Resource resource) { return reinterpret_cast<HANDLE>(resource); }
std::atomic<bool> g_unloading{false};
std::atomic<DWORD> g_lateAttachProbeThreadId{0}, g_hotCleanupProbeThreadId{0};
HANDLE g_stopEvent = nullptr, g_batteryNotificationThread = nullptr;
HANDLE g_batteryResolverThread = nullptr, g_classicClockResolverThread = nullptr;
HANDLE g_hookThread = nullptr;
bool failEvent = false, failHook = true, needBattery = true, stopSignaled = false;
bool classRegistered = false;
bool failLifecycleGuard = false, lifecycleGuardHeld = false;
bool cleanupSucceeded = true, moduleRetained = false, failBatteryStop = false;
std::vector<HANDLE> liveWorkers;
std::vector<HANDLE> joinedWorkers;
unsigned checks = 0;

void require(bool condition, const char* message) {
    ++checks;
    if (!condition) throw std::runtime_error(message);
}
void ClearKnownXamlThreads() {}
void LoadSettings() {}
void ModLog(const wchar_t*, ...) {}
DWORD GetLastError() { return ERROR_NOT_ENOUGH_MEMORY; }
bool CreateLifecycleGuardEvent() {
    if (failLifecycleGuard) return false;
    lifecycleGuardHeld = true;
    return true;
}
void ReleaseLifecycleGuardEvent() { lifecycleGuardHeld = false; }
void RetainModuleOrWait() { moduleRetained = true; }
bool RequestHotCleanupOnUiThread() { return cleanupSucceeded; }
std::atomic<bool> g_callbackRevocationFailed{false};
std::atomic<bool> g_enableLogging{false}, g_enableFileLogging{false};
std::wstring g_sharedDiagnosticLogPath;
template <typename... Args>
int GuardedWhGetIntSetting(const wchar_t*, Args...) { return 1; }
template <typename... Args>
const wchar_t* GuardedWhGetStringSetting(const wchar_t*, Args...) { return L""; }
void GuardedWhFreeStringSetting(const wchar_t*) {}
HANDLE CreateEventW(void*, BOOL, BOOL, const wchar_t*) {
    return failEvent ? nullptr : handle(Resource::Stop);
}
BOOL SetEvent(HANDLE event) {
    require(event == g_stopEvent && event == handle(Resource::Stop), "invalid stop event");
    stopSignaled = true;
    return TRUE;
}
DWORD WaitForSingleObject(HANDLE worker, DWORD) {
    require(g_stopEvent == handle(Resource::Stop), "stop event closed before worker exit");
    require(stopSignaled, "worker waited without signaling stop");
    require(std::find(liveWorkers.begin(), liveWorkers.end(), worker) != liveWorkers.end(),
            "wait did not target a live worker");
    joinedWorkers.push_back(worker);
    return WAIT_OBJECT_0;
}
BOOL CloseHandle(HANDLE resource) {
    if (resource == handle(Resource::Stop)) {
        require(liveWorkers.empty(), "stop event closed with surviving workers");
        require(!classRegistered, "battery window class survived rollback");
    } else {
        const auto worker = std::find(liveWorkers.begin(), liveWorkers.end(), resource);
        require(worker != liveWorkers.end(), "closed unknown worker");
        const auto joined = std::find(joinedWorkers.begin(), joinedWorkers.end(), resource);
        require(joined != joinedWorkers.end(), "closed a worker handle before joining it");
        joinedWorkers.erase(joined);
        liveWorkers.erase(worker);
    }
    return TRUE;
}
void start(HANDLE& worker, Resource resource) {
    worker = handle(resource);
    liveWorkers.push_back(worker);
}
void StartBatteryFlyoutSymbolPrefetch() { start(g_batteryResolverThread, Resource::BatteryResolver); }
void StartClassicClockAbiPrefetch() { start(g_classicClockResolverThread, Resource::ClockResolver); }
void EnsureBatteryNotificationWatcherStarted() {
    if (needBattery) {
        start(g_batteryNotificationThread, Resource::Battery);
        classRegistered = true;
    }
}
constexpr const wchar_t* kBatteryNotifyClass = L"inert-test-class";
LRESULT CALLBACK BatteryNotifyWndProc(HWND, UINT, WPARAM, LPARAM) { return 0; }
void UnregisterPrivateProcessWindowClass(const wchar_t*, WNDPROC) {
    require(!g_batteryNotificationThread, "unregistered battery class before joining worker");
    classRegistered = false;
}
bool StopBatteryNotificationWatcher() {
    if (g_batteryNotificationThread) {
        WaitForSingleObject(g_batteryNotificationThread, INFINITE);
        CloseHandle(g_batteryNotificationThread);
        g_batteryNotificationThread = nullptr;
    }
    UnregisterPrivateProcessWindowClass(kBatteryNotifyClass, BatteryNotifyWndProc);
    if (failBatteryStop) g_callbackRevocationFailed = true;
    return !failBatteryStop;
}
DWORD WINAPI HookThreadProc(void*) { return 0; }
HANDLE CreateThread(void*, SIZE_T, LPTHREAD_START_ROUTINE, void*, DWORD, DWORD*) {
    if (failHook) return nullptr;
    start(g_hookThread, Resource::Hook);
    return g_hookThread;
}
namespace UserStatus {
BOOL Initialize() { return TRUE; }
void BeforeUninit() { require(stopSignaled, "UserStatus teardown began before shared stop"); }
void Uninitialize() {}
}
// Windhawk API results and external lifecycle actions are modeled here; the
// production Wh_ModInit excerpt and its rollback ordering are compiled below.
unsigned featuresStarted = 0, batteryReleases = 0;
void ReleaseLegacyBatteryResourceDll() { ++batteryReleases; }
bool PrepareLegacyBatteryResourceTheme() { return true; }
std::atomic<bool> g_legacyBatteryThemeReady{false};
std::wstring ExpandEnvironmentPathOrDefault(const wchar_t*, const wchar_t* fallback) { return fallback; }
namespace MediaBroker {
std::atomic<bool> g_enabled{false}, g_logo{false};
bool InExplorer() { return false; }
void Start() { require(false, "the media broker started outside explorer.exe"); }
}
namespace InactiveLock { void LoadSettings() {} void Start() {} }
namespace LockScreen {
void LoadSettings() {}
void ApplyIdleTimeout() {}
void InstallLockRoutineHook() {}
void RestoreIdleTimeout() {}
void StopPowerWatch() {}
void StartVideoPlayer() {}
void StopVideoPlayer() {}
void StartKeepingPictures() {}
}
namespace SwitchUser { void LoadSettings() {} }
void ShutdownClassicClockBackend() {}
void RemoveLegacyBatteryResourceRedirectHook() {}
void WaitForLoadImageHookCalls() {}
void CleanupBatMeterBackendAndUnload() {}
namespace CustomScale {
void Init() {}
void UnhookAccountPictureScale() {}
void WaitForCalls() {}
void AfterUnhook() {}
void AfterInit() {}
}
namespace TouchKeyboard { std::atomic<bool> g_enabled{false}; }
namespace VolumeOsd {
std::atomic<bool> g_enabled{false}, g_mediaEnabled{false}, g_windows10Slider{false},
    g_windows8Text{false}, g_windows8Media{false}, g_windows11{false};
void Start() { ++featuresStarted; }
void Stop() {}
}
namespace SecondaryMonitors {
void LoadSettings() {}
void Start() { ++featuresStarted; }
void Stop() {}
}
namespace Screenshots {
std::atomic<bool> g_enabled{false};
std::wstring g_folder;
void Start() { ++featuresStarted; }
void Stop() {}
}
#include "logonui-init-excerpt.inc"

void reset() {
    g_unloading = false;
    g_stopEvent = g_batteryNotificationThread = g_batteryResolverThread = nullptr;
    g_classicClockResolverThread = g_hookThread = nullptr;
    stopSignaled = classRegistered = false;
    failLifecycleGuard = false;
    lifecycleGuardHeld = false;
    cleanupSucceeded = true;
    moduleRetained = false;
    failBatteryStop = false;
    g_callbackRevocationFailed = false;
    liveWorkers.clear();
    joinedWorkers.clear();
    featuresStarted = batteryReleases = 0;
}
void run() {
    reset();
    failLifecycleGuard = true;
    require(!Wh_ModInit(), "lifecycle guard failure unexpectedly succeeded");
    require(!g_stopEvent && liveWorkers.empty(), "guard failure started producers");
    require(!lifecycleGuardHeld && featuresStarted == 0,
            "guard failure left state or started features");

    for (bool watcher : {false, true}) {
        reset();
        failEvent = false;
        failHook = true;
        needBattery = watcher;
        require(!Wh_ModInit(), "injected hook-thread failure unexpectedly succeeded");
        require(stopSignaled, "rollback did not signal stop");
        require(!g_stopEvent && liveWorkers.empty(), "rollback retained event or worker");
        require(!g_batteryNotificationThread && !classRegistered, "battery rollback incomplete");
        require(featuresStarted == 0, "display, monitors or screenshots started after a failed start");
        require(batteryReleases > 0, "rollback kept the legacy battery resources");
        require(!moduleRetained && !lifecycleGuardHeld,
                "confirmed rollback retained the module guard");
    }

    for (bool callbackFailure : {false, true}) {
        reset();
        failEvent = false;
        failHook = true;
        needBattery = true;
        cleanupSucceeded = callbackFailure;
        g_callbackRevocationFailed = callbackFailure;
        require(!Wh_ModInit(), "failed-cleanup initialization unexpectedly succeeded");
        require(moduleRetained, "unconfirmed cleanup did not retain the module");
        require(lifecycleGuardHeld, "retained module released its process guard");
        require(g_stopEvent == handle(Resource::Stop),
                "retained module closed shared state needed by callbacks");
    }

    reset();
    failEvent = false;
    failHook = true;
    needBattery = true;
    failBatteryStop = true;
    require(!Wh_ModInit(), "Battery worker cleanup failure unexpectedly succeeded");
    require(moduleRetained && lifecycleGuardHeld,
            "Battery worker cleanup failure did not retain the module");
    require(g_stopEvent == handle(Resource::Stop),
            "Battery worker cleanup failure released shared state");

    reset();
    failEvent = true;
    require(!Wh_ModInit(), "injected event failure unexpectedly succeeded");
    require(liveWorkers.empty(), "event failure started producers");
    require(featuresStarted == 0 && batteryReleases > 0, "event failure started features or kept resources");
    require(!lifecycleGuardHeld, "event failure leaked the process guard");
    reset();
    failEvent = false;
    failHook = false;
    needBattery = true;
    require(Wh_ModInit(), "successful mock startup failed");
    require(!stopSignaled && liveWorkers.size() == 4, "normal startup unexpectedly rolled back");
    require(featuresStarted == 3, "display, other monitors and screenshots didn't all start");
    require(lifecycleGuardHeld && !moduleRetained,
            "successful startup lost its process guard or retained state");
    reset(); // Mock resources only; no OS worker/handle was created.
    std::printf("Initialization rollback: %u checks passed (all Win32 effects mocked).\n", checks);
}
}

namespace UserListIdentityTest {
struct WtsSessionSnapshot {
    std::wstring domainName;
    std::wstring userName;
};
#include "logonui-userlist-identity-excerpt.inc"

unsigned checks = 0;
void check(bool result, const char* message) {
    ++checks;
    if (!result) throw std::runtime_error(message);
}

void run() {
    const std::vector<WtsSessionSnapshot> oneSession = {
        {L"DOMAIN", L"Amiya"},
    };
    bool ambiguous = true;
    check(FindWtsSessionForQualifiedName(L"domain\\amiya", oneSession,
                                         &ambiguous) == &oneSession[0],
          "unique account-to-session match was not returned");
    check(!ambiguous, "unique account match was marked ambiguous");

    const std::vector<WtsSessionSnapshot> duplicateSessions = {
        {L"DOMAIN", L"Amiya"},
        {L"domain", L"amiya"},
    };
    ambiguous = false;
    check(FindWtsSessionForQualifiedName(L"DOMAIN\\Amiya",
                                         duplicateSessions,
                                         &ambiguous) == nullptr,
          "duplicate account sessions selected an arbitrary session");
    check(ambiguous, "duplicate account sessions were not reported ambiguous");

    ambiguous = true;
    check(FindWtsSessionForQualifiedName(L"DOMAIN\\Other", oneSession,
                                         &ambiguous) == nullptr,
          "unmatched account unexpectedly selected a session");
    check(!ambiguous, "unmatched account was marked ambiguous");

    check(BindingPathNamesProperty(L"DisplayName", L"DisplayName"),
          "DisplayName binding path was not recognized");
    check(BindingPathNamesProperty(L"RequestCredentialsViewModel.QualifiedName",
                                   L"QualifiedName"),
          "QualifiedName binding leaf was not recognized");
    check(!BindingPathNamesProperty(L"EmailAddress", L"QualifiedName"),
          "EmailAddress was mistaken for QualifiedName");
    std::printf("User-list identity: %u checks passed.\n", checks);
}
}

namespace SystemStripPositionTest {
enum class SystemStripPosition : int { Native = 0, Left, Center, Right };
#include "logonui-strip-position-excerpt.inc"

unsigned checks = 0;
void check(bool result, const char* message) {
    ++checks;
    if (!result) throw std::runtime_error(message);
}
void assertNear(double actual, double expected, const char* message) {
    check(std::fabs(actual - expected) < 0.01, message);
}

void run() {
    double offset = 0.0;
    // On this LogonUX password layout the parent cell is x=320..1280 in a
    // 1280-DIP page. Aligning within that cell leaves Center at 62.5% of the
    // screen. The global calculation must move a 400-DIP strip to x=440.
    check(ComputeSystemStripScreenOffset(SystemStripPosition::Center,
                                         1280.0, 708.0, 1108.0,
                                         0.0, 24.0, &offset),
          "center position calculation failed for an offset layout slot");
    assertNear(offset, -268.0,
         "center position did not compensate the offset parent slot");

    check(ComputeSystemStripScreenOffset(SystemStripPosition::Left,
                                         1280.0, 320.0, 720.0,
                                         24.0, 24.0, &offset),
          "left position calculation failed");
    assertNear(offset, -296.0,
               "left position didn't preserve the matching page inset");

    check(ComputeSystemStripScreenOffset(SystemStripPosition::Right,
                                         1280.0, 320.0, 720.0,
                                         0.0, 24.0, &offset),
          "right position calculation failed");
    assertNear(offset, 536.0,
         "right position did not preserve the 24-DIP page inset");

    check(!ComputeSystemStripScreenOffset(SystemStripPosition::Native,
                                          1280.0, 320.0, 720.0,
                                          0.0, 0.0, &offset),
          "native position unexpectedly requested a transform");
    check(!ComputeSystemStripScreenOffset(SystemStripPosition::Center,
                                          0.0, 320.0, 720.0,
                                          0.0, 0.0, &offset),
          "invalid page geometry was accepted");

    double localX = 0.0, localY = 0.0;
    check(ComputeLocalTransformOffset(240.0, 0.0, 2.0 / 3.0, 0.0,
                                      0.0, 2.0 / 3.0, &localX, &localY),
          "scaled XAML transform basis was rejected");
    assertNear(localX, 360.0,
               "page-space offset wasn't converted into local scale units");
    assertNear(localY, 0.0,
               "horizontal page movement changed local Y without rotation");
    check(!ComputeLocalTransformOffset(10.0, 0.0, 1.0, 0.0,
                                       2.0, 0.0, &localX, &localY),
          "singular transform basis was accepted");

    check(ShouldInjectCredentialPageStrip(false, true, true),
          "normal credential page did not request missing strip visuals");
    check(!ShouldInjectCredentialPageStrip(true, true, true),
          "password-page state requested the normal credential reinjection");
    check(!ShouldInjectCredentialPageStrip(false, false, true),
          "collapsed credential branch requested injection");
    check(!ShouldInjectCredentialPageStrip(false, true, false),
          "complete strip requested duplicate injection");

    double shiftY = 0.0;
    check(ComputeUserListSeparationShift(true, 300.0, 690.0,
                                         650.0, 698.0, 16.0, 16.0,
                                         &shiftY),
          "overlapping user-list bounds were rejected");
    assertNear(shiftY, -56.0,
               "user list did not move just above the bottom strip");
    check(ComputeUserListSeparationShift(false, 300.0, 690.0,
                                         650.0, 698.0, 16.0, 16.0,
                                         &shiftY),
          "non-overlapping user-list bounds were rejected");
    assertNear(shiftY, 0.0,
               "non-overlapping user list moved unnecessarily");
    check(ComputeUserListSeparationShift(true, 10.0, 100.0,
                                         50.0, 90.0, 16.0, 16.0,
                                         &shiftY),
          "top-clamped user-list geometry was rejected");
    assertNear(shiftY, 0.0,
               "user list was moved beyond the page's top inset");
    check(!ComputeUserListSeparationShift(true, 10.0, 5.0,
                                          50.0, 90.0, 16.0, 16.0,
                                          &shiftY),
          "invalid user-list bounds were accepted");

    std::printf("System strip position: %u checks passed.\n", checks);
}
}

static void require(bool condition, const char* message) {
    if (!condition) throw std::runtime_error(message);
}

static std::vector<BYTE> mapAsData(const wchar_t* path) {
    std::ifstream stream(std::filesystem::path(path), std::ios::binary);
    require(stream.good(), "cannot read input image");
    std::vector<BYTE> raw{std::istreambuf_iterator<char>(stream), {}};
    require(raw.size() >= sizeof(IMAGE_DOS_HEADER), "short DOS header");
    auto dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(raw.data());
    require(dos->e_magic == IMAGE_DOS_SIGNATURE && dos->e_lfanew > 0 &&
            static_cast<size_t>(dos->e_lfanew) + sizeof(IMAGE_NT_HEADERS64) <= raw.size(),
            "invalid image header bounds");
    auto nt = reinterpret_cast<const IMAGE_NT_HEADERS64*>(raw.data() + dos->e_lfanew);
    require(nt->Signature == IMAGE_NT_SIGNATURE && nt->FileHeader.Machine == IMAGE_FILE_MACHINE_AMD64 &&
            nt->OptionalHeader.Magic == IMAGE_NT_OPTIONAL_HDR64_MAGIC, "input is not AMD64 PE");
    const size_t sectionOffset = reinterpret_cast<const BYTE*>(IMAGE_FIRST_SECTION(nt)) - raw.data();
    require(sectionOffset + nt->FileHeader.NumberOfSections * sizeof(IMAGE_SECTION_HEADER) <= raw.size(),
            "short section headers");
    require(nt->OptionalHeader.SizeOfImage >= 0x1000 && nt->OptionalHeader.SizeOfImage < 0x10000000,
            "invalid image size");
    std::vector<BYTE> image(nt->OptionalHeader.SizeOfImage);
    require(nt->OptionalHeader.SizeOfHeaders <= raw.size() &&
            nt->OptionalHeader.SizeOfHeaders <= image.size(), "invalid header size");
    std::copy_n(raw.begin(), nt->OptionalHeader.SizeOfHeaders, image.begin());
    auto sections = IMAGE_FIRST_SECTION(nt);
    for (WORD i = 0; i < nt->FileHeader.NumberOfSections; ++i) {
        const auto& section = sections[i];
        require(uint64_t(section.PointerToRawData) + section.SizeOfRawData <= raw.size() &&
                uint64_t(section.VirtualAddress) + section.SizeOfRawData <= image.size(),
                "invalid raw section bounds");
        std::copy_n(raw.begin() + section.PointerToRawData, section.SizeOfRawData,
                    image.begin() + section.VirtualAddress);
    }
    return image;
}

static void testImage(const wchar_t* path, DWORD expected) {
    auto image = mapAsData(path);
    auto module = reinterpret_cast<HMODULE>(image.data());
    const auto target = static_cast<BYTE*>(ResolveOnLoadedByStructure(module));
    require(target && static_cast<DWORD>(target - image.data()) == expected,
            "structural resolver disagrees with independently named PDB target");
    StobjectPeView view{};
    require(GetStobjectPeView(module, &view), "mapped data PE rejected");
    auto nt = const_cast<IMAGE_NT_HEADERS64*>(view.nt);
    nt->FileHeader.Machine = IMAGE_FILE_MACHINE_ARM64;
    require(!ResolveOnLoadedByStructure(module), "x64 resolver accepted ARM64 machine");
    nt->FileHeader.Machine = IMAGE_FILE_MACHINE_AMD64;
    const auto first = image[expected];
    image[expected] = 0;
    require(!ResolveOnLoadedByStructure(module), "altered handler prefix still resolved");
    image[expected] = first;
    auto& directory = nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_EXCEPTION];
    const auto exceptionSize = directory.Size;
    directory.Size = 0;
    require(!ResolveOnLoadedByStructure(module), "missing unwind table still resolved");
    directory.Size = exceptionSize;
    const auto functions = reinterpret_cast<RUNTIME_FUNCTION*>(image.data() + directory.VirtualAddress);
    const auto functionCount = directory.Size / sizeof(RUNTIME_FUNCTION);
    DWORD originalEnd = 0;
    for (size_t i = 0; i < functionCount; ++i)
        if (functions[i].BeginAddress == expected) originalEnd = functions[i].EndAddress;
    require(originalEnd > expected, "PDB target is not a runtime-function start");
    const auto text = FindPeSectionByName(view, ".text");
    require(text && text->Misc.VirtualSize > 0x1000, "missing test text space");
    DWORD duplicate = text->VirtualAddress + text->Misc.VirtualSize - 0x800;
    require(duplicate != expected && uint64_t(duplicate) + originalEnd - expected <= image.size(),
            "invalid duplicate-candidate test range");
    std::memcpy(image.data() + duplicate, image.data() + expected, 64);
    functions[functionCount - 1].BeginAddress = duplicate;
    functions[functionCount - 1].EndAddress = duplicate + originalEnd - expected;
    require(!ResolveOnLoadedByStructure(module), "ambiguous handler candidates were accepted");
    std::wprintf(L"Resolver: %ls => 0x%lX; architecture, changed-prefix, missing-unwind, ambiguity rejection passed.\n",
                 path, static_cast<unsigned long>(expected));
}

int wmain(int argc, wchar_t** argv) {
    try {
        RollbackTest::run();
        UserListIdentityTest::run();
        SystemStripPositionTest::run();
        if (argc == 2 && wcscmp(argv[1], L"--rollback-only") == 0) {
            std::printf("Resolver tests skipped by request; lifecycle rollback suite completed.\n");
            return 0;
        }
        require(argc >= 3 && argc % 2 == 1, "provide image-path / expected-RVA pairs");
        for (int i = 1; i < argc; i += 2) {
            wchar_t* end = nullptr;
            const auto rva = std::wcstoul(argv[i + 1], &end, 0);
            require(end && *end == 0, "invalid expected RVA");
            testImage(argv[i], static_cast<DWORD>(rva));
        }
        return 0;
    } catch (const std::exception& error) {
        std::fprintf(stderr, "FAILED: %s\n", error.what());
        return 1;
    }
}
