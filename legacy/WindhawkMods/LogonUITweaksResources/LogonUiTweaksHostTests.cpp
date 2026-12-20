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
#include <string_view>
#include <vector>

void ModLog(const wchar_t*, ...) {}
#include "logonui-resolver-excerpt.inc"
namespace StatusScreen {
#include "logonui-status-logic-excerpt.inc"
}
namespace Biometrics {
#include "logonui-biometrics-logic-excerpt.inc"
}
namespace XamlStyler {
#include "logonui-xamlstyler-logic-excerpt.inc"
}
namespace SecondarySlideshow {
#include "logonui-slideshow-logic-excerpt.inc"
}
namespace LockScreen1511 {
#include "logonui-lockscreen1511-logic-excerpt.inc"
}
namespace LockAppElements {
#include "logonui-lockappelements-logic-excerpt.inc"
}
namespace LogonResolve {
#include "logonui-logonresolve-excerpt.inc"
}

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
void MarkCallbackRevocationFailure(const wchar_t*) {
    g_callbackRevocationFailed.store(true, std::memory_order_release);
}
std::atomic<bool> g_enableFileLogging{false};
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
namespace LockAppElements { void LoadSettings() {} }
namespace LockAppHost {
bool InLockApp() { return false; }
void LoadSettings() {}
void Start() { require(false, "LockAppHost started outside LockApp.exe"); }
}
namespace LockScreen {
void LoadSettings() {}
void ApplyIdleTimeout() {}
void InstallLockRoutineHook() {}
void ReleaseLockRoutineModule() {}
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
enum class Position11 { Auto, BottomCenter, TopLeft, TopCenter };
enum class Theme11 { Dark, System, Light };
enum class StartupVolume { Off, Bluetooth, Always };
std::atomic<bool> g_enabled{false}, g_mediaEnabled{false}, g_windows10Slider{false},
    g_windows8Text{false}, g_windows8Media{false}, g_windows11{false};
std::atomic<Position11> g_position11{Position11::Auto};
std::atomic<Theme11> g_theme11{Theme11::Dark};
std::atomic<StartupVolume> g_startupVolume{StartupVolume::Off};
void Start() { ++featuresStarted; }
void Stop() {}
}
namespace SecondaryMonitors {
void LoadSettings() {}
void Start() { ++featuresStarted; }
void Stop() {}
}
namespace StatusScreen {
void LoadSettings() {}
void WaitForCalls() {}
}
namespace Biometrics {
void Init() {}
void WaitForCalls() {}
}
namespace XamlStyler {
void LoadSettings() {}
}
namespace CustomLaunchers {
void LoadSettings() {}
void Cleanup() {}
}
namespace LockScreen1511 {
void LoadSettings() {}
}
namespace Screenshots {
std::atomic<bool> g_enabled{false};
std::wstring g_folder;
void Start() { ++featuresStarted; }
void Stop() {}
}
constexpr size_t kMaxDiagnosticLogBytes = 4 * 1024 * 1024;
struct StubFileLogger {
    void Configure(const std::wstring&, size_t) {}
    void SetEnabled(bool) {}
    void WriteLine(const wchar_t*) {}
} g_fileLogger;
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
        {L"DOMAIN", L"Alice"},
    };
    bool ambiguous = true;
    check(FindWtsSessionForQualifiedName(L"domain\\alice", oneSession,
                                         &ambiguous) == &oneSession[0],
          "unique account-to-session match was not returned");
    check(!ambiguous, "unique account match was marked ambiguous");

    const std::vector<WtsSessionSnapshot> duplicateSessions = {
        {L"DOMAIN", L"Alice"},
        {L"domain", L"alice"},
    };
    ambiguous = false;
    check(FindWtsSessionForQualifiedName(L"DOMAIN\\Alice",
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
enum class SystemStripPosition : int {
    Native = 0,
    Windows81,
    Left,
    Center,
    Right,
    Split,
};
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

    check(!ComputeSystemStripScreenOffset(SystemStripPosition::Windows81,
                                          1280.0, 320.0, 720.0,
                                          24.0, 24.0, &offset),
          "windows81 split position unexpectedly used single-strip offset");
    check(!ComputeSystemStripScreenOffset(SystemStripPosition::Split,
                                          1280.0, 320.0, 720.0,
                                          24.0, 24.0, &offset),
          "split position unexpectedly used single-strip offset");

    SplitZoneBudgets budgets{};
    // Two zones only (Windows 8/8.1 / Split without center):
    // usable = 1280 - 48 = 1232, pairSpace = 1232 - 16 = 1216, half = 608.
    check(ComputeSplitZoneBudgets(1280.0, 24.0, 16.0, 136.0, 0.0, 200.0,
                                  &budgets),
          "balanced 2-zone split budgets failed");
    assertNear(budgets.leftAvailable, 1016.0,
               "left 2-zone budget did not leave right zone space");
    assertNear(budgets.centerAvailable, 0.0,
               "empty center zone received non-zero budget");
    assertNear(budgets.rightAvailable, 1080.0,
               "right 2-zone budget did not leave left zone space");

    // Two wide zones competing for limited width split down around half:
    check(ComputeSplitZoneBudgets(480.0, 24.0, 16.0, 300.0, 0.0, 300.0,
                                  &budgets),
          "tight 2-zone split budgets failed");
    assertNear(budgets.leftAvailable, 208.0,
               "tight 2-zone left budget exceeded pair midpoint");
    assertNear(budgets.rightAvailable, 208.0,
               "tight 2-zone right budget exceeded pair midpoint");

    // Three zones (Left, Center, Right): usable = 1232.
    check(ComputeSplitZoneBudgets(1280.0, 24.0, 16.0, 136.0, 200.0, 184.0,
                                  &budgets),
          "3-zone split budgets failed");
    assertNear(budgets.centerAvailable, 832.0,
               "3-zone center budget did not reserve wider side zone");
    assertNear(budgets.leftAvailable, 500.0,
               "3-zone left budget did not fit centered content");
    assertNear(budgets.rightAvailable, 500.0,
               "3-zone right budget did not fit centered content");

    // Single active center zone receives full usable width:
    check(ComputeSplitZoneBudgets(1000.0, 20.0, 16.0, 0.0, 250.0, 0.0,
                                  &budgets),
          "single-center split budget failed");
    assertNear(budgets.leftAvailable, 0.0, "empty left got budget");
    assertNear(budgets.centerAvailable, 960.0,
               "sole center zone didn't receive full usable width");
    assertNear(budgets.rightAvailable, 0.0, "empty right got budget");

    // Invalid inputs rejected:
    check(!ComputeSplitZoneBudgets(0.0, 24.0, 16.0, 100.0, 0.0, 100.0, &budgets),
          "zero page width was accepted by split budgets");
    check(!ComputeSplitZoneBudgets(1280.0, -1.0, 16.0, 100.0, 0.0, 100.0,
                                   &budgets),
          "negative inset was accepted by split budgets");

    double startX = 0.0;
    check(ComputeZoneRowStartPageX(SystemButtonZone::Left, 1280.0, 24.0,
                                   136.0, 8.0, &startX),
          "left zone start X failed");
    assertNear(startX, 16.0,
               "left zone start X did not subtract leading margin");
    check(ComputeZoneRowStartPageX(SystemButtonZone::Center, 1280.0, 24.0,
                                   100.0, 8.0, &startX),
          "center zone start X failed");
    assertNear(startX, 582.0,
               "center zone start X did not center visually");
    check(ComputeZoneRowStartPageX(SystemButtonZone::Right, 1280.0, 24.0,
                                   136.0, 8.0, &startX),
          "right zone start X failed");
    assertNear(startX, 1112.0,
               "right zone start X did not align visually with inset");
    // Very narrow page clamps Right visual start to inset rather than negative:
    check(ComputeZoneRowStartPageX(SystemButtonZone::Right, 200.0, 24.0,
                                   190.0, 8.0, &startX),
          "clamped right zone start X failed");
    assertNear(startX, 16.0,
               "narrow right zone was not clamped to left inset");

    // Per-zone user-list separation:
    // Center/Right buttons beside user list [24..220] do NOT overlap horizontally.
    check(ComputeUserListSeparationShiftForRects(
              PageRect{24.0, 300.0, 220.0, 690.0},
              {PageRect{540.0, 650.0, 740.0, 696.0},
               PageRect{1120.0, 650.0, 1256.0, 696.0}},
              16.0, 16.0, &shiftY),
          "disjoint multi-zone user-list separation check failed");
    assertNear(shiftY, 0.0,
               "non-overlapping Center/Right zones shifted Portrait user list");

    // Multi-zone overlap picks the worst (most upward) shift needed:
    check(ComputeUserListSeparationShiftForRects(
              PageRect{24.0, 300.0, 660.0, 690.0},
              {PageRect{24.0, 650.0, 160.0, 696.0},
               PageRect{590.0, 594.0, 690.0, 696.0}},
              16.0, 16.0, &shiftY),
          "multi-zone overlapping user-list separation failed");
    assertNear(shiftY, -112.0,
               "multi-zone user-list separation didn't clear tallest overlapping zone");

    std::printf("System strip position: %u checks passed.\n", checks);
}
}

namespace StatusScreenTest {
void run() {
    using namespace StatusScreen;
    unsigned checks = 0;
    auto check = [&](bool cond, const char* msg) {
        ++checks;
        if (!cond) throw std::runtime_error(msg);
    };

    check(ParseViewMode(L"windows") == ViewMode::kWindows, "view windows");
    check(ParseViewMode(L"fullScreen") == ViewMode::kFullScreen, "view fullScreen");
    check(ParseViewMode(L"credentialPage") == ViewMode::kCredentialPage, "view credentialPage");
    check(ParseViewMode(L"bogus") == ViewMode::kWindows, "view fallback");
    check(ParseViewMode(nullptr) == ViewMode::kWindows, "view null");

    check(ParseBackgroundMode(L"windows81") == BackgroundMode::kWindows81, "bg 81");
    check(ParseBackgroundMode(L"windows10") == BackgroundMode::kWindows10, "bg 10");
    check(ParseBackgroundMode(L"windows11") == BackgroundMode::kWindows11, "bg 11");
    check(ParseBackgroundMode(L"accent") == BackgroundMode::kAccent, "bg accent");
    check(ParseBackgroundMode(L"custom") == BackgroundMode::kCustom, "bg custom");
    check(ParseBackgroundMode(nullptr) == BackgroundMode::kWindows, "bg null");

    check(ParseSpinnerLayout(L"beside") == SpinnerLayout::kBeside, "spinner beside");
    check(ParseSpinnerLayout(L"windows") == SpinnerLayout::kWindows, "spinner windows");
    check(ParseSpinnerLayout(nullptr) == SpinnerLayout::kWindows, "spinner null");

    check(ParseSpinnerStyle(L"windows10") == SpinnerStyle::kWindows10, "style w10");
    check(ParseSpinnerStyle(L"windows") == SpinnerStyle::kWindows, "style windows");
    check(ParseSpinnerStyle(nullptr) == SpinnerStyle::kWindows, "style null");

    check(ParseHexColorRgb(L"#123456") == RGB(0x12, 0x34, 0x56), "hex #");
    check(ParseHexColorRgb(L"ABCDEF") == RGB(0xAB, 0xCD, 0xEF), "hex bare");
    check(ParseHexColorRgb(L"  #1a2B3c ") == RGB(0x1A, 0x2B, 0x3C), "hex spaces/mixed");
    check(ParseHexColorRgb(L"#12345", RGB(1, 2, 3)) == RGB(1, 2, 3), "hex short fallback");
    check(ParseHexColorRgb(L"#12345G", RGB(1, 2, 3)) == RGB(1, 2, 3), "hex bad char fallback");
    check(ParseHexColorRgb(nullptr, RGB(1, 2, 3)) == RGB(1, 2, 3), "hex null fallback");

    check(ShouldForceFullScreenView(ViewMode::kFullScreen, true, 9), "force fullscreen on 9");
    check(!ShouldForceFullScreenView(ViewMode::kFullScreen, true, 8), "no force on 8");
    check(!ShouldForceFullScreenView(ViewMode::kFullScreen, false, 9), "no force outside dls");
    check(!ShouldForceFullScreenView(ViewMode::kCredentialPage, true, 9), "no force when cred mode");

    check(ShouldForceCredentialPage(ViewMode::kCredentialPage, KeepOnLoadingConfig{}, true, false, false), "force cred from desktop");
    check(!ShouldForceCredentialPage(ViewMode::kCredentialPage, KeepOnLoadingConfig{}, false, false, false), "no force without target");
    check(!ShouldForceCredentialPage(ViewMode::kCredentialPage, KeepOnLoadingConfig{}, true, true, false), "no force when cred page active");
    check(!ShouldForceCredentialPage(ViewMode::kCredentialPage, KeepOnLoadingConfig{}, true, false, true), "no force repeat rootvm");
    check(!ShouldForceCredentialPage(ViewMode::kWindows, KeepOnLoadingConfig{}, true, false, false), "no force in windows mode without keepOnLoading");
    check(ShouldForceCredentialPage(ViewMode::kWindows, KeepOnLoadingConfig{true, false, false}, true, false, false), "force cred in windows mode when keepOnLoading set");
    check(!ShouldForceCredentialPage(ViewMode::kFullScreen, KeepOnLoadingConfig{true, false, false}, true, false, false), "no force in fullScreen mode even with keepOnLoading");

    check(ShouldZeroCornerRadius(4.0, 4.0, 4.0, 4.0), "zero Fluent 4");
    check(ShouldZeroCornerRadius(3.0, 3.0, 3.0, 3.0), "zero Fluent 3");
    check(ShouldZeroCornerRadius(12.0, 0.0, 0.0, 12.0), "zero mixed <=12");
    check(!ShouldZeroCornerRadius(0.0, 0.0, 0.0, 0.0), "skip zero");
    check(!ShouldZeroCornerRadius(96.0, 96.0, 96.0, 96.0), "preserve circular 96");
    check(!ShouldZeroCornerRadius(20.0, 20.0, 20.0, 20.0), "preserve circular 20");
    check(!ShouldZeroCornerRadius(-1.0, 4.0, 4.0, 4.0), "reject negative radius");
    check(ShouldZeroCornerRadiusForOptions(96.0, 96.0, 96.0, 96.0, true, true),
          "zero circular avatar when squareAvatar + sharpCorners");
    check(ShouldZeroCornerRadiusForOptions(96.0, 96.0, 96.0, 96.0, false, true),
          "zero circular avatar when squareAvatar only");
    check(!ShouldZeroCornerRadiusForOptions(4.0, 4.0, 4.0, 4.0, false, true),
          "preserve Fluent 4 when squareAvatar only");
    check(ShouldSquareAvatarEllipse(192.0, 192.0), "square 192x192 avatar ellipse");
    check(ShouldSquareAvatarEllipse(40.0, 40.0), "square 40x40 user list ellipse");
    check(!ShouldSquareAvatarEllipse(8.0, 8.0), "skip tiny spinner dot ellipse");
    check(!ShouldSquareAvatarEllipse(40.0, 80.0), "skip non-square ellipse");

    {
        KeepOnLoadingConfig none{};
        check(!none.Any(), "KeepOnLoadingConfig empty");
        KeepOnLoadingConfig wall{true, false, false};
        KeepOnLoadingConfig list{false, true, false};
        KeepOnLoadingConfig btns{false, false, true};
        check(wall.Any() && list.Any() && btns.Any(), "KeepOnLoadingConfig::Any");
        check(IsLoadingFrameState(L"DisplayFullScreenMessage") &&
                  IsLoadingFrameState(L"Shutdown") &&
                  !IsLoadingFrameState(L"RequestCredential") &&
                  !IsLoadingFrameState(L"SecureLock"),
              "IsLoadingFrameState");
        check(ShouldKeepRequestCredVisibleInFrameState(
                  L"DisplayFullScreenMessage", wall) &&
                  ShouldKeepRequestCredVisibleInFrameState(L"Shutdown", btns) &&
                  !ShouldKeepRequestCredVisibleInFrameState(
                      L"DisplayFullScreenMessage", none) &&
                  !ShouldKeepRequestCredVisibleInFrameState(
                      L"RequestCredential", wall),
              "ShouldKeepRequestCredVisibleInFrameState");
    }

    std::printf("Status screen logic: %u checks passed.\n", checks);
}
}

namespace BiometricsTest {
void run() {
    using namespace Biometrics;
    unsigned checks = 0;
    auto check = [&](bool cond, const char* msg) {
        ++checks;
        if (!cond) throw std::runtime_error(msg);
    };

    check(ParseFeatureOverride(L"windows") == FeatureOverride::kWindows,
          "feature windows");
    check(ParseFeatureOverride(L"enabled") == FeatureOverride::kEnabled,
          "feature enabled");
    check(ParseFeatureOverride(L"disabled") == FeatureOverride::kDisabled,
          "feature disabled");
    check(ParseFeatureOverride(L"other") == FeatureOverride::kWindows,
          "feature fallback");
    check(ParseFeatureOverride(nullptr) == FeatureOverride::kWindows,
          "feature null");

    check(!ShouldHookFeatureQueries(FeatureOverride::kWindows,
                                    FeatureOverride::kWindows, false),
          "skip hook when both windows");
    check(ShouldHookFeatureQueries(FeatureOverride::kEnabled,
                                   FeatureOverride::kWindows, false),
          "hook parallel enabled");
    check(ShouldHookFeatureQueries(FeatureOverride::kWindows,
                                   FeatureOverride::kDisabled, false),
          "hook tiered disabled");
    check(!ShouldHookFeatureQueries(FeatureOverride::kEnabled,
                                    FeatureOverride::kEnabled, true),
          "skip hook when late attached");

    check(ResolveFeatureOverride(kFeatureHelloParallelAuth,
                                 FeatureOverride::kEnabled,
                                 FeatureOverride::kDisabled) ==
              FeatureOverride::kEnabled,
          "resolve parallel");
    check(ResolveFeatureOverride(kFeatureTieredModalityUx,
                                 FeatureOverride::kEnabled,
                                 FeatureOverride::kDisabled) ==
              FeatureOverride::kDisabled,
          "resolve tiered");
    check(ResolveFeatureOverride(59294544u, FeatureOverride::kEnabled,
                                 FeatureOverride::kDisabled) ==
              FeatureOverride::kWindows,
          "ignore unrelated feature");

    ULONGLONG stamp = 0;
    RtlFeatureConfiguration cfg{99u, 0xABCu, 77u};
    check(ApplyFeatureConfigurationOverride(
              kFeatureHelloParallelAuth, FeatureOverride::kEnabled,
              FeatureOverride::kWindows, &stamp, &cfg),
          "apply parallel enabled");
    check(cfg.featureId == kFeatureHelloParallelAuth, "cfg id parallel");
    check(cfg.bitfields == (2u << 4), "cfg enabled bitfields");
    check(cfg.variantPayload == 0, "cfg enabled variantPayload");
    check(stamp == 1, "zero stamp initialized");

    stamp = 0x1234ull;
    check(ApplyFeatureConfigurationOverride(
              kFeatureTieredModalityUx, FeatureOverride::kEnabled,
              FeatureOverride::kDisabled, &stamp, &cfg),
          "apply tiered disabled");
    check(cfg.featureId == kFeatureTieredModalityUx, "cfg id tiered");
    check(cfg.bitfields == (1u << 4), "cfg disabled bitfields");
    check(stamp == 0x1234ull, "nonzero stamp preserved");

    check(ApplyFeatureConfigurationOverride(
              kFeatureTieredModalityUx, FeatureOverride::kEnabled,
              FeatureOverride::kEnabled, nullptr, &cfg),
          "apply with null stamp");
    check(cfg.bitfields == (2u << 4), "tiered enabled bitfields");

    RtlFeatureConfiguration untouched{42u, 0x55u, 9u};
    check(!ApplyFeatureConfigurationOverride(
              kFeatureHelloParallelAuth, FeatureOverride::kWindows,
              FeatureOverride::kEnabled, &stamp, &untouched),
          "pass through windows override");
    check(untouched.featureId == 42u && untouched.bitfields == 0x55u &&
              untouched.variantPayload == 9u,
          "windows pass through mutated cfg");
    check(!ApplyFeatureConfigurationOverride(
              59294544u, FeatureOverride::kEnabled,
              FeatureOverride::kEnabled, &stamp, &untouched),
          "ignore unrelated cfg override");
    check(!ApplyFeatureConfigurationOverride(
              kFeatureHelloParallelAuth, FeatureOverride::kEnabled,
              FeatureOverride::kEnabled, &stamp, nullptr),
          "reject null cfg");

    BYTE val = 1;
    check(ShouldForceIgnoreLastLoggedOn(true, false, S_OK, &val),
          "force ignore last provider");
    check(!ShouldForceIgnoreLastLoggedOn(false, false, S_OK, &val),
          "skip when option disabled");
    check(!ShouldForceIgnoreLastLoggedOn(true, true, S_OK, &val),
          "skip when unloading");
    check(!ShouldForceIgnoreLastLoggedOn(true, false, E_FAIL, &val),
          "skip when original call failed");
    check(!ShouldForceIgnoreLastLoggedOn(true, false, S_OK, nullptr),
          "skip when null output pointer");

    std::printf("Biometrics logic: %u checks passed.\n", checks);
}
}

namespace XamlStylerTest {
void run() {
    using namespace XamlStyler;
    unsigned checks = 0;
    auto check = [&](bool cond, const char* msg) {
        ++checks;
        if (!cond) throw std::runtime_error(msg);
    };

    const auto constants = ParseStyleConstants({
        L"",
        L"// comment line",
        L"Accent = #FF112233",
        L"123bad = nope",
        L"=missingName",
        L"noEqualsHere",
        L" _pad_1 = 4,8 ",
        L"Accent = #FF445566",
    });
    check(constants.size() == 2 && constants[0].name == L"Accent" &&
              constants[0].value == L"#FF445566" &&
              constants[1].name == L"_pad_1" && constants[1].value == L"4,8",
          "ParseStyleConstants");
    check(ExpandStyleConstants(L"Color=$Accent Margin=$_pad_1 Missing=$Nope",
                               constants) ==
              L"Color=#FF445566 Margin=4,8 Missing=$Nope",
          "ExpandStyleConstants");
    check(ExpandStyleConstants(L"$_pad_1/$_pad_10", constants) ==
              L"4,8/$_pad_10",
          "ExpandStyleConstants identifier boundary");

    const auto targets = SplitTargets(
        L"Border#Foo[Margin=4,8,4,8], TextBlock#Bar");
    check(targets.size() == 2 &&
              targets[0] == L"Border#Foo[Margin=4,8,4,8]" &&
              targets[1] == L"TextBlock#Bar",
          "SplitTargets preserves bracketed commas");
    check(SplitTargets(L"// commented out").empty(), "SplitTargets comments");

    ParsedTarget pt;
    check(ParseSingleTarget(
              L"Windows.UI.Xaml.Controls.Button#Submit[2][Tag=Primary]@CommonStates",
              &pt) &&
              pt.segments.size() == 1 &&
              pt.segments[0].className == L"Windows.UI.Xaml.Controls.Button" &&
              pt.segments[0].elementName == L"Submit" &&
              pt.segments[0].childIndex == 2 &&
              pt.segments[0].predicates.size() == 1 &&
              pt.segments[0].predicates[0].property == L"Tag" &&
              pt.segments[0].predicates[0].value == L"Primary" &&
              pt.segments[0].visualStateGroup == L"CommonStates" &&
              pt.visualStateSegmentIndex == 0,
          "ParseSingleTarget full segment");

    check(ParseSingleTarget(L"[Padding=4,8]@StateGrp", &pt) &&
              pt.segments.size() == 1 && pt.segments[0].className.empty() &&
              pt.segments[0].predicates.size() == 1 &&
              pt.segments[0].predicates[0].value == L"4,8" &&
              pt.segments[0].visualStateGroup == L"StateGrp",
          "ParseSingleTarget bracket predicates before @group");

    check(ParseSingleTarget(L":root > Grid > * > TextBlock#Title", &pt) &&
              pt.segments.size() == 4 && pt.segments[0].isRoot &&
              pt.segments[1].className == L"Grid" &&
              pt.segments[2].isAnyAncestor &&
              pt.segments[3].className == L"TextBlock" &&
              pt.segments[3].elementName == L"Title",
          "ParseSingleTarget root + combinators");

    for (const wchar_t* bad :
         {L"", L"// note", L":root", L":root > *", L"* > Button", L"Grid > *",
          L"Grid > * > * > Button", L"Button#A#B", L"Button@G1@G2",
          L"Button[0][1]", L"Button[-1]", L"Button[Unclosed", L"Button[]",
          L"Button[=val]"}) {
        check(!ParseSingleTarget(bad, &pt), "ParseSingleTarget rejects invalid");
    }

    check(ClassNameMatches(L"Windows.UI.Xaml.Controls.Button", L"Button"),
          "ClassNameMatches short name");
    check(ClassNameMatches(L"Windows.UI.Xaml.Controls.Button", L"*"),
          "ClassNameMatches wildcard");
    check(ClassNameMatches(L"Windows.UI.Xaml.Controls.Button",
                           L"Windows.UI.Xaml.Controls.Button"),
          "ClassNameMatches qualified");
    check(!ClassNameMatches(L"Windows.UI.Xaml.Controls.Button",
                            L"LogonUX.Button"),
          "ClassNameMatches rejects wrong namespace");
    check(!ClassNameMatches(L"Windows.UI.Xaml.Controls.Button", L"TextBlock"),
          "ClassNameMatches rejects mismatch");

    const wchar_t* chainClasses[] = {
        L"Windows.UI.Xaml.Controls.Button",
        L"Windows.UI.Xaml.Controls.Grid",
        L"LogonUX.OuterBorder",
        L"Windows.UI.Xaml.Controls.Frame",
    };
    auto matchSeg = [&](const TargetSegment& seg, size_t idx) -> bool {
        if (!seg.className.empty() &&
            !ClassNameMatches(chainClasses[idx], seg.className)) {
            return false;
        }
        return true;
    };
    int vsIdx = -1;
    check(ParseSingleTarget(L":root > Frame > OuterBorder > Grid > Button", &pt) &&
              MatchTargetChain(pt, 4, matchSeg, &vsIdx) && vsIdx == -1,
          "MatchTargetChain :root full chain");
    check(ParseSingleTarget(L":root > OuterBorder > Grid > Button", &pt) &&
              !MatchTargetChain(pt, 4, matchSeg, &vsIdx),
          "MatchTargetChain :root anchored");
    check(ParseSingleTarget(L"Frame > * > Button", &pt) &&
              MatchTargetChain(pt, 4, matchSeg, &vsIdx),
          "MatchTargetChain * ancestor");
    check(ParseSingleTarget(L"OuterBorder@CommonStates > Grid > Button", &pt) &&
              MatchTargetChain(pt, 4, matchSeg, &vsIdx) && vsIdx == 2,
          "MatchTargetChain returns visualStateChainIndex");
    check(ParseSingleTarget(L"TextBlock > * > Button", &pt) &&
              !MatchTargetChain(pt, 4, matchSeg, &vsIdx),
          "MatchTargetChain rejects missing ancestor");

    StyleRule sr;
    check(ParseStyleRule(L"Background := <SolidColorBrush Color=\"$Accent\"/>",
                         constants, &sr) &&
              sr.property == L"Background" && sr.isXaml && !sr.isClear &&
              sr.visualState.empty() &&
              sr.value == L"<SolidColorBrush Color=\"#FF445566\"/>",
          "ParseStyleRule XAML + constant");
    check(ParseStyleRule(L"Opacity@PointerOver = 0.8", constants, &sr) &&
              sr.property == L"Opacity" && sr.visualState == L"PointerOver" &&
              sr.value == L"0.8" && !sr.isXaml && !sr.isClear,
          "ParseStyleRule @VisualState");
    check(ParseStyleRule(L"CornerRadius :=", constants, &sr) &&
              sr.property == L"CornerRadius" && sr.isXaml && sr.isClear &&
              sr.value.empty(),
          "ParseStyleRule := clear");
    check(!ParseStyleRule(L"// Opacity = 0.5", constants, &sr) &&
              !ParseStyleRule(L"= 1", constants, &sr) &&
              !ParseStyleRule(L"Prop@", constants, &sr),
          "ParseStyleRule rejects comments/invalid");

    ResourceRule rr;
    check(ParseResourceRule(L"SystemAccentColor@dark = $Accent", constants,
                            &rr) &&
              rr.key == L"SystemAccentColor" && rr.theme == L"Dark" &&
              rr.value == L"#FF445566" && !rr.isXaml && !rr.isClear,
          "ParseResourceRule @theme normalization");
    check(ParseResourceRule(L"OldKey :=", constants, &rr) &&
              rr.key == L"OldKey" && rr.isXaml && rr.isClear,
          "ParseResourceRule := clear");
    check(!ParseResourceRule(L"Key@BadTheme = 1", constants, &rr),
          "ParseResourceRule rejects unknown theme");

    check(NormalizeNumericEnumValue(L"Visibility", L"1") == L"Collapsed",
          "NormalizeNumericEnumValue Visibility");
    check(NormalizeNumericEnumValue(L"Grid.Visibility", L"0") == L"Visible",
          "NormalizeNumericEnumValue qualified prop");
    check(NormalizeNumericEnumValue(L"HorizontalAlignment", L"1") == L"Center",
          "NormalizeNumericEnumValue HorizontalAlignment");
    check(NormalizeNumericEnumValue(L"VerticalAlignment", L"3") == L"Stretch",
          "NormalizeNumericEnumValue VerticalAlignment");
    check(NormalizeNumericEnumValue(L"Orientation", L"1") == L"Horizontal",
          "NormalizeNumericEnumValue Orientation");
    check(NormalizeNumericEnumValue(L"TextAlignment", L"2") == L"Right",
          "NormalizeNumericEnumValue TextAlignment");
    check(NormalizeNumericEnumValue(L"TextWrapping", L"3") ==
              L"WrapWholeWords",
          "NormalizeNumericEnumValue TextWrapping");
    check(NormalizeNumericEnumValue(L"Opacity", L"0") == L"0",
          "NormalizeNumericEnumValue leaves non-enums alone");

    const std::wstring attrStyle = BuildSetterStyleXaml(
        L"Button", L"", L"Tag", L"\"A\"&<B>", false);
    check(attrStyle.find(L"Value=\"&quot;A&quot;&amp;&lt;B&gt;\"") !=
              std::wstring::npos,
          "BuildSetterStyleXaml escapes XML attr");
    const std::wstring elemStyle = BuildSetterStyleXaml(
        L"t:Custom", L"xmlns:t=\"using:LogonUX\"", L"Background",
        L"<SolidColorBrush Color=\"#FF112233\"/>", true);
    check(elemStyle.find(L"xmlns:t=\"using:LogonUX\" TargetType=\"t:Custom\"") !=
                  std::wstring::npos &&
              elemStyle.find(L"<Setter.Value><SolidColorBrush") !=
                  std::wstring::npos,
          "BuildSetterStyleXaml element XAML + extra xmlns");
    check(BuildResourceDictionaryXaml(
              L"Accent", L"<SolidColorBrush Color=\"#FF112233\"/>")
                  .find(L"<SolidColorBrush x:Key=\"Accent\" Color=\"#FF112233\"/>") !=
              std::wstring::npos,
          "BuildResourceDictionaryXaml injects x:Key");
    check(BuildResourceDictionaryXaml(L"Accent", L"not xml").empty(),
          "BuildResourceDictionaryXaml rejects non-element");

    const Config disabled = CompileConfig(
        false, false, {L"A=1"}, {{L"Button", {L"Opacity=0.5"}}}, {L"R=1"});
    check(!disabled.enabled && disabled.controlStyles.empty() &&
              disabled.resourceVariables.empty(),
          "CompileConfig disabled returns empty");
    const Config dumpOnly = CompileConfig(false, true, {}, {}, {});
    check(!dumpOnly.enabled && dumpOnly.dumpVisualTree,
          "CompileConfig dumpVisualTree only");
    const Config enabledCfg = CompileConfig(
        true, false, {L"Pad=8"},
        {{L"Button#Ok, TextBlock#Msg", {L"// skip", L"Margin=$Pad"}}},
        {L"TestBrush=#FF000000"});
    check(enabledCfg.enabled && enabledCfg.controlStyles.size() == 1 &&
              enabledCfg.controlStyles[0].targets.size() == 2 &&
              enabledCfg.controlStyles[0].rules.size() == 1 &&
              enabledCfg.controlStyles[0].rules[0].value == L"8" &&
              enabledCfg.resourceVariables.size() == 1,
          "CompileConfig enabled populates parsed targets/rules/resources");

    bool isRowDef = false;
    check(IsGridDefinitionsProperty(L"RowDefinitions", &isRowDef) && isRowDef &&
              IsGridDefinitionsProperty(L" Grid.RowDefinitions ", &isRowDef) &&
              isRowDef,
          "IsGridDefinitionsProperty recognizes row properties");
    check(IsGridDefinitionsProperty(L"ColumnDefinitions", &isRowDef) &&
              !isRowDef &&
              IsGridDefinitionsProperty(L"Grid.ColumnDefinitions", &isRowDef) &&
              !isRowDef,
          "IsGridDefinitionsProperty recognizes column properties");
    check(!IsGridDefinitionsProperty(L"Grid.Row", &isRowDef) &&
              !IsGridDefinitionsProperty(L"Background", &isRowDef) &&
              !IsGridDefinitionsProperty(L"RowDefinition", &isRowDef),
          "IsGridDefinitionsProperty rejects non-collection properties");

    const std::wstring rowWrap = BuildGridDefinitionsWrapperXaml(
        true,
        L"<RowDefinitionCollection><RowDefinition Height=\"*\"/><RowDefinition Height=\"Auto\"/></RowDefinitionCollection>");
    check(rowWrap.find(L"<Grid.RowDefinitions><RowDefinition Height=\"*\"/><RowDefinition Height=\"Auto\"/></Grid.RowDefinitions>") !=
                  std::wstring::npos &&
              rowWrap.find(L"RowDefinitionCollection") == std::wstring::npos,
          "BuildGridDefinitionsWrapperXaml unwraps RowDefinitionCollection");

    const std::wstring colWrap = BuildGridDefinitionsWrapperXaml(
        false,
        L"<ColumnDefinitionCollection><ColumnDefinition Width=\"Auto\"/><ColumnDefinition Width=\"*\"/></ColumnDefinitionCollection>");
    check(colWrap.find(L"<Grid.ColumnDefinitions><ColumnDefinition Width=\"Auto\"/><ColumnDefinition Width=\"*\"/></Grid.ColumnDefinitions>") !=
                  std::wstring::npos &&
              colWrap.find(L"ColumnDefinitionCollection") == std::wstring::npos,
          "BuildGridDefinitionsWrapperXaml unwraps ColumnDefinitionCollection");

    const std::wstring bareRowWrap =
        BuildGridDefinitionsWrapperXaml(true, L"<RowDefinition Height=\"100\"/>");
    check(bareRowWrap.find(L"<Grid.RowDefinitions><RowDefinition Height=\"100\"/></Grid.RowDefinitions>") !=
              std::wstring::npos,
          "BuildGridDefinitionsWrapperXaml wraps bare RowDefinition items");

    const std::wstring selfClosedWrap =
        BuildGridDefinitionsWrapperXaml(true, L"<RowDefinitionCollection/>");
    const std::wstring emptyWrap = BuildGridDefinitionsWrapperXaml(false, L"");
    check(selfClosedWrap.find(L"<Grid.RowDefinitions>") == std::wstring::npos &&
              selfClosedWrap.find(L"<Grid ") != std::wstring::npos &&
              emptyWrap.find(L"<Grid.ColumnDefinitions>") == std::wstring::npos &&
              emptyWrap.find(L"<Grid ") != std::wstring::npos,
          "BuildGridDefinitionsWrapperXaml handles empty/self-closed definitions");
    check(BuildGridDefinitionsWrapperXaml(
              true, L"<RowDefinitionCollection><RowDefinition/>")
                  .empty() &&
              BuildGridDefinitionsWrapperXaml(
                  true, L"<RowDefinitionCollection></RowDefinitionCollection>extra")
                  .empty(),
          "BuildGridDefinitionsWrapperXaml rejects malformed collections");

    uint16_t fw = 0;
    check(IsFontWeightProperty(L"FontWeight") &&
              IsFontWeightProperty(L" TextBlock.FontWeight ") &&
              IsFontWeightProperty(L"Control.FontWeight") &&
              !IsFontWeightProperty(L"FontSize") &&
              !IsFontWeightProperty(L"Weight"),
          "IsFontWeightProperty");
    check(TryParseFontWeight(L"Light", &fw) && fw == 300 &&
              TryParseFontWeight(L"semilight", &fw) && fw == 350 &&
              TryParseFontWeight(L"Normal", &fw) && fw == 400 &&
              TryParseFontWeight(L"SemiBold", &fw) && fw == 600 &&
              TryParseFontWeight(L"Bold", &fw) && fw == 700 &&
              TryParseFontWeight(L"ExtraBlack", &fw) && fw == 950 &&
              TryParseFontWeight(L"350", &fw) && fw == 350,
          "TryParseFontWeight named and numeric weights");
    check(!TryParseFontWeight(L"", &fw) &&
              !TryParseFontWeight(L"0", &fw) &&
              !TryParseFontWeight(L"1000", &fw) &&
              !TryParseFontWeight(L"abc", &fw),
          "TryParseFontWeight rejects empty/out-of-range/unknown");

    {
        const auto parts = SplitTargets(
            L"Grid#LockRootGrid@* > * > TextBlock#TimeText, "
            L"LogonUX.RequireCADSecureLockScreenUserControl > Grid@* > * > TextBlock#TimeText");
        ParsedTarget t0, t1;
        check(parts.size() == 2 &&
                  ParseSingleTarget(parts[0], &t0) &&
                  ParseSingleTarget(parts[1], &t1) &&
                  t0.visualStateSegmentIndex == 0 &&
                  t0.segments[0].visualStateGroup == L"*" &&
                  t1.visualStateSegmentIndex == 1 &&
                  t1.segments[1].visualStateGroup == L"*",
              "ParseSingleTarget supports @* unnamed VisualStateGroup selector");
    }

    std::printf("XamlStyler logic: %u checks passed.\n", checks);
}
}

namespace SecondarySlideshowTest {
std::wstring encodeBinaryText(const std::vector<BYTE>& bytes) {
    static constexpr wchar_t kAlpha[] =
        L"ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    std::wstring out;
    uint32_t acc = 0;
    uint32_t bits = 0;
    for (BYTE b : bytes) {
        acc |= (static_cast<uint32_t>(b) << bits);
        bits += 8;
        while (bits >= 6) {
            out.push_back(kAlpha[acc & 0x3Fu]);
            acc >>= 6;
            bits -= 6;
        }
    }
    if (bits > 0) {
        out.push_back(kAlpha[acc & 0x3Fu]);
    }
    return out;
}

void run() {
    using namespace SecondarySlideshow;
    unsigned checks = 0;
    auto check = [&](bool ok, const char* msg) {
        if (!ok) {
            throw std::runtime_error(msg);
        }
        ++checks;
    };

    check(ParseOtherMonitorsMode(nullptr) == OtherMonitorsMode::kWindows81,
          "null otherMonitors defaults to windows81");
    check(ParseOtherMonitorsMode(L"windows81") == OtherMonitorsMode::kWindows81,
          "windows81 mode");
    check(ParseOtherMonitorsMode(L"windows81Slideshow") ==
              OtherMonitorsMode::kWindows81Slideshow,
          "windows81Slideshow mode");
    check(ParseOtherMonitorsMode(L"accent") == OtherMonitorsMode::kAccent,
          "accent mode");
    check(ParseOtherMonitorsMode(L"custom") == OtherMonitorsMode::kCustom,
          "custom mode");
    check(ParseOtherMonitorsMode(L"slideshow") ==
              OtherMonitorsMode::kSlideshowAlways,
          "slideshow always mode");
    check(ParseOtherMonitorsMode(L"windows10") == OtherMonitorsMode::kWindows10,
          "windows10 mode");
    check(ParseOtherMonitorsMode(L"bogus") == OtherMonitorsMode::kWindows10,
          "unknown mode falls back to windows10");
    check(ParseLayoutMode(nullptr) == LayoutMode::kWindows,
          "null layout defaults to windows");
    check(ParseLayoutMode(L"single") == LayoutMode::kSingle,
          "single layout");
    check(ParseLayoutMode(L"windows") == LayoutMode::kWindows,
          "windows layout");

    for (size_t len = 1; len <= 17; ++len) {
        std::vector<BYTE> src(len);
        for (size_t i = 0; i < len; ++i) {
            src[i] = static_cast<BYTE>((i * 53 + 17) & 0xFF);
        }
        const std::wstring enc = encodeBinaryText(src);
        std::vector<BYTE> dec;
        check(DecodeWindowsBinaryText(enc, &dec) && dec == src,
              "DecodeWindowsBinaryText round-trip mismatch");
    }
    {
        std::vector<BYTE> dec;
        check(!DecodeWindowsBinaryText(L"", &dec), "empty BinaryText rejected");
        check(!DecodeWindowsBinaryText(L"AB?D", &dec), "invalid char rejected");
        check(!DecodeWindowsBinaryText(L"A", &dec), "1-char BinaryText rejected");
    }

    check(IsSupportedImageExtension(L"photo.jpg"), "jpg supported");
    check(IsSupportedImageExtension(L"C:\\Pictures\\PIC.JPEG"), "JPEG supported");
    check(IsSupportedImageExtension(L"a/b/c.png"), "png supported");
    check(IsSupportedImageExtension(L"x.bmp"), "bmp supported");
    check(IsSupportedImageExtension(L"x.webp"), "webp supported");
    check(IsSupportedImageExtension(L"x.jxr"), "jxr supported");
    check(!IsSupportedImageExtension(L"notes.txt"), "txt rejected");
    check(!IsSupportedImageExtension(L"clip.mp4"), "mp4 rejected");
    check(!IsSupportedImageExtension(L"C:\\dir.jpg\\noext"), "dir ext ignored");

    {
        const auto folders =
            SplitFolderPaths(L" \"C:\\Pics\" ; ; D:\\Photos\\Sub ;  ");
        check(folders.size() == 2 && folders[0] == L"C:\\Pics" &&
                  folders[1] == L"D:\\Photos\\Sub",
              "SplitFolderPaths failed");
    }

    check(ShouldPlaySlideshow(OtherMonitorsMode::kWindows81Slideshow, false,
                              false, true, true, false, true, true, true),
          "8.1 slideshow plays when lock screen active");
    check(!ShouldPlaySlideshow(OtherMonitorsMode::kWindows81Slideshow, false,
                               false, true, true, false, true, true, false),
          "8.1 slideshow stops on sign-in screen");
    check(ShouldPlaySlideshow(OtherMonitorsMode::kSlideshowAlways, false, false,
                              false, true, false, true, true, false),
          "slideshowAlways plays on sign-in screen");
    check(!ShouldPlaySlideshow(OtherMonitorsMode::kSlideshowAlways, true, true,
                               true, true, true, true, true, true),
          "NoLockScreenSlideshow policy disables slideshow");
    check(!ShouldPlaySlideshow(OtherMonitorsMode::kWindows81Slideshow, false,
                               false, false, true, true, true, true, true),
          "disabled Windows slideshow stops without custom folder");
    check(ShouldPlaySlideshow(OtherMonitorsMode::kWindows81Slideshow, true,
                              false, false, true, true, true, true, true),
          "custom folder overrides disabled Windows slideshow setting");
    check(!ShouldPlaySlideshow(OtherMonitorsMode::kWindows81Slideshow, true,
                               false, true, false, false, true, true, true),
          "battery stops slideshow unless allowOnBattery");
    check(ShouldPlaySlideshow(OtherMonitorsMode::kWindows81Slideshow, true,
                              false, true, false, true, true, true, true),
          "allowOnBattery permits battery slideshow");
    check(!ShouldPlaySlideshow(OtherMonitorsMode::kSlideshowAlways, true, false,
                               true, true, true, false, true, true),
          "display off pauses slideshow");
    check(!ShouldPlaySlideshow(OtherMonitorsMode::kSlideshowAlways, true, false,
                               true, true, true, true, false, true),
          "inactive session pauses slideshow");

    {
        const auto s1 = ComputeSlideSlots(1920, 1080, LayoutMode::kWindows, 5, 0);
        check(s1.size() == 1 && s1[0].left == 0 && s1[0].top == 0 &&
                  s1[0].right == 1920 && s1[0].bottom == 1080,
              "S1 full-screen slot");
        const auto s2 = ComputeSlideSlots(1920, 1080, LayoutMode::kWindows, 5, 1);
        check(s2.size() == 2 && s2[1].left - s2[0].right == 10,
              "S2 landscape 10 px gutter");
        const auto s3 = ComputeSlideSlots(1920, 1080, LayoutMode::kWindows, 5, 2);
        check(s3.size() == 3 && s3[1].left - s3[0].right == 10 &&
                  s3[2].top - s3[1].bottom == 10,
              "S3 landscape 3-slot 10 px gutters");
        const auto s2p = ComputeSlideSlots(1080, 1920, LayoutMode::kWindows, 5, 1);
        check(s2p.size() == 2 && s2p[1].top - s2p[0].bottom == 10,
              "S2 portrait vertical split 10 px gutter");
        const auto sSingle =
            ComputeSlideSlots(1920, 1080, LayoutMode::kSingle, 5, 2);
        check(sSingle.size() == 1, "Single layout forces 1 slot");
        const auto sOneImg =
            ComputeSlideSlots(1920, 1080, LayoutMode::kWindows, 1, 2);
        check(sOneImg.size() == 1, "1 image forces 1 slot");
        for (const auto& s : s3) {
            check(s.left >= 0 && s.left < s.right && s.right <= 1920 &&
                      s.top >= 0 && s.top < s.bottom && s.bottom <= 1080,
                  "S3 bounds within viewport");
        }
    }

    {
        const auto wide = ComputeAspectFillCrop(1920, 1080, 1000, 1000);
        check(wide.x == 420 && wide.y == 0 && wide.w == 1080 && wide.h == 1080,
              "wide aspect-fill crop");
        const auto tall = ComputeAspectFillCrop(1000, 2000, 1000, 1000);
        check(tall.x == 0 && tall.y == 500 && tall.w == 1000 && tall.h == 1000,
              "tall aspect-fill crop");
        const auto same = ComputeAspectFillCrop(1280, 720, 1920, 1080);
        check(same.x == 0 && same.y == 0 && same.w == 1280 && same.h == 720,
              "equal aspect crop");
        check(ClampTransitionIntervalMs(0) == 15000 &&
                  ClampTransitionIntervalMs(1000) == 3000 &&
                  ClampTransitionIntervalMs(25000) == 25000 &&
                  ClampTransitionIntervalMs(999999) == 300000,
              "ClampTransitionIntervalMs");
    }

    {
        check(ParseOtherMonitorsMode(L"duplicateLogonUi") ==
                      OtherMonitorsMode::kDuplicateLogonUi &&
                  ParseOtherMonitorsMode(L"duplicateLockApp") ==
                      OtherMonitorsMode::kDuplicateLockApp &&
                  ParseOtherMonitorsMode(L"duplicateBoth") ==
                      OtherMonitorsMode::kDuplicateBoth,
              "ParseOtherMonitorsMode duplicate modes");
        check(!IsDuplicateMode(OtherMonitorsMode::kWindows81) &&
                  IsDuplicateMode(OtherMonitorsMode::kDuplicateLogonUi) &&
                  IsDuplicateMode(OtherMonitorsMode::kDuplicateLockApp) &&
                  IsDuplicateMode(OtherMonitorsMode::kDuplicateBoth),
              "IsDuplicateMode");
        check(WantsDuplicateLogonUi(OtherMonitorsMode::kDuplicateLogonUi) &&
                  WantsDuplicateLogonUi(OtherMonitorsMode::kDuplicateBoth) &&
                  !WantsDuplicateLogonUi(OtherMonitorsMode::kDuplicateLockApp),
              "WantsDuplicateLogonUi");
        check(WantsDuplicateLockApp(OtherMonitorsMode::kDuplicateLockApp) &&
                  WantsDuplicateLockApp(OtherMonitorsMode::kDuplicateBoth) &&
                  !WantsDuplicateLockApp(OtherMonitorsMode::kDuplicateLogonUi),
              "WantsDuplicateLockApp");

        const RECT sameRatio = ComputeMirrorDestRect(1920, 1080, 3840, 2160);
        check(sameRatio.left == 0 && sameRatio.top == 0 &&
                  sameRatio.right == 1920 && sameRatio.bottom == 1080,
              "ComputeMirrorDestRect same aspect");
        const RECT widerSrc = ComputeMirrorDestRect(1080, 1920, 1920, 1080);
        check(widerSrc.left == 0 && widerSrc.right == 1080 &&
                  widerSrc.top > 0 && widerSrc.bottom < 1920 &&
                  (widerSrc.bottom - widerSrc.top) == 608,
              "ComputeMirrorDestRect wider source letterbox");
        const RECT tallerSrc = ComputeMirrorDestRect(1920, 1080, 1080, 1920);
        check(tallerSrc.top == 0 && tallerSrc.bottom == 1080 &&
                  tallerSrc.left > 0 && tallerSrc.right < 1920 &&
                  (tallerSrc.right - tallerSrc.left) == 608,
              "ComputeMirrorDestRect taller source pillarbox");

        check(IsLockAppWindowCandidate(L"LockAppHostFrameWindow", L"LogonUI.exe") &&
                  IsLockAppWindowCandidate(L"Windows.UI.Core.CoreWindow", L"LockApp.exe") &&
                  !IsLockAppWindowCandidate(L"Windows.UI.Core.CoreWindow", L"LogonUI.exe"),
              "IsLockAppWindowCandidate");
        check(IsLogonUiWindowCandidate(L"Windows.UI.Core.CoreWindow", 100, 100) &&
                  !IsLogonUiWindowCandidate(L"Windows.UI.Core.CoreWindow", 200, 100) &&
                  !IsLogonUiWindowCandidate(L"Static", 100, 100),
              "IsLogonUiWindowCandidate");
    }

    std::printf("SecondarySlideshow logic: %u checks passed.\n", checks);
}
}

namespace LockScreen1511Test {
void run() {
    using namespace LockScreen1511;
    unsigned checks = 0;
    auto check = [&](bool ok, const char* msg) {
        if (!ok) {
            throw std::runtime_error(msg);
        }
        ++checks;
    };

    check(ParseCurtainMode(nullptr) == CurtainMode::kOff &&
              ParseCurtainMode(L"windows") == CurtainMode::kOff &&
              ParseCurtainMode(L"bogus") == CurtainMode::kOff,
          "null/windows/unknown curtain defaults to kOff");
    check(ParseCurtainMode(L"dimmed") == CurtainMode::kDimmed &&
              ParseCurtainMode(L"DIMMED") == CurtainMode::kDimmed,
          "dimmed curtain mode");
    check(ParseCurtainMode(L"undimmed") == CurtainMode::kUndimmed &&
              ParseCurtainMode(L"Undimmed") == CurtainMode::kUndimmed,
          "undimmed curtain mode");
    check(CurtainDimOpacity(CurtainMode::kDimmed) == 0.2 &&
              CurtainDimOpacity(CurtainMode::kUndimmed) == 0.0,
          "CurtainDimOpacity dimmed=0.2 undimmed=0.0");
    check(!ShouldApplySlidingCurtain(CurtainMode::kOff, false) &&
              ShouldApplySlidingCurtain(CurtainMode::kDimmed, false) &&
              ShouldApplySlidingCurtain(CurtainMode::kUndimmed, false) &&
              !ShouldApplySlidingCurtain(CurtainMode::kDimmed, true) &&
              !ShouldApplySlidingCurtain(CurtainMode::kUndimmed, true),
          "ShouldApplySlidingCurtain");

    check(ParseSignInBgMode(nullptr) == SignInBgMode::kWindows &&
              ParseSignInBgMode(L"windows") == SignInBgMode::kWindows &&
              ParseSignInBgMode(L"bogus") == SignInBgMode::kWindows,
          "null/windows/unknown signInBackground defaults to kWindows");
    check(ParseSignInBgMode(L"accent") == SignInBgMode::kAccent &&
              ParseSignInBgMode(L"image") == SignInBgMode::kImage &&
              ParseSignInBgMode(L"customColor") == SignInBgMode::kCustomColor,
          "accent/image/customColor signInBackground");

    check(ParseSwipeFadeMode(nullptr) == SwipeFadeMode::kWindows &&
              ParseSwipeFadeMode(L"windows") == SwipeFadeMode::kWindows &&
              ParseSwipeFadeMode(L"none") == SwipeFadeMode::kNone &&
              ParseSwipeFadeMode(L"NONE") == SwipeFadeMode::kNone,
          "ParseSwipeFadeMode");

    COLORREF c = 0;
    check(ParseHexRgb(L"#005A9E", &c) && c == RGB(0x00, 0x5A, 0x9E),
          "ParseHexRgb #005A9E");
    check(ParseHexRgb(L" 123456 ", &c) && c == RGB(0x12, 0x34, 0x56),
          "ParseHexRgb without #");
    check(!ParseHexRgb(L"#12345", &c) && !ParseHexRgb(L"#12345G", &c) &&
              !ParseHexRgb(nullptr, &c),
          "ParseHexRgb invalid rejected");

    check(ShouldDisableSwipeFadeOut(SwipeFadeMode::kNone) &&
              !ShouldDisableSwipeFadeOut(SwipeFadeMode::kWindows),
          "ShouldDisableSwipeFadeOut");
    check(ShouldClampSwipeOpacity(SwipeFadeMode::kNone, 0.5) &&
              !ShouldClampSwipeOpacity(SwipeFadeMode::kNone, 1.0) &&
              !ShouldClampSwipeOpacity(SwipeFadeMode::kWindows, 0.5),
          "ShouldClampSwipeOpacity");

    check(ShouldApplySignInBackground(SignInBgMode::kAccent, false) &&
              ShouldApplySignInBackground(SignInBgMode::kImage, false) &&
              ShouldApplySignInBackground(SignInBgMode::kCustomColor, false),
          "signInBg applies normally");
    check(!ShouldApplySignInBackground(SignInBgMode::kAccent, true),
          "High Contrast suppresses signInBg");
    check(!ShouldApplySignInBackground(SignInBgMode::kWindows, false),
          "kWindows skips signInBg");

    check(!HasAnyLockScreen1511Feature(CurtainMode::kOff,
                                       SignInBgMode::kWindows,
                                       SwipeFadeMode::kWindows),
          "HasAnyLockScreen1511Feature false when all off");
    check(HasAnyLockScreen1511Feature(CurtainMode::kDimmed,
                                      SignInBgMode::kWindows,
                                      SwipeFadeMode::kWindows) &&
              HasAnyLockScreen1511Feature(CurtainMode::kOff,
                                          SignInBgMode::kAccent,
                                          SwipeFadeMode::kWindows) &&
              HasAnyLockScreen1511Feature(CurtainMode::kOff,
                                          SignInBgMode::kWindows,
                                          SwipeFadeMode::kNone),
          "HasAnyLockScreen1511Feature independent toggles");

    check(ShouldShowSignInLayer(false, false), "visible outside LockLayout");
    check(!ShouldShowSignInLayer(true, false),
          "hidden inside LockLayout without curtain");
    check(ShouldShowSignInLayer(true, true),
          "visible inside LockLayout behind opaque curtain");

    std::printf("LockScreen1511 logic: %u checks passed.\n", checks);
}
}

namespace LockAppElementsTest {
void run() {
    using namespace LockAppElements;
    unsigned checks = 0;
    auto check = [&](bool ok, const char* msg) {
        if (!ok) {
            throw std::runtime_error(msg);
        }
        ++checks;
    };

    check(ParseStyleSetting(nullptr) == StyleSetting::kAuto &&
              ParseStyleSetting(L"auto") == StyleSetting::kAuto &&
              ParseStyleSetting(L"windows10") == StyleSetting::kWindows10 &&
              ParseStyleSetting(L"WINDOWS11") == StyleSetting::kWindows11 &&
              ParseStyleSetting(L"bogus") == StyleSetting::kAuto,
          "ParseStyleSetting");

    check(ResolveElementStyle(StyleSetting::kWindows10, false, true) ==
                  ResolvedStyle::kWindows10 &&
              ResolveElementStyle(StyleSetting::kWindows11, true, false) ==
                  ResolvedStyle::kWindows11 &&
              ResolveElementStyle(StyleSetting::kAuto, true, true) ==
                  ResolvedStyle::kWindows10 &&
              ResolveElementStyle(StyleSetting::kAuto, false, false) ==
                  ResolvedStyle::kWindows10 &&
              ResolveElementStyle(StyleSetting::kAuto, false, true) ==
                  ResolvedStyle::kWindows11,
          "ResolveElementStyle matrix");

    const auto w10Sm = Win10MetricsForWidth(400.0);
    const auto w10Md = Win10MetricsForWidth(1024.0);
    const auto w10Lg = Win10MetricsForWidth(1920.0);
    const auto w10Xl = Win10MetricsForWidth(1921.0);
    const auto w10Uhd = Win10MetricsForWidth(3840.0);
    check(w10Sm.marginH == 24.0 && w10Sm.detailTopMargin == 32.0 &&
              w10Sm.detailFontSize == 15.0 && w10Sm.alarmSize == 16.0 &&
              w10Sm.mediaBottomMargin == 66.0,
          "Win10MetricsForWidth <601");
    check(w10Md.marginH == 24.0 && w10Md.detailTopMargin == 40.0 &&
              w10Md.detailFontSize == 20.0 && w10Md.alarmSize == 16.0 &&
              w10Md.mediaBottomMargin == 66.0,
          "Win10MetricsForWidth 601..1366");
    check(w10Lg.marginH == 36.0 && w10Lg.detailTopMargin == 40.0 &&
              !w10Lg.detailSemiLight && w10Lg.alarmMarginTop == 48.0 &&
              w10Lg.mediaBottomMargin == 98.0,
          "Win10MetricsForWidth 1920 stays in layout3");
    check(w10Xl.marginH == 72.0 && w10Xl.detailTopMargin == 96.0 &&
              w10Xl.detailSemiLight && w10Xl.alarmMarginTop == 60.0 &&
              w10Xl.mediaBottomMargin == 172.0 &&
              w10Uhd.alarmMarginTop == 60.0,
          "Win10MetricsForWidth >=1921 layout4");

    const auto w11Sm = Win11MetricsForWidth(500.0);
    const auto w11Md = Win11MetricsForWidth(1024.0);
    const auto w11Lg = Win11MetricsForWidth(1600.0);
    const auto w11Xl = Win11MetricsForWidth(1920.0);
    check(w11Sm.detailMargin == 24.0 && w11Sm.alarmMarginTop == 22.0,
          "Win11MetricsForWidth <601");
    check(w11Md.detailMargin == 32.0 && w11Md.alarmMarginTop == 28.0,
          "Win11MetricsForWidth 601..1365");
    check(w11Lg.detailMargin == 32.0 && w11Lg.alarmSize == 24.0 &&
              w11Lg.alarmMarginLeft == 10.0 && w11Lg.alarmMarginTop == 34.0,
          "Win11MetricsForWidth 1366..1919");
    check(w11Xl.detailMargin == 48.0 && w11Xl.detailFontSize == 20.0 &&
              w11Xl.alarmMarginLeft == 12.0 && w11Xl.alarmMarginTop == 38.0,
          "Win11MetricsForWidth >=1920");

    std::printf("LockAppElements logic: %u checks passed.\n", checks);
}
}

namespace LockAppBridge {
#include "logonui-lockapp-logic-excerpt.inc"
}

namespace LockAppBridgeTest {
void run() {
    using namespace LockAppBridge;
    unsigned checks = 0;
    auto check = [&](bool ok, const char* msg) {
        if (!ok) {
            throw std::runtime_error(msg);
        }
        ++checks;
    };

    check(ParseWallpaperRenderer(nullptr) == WallpaperRenderer::kAuto,
          "null renderer defaults to auto");
    check(ParseWallpaperRenderer(L"") == WallpaperRenderer::kAuto,
          "empty renderer defaults to auto");
    check(ParseWallpaperRenderer(L"unknown") == WallpaperRenderer::kAuto,
          "unknown renderer defaults to auto");
    check(ParseWallpaperRenderer(L"LogonUI") == WallpaperRenderer::kLogonUi,
          "case-insensitive logonui renderer");
    check(ParseWallpaperRenderer(L"LockApp") == WallpaperRenderer::kLockApp,
          "case-insensitive lockapp renderer");
    check(wcscmp(WallpaperRendererName(WallpaperRenderer::kAuto), L"auto") == 0 &&
              wcscmp(WallpaperRendererName(WallpaperRenderer::kLogonUi), L"logonui") == 0 &&
              wcscmp(WallpaperRendererName(WallpaperRenderer::kLockApp), L"lockapp") == 0,
          "WallpaperRendererName");

    // ResolveWallpaperRenderer decision matrix (D6)
    {
        const auto noVid = ResolveWallpaperRenderer(
            WallpaperRenderer::kAuto, false, true, false, false);
        check(!noVid.logonUiPlaysVideo && !noVid.lockAppPlaysVideo &&
                  !noVid.lockAppClearsPasswordImage &&
                  !noVid.logonUiPausesWhenLockScreenActive,
              "kAuto without video leaves both hosts alone");

        const auto logonStaticPw = ResolveWallpaperRenderer(
            WallpaperRenderer::kLogonUi, false, true, false, false);
        check(!logonStaticPw.logonUiPlaysVideo &&
                  !logonStaticPw.lockAppPlaysVideo &&
                  logonStaticPw.lockAppClearsPasswordImage &&
                  !logonStaticPw.logonUiPausesWhenLockScreenActive,
              "kLogonUi clears LockApp password wallpaper globally even without video");

        const auto logonStaticSoft = ResolveWallpaperRenderer(
            WallpaperRenderer::kLogonUi, false, false, false, false);
        check(!logonStaticSoft.lockAppClearsPasswordImage &&
                  !logonStaticSoft.logonUiPlaysVideo,
              "kLogonUi without video leaves Modern Standby soft lock untouched");

        const auto lockAppStatic = ResolveWallpaperRenderer(
            WallpaperRenderer::kLockApp, false, true, false, false);
        check(!lockAppStatic.logonUiPlaysVideo &&
                  !lockAppStatic.lockAppPlaysVideo &&
                  !lockAppStatic.lockAppClearsPasswordImage &&
                  !lockAppStatic.logonUiPausesWhenLockScreenActive,
              "kLockApp without video keeps LockApp rendering without pausing absent video");

        const auto autoUseLogonUi = ResolveWallpaperRenderer(
            WallpaperRenderer::kAuto, true, true, true, false);
        check(autoUseLogonUi.logonUiPlaysVideo &&
                  !autoUseLogonUi.logonUiPausesWhenLockScreenActive &&
                  !autoUseLogonUi.lockAppPlaysVideo &&
                  !autoUseLogonUi.lockAppClearsPasswordImage,
              "auto + useLogonUi keeps video in LogonUI only");

        const auto autoPwHealthy = ResolveWallpaperRenderer(
            WallpaperRenderer::kAuto, false, true, true, false);
        check(autoPwHealthy.logonUiPlaysVideo &&
                  autoPwHealthy.logonUiPausesWhenLockScreenActive &&
                  autoPwHealthy.lockAppPlaysVideo &&
                  !autoPwHealthy.lockAppClearsPasswordImage,
              "auto password lock plays in LockApp and pauses LogonUI");

        const auto autoPwDenied = ResolveWallpaperRenderer(
            WallpaperRenderer::kAuto, false, true, true, true);
        check(autoPwDenied.logonUiPlaysVideo &&
                  !autoPwDenied.logonUiPausesWhenLockScreenActive &&
                  !autoPwDenied.lockAppPlaysVideo &&
                  autoPwDenied.lockAppClearsPasswordImage,
              "auto AppContainer fallback clears password image and unpauses LogonUI");

        const auto autoSoftDenied = ResolveWallpaperRenderer(
            WallpaperRenderer::kAuto, false, false, true, true);
        check(!autoSoftDenied.lockAppPlaysVideo &&
                  !autoSoftDenied.lockAppClearsPasswordImage,
              "soft lock AppContainer fallback never clears NoPassword layers");

        const auto logonPw = ResolveWallpaperRenderer(
            WallpaperRenderer::kLogonUi, false, true, true, false);
        check(logonPw.logonUiPlaysVideo &&
                  !logonPw.logonUiPausesWhenLockScreenActive &&
                  !logonPw.lockAppPlaysVideo &&
                  logonPw.lockAppClearsPasswordImage,
              "renderer=logonui clears password image in LockApp");

        const auto logonSoft = ResolveWallpaperRenderer(
            WallpaperRenderer::kLogonUi, false, false, true, false);
        check(!logonSoft.logonUiPausesWhenLockScreenActive &&
                  logonSoft.lockAppPlaysVideo &&
                  !logonSoft.lockAppClearsPasswordImage,
              "renderer=logonui still renders soft-lock video in LockApp");

        const auto lockAppMode = ResolveWallpaperRenderer(
            WallpaperRenderer::kLockApp, false, true, true, false);
        check(lockAppMode.logonUiPausesWhenLockScreenActive &&
                  lockAppMode.lockAppPlaysVideo &&
                  !lockAppMode.lockAppClearsPasswordImage,
              "renderer=lockapp owns playback when active");
    }

    check(!ShouldLogonUiPauseVideoForLockApp(WallpaperRenderer::kAuto, false, false),
          "LogonUI never pauses when lock screen is inactive");
    check(!ShouldLogonUiPauseVideoForLockApp(WallpaperRenderer::kAuto, true, true),
          "LogonUI never pauses when useLogonUi is enabled");
    check(!ShouldLogonUiPauseVideoForLockApp(WallpaperRenderer::kLogonUi, false, true),
          "LogonUI never pauses when renderer=logonui");
    check(!ShouldLogonUiPauseVideoForLockApp(WallpaperRenderer::kAuto, false, true, true),
          "LogonUI never pauses under auto when LockApp hit ACL fallback");
    check(ShouldLogonUiPauseVideoForLockApp(WallpaperRenderer::kAuto, false, true, false),
          "LogonUI pauses while healthy LockApp renders active lock screen");

    // Snapshot binary validation, corruption checks, and atomic file round-trip
    {
        SnapshotRecord rec{};
        ZeroSnapshotRecord(&rec);
        rec.capturedTickMs = 50000;
        rec.flags = kSnapshotIsPasswordLock | kSnapshotHasAlarm |
                    kSnapshotHasWeather | kSnapshotVideoDenied;
        CopyBoundedText(rec.alarmGlyph, L"\uE823");
        CopyBoundedText(rec.alarmText, L"7:00 AM");
        CopyBoundedText(rec.detail1, L"Next meeting at 9:00");
        CopyBoundedText(rec.weatherLocation, L"Seattle");
        CopyBoundedText(rec.weatherTemp, L"58\x00B0" L"F");
        CopyBoundedText(rec.weatherCondition, L"Cloudy");
        CopyBoundedText(rec.spotlightTitle, L"Alpine Lake");
        CopyBoundedText(rec.spotlightCaption, L"\x00A9 Nature Photo");
        FinalizeSnapshot(&rec);

        check(ValidateSnapshot(rec, sizeof(rec)), "valid snapshot accepted");
        check(!ValidateSnapshot(rec, sizeof(rec) - 1),
              "truncated snapshot size rejected");

        auto corruptChecksum = rec;
        corruptChecksum.flags ^= kSnapshotHasMedia;
        check(!ValidateSnapshot(corruptChecksum, sizeof(corruptChecksum)),
              "checksum detects modified flags");

        auto corruptVersion = rec;
        corruptVersion.version = 99;
        FinalizeSnapshot(&corruptVersion);
        corruptVersion.version = 99;
        check(!ValidateSnapshot(corruptVersion, sizeof(corruptVersion)),
              "unsupported snapshot version rejected");

        auto noNull = rec;
        std::fill(std::begin(noNull.alarmText), std::end(noNull.alarmText), L'X');
        noNull.checksum = ComputeSnapshotChecksum(noNull);
        check(!ValidateSnapshot(noNull, sizeof(noNull)),
              "unterminated string rejected even with matching checksum");

        check(IsSnapshotVideoDeniedRecently(rec, 60000),
              "recent denied flag honored");
        check(!IsSnapshotVideoDeniedRecently(rec, 50000 + 20ull * 60ull * 1000ull),
              "expired denied flag ignored");
        check(!IsSnapshotVideoDeniedRecently(rec, 40000),
              "future-tick denied flag rejected");

        wchar_t tempBase[MAX_PATH] = {};
        check(GetTempPathW(ARRAYSIZE(tempBase), tempBase) > 0, "GetTempPathW");
        const std::wstring dir =
            std::wstring(tempBase) + L"lt-snap-test-" +
            std::to_wstring(GetCurrentProcessId());
        DWORD err = 0;
        check(WriteSnapshotFile(dir.c_str(), rec, &err),
              "WriteSnapshotFile succeeded");
        SnapshotRecord loaded{};
        check(ReadSnapshotFile(dir.c_str(), &loaded),
              "ReadSnapshotFile succeeded");
        check(wcscmp(loaded.alarmText, L"7:00 AM") == 0 &&
                  wcscmp(loaded.detail1, L"Next meeting at 9:00") == 0 &&
                  wcscmp(loaded.weatherLocation, L"Seattle") == 0 &&
                  wcscmp(loaded.spotlightTitle, L"Alpine Lake") == 0,
              "snapshot text round-trip preserved");
        const std::wstring snapFile = JoinSnapshotPath(dir.c_str(), kSnapshotFileName);
        const std::wstring tmpFile = JoinSnapshotPath(dir.c_str(), kSnapshotTempFileName);
        check(GetFileAttributesW(tmpFile.c_str()) == INVALID_FILE_ATTRIBUTES,
              "temp snapshot file cleaned after atomic rename");
        DeleteFileW(snapFile.c_str());
        RemoveDirectoryW(dir.c_str());
    }

    // CreativeJson Spotlight parser
    {
        std::wstring title, caption;
        const std::wstring spotlightJson =
            LR"({"ad":{"items":[{"properties":{"title_text":{"tx":"  Mount Rainier  "},"copyright_text":{"tx":"\u00A9 National Park \"Photo\"\nLine2"}}}]}})";
        check(ParseCreativeJsonText(spotlightJson, &title, &caption),
              "nested CreativeJson parsed");
        check(title == L"Mount Rainier", "nested Spotlight title trimmed");
        check(caption == L"\x00A9 National Park \"Photo\" Line2",
              "Spotlight caption unescaped \\uXXXX, quote, and newline");

        const std::wstring flatJson =
            LR"({"title":"Ocean Mist","description":"Pacific Coast"})";
        check(ParseCreativeJsonText(flatJson, &title, &caption) &&
                  title == L"Ocean Mist" && caption == L"Pacific Coast",
              "flat title/description parsed");

        const std::wstring dupJson =
            LR"({"title":"Same","caption":"Same"})";
        check(ParseCreativeJsonText(dupJson, &title, &caption) &&
                  title == L"Same" && caption.empty(),
              "duplicate caption suppressed");

        check(!ParseCreativeJsonText(L"{invalid", &title, &caption),
              "malformed CreativeJson rejected");
    }

    std::printf("LockAppBridge logic: %u checks passed.\n", checks);
}
}

namespace LockScreenVideoLogic {
#include "logonui-video-logic-excerpt.inc"
}

namespace LockScreenVideoLogicTest {
void run() {
    using namespace LockScreenVideoLogic;
    unsigned checks = 0;
    auto check = [&](bool ok, const char* msg) {
        if (!ok) {
            throw std::runtime_error(msg);
        }
        ++checks;
    };

    check(ParseVideoFolderOrder(nullptr) == VideoFolderOrder::Random &&
              ParseVideoFolderOrder(L"") == VideoFolderOrder::Random &&
              ParseVideoFolderOrder(L"random") == VideoFolderOrder::Random &&
              ParseVideoFolderOrder(L"Sequential") == VideoFolderOrder::Sequential &&
              ParseVideoFolderOrder(L"FIXED") == VideoFolderOrder::Fixed &&
              ParseVideoFolderOrder(L"unknown") == VideoFolderOrder::Random,
          "ParseVideoFolderOrder");

    check(IsSupportedLiveWallpaperExtension(L"C:\\Videos\\loop.mp4") &&
              IsSupportedLiveWallpaperExtension(L"C:\\Videos\\LOOP.MP4") &&
              IsSupportedLiveWallpaperExtension(L"C:\\Videos\\a.M4V") &&
              IsSupportedLiveWallpaperExtension(L"C:\\Videos\\a.mov") &&
              IsSupportedLiveWallpaperExtension(L"C:\\Videos\\a.wmv") &&
              IsSupportedLiveWallpaperExtension(L"C:\\Videos\\a.avi") &&
              IsSupportedLiveWallpaperExtension(L"C:\\Videos\\a.mkv") &&
              IsSupportedLiveWallpaperExtension(L"C:\\Videos\\a.webm") &&
              IsSupportedLiveWallpaperExtension(L"C:\\Videos\\anim.gif") &&
              IsSupportedLiveWallpaperExtension(L"C:\\Videos\\ANIM.GIF"),
          "IsSupportedLiveWallpaperExtension accepts videos and GIF");
    check(!IsSupportedLiveWallpaperExtension(L"") &&
              !IsSupportedLiveWallpaperExtension(L"C:\\dir.mp4\\file") &&
              !IsSupportedLiveWallpaperExtension(L"C:\\Videos\\pic.png") &&
              !IsSupportedLiveWallpaperExtension(L"C:\\Videos\\pic.jpg"),
          "IsSupportedLiveWallpaperExtension rejects unsupported/no ext");

    check(IsGifExtension(L"anim.gif") && IsGifExtension(L"ANIM.GiF") &&
              !IsGifExtension(L"loop.mp4") &&
              !IsGifExtension(L"C:\\dir.gif\\video") &&
              !IsGifExtension(L"loop.gif.bak"),
          "IsGifExtension");

    const std::vector<std::wstring> files = {L"a.mp4", L"b.gif", L"c.webm"};
    check(SelectMediaFromList({}, VideoFolderOrder::Random, 42).empty() &&
              SelectMediaFromList({L"only.mp4"}, VideoFolderOrder::Random, 9) ==
                  L"only.mp4" &&
              SelectMediaFromList(files, VideoFolderOrder::Fixed, 99) == L"a.mp4",
          "SelectMediaFromList empty/single/fixed");
    check(SelectMediaFromList(files, VideoFolderOrder::Sequential, 0) == L"a.mp4" &&
              SelectMediaFromList(files, VideoFolderOrder::Sequential, 1) == L"b.gif" &&
              SelectMediaFromList(files, VideoFolderOrder::Sequential, 2) == L"c.webm" &&
              SelectMediaFromList(files, VideoFolderOrder::Sequential, 3) == L"a.mp4",
          "SelectMediaFromList sequential");
    const std::wstring r0 = SelectMediaFromList(files, VideoFolderOrder::Random, 17);
    const std::wstring r1 = SelectMediaFromList(files, VideoFolderOrder::Random, 17);
    check(r0 == r1 && (r0 == L"a.mp4" || r0 == L"b.gif" || r0 == L"c.webm"),
          "SelectMediaFromList random deterministic within bounds");

    UINT cropBottom = 1088;
    ApplyNativePaddedHeightFallback(1920, 1088, 1920, 1080, false, &cropBottom);
    check(cropBottom == 1080,
          "ApplyNativePaddedHeightFallback trims padded 1088->1080");
    UINT keepAperture = 1088;
    ApplyNativePaddedHeightFallback(1920, 1088, 1920, 1080, true, &keepAperture);
    check(keepAperture == 1088,
          "ApplyNativePaddedHeightFallback respects explicit aperture");
    UINT widthMismatch = 1088;
    ApplyNativePaddedHeightFallback(1920, 1088, 1280, 1080, false, &widthMismatch);
    check(widthMismatch == 1088,
          "ApplyNativePaddedHeightFallback ignores mismatched native width");
    UINT smallerCrop = 1000;
    ApplyNativePaddedHeightFallback(1920, 1088, 1920, 1080, false, &smallerCrop);
    check(smallerCrop == 1000,
          "ApplyNativePaddedHeightFallback does not expand smaller aperture");

    std::printf("LockScreenVideo logic: %u checks passed.\n", checks);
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

    LogonResolve::Image resolveImg{};
    require(LogonResolve::Open(module, &resolveImg), "LogonResolve::Open rejected mapped image");
    DWORD dls = 0, ucvv = 0, abiDs = 0, abiDsf = 0;
    DWORD frameInit = 0, dmInit = 0, cdmInit = 0, bgSet = 0;
    LogonResolve::FindStatusFunctions(resolveImg, &dls, &ucvv, &abiDs, &abiDsf);
    LogonResolve::FindStatusControls(resolveImg, &frameInit, &dmInit, &cdmInit, &bgSet);
    const ULONGLONG ver = LogonResolve::FileVersion(resolveImg);
    const WORD build = static_cast<WORD>((ver >> 16) & 0xFFFF);
    require(dls && LogonResolve::StartsFunction(resolveImg, dls), "missing _DisplayLogonStatus");
    require(ucvv && LogonResolve::StartsFunction(resolveImg, ucvv), "missing _UpdateChildViewVisibility");
    require(abiDs && LogonResolve::StartsFunction(resolveImg, abiDs), "missing __abi_DisplayStatus");
    if (build >= 18362) {
        require(abiDsf && LogonResolve::StartsFunction(resolveImg, abiDsf),
                "missing __abi_DisplayStatusAndForceCredentialPage on 18362+");
    } else {
        require(abiDsf == 0, "unexpected DisplayStatusAndForce on pre-18362 build");
    }
    require(frameInit && LogonResolve::StartsFunction(resolveImg, frameInit), "missing Frame::InitializeComponent");
    require(dmInit && LogonResolve::StartsFunction(resolveImg, dmInit), "missing DisplayMessageUserControl::InitializeComponent");
    require(cdmInit && LogonResolve::StartsFunction(resolveImg, cdmInit), "missing CredentialDisplayMessageUserControl::InitializeComponent");
    require(bgSet && LogonResolve::StartsFunction(resolveImg, bgSet), "missing UserThemeViewModel::BackgroundColor::set");
    const DWORD dsUseLast =
        LogonResolve::FindDefaultSelectorUseLastLoggedOnProvider(resolveImg);
    require(dsUseLast && LogonResolve::StartsFunction(resolveImg, dsUseLast),
            "missing DefaultSelector::__abi_get_UseLastLoggedOnProvider");

    if (expected == 0x494E0) {
        require(dls == 0x249CC && ucvv == 0x2A780 && abiDs == 0x22A34 &&
                    abiDsf == 0 && frameInit == 0x453A0 && dmInit == 0x70C50 &&
                    cdmInit == 0x42CC0 && bgSet == 0x77FD0 &&
                    dsUseLast == 0x73BE8,
                "1809 LogonResolve status/control/selector RVA mismatch");
    } else if (expected == 0x472A0) {
        require(dls == 0x1B6A8 && ucvv == 0x1E950 && abiDs == 0x1A4B8 &&
                    abiDsf == 0x110EFC && frameInit == 0x175E0 &&
                    dmInit == 0x6E850 && cdmInit == 0x69CD0 &&
                    bgSet == 0x75C10 && dsUseLast == 0x70AFC,
                "22H2 LogonResolve status/control/selector RVA mismatch");
    } else if (expected == 0x39D70) {
        require(dls == 0x44B20 && ucvv == 0x45E3C && abiDs == 0x49828 &&
                    abiDsf == 0x144F30 && frameInit == 0xA0980 &&
                    dmInit == 0xAB470 && cdmInit == 0x3C2A0 &&
                    bgSet == 0xA9010 && dsUseLast == 0xA0ED0,
                "26H2 LogonResolve status/control/selector RVA mismatch");
    }
    std::wprintf(L"Status/control/selector resolvers: %ls => dls=0x%lX ucvv=0x%lX abi=0x%lX force=0x%lX frame=0x%lX dm=0x%lX cdm=0x%lX bg=0x%lX sel=0x%lX passed.\n",
                 path, static_cast<unsigned long>(dls), static_cast<unsigned long>(ucvv),
                 static_cast<unsigned long>(abiDs), static_cast<unsigned long>(abiDsf),
                 static_cast<unsigned long>(frameInit), static_cast<unsigned long>(dmInit),
                 static_cast<unsigned long>(cdmInit), static_cast<unsigned long>(bgSet),
                 static_cast<unsigned long>(dsUseLast));
}

int wmain(int argc, wchar_t** argv) {
    try {
        RollbackTest::run();
        UserListIdentityTest::run();
        SystemStripPositionTest::run();
        StatusScreenTest::run();
        BiometricsTest::run();
        XamlStylerTest::run();
        SecondarySlideshowTest::run();
        LockScreen1511Test::run();
        LockAppElementsTest::run();
        LockAppBridgeTest::run();
        LockScreenVideoLogicTest::run();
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
