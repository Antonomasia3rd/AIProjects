// ==WindhawkMod==
// @id              windows-11-lockapp-styler
// @name            Windows 11 Lock Screen Styler - Windows 10 layout
// @description     Fork of Windows 11 Lock Screen Styler tailored for a Windows 10 lock screen layout
// @version         1.0.3
// @author          m417z (forked by Antonomasia3rd)
// @github          https://github.com/m417z
// @include         LockApp.exe
// @architecture    x86-64
// @compilerOptions -lcomctl32 -lole32 -loleaut32 -lruntimeobject -Wl,--export-all-symbols
// ==/WindhawkMod==

// Source code is published under The GNU General Public License v3.0.
//
// For bug reports and feature requests, please open an issue here:
// https://github.com/ramensoftware/windhawk-mods/issues
//
// For pull requests, development takes place here:
// https://github.com/m417z/my-windhawk-mods

// ==WindhawkModReadme==
/*
# Windows 10 lock screen layout

Use windows-10-lockscreen.advanced-settings.json in Advanced > Mod settings.
Or use windows-10-lockscreen.wh.preferences.yaml in the Settings tab's YAML editor.
Disable other XAML stylers targeting LockApp.exe while testing.
The helpers preserve native controls, their commands, and the live location text.
The source is based on the user's Windows 11 Lock Screen Styler fork and the
upstream Notification Center Styler (GPLv3). See README.md for evidence and
the remaining runtime validation steps. This is a test candidate, not a claim
of a verified pixel-perfect match on every Windows build or display scale.
*/
// ==/WindhawkModReadme==

// ==WindhawkModSettings==
/*
- win10Spotlight: false
  $name: Windows 10 Spotlight badges and location
  $description: Use with the included Windows 10 preset. Keeps native links and live photo location.
- syncDismissalFade: false
  $name: Synchronize widget and media dismissal opacity
  $description: Follow the native clock panel opacity on the compositor.
- controlStyles:
  - - target: ""
      $name: Target
    - styles: [""]
      $name: Styles
  $name: Control styles
- styleConstants: [""]
  $name: Style constants
  $description: >-
    Constants which can be defined once and used in multiple styles.

    Each entry contains a style name and value, separated by '=', for example:

    mainColor=#fafad2

    The constant can then be used in style definitions by prepending '$', for
    example:

    Fill=$mainColor

    Background:=<AcrylicBrush TintColor="$mainColor" TintOpacity="0.3" />
- themeResourceVariables: [""]
  $name: Resource variables
  $description: >-
    Use "Key=Value" to override an existing resource with a new value.

    Use "Key@Dark=Value" or "Key@Light=Value" to define theme-aware resources
    that can be referenced with {ThemeResource Key} in styles.
- diagnostics:
  - fileLogging: false
    $name: Enable file logging
    $description: Opt-in file logging for headless diagnostics (e.g. via tools/CollectWindhawkLogs.ps1).
  - fileLogPath: ""
    $name: File log path
    $description: Target .log file path (supports environment variables like %USERPROFILE%).
  - verboseTreeLogging: false
    $name: Verbose visual tree logging
    $description: Log every XAML visual tree add/remove mutation (very noisy; off by default).
  $name: Diagnostics
*/
// ==/WindhawkModSettings==

#include <xamlom.h>

// @include-dep "dependencies/WindhawkCommon/wh_hook_drain.h"
// @include-dep "dependencies/WindhawkCommon/wh_file_log.h"

static wh_common::FileLogger g_fileLogger;

static std::atomic<bool> g_verboseTreeLogging{false};

static void LoadFileLoggerSettings() {
    wh_common::LoadWindhawkFileLoggerSettings(g_fileLogger);
    g_verboseTreeLogging.store(
        Wh_GetIntSetting(L"diagnostics.verboseTreeLogging") != 0,
        std::memory_order_release);
}

#define ModLog(...)                                                    \
    do {                                                               \
        Wh_Log(__VA_ARGS__);                                           \
        if (g_fileLogger.IsEnabled()) {                                \
            g_fileLogger.Logf(__LINE__, __func__, __VA_ARGS__);        \
        }                                                              \
    } while (0)

#include <vector>

#undef GetCurrentTime

#include <winrt/Windows.UI.Xaml.h>

wh_common::HookDrainState g_hookDrain;

struct ThemeTargetStyles {
    PCWSTR target;
    std::vector<PCWSTR> styles;
};

struct Theme {
    std::vector<ThemeTargetStyles> targetStyles;
    std::vector<PCWSTR> styleConstants;
};

// clang-format off


// clang-format on

std::atomic<bool> g_initialized;
thread_local bool g_initializedForThread;

void ApplyCustomizations(InstanceHandle handle,
                         winrt::Windows::UI::Xaml::FrameworkElement element,
                         PCWSTR fallbackClassName);
void CleanupCustomizations(InstanceHandle handle);
void Win10Initialize();
void Win10Uninitialize();
void Win10TrackElement(InstanceHandle, winrt::Windows::UI::Xaml::FrameworkElement);
void Win10RemoveElement(InstanceHandle);

HMODULE GetCurrentModuleHandle() {
    HMODULE module;
    if (!GetModuleHandleEx(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS |
                               GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                           L"", &module)) {
        return nullptr;
    }

    return module;
}

////////////////////////////////////////////////////////////////////////////////
// clang-format off

#pragma region winrt_hpp

#include <Unknwn.h>
#include <winrt/base.h>

// forward declare namespaces we alias
namespace winrt {
    namespace Windows {
        namespace Foundation {}
        namespace UI::Xaml {}
    }
}

// alias some long namespaces for convenience
namespace wf = winrt::Windows::Foundation;
namespace wux = winrt::Windows::UI::Xaml;

#pragma endregion  // winrt_hpp

#pragma region visualtreewatcher_hpp

#include <winrt/Windows.UI.Xaml.h>

class VisualTreeWatcher : public winrt::implements<VisualTreeWatcher, IVisualTreeServiceCallback2, winrt::non_agile>
{
public:
    VisualTreeWatcher(winrt::com_ptr<IUnknown> site);

    VisualTreeWatcher(const VisualTreeWatcher&) = delete;
    VisualTreeWatcher& operator=(const VisualTreeWatcher&) = delete;

    VisualTreeWatcher(VisualTreeWatcher&&) = delete;
    VisualTreeWatcher& operator=(VisualTreeWatcher&&) = delete;

    ~VisualTreeWatcher();

    void JoinAdviseThread();
    void UnadviseVisualTreeChange();

private:
    HRESULT STDMETHODCALLTYPE OnVisualTreeChange(ParentChildRelation relation, VisualElement element, VisualMutationType mutationType) override;
    HRESULT STDMETHODCALLTYPE OnElementStateChanged(InstanceHandle element, VisualElementState elementState, LPCWSTR context) noexcept override;

    wf::IInspectable FromHandle(InstanceHandle handle)
    {
        wf::IInspectable obj;
        winrt::check_hresult(m_XamlDiagnostics->GetIInspectableFromHandle(handle, reinterpret_cast<::IInspectable**>(winrt::put_abi(obj))));
        return obj;
    }

    winrt::com_ptr<IXamlDiagnostics> m_XamlDiagnostics = nullptr;
    std::atomic<HANDLE> m_adviseThread{nullptr};
};

#pragma endregion  // visualtreewatcher_hpp

#pragma region visualtreewatcher_cpp

VisualTreeWatcher::VisualTreeWatcher(winrt::com_ptr<IUnknown> site) :
    m_XamlDiagnostics(site.as<IXamlDiagnostics>())
{
    ModLog(L"Constructing VisualTreeWatcher");
    // winrt::check_hresult(m_XamlDiagnostics.as<IVisualTreeService3>()->AdviseVisualTreeChange(this));

    // Calling AdviseVisualTreeChange from the current thread causes the app to
    // hang in Advising::RunOnUIThread sometimes. Creating a new thread and
    // calling it from there fixes it.
    AddRef();
    HANDLE thread = CreateThread(
        nullptr, 0,
        [](LPVOID lpParam) -> DWORD {
            auto watcher = reinterpret_cast<VisualTreeWatcher*>(lpParam);
            HRESULT hr = S_OK;
            try {
                hr = watcher->m_XamlDiagnostics.as<IVisualTreeService3>()->AdviseVisualTreeChange(watcher);
            } catch (...) {
                hr = winrt::to_hresult();
            }
            if (FAILED(hr)) {
                ModLog(L"Error %08X", hr);
            }
            watcher->Release();
            return 0;
        },
        this, 0, nullptr);
    if (thread) {
        m_adviseThread.store(thread, std::memory_order_release);
    } else {
        Release();
    }
}

VisualTreeWatcher::~VisualTreeWatcher()
{
    ModLog(L"Destructing VisualTreeWatcher");
    JoinAdviseThread();
}

void VisualTreeWatcher::JoinAdviseThread()
{
    HANDLE thread = m_adviseThread.exchange(nullptr, std::memory_order_acq_rel);
    if (!thread) {
        return;
    }
    if (GetThreadId(thread) != GetCurrentThreadId()) {
        g_hookDrain.WaitWorkerOrPin(thread, 5000,
                                    L"AdviseVisualTreeChange thread");
    }
    CloseHandle(thread);
}

void VisualTreeWatcher::UnadviseVisualTreeChange()
{
    ModLog(L"UnadviseVisualTreeChange VisualTreeWatcher");
    winrt::com_ptr<VisualTreeWatcher> self;
    self.copy_from(this);
    JoinAdviseThread();
    try {
        HRESULT hr = m_XamlDiagnostics.as<IVisualTreeService3>()->UnadviseVisualTreeChange(this);
        if (FAILED(hr)) {
            ModLog(L"UnadviseVisualTreeChange failed with error %08X", hr);
        }
    } catch (...) {
        ModLog(L"UnadviseVisualTreeChange threw %08X", winrt::to_hresult());
    }
}

HRESULT VisualTreeWatcher::OnVisualTreeChange(ParentChildRelation, VisualElement element, VisualMutationType mutationType) try
{
    if (g_hookDrain.IsUnloading()) {
        return S_OK;
    }
    const bool verboseTree = g_verboseTreeLogging.load(std::memory_order_acquire);
    if (verboseTree) {
        ModLog(L"========================================");

        if (!g_initializedForThread) {
            ModLog(L"NOTE: Not initialized for thread %u", GetCurrentThreadId());
        }

        switch (mutationType)
        {
        case Add:
            ModLog(L"Mutation type: Add");
            break;

        case Remove:
            ModLog(L"Mutation type: Remove");
            break;

        default:
            ModLog(L"Mutation type: %d", static_cast<int>(mutationType));
            break;
        }

        ModLog(L"Element type: %s", element.Type);
    }

    if (mutationType == Add)
    {
        const auto inspectable = FromHandle(element.Handle);
        auto frameworkElement = inspectable.try_as<wux::FrameworkElement>();
        if (frameworkElement)
        {
            if (verboseTree) {
                ModLog(L"FrameworkElement name: %s", frameworkElement.Name().c_str());
            }
            ApplyCustomizations(element.Handle, frameworkElement, element.Type);
            Win10TrackElement(element.Handle, frameworkElement);
        }
        else if (verboseTree)
        {
            ModLog(L"Skipping non-FrameworkElement");
        }
    }
    else if (mutationType == Remove)
    {
        Win10RemoveElement(element.Handle);
        CleanupCustomizations(element.Handle);
    }

    return S_OK;
}
catch (...)
{
    HRESULT hr = winrt::to_hresult();
    ModLog(L"Error %08X", hr);

    // Returning an error prevents (some?) further messages, always return
    // success.
    // return hr;
    return S_OK;
}

HRESULT VisualTreeWatcher::OnElementStateChanged(InstanceHandle, VisualElementState, LPCWSTR) noexcept
{
    return S_OK;
}

#pragma endregion  // visualtreewatcher_cpp

#pragma region tap_hpp

#include <ocidl.h>
#include <mutex>

std::mutex g_visualTreeWatcherMutex;
winrt::com_ptr<VisualTreeWatcher> g_visualTreeWatcher;
std::atomic<DWORD> g_tapUiThreadId{0};

// {C85D8CC7-5463-40E8-A432-F5916B6427E5}
static constexpr CLSID CLSID_WindhawkTAP = { 0xc85d8cc7, 0x5463, 0x40e8, { 0xa4, 0x32, 0xf5, 0x91, 0x6b, 0x64, 0x27, 0xe5 } };

class WindhawkTAP : public winrt::implements<WindhawkTAP, IObjectWithSite, winrt::non_agile>
{
public:
    HRESULT STDMETHODCALLTYPE SetSite(IUnknown *pUnkSite) override;
    HRESULT STDMETHODCALLTYPE GetSite(REFIID riid, void **ppvSite) noexcept override;

private:
    winrt::com_ptr<IUnknown> site;
    std::atomic<bool> m_releasedSelfModule{false};
};

#pragma endregion  // tap_hpp

#pragma region tap_cpp

HRESULT WindhawkTAP::SetSite(IUnknown *pUnkSite) try
{
    // Only ever 1 VTW at once. Hold a strong reference across
    // UnadviseVisualTreeChange/JoinAdviseThread so the advise thread cannot
    // destroy VisualTreeWatcher on itself.
    winrt::com_ptr<VisualTreeWatcher> oldWatcher;
    {
        std::lock_guard<std::mutex> lock(g_visualTreeWatcherMutex);
        oldWatcher = std::move(g_visualTreeWatcher);
    }
    if (oldWatcher)
    {
        oldWatcher->UnadviseVisualTreeChange();
    }

    site.copy_from(pUnkSite);

    if (site)
    {
        if (!m_releasedSelfModule.exchange(true, std::memory_order_acq_rel))
        {
            // Decrease refcount increased by InitializeXamlDiagnosticsEx.
            FreeLibrary(GetCurrentModuleHandle());
        }

        g_tapUiThreadId.store(GetCurrentThreadId(), std::memory_order_release);
        auto newWatcher = winrt::make_self<VisualTreeWatcher>(site);
        std::lock_guard<std::mutex> lock(g_visualTreeWatcherMutex);
        g_visualTreeWatcher = std::move(newWatcher);
    }

    return S_OK;
}
catch (...)
{
    HRESULT hr = winrt::to_hresult();
    ModLog(L"Error %08X", hr);
    return hr;
}

HRESULT WindhawkTAP::GetSite(REFIID riid, void **ppvSite) noexcept
{
    return site.as(riid, ppvSite);
}

#pragma endregion  // tap_cpp

#pragma region simplefactory_hpp

#include <Unknwn.h>

template<class T>
struct SimpleFactory : winrt::implements<SimpleFactory<T>, IClassFactory, winrt::non_agile>
{
    HRESULT STDMETHODCALLTYPE CreateInstance(IUnknown* pUnkOuter, REFIID riid, void** ppvObject) override try
    {
        if (!pUnkOuter)
        {
            *ppvObject = nullptr;
            return winrt::make<T>().as(riid, ppvObject);
        }
        else
        {
            return CLASS_E_NOAGGREGATION;
        }
    }
    catch (...)
    {
        HRESULT hr = winrt::to_hresult();
        ModLog(L"Error %08X", hr);
        return hr;
    }

    HRESULT STDMETHODCALLTYPE LockServer(BOOL) noexcept override
    {
        return S_OK;
    }
};

#pragma endregion  // simplefactory_hpp

#pragma region module_cpp

#include <combaseapi.h>

#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wdll-attribute-on-redeclaration"

__declspec(dllexport)
_Use_decl_annotations_ STDAPI DllGetClassObject(REFCLSID rclsid, REFIID riid, LPVOID* ppv) try
{
    if (rclsid == CLSID_WindhawkTAP)
    {
        *ppv = nullptr;
        return winrt::make<SimpleFactory<WindhawkTAP>>().as(riid, ppv);
    }
    else
    {
        return CLASS_E_CLASSNOTAVAILABLE;
    }
}
catch (...)
{
    HRESULT hr = winrt::to_hresult();
    ModLog(L"Error %08X", hr);
    return hr;
}

__declspec(dllexport)
_Use_decl_annotations_ STDAPI DllCanUnloadNow(void)
{
    if (winrt::get_module_lock())
    {
        return S_FALSE;
    }
    else
    {
        return S_OK;
    }
}

#pragma clang diagnostic pop

#pragma endregion  // module_cpp

#pragma region api_cpp

using PFN_INITIALIZE_XAML_DIAGNOSTICS_EX = decltype(&InitializeXamlDiagnosticsEx);

HRESULT InjectWindhawkTAP() noexcept
{
    HMODULE module = GetCurrentModuleHandle();
    if (!module)
    {
        return HRESULT_FROM_WIN32(GetLastError());
    }

    WCHAR location[MAX_PATH];
    switch (GetModuleFileName(module, location, ARRAYSIZE(location)))
    {
    case 0:
    case ARRAYSIZE(location):
        return HRESULT_FROM_WIN32(GetLastError());
    }

    const HMODULE wux(LoadLibraryEx(L"Windows.UI.Xaml.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32));
    if (!wux) [[unlikely]]
    {
        return HRESULT_FROM_WIN32(GetLastError());
    }

    const auto ixde = reinterpret_cast<PFN_INITIALIZE_XAML_DIAGNOSTICS_EX>(GetProcAddress(wux, "InitializeXamlDiagnosticsEx"));
    if (!ixde) [[unlikely]]
    {
        DWORD error = GetLastError();
        FreeLibrary(wux);
        return HRESULT_FROM_WIN32(error);
    }

    // I didn't find a better way than trying many connections until one works.
    // Reference:
    // https://github.com/microsoft/microsoft-ui-xaml/blob/d74a0332cf0d5e58f12eddce1070fa7a79b4c2db/src/dxaml/xcp/dxaml/lib/DXamlCore.cpp#L2782
    HRESULT hr;
    for (int i = 0; i < 10000; i++)
    {
        WCHAR connectionName[256];
        swprintf_s(connectionName, ARRAYSIZE(connectionName),
                   L"VisualDiagConnection%d", i + 1);

        hr = ixde(connectionName, GetCurrentProcessId(), L"", location, CLSID_WindhawkTAP, nullptr);
        if (hr != HRESULT_FROM_WIN32(ERROR_NOT_FOUND))
        {
            break;
        }
    }

    FreeLibrary(wux);
    return hr;
}

#pragma endregion  // api_cpp

// clang-format on
////////////////////////////////////////////////////////////////////////////////

#include <list>
#include <mutex>
#include <optional>
#include <sstream>
#include <string>
#include <string_view>
#include <unordered_map>
#include <unordered_set>
#include <variant>
#include <vector>

using namespace std::string_view_literals;

#include <commctrl.h>
#include <roapi.h>
#include <winstring.h>

#include <winrt/Windows.Foundation.Collections.h>
#include <winrt/Windows.Foundation.h>
#include <winrt/Windows.Networking.Connectivity.h>
#include <winrt/Windows.System.h>
#include <winrt/Windows.UI.Text.h>
#include <winrt/Windows.UI.ViewManagement.h>
#include <winrt/Windows.UI.Xaml.Controls.h>
#include <winrt/Windows.UI.Xaml.Markup.h>
#include <winrt/Windows.UI.Xaml.Media.Imaging.h>
#include <winrt/Windows.UI.Xaml.Media.h>
#include <winrt/Windows.UI.Xaml.Shapes.h>
#include <winrt/Windows.UI.Xaml.h>

using namespace winrt::Windows::UI::Xaml;

// Target is always LockApp.exe (Windows.UI.Core.CoreWindow).

// https://stackoverflow.com/a/51274008
template <auto fn>
struct deleter_from_fn {
    template <typename T>
    constexpr void operator()(T* arg) const {
        fn(arg);
    }
};
using string_setting_unique_ptr =
    std::unique_ptr<const WCHAR[], deleter_from_fn<Wh_FreeStringSetting>>;

using PropertyKeyValue =
    std::pair<DependencyProperty, winrt::Windows::Foundation::IInspectable>;

using PropertyValuesUnresolved =
    std::vector<std::pair<std::wstring, std::wstring>>;
using PropertyValues = std::vector<PropertyKeyValue>;
using PropertyValuesMaybeUnresolved =
    std::variant<PropertyValuesUnresolved, PropertyValues>;

struct ElementMatcher {
    std::wstring type;
    std::wstring name;
    std::optional<std::wstring> visualStateGroupName;
    int oneBasedIndex = 0;
    PropertyValuesMaybeUnresolved propertyValues;
};

struct StyleRule {
    std::wstring name;
    std::wstring visualState;
    std::wstring value;
    bool isXamlValue = false;
};

using PropertyOverridesUnresolved = std::vector<StyleRule>;

struct XamlBlurBrushParams {
    float blurAmount;
    winrt::Windows::UI::Color tint;
    std::optional<uint8_t> tintOpacity;
    std::wstring tintThemeResourceKey;  // Empty if not from ThemeResource
};

using PropertyOverrideValue =
    std::variant<winrt::Windows::Foundation::IInspectable, XamlBlurBrushParams>;

// Property -> visual state -> value.
using PropertyOverrides =
    std::unordered_map<DependencyProperty,
                       std::unordered_map<std::wstring, PropertyOverrideValue>>;

using PropertyOverridesMaybeUnresolved =
    std::variant<PropertyOverridesUnresolved, PropertyOverrides>;

struct ElementCustomizationRules {
    ElementMatcher elementMatcher;
    std::vector<ElementMatcher> parentElementMatchers;
    PropertyOverridesMaybeUnresolved propertyOverrides;
};

thread_local std::vector<ElementCustomizationRules>
    g_elementsCustomizationRules;

struct ElementPropertyCustomizationState {
    std::optional<winrt::Windows::Foundation::IInspectable> originalValue;
    std::optional<PropertyOverrideValue> customValue;
    int64_t propertyChangedToken = 0;
};

struct ElementCustomizationStateForVisualStateGroup {
    std::unordered_map<DependencyProperty, ElementPropertyCustomizationState>
        propertyCustomizationStates;
    winrt::event_token visualStateGroupCurrentStateChangedToken;
};

struct ElementCustomizationState {
    winrt::weak_ref<FrameworkElement> element;

    // Use list to avoid reallocations on insertion, as pointers to items are
    // captured in callbacks and stored.
    std::list<std::pair<std::optional<winrt::weak_ref<VisualStateGroup>>,
                        ElementCustomizationStateForVisualStateGroup>>
        perVisualStateGroup;
};

thread_local std::unordered_map<InstanceHandle, ElementCustomizationState>
    g_elementsCustomizationState;

thread_local bool g_elementPropertyModifying;

struct ScopedElementPropertyModifying {
    bool previous;
    ScopedElementPropertyModifying() : previous(g_elementPropertyModifying) {
        g_elementPropertyModifying = true;
    }
    ~ScopedElementPropertyModifying() {
        g_elementPropertyModifying = previous;
    }
    ScopedElementPropertyModifying(const ScopedElementPropertyModifying&) = delete;
    ScopedElementPropertyModifying& operator=(const ScopedElementPropertyModifying&) = delete;
};

// Global list to track ImageBrushes with failed loads for retry on network
// reconnection.
struct ImageBrushFailedLoadInfo {
    winrt::weak_ref<Media::ImageBrush> brush;
    winrt::hstring imageSource;
    Media::ImageBrush::ImageFailed_revoker imageFailedRevoker;
    Media::ImageBrush::ImageOpened_revoker imageOpenedRevoker;
};

struct FailedImageBrushesForThread {
    std::list<ImageBrushFailedLoadInfo> failedImageBrushes;
    winrt::Windows::System::DispatcherQueue dispatcher{nullptr};
};

thread_local FailedImageBrushesForThread g_failedImageBrushesForThread;

std::atomic<int> g_inFlightHookCalls{0};
std::atomic<int> g_inFlightNetworkCallbacks{0};
std::atomic<int> g_inFlightColorCallbacks{0};

struct ScopedInFlightCall {
    std::atomic<int>& counter;
    explicit ScopedInFlightCall(std::atomic<int>& c) noexcept : counter(c) {
        counter.fetch_add(1, std::memory_order_acq_rel);
    }
    ~ScopedInFlightCall() {
        counter.fetch_sub(1, std::memory_order_acq_rel);
    }
    ScopedInFlightCall(const ScopedInFlightCall&) = delete;
    ScopedInFlightCall& operator=(const ScopedInFlightCall&) = delete;
};

void DrainInFlightCounter(std::atomic<int>& counter, DWORD timeoutMs = 3000) {
    const ULONGLONG deadline = GetTickCount64() + timeoutMs;
    while (counter.load(std::memory_order_acquire) > 0 &&
           GetTickCount64() < deadline) {
        Sleep(10);
    }
}

std::mutex g_initializedThreadsMutex;
std::unordered_set<DWORD> g_initializedThreadIds;

// Global registry of all threads that have failed image brushes.
std::mutex g_failedImageBrushesRegistryMutex;
std::vector<winrt::weak_ref<winrt::Windows::System::DispatcherQueue>>
    g_failedImageBrushesRegistry;
std::mutex g_networkStatusMutex;
winrt::event_token g_networkStatusChangedToken{};

enum class ResourceVariableTheme {
    None,
    Dark,
    Light,
};

struct ResourceVariableEntry {
    std::wstring key;
    std::wstring value;
    ResourceVariableTheme theme;
};

// Track original resource values for restoration (per-thread since
// Application::Current().Resources() is per-thread).
thread_local std::unordered_map<std::wstring,
                                winrt::Windows::Foundation::IInspectable>
    g_originalResourceValues;

// Track our merged theme dictionary for cleanup (per-thread).
thread_local ResourceDictionary g_resourceVariablesThemeDict{nullptr};

// Track theme resource entries that reference {ThemeResource ...} for refresh
// (per-thread).
thread_local std::vector<ResourceVariableEntry> g_themeResourceEntries;

// For listening to theme color changes (per-thread).
thread_local winrt::Windows::UI::ViewManagement::UISettings g_uiSettings{
    nullptr};
thread_local winrt::event_token g_colorValuesChangedToken;

winrt::Windows::Foundation::IInspectable ReadLocalValueWithWorkaround(
    DependencyObject elementDo,
    DependencyProperty property) {
    auto value = elementDo.ReadLocalValue(property);
    if (value) {
        auto className = winrt::get_class_name(value);
        if (className == L"Windows.UI.Xaml.Data.BindingExpressionBase" ||
            className == L"Windows.UI.Xaml.Data.BindingExpression") {
            // BindingExpressionBase was observed to be returned for XAML
            // properties that were declared as following:
            //
            // <Border ... CornerRadius="{TemplateBinding CornerRadius}" />
            //
            // Calling SetValue with it fails with an error, so we won't be able
            // to use it to restore the value. As a workaround, we use
            // GetAnimationBaseValue to get the value.
            ModLog(L"ReadLocalValue returned %s, using GetAnimationBaseValue",
                   className.c_str());
            value = elementDo.GetAnimationBaseValue(property);
        }
    } else {
        // A workaround for Fill of HorizontalTrackRect which can't be read by
        // ReadLocalValue for some reason (null is returned instead).
        auto rect = elementDo.try_as<Shapes::Rectangle>();
        if (rect && rect.Name() == L"HorizontalTrackRect") {
            auto value2 = elementDo.GetValue(property);
            if (value2 && winrt::get_class_name(value2) ==
                              L"Windows.UI.Xaml.Media.SolidColorBrush") {
                ModLog(L"Using GetValue workaround for HorizontalTrackRect");
                value = std::move(value2);
            }
        }
    }

    ModLog(L"Read property value %s",
           value ? (value == DependencyProperty::UnsetValue()
                        ? L"(unset)"
                        : winrt::get_class_name(value).c_str())
                 : L"(null)");

    return value;
}

// Blur background implementation, copied from TranslucentTB.
////////////////////////////////////////////////////////////////////////////////
// clang-format off

#include <initguid.h>

#include <winrt/Windows.UI.Xaml.Hosting.h>

namespace wge = winrt::Windows::Graphics::Effects;
namespace wuc = winrt::Windows::UI::Composition;
namespace wuxh = wux::Hosting;

template <> inline constexpr winrt::guid winrt::impl::guid_v<winrt::impl::abi_t<winrt::Windows::Foundation::IPropertyValue>>{
    winrt::impl::guid_v<winrt::Windows::Foundation::IPropertyValue>
};

#ifndef E_BOUNDS
#define E_BOUNDS (HRESULT)(0x8000000BL)
#endif

typedef enum MY_D2D1_GAUSSIANBLUR_OPTIMIZATION
{
    MY_D2D1_GAUSSIANBLUR_OPTIMIZATION_SPEED = 0,
    MY_D2D1_GAUSSIANBLUR_OPTIMIZATION_BALANCED = 1,
    MY_D2D1_GAUSSIANBLUR_OPTIMIZATION_QUALITY = 2,
    MY_D2D1_GAUSSIANBLUR_OPTIMIZATION_FORCE_DWORD = 0xffffffff

} MY_D2D1_GAUSSIANBLUR_OPTIMIZATION;

////////////////////////////////////////////////////////////////////////////////
// XamlBlurBrush.h
#include <winrt/Windows.Foundation.Numerics.h>
#include <winrt/Windows.UI.Composition.h>
#include <winrt/Windows.UI.Xaml.Media.h>
#include <winrt/Windows.UI.ViewManagement.h>

class XamlBlurBrush : public wux::Media::XamlCompositionBrushBaseT<XamlBlurBrush, wux::Media::ISolidColorBrush>
{
public:
	XamlBlurBrush(wuc::Compositor compositor,
	              float blurAmount,
	              winrt::Windows::UI::Color tint,
	              std::optional<uint8_t> tintOpacity,
	              winrt::hstring tintThemeResourceKey);

	void OnConnected();
	void OnDisconnected();

	// The ISolidColorBrush implementation is required for
	// ActionCenter::FlexibleToastView::OnToastBackgroundBorderBackgroundChanged
	// in Windows.UI.ActionCenter.dll. If missing, the app crashes while trying
	// to show the first notification, which results in a crash loop.
	winrt::Windows::UI::Color Color() const {
		return m_tint;
	}
	void Color(winrt::Windows::UI::Color const& /*value*/) {
		// Do nothing.
	}

private:
	void RefreshThemeTint();
	void OnThemeRefreshed();

	wuc::Compositor m_compositor;
	float m_blurAmount;
	winrt::Windows::UI::Color m_tint;
	std::optional<uint8_t> m_tintOpacity;
	winrt::hstring m_tintThemeResourceKey;
	winrt::Windows::UI::ViewManagement::UISettings m_uiSettings;
	winrt::Windows::UI::ViewManagement::UISettings::ColorValuesChanged_revoker m_colorValuesChangedRevoker;
};

////////////////////////////////////////////////////////////////////////////////
// CompositeEffect.h
#include <d2d1effects.h>
#include <d2d1_1.h>
#include <winrt/Windows.Foundation.h>
#include <winrt/Windows.Graphics.Effects.h>
// #include <windows.graphics.effects.interop.h>

#include <windows.graphics.effects.h>
#include <sdkddkver.h>

#ifndef BUILD_WINDOWS
namespace ABI {
#endif
namespace Windows {
namespace Graphics {
namespace Effects {

typedef interface IGraphicsEffectSource                         IGraphicsEffectSource;
typedef interface IGraphicsEffectD2D1Interop                    IGraphicsEffectD2D1Interop;


typedef enum GRAPHICS_EFFECT_PROPERTY_MAPPING
{
    GRAPHICS_EFFECT_PROPERTY_MAPPING_UNKNOWN,
    GRAPHICS_EFFECT_PROPERTY_MAPPING_DIRECT,
    GRAPHICS_EFFECT_PROPERTY_MAPPING_VECTORX,
    GRAPHICS_EFFECT_PROPERTY_MAPPING_VECTORY,
    GRAPHICS_EFFECT_PROPERTY_MAPPING_VECTORZ,
    GRAPHICS_EFFECT_PROPERTY_MAPPING_VECTORW,
    GRAPHICS_EFFECT_PROPERTY_MAPPING_RECT_TO_VECTOR4,
    GRAPHICS_EFFECT_PROPERTY_MAPPING_RADIANS_TO_DEGREES,
    GRAPHICS_EFFECT_PROPERTY_MAPPING_COLORMATRIX_ALPHA_MODE,
    GRAPHICS_EFFECT_PROPERTY_MAPPING_COLOR_TO_VECTOR3, 
    GRAPHICS_EFFECT_PROPERTY_MAPPING_COLOR_TO_VECTOR4
} GRAPHICS_EFFECT_PROPERTY_MAPPING;

//+-----------------------------------------------------------------------------
//
//  Interface:
//      IGraphicsEffectD2D1Interop
//
//  Synopsis:
//      An interface providing a Interop counterpart to IGraphicsEffect
//      and allowing for metadata queries.
//
//------------------------------------------------------------------------------

#undef INTERFACE
#define INTERFACE IGraphicsEffectD2D1Interop
DECLARE_INTERFACE_IID_(IGraphicsEffectD2D1Interop, IUnknown, "2FC57384-A068-44D7-A331-30982FCF7177")
{
    STDMETHOD(GetEffectId)(
        _Out_ GUID * id
        ) PURE;

    STDMETHOD(GetNamedPropertyMapping)(
        LPCWSTR name,
        _Out_ UINT * index,
        _Out_ GRAPHICS_EFFECT_PROPERTY_MAPPING * mapping
        ) PURE;

    STDMETHOD(GetPropertyCount)(
        _Out_ UINT * count
        ) PURE;

    STDMETHOD(GetProperty)(
        UINT index,
        _Outptr_ winrt::impl::abi_t<winrt::Windows::Foundation::IPropertyValue> ** value
        ) PURE;

    STDMETHOD(GetSource)(
        UINT index,
        _Outptr_ IGraphicsEffectSource ** source
        ) PURE;

    STDMETHOD(GetSourceCount)(
        _Out_ UINT * count
        ) PURE;
};


} // namespace Effects
} // namespace Graphics
} // namespace Windows
#ifndef BUILD_WINDOWS
} // namespace ABI 
#endif

template <> inline constexpr winrt::guid winrt::impl::guid_v<ABI::Windows::Graphics::Effects::IGraphicsEffectD2D1Interop>{
    0x2FC57384, 0xA068, 0x44D7, { 0xA3, 0x31, 0x30, 0x98, 0x2F, 0xCF, 0x71, 0x77 }
};



namespace awge = ABI::Windows::Graphics::Effects;

struct CompositeEffect : winrt::implements<CompositeEffect, wge::IGraphicsEffect, wge::IGraphicsEffectSource, awge::IGraphicsEffectD2D1Interop>
{
public:
	// IGraphicsEffectD2D1Interop
	HRESULT STDMETHODCALLTYPE GetEffectId(GUID* id) noexcept override;
	HRESULT STDMETHODCALLTYPE GetNamedPropertyMapping(LPCWSTR name, UINT* index, awge::GRAPHICS_EFFECT_PROPERTY_MAPPING* mapping) noexcept override;
	HRESULT STDMETHODCALLTYPE GetPropertyCount(UINT* count) noexcept override;
	HRESULT STDMETHODCALLTYPE GetProperty(UINT index, winrt::impl::abi_t<winrt::Windows::Foundation::IPropertyValue>** value) noexcept override;
	HRESULT STDMETHODCALLTYPE GetSource(UINT index, awge::IGraphicsEffectSource** source) noexcept override;
	HRESULT STDMETHODCALLTYPE GetSourceCount(UINT* count) noexcept override;

	// IGraphicsEffect
	winrt::hstring Name();
	void Name(winrt::hstring name);

	std::vector<wge::IGraphicsEffectSource> Sources;
	D2D1_COMPOSITE_MODE Mode = D2D1_COMPOSITE_MODE_SOURCE_OVER;
private:
	winrt::hstring m_name = L"CompositeEffect";
};

////////////////////////////////////////////////////////////////////////////////
// CompositeEffect.cpp
HRESULT CompositeEffect::GetEffectId(GUID* id) noexcept
{
	if (id == nullptr) [[unlikely]]
	{
		return E_INVALIDARG;
	}

	*id = CLSID_D2D1Composite;
	return S_OK;
}

HRESULT CompositeEffect::GetNamedPropertyMapping(LPCWSTR name, UINT* index, awge::GRAPHICS_EFFECT_PROPERTY_MAPPING* mapping) noexcept
{
	if (index == nullptr || mapping == nullptr) [[unlikely]]
	{
		return E_INVALIDARG;
	}

	const std::wstring_view nameView(name);
	if (nameView == L"Mode")
	{
		*index = D2D1_COMPOSITE_PROP_MODE;
		*mapping = awge::GRAPHICS_EFFECT_PROPERTY_MAPPING_DIRECT;

		return S_OK;
	}

	return E_INVALIDARG;
}

HRESULT CompositeEffect::GetPropertyCount(UINT* count) noexcept
{
	if (count == nullptr) [[unlikely]]
	{
		return E_INVALIDARG;
	}

	*count = 1;
	return S_OK;
}

HRESULT CompositeEffect::GetProperty(UINT index, winrt::impl::abi_t<winrt::Windows::Foundation::IPropertyValue>** value) noexcept try
{
	if (value == nullptr) [[unlikely]]
	{
		return E_INVALIDARG;
	}

	switch (index)
	{
		case D2D1_COMPOSITE_PROP_MODE:
			*value = wf::PropertyValue::CreateUInt32((UINT32)Mode).as<winrt::impl::abi_t<winrt::Windows::Foundation::IPropertyValue>>().detach();
			break;

		default:
			return E_BOUNDS;
	}

	return S_OK;
}
catch (...)
{
	return winrt::to_hresult();
}

HRESULT CompositeEffect::GetSource(UINT index, awge::IGraphicsEffectSource** source) noexcept try
{
	if (source == nullptr) [[unlikely]]
	{
		return E_INVALIDARG;
	}

	winrt::copy_to_abi(Sources.at(index), *reinterpret_cast<void**>(source));
	return S_OK;
}
catch (...)
{
	return winrt::to_hresult();
}

HRESULT CompositeEffect::GetSourceCount(UINT* count) noexcept
{
	if (count == nullptr) [[unlikely]]
	{
		return E_INVALIDARG;
	}

	*count = static_cast<UINT>(Sources.size());
	return S_OK;
}

winrt::hstring CompositeEffect::Name()
{
	return m_name;
}

void CompositeEffect::Name(winrt::hstring name)
{
	m_name = name;
}

////////////////////////////////////////////////////////////////////////////////
// FloodEffect.h
#include <d2d1effects.h>
#include <winrt/Windows.Foundation.h>
#include <winrt/Windows.Foundation.Numerics.h>
#include <winrt/Windows.Graphics.Effects.h>
// #include <windows.graphics.effects.interop.h>

namespace awge = ABI::Windows::Graphics::Effects;

struct FloodEffect : winrt::implements<FloodEffect, wge::IGraphicsEffect, wge::IGraphicsEffectSource, awge::IGraphicsEffectD2D1Interop>
{
public:
	// IGraphicsEffectD2D1Interop
	HRESULT STDMETHODCALLTYPE GetEffectId(GUID* id) noexcept override;
	HRESULT STDMETHODCALLTYPE GetNamedPropertyMapping(LPCWSTR name, UINT* index, awge::GRAPHICS_EFFECT_PROPERTY_MAPPING* mapping) noexcept override;
	HRESULT STDMETHODCALLTYPE GetPropertyCount(UINT* count) noexcept override;
	HRESULT STDMETHODCALLTYPE GetProperty(UINT index, winrt::impl::abi_t<winrt::Windows::Foundation::IPropertyValue>** value) noexcept override;
	HRESULT STDMETHODCALLTYPE GetSource(UINT index, awge::IGraphicsEffectSource** source) noexcept override;
	HRESULT STDMETHODCALLTYPE GetSourceCount(UINT* count) noexcept override;

	// IGraphicsEffect
	winrt::hstring Name();
	void Name(winrt::hstring name);

	winrt::Windows::UI::Color Color{};
private:
	winrt::hstring m_name = L"FloodEffect";
};

////////////////////////////////////////////////////////////////////////////////
// FloodEffect.cpp
HRESULT FloodEffect::GetEffectId(GUID* id) noexcept
{
	if (id == nullptr) [[unlikely]]
	{
		return E_INVALIDARG;
	}

	*id = CLSID_D2D1Flood;
	return S_OK;
}

HRESULT FloodEffect::GetNamedPropertyMapping(LPCWSTR name, UINT* index, awge::GRAPHICS_EFFECT_PROPERTY_MAPPING* mapping) noexcept
{
	if (index == nullptr || mapping == nullptr) [[unlikely]]
	{
		return E_INVALIDARG;
	}

	const std::wstring_view nameView(name);
	if (nameView == L"Color")
	{
		*index = D2D1_FLOOD_PROP_COLOR;
		*mapping = awge::GRAPHICS_EFFECT_PROPERTY_MAPPING_DIRECT;

		return S_OK;
	}

	return E_INVALIDARG;
}

HRESULT FloodEffect::GetPropertyCount(UINT* count) noexcept
{
	if (count == nullptr) [[unlikely]]
	{
		return E_INVALIDARG;
	}

	*count = 1;
	return S_OK;
}

HRESULT FloodEffect::GetProperty(UINT index, winrt::impl::abi_t<winrt::Windows::Foundation::IPropertyValue>** value) noexcept try
{
	if (value == nullptr) [[unlikely]]
	{
		return E_INVALIDARG;
	}

	switch (index)
	{
		case D2D1_FLOOD_PROP_COLOR:
			*value = wf::PropertyValue::CreateSingleArray({
				Color.R / 255.0f,
				Color.G / 255.0f,
				Color.B / 255.0f,
				Color.A / 255.0f,
			}).as<winrt::impl::abi_t<winrt::Windows::Foundation::IPropertyValue>>().detach();
			break;

		default:
			return E_BOUNDS;
	}

	return S_OK;
}
catch (...)
{
	return winrt::to_hresult();
}

HRESULT FloodEffect::GetSource(UINT, awge::IGraphicsEffectSource** source) noexcept
{
	if (source == nullptr) [[unlikely]]
	{
		return E_INVALIDARG;
	}

	return E_BOUNDS;
}

HRESULT FloodEffect::GetSourceCount(UINT* count) noexcept
{
	if (count == nullptr) [[unlikely]]
	{
		return E_INVALIDARG;
	}

	*count = 0;
	return S_OK;
}

winrt::hstring FloodEffect::Name()
{
	return m_name;
}

void FloodEffect::Name(winrt::hstring name)
{
	m_name = name;
}

////////////////////////////////////////////////////////////////////////////////
// GaussianBlurEffect.h
#include <d2d1effects.h>
#include <winrt/Windows.Foundation.h>
#include <winrt/Windows.Graphics.Effects.h>
// #include <windows.graphics.effects.interop.h>

namespace wge = winrt::Windows::Graphics::Effects;
namespace awge = ABI::Windows::Graphics::Effects;

struct GaussianBlurEffect : winrt::implements<GaussianBlurEffect, wge::IGraphicsEffect, wge::IGraphicsEffectSource, awge::IGraphicsEffectD2D1Interop>
{
public:
	// IGraphicsEffectD2D1Interop
	HRESULT STDMETHODCALLTYPE GetEffectId(GUID* id) noexcept override;
	HRESULT STDMETHODCALLTYPE GetNamedPropertyMapping(LPCWSTR name, UINT* index, awge::GRAPHICS_EFFECT_PROPERTY_MAPPING* mapping) noexcept override;
	HRESULT STDMETHODCALLTYPE GetPropertyCount(UINT* count) noexcept override;
	HRESULT STDMETHODCALLTYPE GetProperty(UINT index, winrt::impl::abi_t<winrt::Windows::Foundation::IPropertyValue>** value) noexcept override;
	HRESULT STDMETHODCALLTYPE GetSource(UINT index, awge::IGraphicsEffectSource** source) noexcept override;
	HRESULT STDMETHODCALLTYPE GetSourceCount(UINT* count) noexcept override;

	// IGraphicsEffect
	winrt::hstring Name();
	void Name(winrt::hstring name);

	wge::IGraphicsEffectSource Source;

	float BlurAmount = 3.0f;
	MY_D2D1_GAUSSIANBLUR_OPTIMIZATION Optimization = MY_D2D1_GAUSSIANBLUR_OPTIMIZATION_BALANCED;
	D2D1_BORDER_MODE BorderMode = D2D1_BORDER_MODE_SOFT;
private:
	winrt::hstring m_name = L"GaussianBlurEffect";
};

////////////////////////////////////////////////////////////////////////////////
// GaussianBlurEffect.cpp
HRESULT GaussianBlurEffect::GetEffectId(GUID* id) noexcept
{
	if (id == nullptr) [[unlikely]]
	{
		return E_INVALIDARG;
	}

	*id = CLSID_D2D1GaussianBlur;
	return S_OK;
}

HRESULT GaussianBlurEffect::GetNamedPropertyMapping(LPCWSTR name, UINT* index, awge::GRAPHICS_EFFECT_PROPERTY_MAPPING* mapping) noexcept
{
	if (index == nullptr || mapping == nullptr) [[unlikely]]
	{
		return E_INVALIDARG;
	}

	const std::wstring_view nameView(name);
	if (nameView == L"BlurAmount")
	{
		*index = D2D1_GAUSSIANBLUR_PROP_STANDARD_DEVIATION;
		*mapping = awge::GRAPHICS_EFFECT_PROPERTY_MAPPING_DIRECT;

		return S_OK;
	}
	else if (nameView == L"Optimization")
	{
		*index = D2D1_GAUSSIANBLUR_PROP_OPTIMIZATION;
		*mapping = awge::GRAPHICS_EFFECT_PROPERTY_MAPPING_DIRECT;

		return S_OK;
	}
	else if (nameView == L"BorderMode")
	{
		*index = D2D1_GAUSSIANBLUR_PROP_BORDER_MODE;
		*mapping = awge::GRAPHICS_EFFECT_PROPERTY_MAPPING_DIRECT;

		return S_OK;
	}

	return E_INVALIDARG;
}

HRESULT GaussianBlurEffect::GetPropertyCount(UINT* count) noexcept
{
	if (count == nullptr) [[unlikely]]
	{
		return E_INVALIDARG;
	}

	*count = 3;
	return S_OK;
}

HRESULT GaussianBlurEffect::GetProperty(UINT index, winrt::impl::abi_t<winrt::Windows::Foundation::IPropertyValue>** value) noexcept try
{
	if (value == nullptr) [[unlikely]]
	{
		return E_INVALIDARG;
	}

	switch (index)
	{
		case D2D1_GAUSSIANBLUR_PROP_STANDARD_DEVIATION:
			*value = wf::PropertyValue::CreateSingle(BlurAmount).as<winrt::impl::abi_t<winrt::Windows::Foundation::IPropertyValue>>().detach();
			break;

		case D2D1_GAUSSIANBLUR_PROP_OPTIMIZATION:
			*value = wf::PropertyValue::CreateUInt32((UINT32)Optimization).as<winrt::impl::abi_t<winrt::Windows::Foundation::IPropertyValue>>().detach();
			break;

		case D2D1_GAUSSIANBLUR_PROP_BORDER_MODE:
			*value = wf::PropertyValue::CreateUInt32((UINT32)BorderMode).as<winrt::impl::abi_t<winrt::Windows::Foundation::IPropertyValue>>().detach();
			break;

		default:
			return E_BOUNDS;
	}

	return S_OK;
}
catch (...)
{
	return winrt::to_hresult();
}

HRESULT GaussianBlurEffect::GetSource(UINT index, awge::IGraphicsEffectSource** source) noexcept
{
	if (source == nullptr) [[unlikely]]
	{
		return E_INVALIDARG;
	}

	if (index == 0)
	{
		winrt::copy_to_abi(Source, *reinterpret_cast<void**>(source));
		return S_OK;
	}
	else
	{
		return E_BOUNDS;
	}
}

HRESULT GaussianBlurEffect::GetSourceCount(UINT* count) noexcept
{
	if (count == nullptr) [[unlikely]]
	{
		return E_INVALIDARG;
	}

	*count = 1;
	return S_OK;
}

winrt::hstring GaussianBlurEffect::Name()
{
	return m_name;
}

void GaussianBlurEffect::Name(winrt::hstring name)
{
	m_name = name;
}

////////////////////////////////////////////////////////////////////////////////
// XamlBlurBrush.cpp
#include <winrt/Windows.System.h>

XamlBlurBrush::XamlBlurBrush(wuc::Compositor compositor,
                             float blurAmount,
                             winrt::Windows::UI::Color tint,
                             std::optional<uint8_t> tintOpacity,
                             winrt::hstring tintThemeResourceKey) :
	m_compositor(std::move(compositor)),
	m_blurAmount(blurAmount),
	m_tint(tint),
	m_tintOpacity(tintOpacity),
	m_tintThemeResourceKey(std::move(tintThemeResourceKey))
{
	if (!m_tintThemeResourceKey.empty())
	{
		RefreshThemeTint();

		if (auto dq = winrt::Windows::System::DispatcherQueue::GetForCurrentThread())
		{
			m_colorValuesChangedRevoker = m_uiSettings.ColorValuesChanged(
				winrt::auto_revoke,
				[weakThis = get_weak(), dq] (auto const&, auto const&)
			{
				dq.TryEnqueue([weakThis]
				{
					if (auto self = weakThis.get())
					{
						self->OnThemeRefreshed();
					}
				});
			});
		}
	}
}

void XamlBlurBrush::OnConnected()
{
	if (!CompositionBrush())
	{
		auto backdropBrush = m_compositor.CreateBackdropBrush();

		auto blurEffect = winrt::make_self<GaussianBlurEffect>();
		blurEffect->Source = wuc::CompositionEffectSourceParameter(L"backdrop");
		blurEffect->BlurAmount = m_blurAmount;

		auto floodEffect = winrt::make_self<FloodEffect>();
		floodEffect->Color = m_tint;

		auto compositeEffect = winrt::make_self<CompositeEffect>();
		compositeEffect->Sources.push_back(*blurEffect);
		compositeEffect->Sources.push_back(*floodEffect);
		compositeEffect->Mode = D2D1_COMPOSITE_MODE_SOURCE_OVER;

		auto factory = m_compositor.CreateEffectFactory(
			*compositeEffect,
			// List of animatable properties.
			{L"FloodEffect.Color"}
		);
		auto blurBrush = factory.CreateBrush();
		blurBrush.SetSourceParameter(L"backdrop", backdropBrush);

		CompositionBrush(blurBrush);
	}
}

void XamlBlurBrush::OnDisconnected()
{
	m_colorValuesChangedRevoker.revoke();

	if (const auto brush = CompositionBrush())
	{
		brush.Close();
		CompositionBrush(nullptr);
	}
}

void XamlBlurBrush::RefreshThemeTint()
{
	if (m_tintThemeResourceKey.empty())
	{
		return;
	}

	auto resources = Application::Current().Resources();
	auto resource = resources.TryLookup(winrt::box_value(m_tintThemeResourceKey));
	if (!resource)
	{
		ModLog(L"Failed to find resource");
		return;
	}

	if (auto colorBrush = resource.try_as<wux::Media::SolidColorBrush>())
	{
		m_tint = colorBrush.Color();
	}
	else if (auto color = resource.try_as<winrt::Windows::UI::Color>())
	{
		m_tint = *color;
	}
	else
	{
		ModLog(L"Resource type is unsupported: %s",
			winrt::get_class_name(resource).c_str());
		return;
	}

	if (m_tintOpacity)
	{
		m_tint.A = *m_tintOpacity;
	}
}

void XamlBlurBrush::OnThemeRefreshed()
{
	ModLog(L"Theme refreshed");

	auto prevTint = m_tint;

	RefreshThemeTint();

	if (prevTint != m_tint)
	{
		if (auto effectBrush = CompositionBrush().try_as<wuc::CompositionEffectBrush>())
		{
			effectBrush.Properties().InsertColor(L"FloodEffect.Color", m_tint);
		}
	}
}

// clang-format on
////////////////////////////////////////////////////////////////////////////////

// Helper functions for tracking and retrying failed ImageBrush loads.
void RetryFailedImageLoadsOnCurrentThread() {
    ModLog(L"Retrying failed image loads on current thread");

    auto& failedImageBrushes = g_failedImageBrushesForThread.failedImageBrushes;

    // Retry loading all failed images by re-setting the ImageSource property.
    for (auto& info : failedImageBrushes) {
        if (auto brush = info.brush.get()) {
            try {
                ModLog(L"Retrying image load for: %s",
                       info.imageSource.c_str());
                // Clear the ImageSource first to force a reload.
                brush.ImageSource(nullptr);
                // Then create a new BitmapImage and set it.
                Media::Imaging::BitmapImage bitmapImage;
                bitmapImage.UriSource(
                    winrt::Windows::Foundation::Uri(info.imageSource));
                brush.ImageSource(bitmapImage);
            } catch (winrt::hresult_error const& ex) {
                ModLog(L"Error retrying image load %08X: %s", ex.code(),
                       ex.message().c_str());
            }
        }
    }

    // Clean up any weak refs that are no longer valid.
    std::erase_if(failedImageBrushes,
                  [](const auto& info) { return !info.brush.get(); });
}

void OnNetworkStatusChanged(
    winrt::Windows::Foundation::IInspectable const& /*sender*/) {
    ScopedInFlightCall inFlightGuard(g_inFlightNetworkCallbacks);
    if (g_hookDrain.IsUnloading()) {
        return;
    }

    ModLog(L"Network status changed, dispatching retry to all UI threads");

    // Get snapshot of dispatchers under lock.
    std::vector<winrt::Windows::System::DispatcherQueue> dispatchers;
    {
        std::lock_guard<std::mutex> lock(g_failedImageBrushesRegistryMutex);

        for (auto& weakDispatcher : g_failedImageBrushesRegistry) {
            if (auto dispatcher = weakDispatcher.get()) {
                dispatchers.push_back(dispatcher);
            }
        }

        // Clean up dead weak refs.
        std::erase_if(
            g_failedImageBrushesRegistry,
            [](const auto& weakDispatcher) { return !weakDispatcher.get(); });
    }

    // Dispatch retry to each UI thread.
    for (auto& dispatcher : dispatchers) {
        try {
            dispatcher.TryEnqueue([]() {
                ScopedInFlightCall queuedGuard(g_inFlightNetworkCallbacks);
                if (g_hookDrain.IsUnloading()) {
                    return;
                }
                RetryFailedImageLoadsOnCurrentThread();
            });
        } catch (winrt::hresult_error const& ex) {
            ModLog(L"Error dispatching retry to UI thread %08X: %s", ex.code(),
                   ex.message().c_str());
        }
    }
}

void RemoveFromFailedImageBrushes(Media::ImageBrush const& brush) {
    auto& failedImageBrushes = g_failedImageBrushesForThread.failedImageBrushes;

    std::erase_if(failedImageBrushes, [&brush](const auto& info) {
        if (auto existingBrush = info.brush.get()) {
            return existingBrush == brush;
        }
        return false;
    });
}

void SetupImageBrushTracking(Media::ImageBrush const& brush,
                             winrt::hstring const& imageSourceUrl) {
    // First remove any existing entry for this brush to avoid duplicates.
    RemoveFromFailedImageBrushes(brush);

    // Add new entry with event handlers.
    ImageBrushFailedLoadInfo info;
    info.brush = winrt::make_weak(brush);
    info.imageSource = imageSourceUrl;

    // Set up ImageFailed event handler - add to list only when load fails.
    info.imageFailedRevoker = brush.ImageFailed(
        winrt::auto_revoke,
        [brushWeak = winrt::make_weak(brush), imageSourceUrl](
            winrt::Windows::Foundation::IInspectable const& /*sender*/,
            ExceptionRoutedEventArgs const& e) {
            ModLog(L"ImageBrush load failed for: %s, error: %s",
                   imageSourceUrl.c_str(), e.ErrorMessage().c_str());
            // The brush should already be in the list, no action needed here as
            // we add it preemptively in SetupImageBrushTracking.
        });

    // Set up ImageOpened event handler - remove from list when load succeeds.
    info.imageOpenedRevoker = brush.ImageOpened(
        winrt::auto_revoke,
        [brushWeak = winrt::make_weak(brush)](
            winrt::Windows::Foundation::IInspectable const& /*sender*/,
            RoutedEventArgs const& /*e*/) {
            ModLog(L"ImageBrush loaded successfully, removing from retry list");

            if (auto brush = brushWeak.get()) {
                RemoveFromFailedImageBrushes(brush);
            }
        });

    // Add to the list preemptively - will be removed if load succeeds.
    auto& failedImageBrushes = g_failedImageBrushesForThread.failedImageBrushes;
    failedImageBrushes.push_back(std::move(info));

    // Ensure we have a dispatcher for this thread.
    if (!g_failedImageBrushesForThread.dispatcher) {
        try {
            g_failedImageBrushesForThread.dispatcher =
                winrt::Windows::System::DispatcherQueue::GetForCurrentThread();
            if (g_failedImageBrushesForThread.dispatcher) {
                // Register this thread's dispatcher globally.
                std::lock_guard<std::mutex> lock(
                    g_failedImageBrushesRegistryMutex);
                g_failedImageBrushesRegistry.push_back(
                    winrt::make_weak(g_failedImageBrushesForThread.dispatcher));
                ModLog(L"Registered UI thread dispatcher for network retry");
            }
        } catch (winrt::hresult_error const& ex) {
            ModLog(L"Error getting dispatcher for current thread %08X: %s",
                   ex.code(), ex.message().c_str());
        }
    }

    // Register global network status changed handler if not already registered.
    {
        std::lock_guard<std::mutex> lock(g_networkStatusMutex);
        if (!g_networkStatusChangedToken &&
            !g_hookDrain.IsUnloading()) {
            try {
                g_networkStatusChangedToken =
                    winrt::Windows::Networking::Connectivity::
                        NetworkInformation::NetworkStatusChanged(
                            OnNetworkStatusChanged);
                ModLog(L"Registered global network status change handler");
            } catch (winrt::hresult_error const& ex) {
                ModLog(L"Error registering network status handler %08X: %s",
                       ex.code(), ex.message().c_str());
            }
        }
    }
}

void SetOrClearValue(DependencyObject elementDo,
                     DependencyProperty property,
                     const PropertyOverrideValue& overrideValue) {
    winrt::Windows::Foundation::IInspectable value;
    if (auto* inspectable =
            std::get_if<winrt::Windows::Foundation::IInspectable>(
                &overrideValue)) {
        value = *inspectable;
    } else if (auto* blurBrushParams =
                   std::get_if<XamlBlurBrushParams>(&overrideValue)) {
        if (auto uiElement = elementDo.try_as<UIElement>()) {
            auto compositor =
                wuxh::ElementCompositionPreview::GetElementVisual(uiElement)
                    .Compositor();

            value = winrt::make<XamlBlurBrush>(
                std::move(compositor), blurBrushParams->blurAmount,
                blurBrushParams->tint, blurBrushParams->tintOpacity,
                winrt::hstring(blurBrushParams->tintThemeResourceKey));
        } else {
            ModLog(L"Can't get UIElement for blur brush");
            return;
        }
    } else {
        ModLog(L"Unsupported override value");
        return;
    }

    if (value == DependencyProperty::UnsetValue()) {
        ModLog(L"Clearing property value");
        elementDo.ClearValue(property);
        return;
    }

    ModLog(L"Setting property value %s",
           value ? winrt::get_class_name(value).c_str() : L"(null)");

    // Track ImageBrush with remote ImageSource for retry on network
    // reconnection. This handles cases where an ImageBrush is set as a property
    // value (e.g., Background).
    if (auto imageBrush = value.try_as<Media::ImageBrush>()) {
        auto imageSource = imageBrush.ImageSource();
        if (auto bitmapImage =
                imageSource.try_as<Media::Imaging::BitmapImage>()) {
            auto uriSource = bitmapImage.UriSource();
            if (uriSource) {
                winrt::hstring uriString = uriSource.ToString();
                if (uriString.starts_with(L"https://") ||
                    uriString.starts_with(L"http://")) {
                    ModLog(L"Tracking ImageBrush with remote source: %s",
                           uriString.c_str());
                    SetupImageBrushTracking(imageBrush, uriString);
                }
            }
        }
    }
    // Also handle direct ImageSource property being set on an ImageBrush.
    else if (auto imageBrush = elementDo.try_as<Media::ImageBrush>()) {
        if (property == Media::ImageBrush::ImageSourceProperty()) {
            // Check if the value is a BitmapImage with an http(s):// URI.
            if (auto bitmapImage =
                    value.try_as<Media::Imaging::BitmapImage>()) {
                auto uriSource = bitmapImage.UriSource();
                if (uriSource) {
                    winrt::hstring uriString = uriSource.ToString();
                    if (uriString.starts_with(L"https://") ||
                        uriString.starts_with(L"http://")) {
                        ModLog(
                            L"Tracking ImageBrush ImageSource property with "
                            L"remote source: %s",
                            uriString.c_str());
                        SetupImageBrushTracking(imageBrush, uriString);
                    }
                }
            }
        }
    }

    // This might fail. See `ReadLocalValueWithWorkaround` for an example (which
    // we now handle but there might be other cases).
    try {
        // `setter.Value()` returns font weight as an int. Using it with
        // `SetValue` results in the following error: 0x80004002 (No such
        // interface supported). Box it as `Windows.UI.Text.FontWeight` as a
        // workaround.
        if (property == Controls::TextBlock::FontWeightProperty() ||
            property == Controls::Control::FontWeightProperty()) {
            auto valueInt = value.try_as<int>();
            if (valueInt && *valueInt >= std::numeric_limits<uint16_t>::min() &&
                *valueInt <= std::numeric_limits<uint16_t>::max()) {
                value = winrt::box_value(winrt::Windows::UI::Text::FontWeight{
                    static_cast<uint16_t>(*valueInt)});
            }
        }

        elementDo.SetValue(property, value);
    } catch (winrt::hresult_error const& ex) {
        ModLog(L"Error %08X: %s", ex.code(), ex.message().c_str());
    }
}

// https://stackoverflow.com/a/5665377
std::wstring EscapeXmlAttribute(std::wstring_view data) {
    std::wstring buffer;
    buffer.reserve(data.size());
    for (const auto c : data) {
        switch (c) {
            case '&':
                buffer.append(L"&amp;");
                break;
            case '\"':
                buffer.append(L"&quot;");
                break;
            // case '\'':
            //     buffer.append(L"&apos;");
            //     break;
            case '<':
                buffer.append(L"&lt;");
                break;
            case '>':
                buffer.append(L"&gt;");
                break;
            default:
                buffer.push_back(c);
                break;
        }
    }

    return buffer;
}

// https://stackoverflow.com/a/54364173
std::wstring_view TrimStringView(std::wstring_view s) {
    s.remove_prefix(std::min(s.find_first_not_of(L" \t\r\v\n"), s.size()));
    s.remove_suffix(
        std::min(s.size() - s.find_last_not_of(L" \t\r\v\n") - 1, s.size()));
    return s;
}

// https://stackoverflow.com/a/46931770
std::vector<std::wstring_view> SplitStringView(std::wstring_view s,
                                               std::wstring_view delimiter) {
    size_t pos_start = 0, pos_end, delim_len = delimiter.length();
    std::wstring_view token;
    std::vector<std::wstring_view> res;

    while ((pos_end = s.find(delimiter, pos_start)) !=
           std::wstring_view::npos) {
        token = s.substr(pos_start, pos_end - pos_start);
        pos_start = pos_end + delim_len;
        res.push_back(token);
    }

    res.push_back(s.substr(pos_start));
    return res;
}

std::optional<PropertyOverrideValue> ParseNonXamlPropertyOverrideValue(
    std::wstring_view stringValue) {
    // Example:
    // <WindhawkBlur BlurAmount="10" TintColor="#FFFF0000"/>

    auto substr = TrimStringView(stringValue);

    constexpr auto kWindhawkBlurPrefix = L"<WindhawkBlur "sv;
    if (!substr.starts_with(kWindhawkBlurPrefix)) {
        return std::nullopt;
    }
    ModLog(L"%.*s", static_cast<int>(substr.length()), substr.data());
    substr = substr.substr(std::size(kWindhawkBlurPrefix));

    constexpr auto kWindhawkBlurSuffix = L"/>"sv;
    if (!substr.ends_with(kWindhawkBlurSuffix)) {
        throw std::runtime_error("WindhawkBlur: Bad suffix");
    }
    substr = substr.substr(0, substr.size() - std::size(kWindhawkBlurSuffix));

    bool pendingTintColorThemeResource = false;
    std::wstring tintThemeResourceKey;
    winrt::Windows::UI::Color tint{};
    float tintOpacity = std::numeric_limits<float>::quiet_NaN();
    float blurAmount = 0;

    constexpr auto kTintColorThemeResourcePrefix =
        L"TintColor=\"{ThemeResource"sv;
    constexpr auto kTintColorThemeResourceSuffix = L"}\""sv;
    constexpr auto kTintColorPrefix = L"TintColor=\"#"sv;
    constexpr auto kTintOpacityPrefix = L"TintOpacity=\""sv;
    constexpr auto kBlurAmountPrefix = L"BlurAmount=\""sv;
    for (const auto prop : SplitStringView(substr, L" ")) {
        const auto propSubstr = TrimStringView(prop);
        if (propSubstr.empty()) {
            continue;
        }

        ModLog(L"  %.*s", static_cast<int>(propSubstr.length()),
               propSubstr.data());

        if (pendingTintColorThemeResource) {
            if (!propSubstr.ends_with(kTintColorThemeResourceSuffix)) {
                throw std::runtime_error(
                    "WindhawkBlur: Invalid TintColor theme resource syntax");
            }

            pendingTintColorThemeResource = false;

            tintThemeResourceKey = propSubstr.substr(
                0,
                propSubstr.size() - std::size(kTintColorThemeResourceSuffix));

            continue;
        }

        if (propSubstr == kTintColorThemeResourcePrefix) {
            pendingTintColorThemeResource = true;
            continue;
        }

        if (propSubstr.starts_with(kTintColorPrefix) &&
            propSubstr.back() == L'\"') {
            auto valStr = propSubstr.substr(
                std::size(kTintColorPrefix),
                propSubstr.size() - std::size(kTintColorPrefix) - 1);

            bool hasAlpha;
            switch (valStr.size()) {
                case 6:
                    hasAlpha = false;
                    break;
                case 8:
                    hasAlpha = true;
                    break;
                default:
                    throw std::runtime_error(
                        "WindhawkBlur: Unsupported TintColor value");
            }

            auto valNum = std::stoul(std::wstring(valStr), nullptr, 16);
            uint8_t a = hasAlpha ? HIBYTE(HIWORD(valNum)) : 255;
            uint8_t r = LOBYTE(HIWORD(valNum));
            uint8_t g = HIBYTE(LOWORD(valNum));
            uint8_t b = LOBYTE(LOWORD(valNum));
            tint = {a, r, g, b};
            continue;
        }

        if (propSubstr.starts_with(kTintOpacityPrefix) &&
            propSubstr.back() == L'\"') {
            auto valStr = propSubstr.substr(
                std::size(kTintOpacityPrefix),
                propSubstr.size() - std::size(kTintOpacityPrefix) - 1);
            tintOpacity = std::stof(std::wstring(valStr));
            continue;
        }

        if (propSubstr.starts_with(kBlurAmountPrefix) &&
            propSubstr.back() == L'\"') {
            auto valStr = propSubstr.substr(
                std::size(kBlurAmountPrefix),
                propSubstr.size() - std::size(kBlurAmountPrefix) - 1);
            blurAmount = std::stof(std::wstring(valStr));
            continue;
        }

        throw std::runtime_error("WindhawkBlur: Bad property");
    }

    if (pendingTintColorThemeResource) {
        throw std::runtime_error(
            "WindhawkBlur: Unterminated TintColor theme resource");
    }

    if (!std::isnan(tintOpacity)) {
        if (tintOpacity < 0.0f) {
            tintOpacity = 0.0f;
        } else if (tintOpacity > 1.0f) {
            tintOpacity = 1.0f;
        }

        tint.A = static_cast<uint8_t>(tintOpacity * 255.0f);
    }

    return XamlBlurBrushParams{
        .blurAmount = blurAmount,
        .tint = tint,
        .tintOpacity =
            !std::isnan(tintOpacity) ? std::optional(tint.A) : std::nullopt,
        .tintThemeResourceKey = std::move(tintThemeResourceKey),
    };
}

Style GetStyleFromXamlSetters(const std::wstring_view type,
                              const std::wstring_view xamlStyleSetters) {
    // The supplied older crash dump identifies UIElement_Translation here.
    // It is a facade property, not a dependency property; XAML's Setter parser
    // dereferences a null CDependencyProperty for it instead of returning HRESULT.
    for (auto unsafe : {L"Property=\"Translation\"", L"Property=\"UIElement.Translation\""}) {
        if (xamlStyleSetters.find(unsafe) != std::wstring_view::npos)
            throw std::runtime_error("Translation cannot be used in a XAML Setter. Use RenderTransform with TranslateTransform instead.");
    }
    std::wstring xaml =
        LR"(<ResourceDictionary
    xmlns="http://schemas.microsoft.com/winfx/2006/xaml/presentation"
    xmlns:x="http://schemas.microsoft.com/winfx/2006/xaml"
    xmlns:d="http://schemas.microsoft.com/expression/blend/2008"
    xmlns:mc="http://schemas.openxmlformats.org/markup-compatibility/2006"
    xmlns:muxc="using:Microsoft.UI.Xaml.Controls")";

    if (auto pos = type.rfind('.'); pos != type.npos) {
        auto typeNamespace = std::wstring_view(type).substr(0, pos);
        auto typeName = std::wstring_view(type).substr(pos + 1);

        xaml += L"\n    xmlns:windhawkstyler=\"using:";
        xaml += EscapeXmlAttribute(typeNamespace);
        xaml +=
            L"\">\n"
            L"    <Style TargetType=\"windhawkstyler:";
        xaml += EscapeXmlAttribute(typeName);
        xaml += L"\">\n";
    } else {
        xaml +=
            L">\n"
            L"    <Style TargetType=\"";
        xaml += EscapeXmlAttribute(type);
        xaml += L"\">\n";
    }

    xaml += xamlStyleSetters;

    xaml +=
        L"    </Style>\n"
        L"</ResourceDictionary>";

    ModLog(L"======================================== XAML:");
    std::wstringstream ss(xaml);
    std::wstring line;
    while (std::getline(ss, line, L'\n')) {
        ModLog(L"%s", line.c_str());
    }
    ModLog(L"========================================");

    auto resourceDictionary =
        Markup::XamlReader::Load(xaml).as<ResourceDictionary>();

    auto [styleKey, styleInspectable] = resourceDictionary.First().Current();
    return styleInspectable.as<Style>();
}

Style GetStyleFromXamlSettersWithFallbackType(
    const std::wstring_view type,
    const std::wstring_view fallbackType,
    const std::wstring_view xamlStyleSetters) {
    try {
        return GetStyleFromXamlSetters(type, xamlStyleSetters);
    } catch (winrt::hresult_error const& ex) {
        constexpr HRESULT kStowedException = 0x802B000A;
        if (ex.code() != kStowedException || fallbackType.empty() ||
            fallbackType == type) {
            throw;
        }

        // For some types such as JumpViewUI.JumpListListViewItem, the following
        // error is returned:
        //
        // Error 802B000A: Failed to create a 'System.Type' from the text
        // 'windhawkstyler:JumpListListViewItem'. [Line: 8 Position: 12]
        //
        // Retry with a fallback type, which will allow to at least use the
        // basic properties.
        ModLog(L"Retrying with fallback type type due to error %08X: %s",
               ex.code(), ex.message().c_str());
        return GetStyleFromXamlSetters(fallbackType, xamlStyleSetters);
    }
}

const PropertyOverrides& GetResolvedPropertyOverrides(
    const std::wstring_view type,
    const std::wstring_view fallbackType,
    PropertyOverridesMaybeUnresolved* propertyOverridesMaybeUnresolved) {
    if (const auto* resolved =
            std::get_if<PropertyOverrides>(propertyOverridesMaybeUnresolved)) {
        return *resolved;
    }

    PropertyOverrides propertyOverrides;

    try {
        const auto& styleRules = std::get<PropertyOverridesUnresolved>(
            *propertyOverridesMaybeUnresolved);
        if (!styleRules.empty()) {
            std::wstring xaml;

            std::vector<std::optional<PropertyOverrideValue>>
                propertyOverrideValues;
            propertyOverrideValues.reserve(styleRules.size());

            for (const auto& rule : styleRules) {
                propertyOverrideValues.push_back(
                    rule.isXamlValue
                        ? ParseNonXamlPropertyOverrideValue(rule.value)
                        : std::nullopt);

                xaml += L"        <Setter Property=\"";
                xaml += EscapeXmlAttribute(rule.name);
                xaml += L"\"";
                if (propertyOverrideValues.back() ||
                    (rule.isXamlValue && rule.value.empty())) {
                    xaml += L" Value=\"{x:Null}\" />\n";
                } else if (!rule.isXamlValue) {
                    xaml += L" Value=\"";
                    xaml += EscapeXmlAttribute(rule.value);
                    xaml += L"\" />\n";
                } else {
                    xaml +=
                        L">\n"
                        L"            <Setter.Value>\n";
                    xaml += rule.value;
                    xaml +=
                        L"\n"
                        L"            </Setter.Value>\n"
                        L"        </Setter>\n";
                }
            }

            auto style = GetStyleFromXamlSettersWithFallbackType(
                type, fallbackType, xaml);

            uint32_t i = 0;
            for (const auto& rule : styleRules) {
                const auto setter = style.Setters().GetAt(i).as<Setter>();
                propertyOverrides[setter.Property()][rule.visualState] =
                    propertyOverrideValues[i].value_or(
                        rule.isXamlValue && rule.value.empty()
                            ? DependencyProperty::UnsetValue()
                            : setter.Value());
                i++;
            }
        }

        ModLog(L"%.*s: %Iu override styles", static_cast<int>(type.length()),
               type.data(), propertyOverrides.size());
    } catch (winrt::hresult_error const& ex) {
        ModLog(L"Error %08X: %s", ex.code(), ex.message().c_str());
    } catch (std::exception const& ex) {
        ModLog(L"Error: %S", ex.what());
    }

    *propertyOverridesMaybeUnresolved = std::move(propertyOverrides);
    return std::get<PropertyOverrides>(*propertyOverridesMaybeUnresolved);
}

const PropertyValues& GetResolvedPropertyValues(
    const std::wstring_view type,
    const std::wstring_view fallbackType,
    PropertyValuesMaybeUnresolved* propertyValuesMaybeUnresolved) {
    if (const auto* resolved =
            std::get_if<PropertyValues>(propertyValuesMaybeUnresolved)) {
        return *resolved;
    }

    PropertyValues propertyValues;

    try {
        const auto& propertyValuesStr =
            std::get<PropertyValuesUnresolved>(*propertyValuesMaybeUnresolved);
        if (!propertyValuesStr.empty()) {
            std::wstring xaml;

            for (const auto& [property, value] : propertyValuesStr) {
                xaml += L"        <Setter Property=\"";
                xaml += EscapeXmlAttribute(property);
                xaml += L"\" Value=\"";
                xaml += EscapeXmlAttribute(value);
                xaml += L"\" />\n";
            }

            auto style = GetStyleFromXamlSettersWithFallbackType(
                type, fallbackType, xaml);

            for (size_t i = 0; i < propertyValuesStr.size(); i++) {
                const auto setter = style.Setters().GetAt(i).as<Setter>();
                propertyValues.push_back({
                    setter.Property(),
                    setter.Value(),
                });
            }
        }

        ModLog(L"%.*s: %Iu matcher styles", static_cast<int>(type.length()),
               type.data(), propertyValues.size());
    } catch (winrt::hresult_error const& ex) {
        ModLog(L"Error %08X: %s", ex.code(), ex.message().c_str());
    } catch (std::exception const& ex) {
        ModLog(L"Error: %S", ex.what());
    }

    *propertyValuesMaybeUnresolved = std::move(propertyValues);
    return std::get<PropertyValues>(*propertyValuesMaybeUnresolved);
}

// https://stackoverflow.com/a/12835139
VisualStateGroup GetVisualStateGroup(FrameworkElement element,
                                     std::wstring_view visualStateGroupName) {
    auto list = VisualStateManager::GetVisualStateGroups(element);

    for (const auto& v : list) {
        if (v.Name() == visualStateGroupName) {
            return v;
        }
    }

    return nullptr;
}

bool TestElementMatcher(FrameworkElement element,
                        ElementMatcher& matcher,
                        VisualStateGroup* visualStateGroup,
                        PCWSTR fallbackClassName) {
    if (!matcher.type.empty() &&
        matcher.type != winrt::get_class_name(element) &&
        (!fallbackClassName || matcher.type != fallbackClassName)) {
        return false;
    }

    if (!matcher.name.empty() && matcher.name != element.Name()) {
        return false;
    }

    if (matcher.oneBasedIndex) {
        auto parent = Media::VisualTreeHelper::GetParent(element);
        if (!parent) {
            return false;
        }

        int index = matcher.oneBasedIndex - 1;
        if (index < 0 ||
            index >= Media::VisualTreeHelper::GetChildrenCount(parent) ||
            Media::VisualTreeHelper::GetChild(parent, index) != element) {
            return false;
        }
    }

    auto elementDo = element.as<DependencyObject>();

    for (const auto& propertyValue : GetResolvedPropertyValues(
             matcher.type,
             fallbackClassName ? fallbackClassName
                               : winrt::name_of<FrameworkElement>(),
             &matcher.propertyValues)) {
        const auto value =
            ReadLocalValueWithWorkaround(elementDo, propertyValue.first);
        if (!value) {
            ModLog(L"Null property value");
            return false;
        }

        const auto className = winrt::get_class_name(value);
        const auto expectedClassName =
            winrt::get_class_name(propertyValue.second);
        if (className != expectedClassName) {
            ModLog(L"Different property class: %s vs. %s", className.c_str(),
                   expectedClassName.c_str());
            return false;
        }

        if (className == L"Windows.Foundation.IReference`1<String>") {
            if (winrt::unbox_value<winrt::hstring>(propertyValue.second) ==
                winrt::unbox_value<winrt::hstring>(value)) {
                continue;
            }

            return false;
        }

        if (className == L"Windows.Foundation.IReference`1<Double>") {
            if (winrt::unbox_value<double>(propertyValue.second) ==
                winrt::unbox_value<double>(value)) {
                continue;
            }

            return false;
        }

        if (className == L"Windows.Foundation.IReference`1<Boolean>") {
            if (winrt::unbox_value<bool>(propertyValue.second) ==
                winrt::unbox_value<bool>(value)) {
                continue;
            }

            return false;
        }

        ModLog(L"Unsupported property class: %s", className.c_str());
        return false;
    }

    if (matcher.visualStateGroupName && visualStateGroup) {
        *visualStateGroup =
            GetVisualStateGroup(element, *matcher.visualStateGroupName);
    }

    return true;
}

std::unordered_map<VisualStateGroup, PropertyOverrides>
FindElementPropertyOverrides(FrameworkElement element,
                             PCWSTR fallbackClassName) {
    std::unordered_map<VisualStateGroup, PropertyOverrides> overrides;
    std::unordered_set<DependencyProperty> propertiesAdded;

    for (auto it = g_elementsCustomizationRules.rbegin();
         it != g_elementsCustomizationRules.rend(); ++it) {
        auto& override = *it;

        VisualStateGroup visualStateGroup = nullptr;

        if (!TestElementMatcher(element, override.elementMatcher,
                                &visualStateGroup, fallbackClassName)) {
            continue;
        }

        auto parentElementIter = element;
        bool parentElementMatchFailed = false;

        for (auto& matcher : override.parentElementMatchers) {
            // Using parentElementIter.Parent() was sometimes returning null.
            parentElementIter =
                Media::VisualTreeHelper::GetParent(parentElementIter)
                    .try_as<FrameworkElement>();
            if (!parentElementIter) {
                parentElementMatchFailed = true;
                break;
            }

            if (!TestElementMatcher(parentElementIter, matcher,
                                    &visualStateGroup, nullptr)) {
                parentElementMatchFailed = true;
                break;
            }
        }

        if (parentElementMatchFailed) {
            continue;
        }

        auto& overridesForVisualStateGroup = overrides[visualStateGroup];
        for (const auto& [property, valuesPerVisualState] :
             GetResolvedPropertyOverrides(
                 override.elementMatcher.type,
                 fallbackClassName ? fallbackClassName
                                   : winrt::name_of<FrameworkElement>(),
                 &override.propertyOverrides)) {
            bool propertyInserted = propertiesAdded.insert(property).second;
            if (!propertyInserted) {
                continue;
            }

            auto& propertyOverrides = overridesForVisualStateGroup[property];
            for (const auto& [visualState, value] : valuesPerVisualState) {
                propertyOverrides.insert({visualState, value});
            }
        }
    }

    std::erase_if(overrides, [](const auto& item) {
        auto const& [key, value] = item;
        return value.empty();
    });

    return overrides;
}

void ApplyCustomizationsForVisualStateGroup(
    FrameworkElement element,
    VisualStateGroup visualStateGroup,
    PropertyOverrides propertyOverrides,
    ElementCustomizationStateForVisualStateGroup*
        elementCustomizationStateForVisualStateGroup) {
    auto elementDo = element.as<DependencyObject>();

    VisualState currentVisualState(
        visualStateGroup ? visualStateGroup.CurrentState() : nullptr);

    std::wstring currentVisualStateName(
        currentVisualState ? currentVisualState.Name() : L"");

    for (const auto& [property, valuesPerVisualState] : propertyOverrides) {
        const auto [propertyCustomizationStatesIt, inserted] =
            elementCustomizationStateForVisualStateGroup
                ->propertyCustomizationStates.insert({property, {}});
        if (!inserted) {
            continue;
        }

        auto& propertyCustomizationState =
            propertyCustomizationStatesIt->second;

        auto it = valuesPerVisualState.find(currentVisualStateName);
        if (it == valuesPerVisualState.end() &&
            !currentVisualStateName.empty()) {
            it = valuesPerVisualState.find(L"");
        }

        if (it != valuesPerVisualState.end()) {
            propertyCustomizationState.originalValue =
                ReadLocalValueWithWorkaround(element, property);
            propertyCustomizationState.customValue = it->second;
            SetOrClearValue(element, property, it->second);
        }

        propertyCustomizationState
            .propertyChangedToken = elementDo.RegisterPropertyChangedCallback(
            property,
            [&propertyCustomizationState](DependencyObject sender,
                                          DependencyProperty property) {
                if (g_elementPropertyModifying) {
                    return;
                }

                auto element = sender.try_as<FrameworkElement>();
                if (!element) {
                    return;
                }

                if (!propertyCustomizationState.customValue) {
                    return;
                }

                ModLog(L"Re-applying style for %s",
                       winrt::get_class_name(element).c_str());

                auto localValue =
                    ReadLocalValueWithWorkaround(element, property);

                if (auto* customValue =
                        std::get_if<winrt::Windows::Foundation::IInspectable>(
                            &*propertyCustomizationState.customValue)) {
                    if (*customValue != localValue) {
                        propertyCustomizationState.originalValue = localValue;
                    }
                }

                ScopedElementPropertyModifying modifyingGuard;
                SetOrClearValue(element, property,
                                *propertyCustomizationState.customValue);
            });
    }

    if (visualStateGroup) {
        winrt::weak_ref<FrameworkElement> elementWeakRef = element;
        elementCustomizationStateForVisualStateGroup
            ->visualStateGroupCurrentStateChangedToken =
            visualStateGroup.CurrentStateChanged(
                [elementWeakRef, propertyOverrides,
                 elementCustomizationStateForVisualStateGroup](
                    winrt::Windows::Foundation::IInspectable const& /*sender*/,
                    VisualStateChangedEventArgs const& e) {
                    auto element = elementWeakRef.get();
                    if (!element) {
                        return;
                    }

                    ModLog(L"Re-applying all styles for %s",
                           winrt::get_class_name(element).c_str());

                    ScopedElementPropertyModifying modifyingGuard;

                    auto& propertyCustomizationStates =
                        elementCustomizationStateForVisualStateGroup
                            ->propertyCustomizationStates;

                    for (const auto& [property, valuesPerVisualState] :
                         propertyOverrides) {
                        auto& propertyCustomizationState =
                            propertyCustomizationStates.at(property);

                        auto newState = e.NewState();
                        auto newStateName =
                            std::wstring{newState ? newState.Name() : L""};
                        auto it = valuesPerVisualState.find(newStateName);
                        if (it == valuesPerVisualState.end()) {
                            it = valuesPerVisualState.find(L"");
                            if (it != valuesPerVisualState.end()) {
                                auto oldState = e.OldState();
                                auto oldStateName = std::wstring{
                                    oldState ? oldState.Name() : L""};
                                if (!valuesPerVisualState.contains(
                                        oldStateName)) {
                                    continue;
                                }
                            }
                        }

                        if (it != valuesPerVisualState.end()) {
                            if (!propertyCustomizationState.originalValue) {
                                propertyCustomizationState.originalValue =
                                    ReadLocalValueWithWorkaround(element,
                                                                 property);
                            }

                            propertyCustomizationState.customValue = it->second;
                            SetOrClearValue(element, property, it->second);
                        } else {
                            if (propertyCustomizationState.originalValue) {
                                SetOrClearValue(
                                    element, property,
                                    *propertyCustomizationState.originalValue);
                                propertyCustomizationState.originalValue
                                    .reset();
                            }

                            propertyCustomizationState.customValue.reset();
                        }
                    }
                });
    }
}

void RestoreCustomizationsForVisualStateGroup(
    FrameworkElement element,
    std::optional<winrt::weak_ref<VisualStateGroup>>
        visualStateGroupOptionalWeakPtr,
    const ElementCustomizationStateForVisualStateGroup&
        elementCustomizationStateForVisualStateGroup) {
    if (element) {
        for (const auto& [property, state] :
             elementCustomizationStateForVisualStateGroup
                 .propertyCustomizationStates) {
            try {
                element.UnregisterPropertyChangedCallback(
                    property, state.propertyChangedToken);
            } catch (...) {
                g_hookDrain.PinCurrentModule(
                    reinterpret_cast<const void*>(&RestoreCustomizationsForVisualStateGroup));
                ModLog(L"Error revoking property changed callback; pinning module");
            }

            if (state.originalValue) {
                try {
                    SetOrClearValue(element, property, *state.originalValue);
                } catch (...) {
                    ModLog(L"Error restoring original property value during cleanup");
                }
            }
        }
    }

    auto visualStateGroupIter = visualStateGroupOptionalWeakPtr
                                    ? visualStateGroupOptionalWeakPtr->get()
                                    : nullptr;
    if (visualStateGroupIter && elementCustomizationStateForVisualStateGroup
                                    .visualStateGroupCurrentStateChangedToken) {
        try {
            visualStateGroupIter.CurrentStateChanged(
                elementCustomizationStateForVisualStateGroup
                    .visualStateGroupCurrentStateChangedToken);
        } catch (...) {
            g_hookDrain.PinCurrentModule(
                reinterpret_cast<const void*>(&RestoreCustomizationsForVisualStateGroup));
            ModLog(L"Error revoking VisualStateGroup CurrentStateChanged callback; pinning module");
        }
    }
}

void ApplyCustomizations(InstanceHandle handle,
                         FrameworkElement element,
                         PCWSTR fallbackClassName) {
    auto overrides = FindElementPropertyOverrides(element, fallbackClassName);
    if (overrides.empty()) {
        return;
    }

    ModLog(L"Applying styles");

    auto& elementCustomizationState = g_elementsCustomizationState[handle];

    for (const auto& [visualStateGroupOptionalWeakPtrIter, stateIter] :
         elementCustomizationState.perVisualStateGroup) {
        RestoreCustomizationsForVisualStateGroup(
            element, visualStateGroupOptionalWeakPtrIter, stateIter);
    }

    elementCustomizationState.element = element;
    elementCustomizationState.perVisualStateGroup.clear();

    for (auto& [visualStateGroup, overridesForVisualStateGroup] : overrides) {
        std::optional<winrt::weak_ref<VisualStateGroup>>
            visualStateGroupOptionalWeakPtr;
        if (visualStateGroup) {
            visualStateGroupOptionalWeakPtr = visualStateGroup;
        }

        elementCustomizationState.perVisualStateGroup.push_back(
            {visualStateGroupOptionalWeakPtr, {}});
        auto* elementCustomizationStateForVisualStateGroup =
            &elementCustomizationState.perVisualStateGroup.back().second;

        ApplyCustomizationsForVisualStateGroup(
            element, visualStateGroup, std::move(overridesForVisualStateGroup),
            elementCustomizationStateForVisualStateGroup);
    }
}

void CleanupCustomizations(InstanceHandle handle) {
    if (auto it = g_elementsCustomizationState.find(handle);
        it != g_elementsCustomizationState.end()) {
        auto& elementCustomizationState = it->second;

        auto element = elementCustomizationState.element.get();

        for (const auto& [visualStateGroupOptionalWeakPtrIter, stateIter] :
             elementCustomizationState.perVisualStateGroup) {
            RestoreCustomizationsForVisualStateGroup(
                element, visualStateGroupOptionalWeakPtrIter, stateIter);
        }

        g_elementsCustomizationState.erase(it);
    }
}

using StyleConstant = std::pair<std::wstring, std::wstring>;
using StyleConstants = std::vector<StyleConstant>;

std::wstring ApplyStyleConstants(std::wstring_view style,
                                 const StyleConstants& styleConstants) {
    std::wstring result;

    size_t lastPos = 0;
    size_t findPos;

    while ((findPos = style.find('$', lastPos)) != style.npos) {
        result.append(style, lastPos, findPos - lastPos);

        const StyleConstant* constant = nullptr;
        for (const auto& s : styleConstants) {
            if (s.first == style.substr(findPos + 1, s.first.size())) {
                constant = &s;
                break;
            }
        }

        if (constant) {
            result += constant->second;
            lastPos = findPos + 1 + constant->first.size();
        } else {
            result += '$';
            lastPos = findPos + 1;
        }
    }

    // Care for the rest after last occurrence.
    result += style.substr(lastPos);

    return result;
}

std::optional<StyleConstant> ParseStyleConstant(
    std::wstring_view constant,
    const StyleConstants& styleConstants) {
    // Skip if commented.
    if (constant.starts_with(L"//")) {
        return std::nullopt;
    }

    auto eqPos = constant.find(L'=');
    if (eqPos == constant.npos) {
        ModLog(L"Skipping entry with no '=': %.*s",
               static_cast<int>(constant.length()), constant.data());
        return std::nullopt;
    }

    auto key = TrimStringView(constant.substr(0, eqPos));
    auto valueRaw = TrimStringView(constant.substr(eqPos + 1));
    auto value = ApplyStyleConstants(valueRaw, styleConstants);

    return StyleConstant{std::wstring(key), std::move(value)};
}

StyleConstants LoadStyleConstants(
    const std::vector<PCWSTR>& themeStyleConstants) {
    StyleConstants result;

    auto addToResult = [&result](StyleConstant sc) {
        // Keep sorted by name length to replace long names first. Reverse the
        // order to allow overriding definitions with the same name.
        auto insertIndex = std::lower_bound(
            result.begin(), result.end(), sc,
            [](const StyleConstant& a, const StyleConstant& b) {
                return a.first.size() > b.first.size();
            });

        result.insert(insertIndex, std::move(sc));
    };

    for (const auto themeStyleConstant : themeStyleConstants) {
        if (auto parsed = ParseStyleConstant(themeStyleConstant, result)) {
            addToResult(std::move(*parsed));
        }
    }

    for (int i = 0;; i++) {
        string_setting_unique_ptr constantSetting(
            Wh_GetStringSetting(L"styleConstants[%d]", i));
        if (!*constantSetting.get()) {
            break;
        }

        if (auto parsed = ParseStyleConstant(constantSetting.get(), result)) {
            addToResult(std::move(*parsed));
        }
    }

    return result;
}

ElementMatcher ElementMatcherFromString(std::wstring_view str) {
    ElementMatcher result;
    PropertyValuesUnresolved propertyValuesUnresolved;

    auto i = str.find_first_of(L"#@[");
    result.type = TrimStringView(str.substr(0, i));
    if (result.type.empty()) {
        throw std::runtime_error("Bad target syntax, empty type");
    }

    while (i != str.npos) {
        auto iNext = str.find_first_of(L"#@[", i + 1);
        auto nextPart =
            str.substr(i + 1, iNext == str.npos ? str.npos : iNext - (i + 1));

        switch (str[i]) {
            case L'#':
                if (!result.name.empty()) {
                    throw std::runtime_error(
                        "Bad target syntax, more than one name");
                }

                result.name = TrimStringView(nextPart);
                if (result.name.empty()) {
                    throw std::runtime_error("Bad target syntax, empty name");
                }
                break;

            case L'@':
                if (result.visualStateGroupName) {
                    throw std::runtime_error(
                        "Bad target syntax, more than one visual state group");
                }

                result.visualStateGroupName = TrimStringView(nextPart);
                break;

            case L'[': {
                auto rule = TrimStringView(nextPart);
                if (rule.length() == 0 || rule.back() != L']') {
                    throw std::runtime_error("Bad target syntax, missing ']'");
                }

                rule = TrimStringView(rule.substr(0, rule.length() - 1));
                if (rule.length() == 0) {
                    throw std::runtime_error(
                        "Bad target syntax, empty property");
                }

                if (rule.find_first_not_of(L"0123456789") == rule.npos) {
                    result.oneBasedIndex = std::stoi(std::wstring(rule));
                    break;
                }

                auto ruleEqPos = rule.find(L'=');
                if (ruleEqPos == rule.npos) {
                    throw std::runtime_error(
                        "Bad target syntax, missing '=' in property");
                }

                auto ruleKey = TrimStringView(rule.substr(0, ruleEqPos));
                auto ruleVal = TrimStringView(rule.substr(ruleEqPos + 1));

                if (ruleKey.length() == 0) {
                    throw std::runtime_error(
                        "Bad target syntax, empty property name");
                }

                propertyValuesUnresolved.push_back(
                    {std::wstring(ruleKey), std::wstring(ruleVal)});
                break;
            }

            default:
                throw std::runtime_error("Bad target syntax");
        }

        i = iNext;
    }

    result.propertyValues = std::move(propertyValuesUnresolved);

    return result;
}

StyleRule StyleRuleFromString(std::wstring_view str) {
    StyleRule result;

    auto eqPos = str.find(L'=');
    if (eqPos == str.npos) {
        throw std::runtime_error("Bad style syntax, '=' is missing");
    }

    auto name = str.substr(0, eqPos);
    auto value = str.substr(eqPos + 1);

    result.value = TrimStringView(value);

    if (name.size() > 0 && name.back() == L':') {
        result.isXamlValue = true;
        name = name.substr(0, name.size() - 1);
    }

    auto atPos = name.find(L'@');
    if (atPos != name.npos) {
        result.visualState = TrimStringView(name.substr(atPos + 1));
        name = name.substr(0, atPos);
    }

    result.name = TrimStringView(name);
    if (result.name.empty()) {
        throw std::runtime_error("Bad style syntax, empty name");
    }

    return result;
}

std::wstring AdjustTypeName(std::wstring_view type) {
    if (type.find_first_of(L".:") == type.npos) {
        if (type == L"Rectangle") {
            return L"Windows.UI.Xaml.Shapes.Rectangle";
        }

        return L"Windows.UI.Xaml.Controls." + std::wstring{type};
    }

    static const std::vector<std::pair<std::wstring_view, std::wstring_view>>
        adjustments = {
            {L"muxc:", L"Microsoft.UI.Xaml.Controls."},
        };

    for (const auto& adjustment : adjustments) {
        if (type.starts_with(adjustment.first)) {
            auto result = std::wstring{adjustment.second};
            result += type.substr(adjustment.first.size());
            return result;
        }
    }

    return std::wstring{type};
}

void AddElementCustomizationRules(std::wstring_view target,
                                  std::vector<std::wstring> styles) {
    ElementCustomizationRules elementCustomizationRules;

    auto targetParts = SplitStringView(target, L" > ");

    bool first = true;
    bool hasVisualStateGroup = false;
    for (auto i = targetParts.rbegin(); i != targetParts.rend(); ++i) {
        const auto& targetPart = *i;

        auto matcher = ElementMatcherFromString(targetPart);
        matcher.type = AdjustTypeName(matcher.type);

        if (matcher.visualStateGroupName) {
            if (hasVisualStateGroup) {
                throw std::runtime_error(
                    "Element type can't have more than one visual state group");
            }

            hasVisualStateGroup = true;
        }

        if (first) {
            std::vector<StyleRule> styleRules;
            for (const auto& style : styles) {
                styleRules.push_back(StyleRuleFromString(style));
            }

            elementCustomizationRules.elementMatcher = std::move(matcher);
            elementCustomizationRules.propertyOverrides = std::move(styleRules);
        } else {
            elementCustomizationRules.parentElementMatchers.push_back(
                std::move(matcher));
        }

        first = false;
    }

    g_elementsCustomizationRules.push_back(
        std::move(elementCustomizationRules));
}

bool ProcessSingleTargetStylesFromSettings(
    int index,
    const StyleConstants& styleConstants) {
    string_setting_unique_ptr targetStringSetting(
        Wh_GetStringSetting(L"controlStyles[%d].target", index));
    if (!*targetStringSetting.get()) {
        return false;
    }

    // Skip if commented.
    if (targetStringSetting[0] == L'/' && targetStringSetting[1] == L'/') {
        return true;
    }

    ModLog(L"Processing styles for %s", targetStringSetting.get());

    std::vector<std::wstring> styles;

    for (int styleIndex = 0;; styleIndex++) {
        string_setting_unique_ptr styleSetting(Wh_GetStringSetting(
            L"controlStyles[%d].styles[%d]", index, styleIndex));
        if (!*styleSetting.get()) {
            break;
        }

        // Skip if commented.
        if (styleSetting[0] == L'/' && styleSetting[1] == L'/') {
            continue;
        }

        styles.push_back(
            ApplyStyleConstants(styleSetting.get(), styleConstants));
    }

    if (styles.size() > 0) {
        AddElementCustomizationRules(targetStringSetting.get(),
                                     std::move(styles));
    }

    return true;
}

void ProcessAllStylesFromSettings() {
    StyleConstants styleConstants = LoadStyleConstants({});

    for (int i = 0;; i++) {
        try {
            if (!ProcessSingleTargetStylesFromSettings(i, styleConstants)) {
                break;
            }
        } catch (winrt::hresult_error const& ex) {
            ModLog(L"Error %08X: %s", ex.code(), ex.message().c_str());
        } catch (std::exception const& ex) {
            ModLog(L"Error: %S", ex.what());
        }
    }
}

std::optional<ResourceVariableEntry> ParseResourceVariable(
    std::wstring_view entry,
    const StyleConstants& styleConstants) {
    // Skip if commented.
    if (entry.starts_with(L"//")) {
        return std::nullopt;
    }

    // Find the first '=' to split key and value.
    auto eqPos = entry.find(L'=');
    if (eqPos == entry.npos) {
        ModLog(L"Skipping entry with no '=': %.*s",
               static_cast<int>(entry.length()), entry.data());
        return std::nullopt;
    }

    auto keyPart = TrimStringView(entry.substr(0, eqPos));
    auto valueRaw = TrimStringView(entry.substr(eqPos + 1));
    auto value = ApplyStyleConstants(valueRaw, styleConstants);

    ResourceVariableTheme theme = ResourceVariableTheme::None;
    std::wstring key;

    // Check for @theme suffix in key part.
    auto atPos = keyPart.find(L'@');
    if (atPos != keyPart.npos) {
        key = TrimStringView(keyPart.substr(0, atPos));
        auto themePart = TrimStringView(keyPart.substr(atPos + 1));
        if (themePart == L"Dark") {
            theme = ResourceVariableTheme::Dark;
        } else if (themePart == L"Light") {
            theme = ResourceVariableTheme::Light;
        } else {
            ModLog(L"Unknown theme '%.*s', expected 'Dark' or 'Light'",
                   static_cast<int>(themePart.size()), themePart.data());
            return std::nullopt;
        }
    } else {
        key = std::wstring(keyPart);
    }

    return ResourceVariableEntry{std::move(key), std::move(value), theme};
}

constexpr std::wstring_view kThemeResourcePrefix = L"{ThemeResource ";

bool IsThemeResourceReference(std::wstring_view value) {
    return value.starts_with(kThemeResourcePrefix) && value.ends_with(L"}");
}

winrt::Windows::Foundation::IInspectable ResolveResourceVariableValue(
    ResourceDictionary resources,
    std::wstring_view value) {
    // Check for {ThemeResource X} syntax - look up the resource directly
    // to preserve dynamic theme-aware behavior.
    if (IsThemeResourceReference(value)) {
        auto resourceKey =
            value.substr(kThemeResourcePrefix.size(),
                         value.size() - kThemeResourcePrefix.size() - 1);
        return resources.Lookup(
            winrt::box_value(winrt::hstring(TrimStringView(resourceKey))));
    }

    // For other values, use boxed string (works for colors, etc.).
    return winrt::box_value(winrt::hstring(value));
}

// Returns true if a theme resource was added.
bool ProcessResourceVariableFromSetting(ResourceDictionary resources,
                                        ResourceDictionary darkDict,
                                        ResourceDictionary lightDict,
                                        const ResourceVariableEntry& entry) {
    auto boxedKey = winrt::box_value(entry.key);

    if (entry.theme != ResourceVariableTheme::None) {
        // Key@Dark= or Key@Light= - add to theme dict.
        auto value = ResolveResourceVariableValue(resources, entry.value);
        if (entry.theme == ResourceVariableTheme::Dark) {
            darkDict.Insert(boxedKey, value);
        } else {
            lightDict.Insert(boxedKey, value);
        }
        return true;
    }

    // key= - convert using existing resource type.
    auto existingResource = resources.TryLookup(boxedKey);
    if (!existingResource) {
        ModLog(L"Resource variable key '%s' not found, skipping",
               entry.key.c_str());
        return false;
    }

    if (!g_originalResourceValues.contains(entry.key)) {
        g_originalResourceValues[entry.key] = existingResource;
    }

    auto resourceClassName = winrt::get_class_name(existingResource);

    // Unwrap IReference<T> to get inner type name.
    if (resourceClassName.starts_with(L"Windows.Foundation.IReference`1<") &&
        resourceClassName.ends_with(L'>')) {
        size_t prefixSize = sizeof("Windows.Foundation.IReference`1<") - 1;
        resourceClassName =
            winrt::hstring(resourceClassName.data() + prefixSize,
                           resourceClassName.size() - prefixSize - 1);
    }

    resources.Insert(boxedKey, Markup::XamlBindingHelper::ConvertValue(
                                   Interop::TypeName{resourceClassName, {}},
                                   winrt::box_value(entry.value)));
    return false;
}

void RefreshThemeResourceEntries() {
    ScopedInFlightCall inFlightGuard(g_inFlightColorCallbacks);
    if (g_hookDrain.IsUnloading() ||
        g_themeResourceEntries.empty()) {
        return;
    }

    ModLog(L"Refreshing %Iu theme resource entries",
           g_themeResourceEntries.size());

    auto resources = Application::Current().Resources();

    auto darkDict = g_resourceVariablesThemeDict.ThemeDictionaries()
                        .TryLookup(winrt::box_value(L"Dark"))
                        .try_as<ResourceDictionary>();
    auto lightDict = g_resourceVariablesThemeDict.ThemeDictionaries()
                         .TryLookup(winrt::box_value(L"Light"))
                         .try_as<ResourceDictionary>();

    for (const auto& entry : g_themeResourceEntries) {
        try {
            auto boxedKey = winrt::box_value(entry.key);
            auto value = ResolveResourceVariableValue(resources, entry.value);

            if (entry.theme == ResourceVariableTheme::Dark && darkDict) {
                darkDict.Insert(boxedKey, value);
            } else if (entry.theme == ResourceVariableTheme::Light &&
                       lightDict) {
                lightDict.Insert(boxedKey, value);
            }
        } catch (winrt::hresult_error const& ex) {
            ModLog(L"Error refreshing '%s': %08X", entry.key.c_str(),
                   ex.code());
        }
    }
}

void ProcessResourceVariablesFromSettings() {
    StyleConstants styleConstants = LoadStyleConstants(std::vector<PCWSTR>{});

    auto resources = Application::Current().Resources();

    // Create theme dictionaries for @Dark/@Light resources.
    g_resourceVariablesThemeDict = ResourceDictionary();
    ResourceDictionary darkDict;
    ResourceDictionary lightDict;
    bool hasThemeResources = false;

    for (int i = 0;; i++) {
        string_setting_unique_ptr setting(
            Wh_GetStringSetting(L"themeResourceVariables[%d]", i));
        if (!*setting.get()) {
            break;
        }

        ModLog(L"Processing theme resource variable %s", setting.get());

        auto parsed = ParseResourceVariable(setting.get(), styleConstants);
        if (!parsed) {
            continue;
        }

        try {
            if (ProcessResourceVariableFromSetting(resources, darkDict,
                                                   lightDict, *parsed)) {
                hasThemeResources = true;

                // Track entries with {ThemeResource ...} for refresh on color
                // change.
                if (IsThemeResourceReference(parsed->value)) {
                    g_themeResourceEntries.push_back(*parsed);
                }
            }
        } catch (winrt::hresult_error const& ex) {
            ModLog(L"Error %08X: %s", ex.code(), ex.message().c_str());
        } catch (std::exception const& ex) {
            ModLog(L"Error: %S", ex.what());
        }
    }

    if (hasThemeResources) {
        g_resourceVariablesThemeDict.ThemeDictionaries().Insert(
            winrt::box_value(L"Dark"), darkDict);
        g_resourceVariablesThemeDict.ThemeDictionaries().Insert(
            winrt::box_value(L"Light"), lightDict);
        resources.MergedDictionaries().Append(g_resourceVariablesThemeDict);
    }

    // Register for color changes to refresh theme resource references.
    if (!g_themeResourceEntries.empty()) {
        if (auto dispatcherQueue =
                winrt::Windows::System::DispatcherQueue::GetForCurrentThread()) {
            g_uiSettings = winrt::Windows::UI::ViewManagement::UISettings();
            g_colorValuesChangedToken =
                g_uiSettings.ColorValuesChanged([dispatcherQueue](auto&&, auto&&) {
                    ScopedInFlightCall inFlightGuard(g_inFlightColorCallbacks);
                    if (g_hookDrain.IsUnloading()) {
                        return;
                    }
                    dispatcherQueue.TryEnqueue([]() {
                        ScopedInFlightCall queuedGuard(
                            g_inFlightColorCallbacks);
                        if (g_hookDrain.IsUnloading()) {
                            return;
                        }
                        RefreshThemeResourceEntries();
                    });
                });
        }
    }
}

void UninitializeResourceVariables() {
    // Unregister color change handler.
    if (g_colorValuesChangedToken) {
        g_uiSettings.ColorValuesChanged(g_colorValuesChangedToken);
        g_colorValuesChangedToken = {};
    }
    g_uiSettings = nullptr;
    g_themeResourceEntries.clear();

    // Restore original resource values.
    auto resources = Application::Current().Resources();
    for (const auto& [key, originalValue] : g_originalResourceValues) {
        try {
            resources.Insert(winrt::box_value(key), originalValue);
        } catch (...) {
            HRESULT hr = winrt::to_hresult();
            ModLog(L"Error %08X", hr);
        }
    }
    g_originalResourceValues.clear();

    // Remove our merged theme dictionary.
    if (g_resourceVariablesThemeDict) {
        auto merged = resources.MergedDictionaries();
        uint32_t index;
        if (merged.IndexOf(g_resourceVariablesThemeDict, index)) {
            merged.RemoveAt(index);
        }
        g_resourceVariablesThemeDict = nullptr;
    }
}

// Candidate 4: reference feedback glyphs and hover states; native controls stay put.
#include <winrt/Windows.UI.Xaml.Hosting.h>
#include <winrt/Windows.UI.Xaml.Input.h>
#include <winrt/Windows.UI.Xaml.Controls.Primitives.h>
#include <winrt/Windows.UI.Xaml.Shapes.h>
#include <winrt/Windows.UI.Xaml.Data.h>
#include <winrt/Windows.UI.Xaml.Automation.Peers.h>
#include <winrt/Windows.UI.Xaml.Automation.Provider.h>
#include <winrt/Windows.UI.Text.h>
#include <winrt/Windows.UI.Composition.h>
#include <memory>

namespace win10lock {
namespace x = winrt::Windows::UI::Xaml;
namespace c = x::Controls;
namespace m = x::Media;
namespace f = winrt::Windows::Foundation;
namespace comp = winrt::Windows::UI::Composition;
using x::Hosting::ElementCompositionPreview;

static x::FrameworkElement Child(x::DependencyObject const& parent, int index) {
    if (!parent || index < 0 || index >= m::VisualTreeHelper::GetChildrenCount(parent)) return nullptr;
    return m::VisualTreeHelper::GetChild(parent,index).try_as<x::FrameworkElement>();
}
static x::FrameworkElement Find(x::DependencyObject const& root, std::wstring_view name) {
    if (!root) return nullptr;
    std::vector<x::DependencyObject> pending{root};
    for (unsigned n=0; !pending.empty() && n<4096; ++n) {
        auto node=pending.back(); pending.pop_back();
        if (auto fe=node.try_as<x::FrameworkElement>(); fe && fe.Name()==name) return fe;
        for (int i=m::VisualTreeHelper::GetChildrenCount(node); i-- > 0;)
            pending.push_back(m::VisualTreeHelper::GetChild(node,i));
    }
    return nullptr;
}
static x::FrameworkElement Ancestor(x::FrameworkElement node, std::wstring_view name) {
    for (unsigned i=0; node && i<100; ++i) {
        if (node.Name()==name) return node;
        auto parent=m::VisualTreeHelper::GetParent(node);
        node=parent ? parent.try_as<x::FrameworkElement>() : nullptr;
    }
    return nullptr;
}
static void RestoreValue(x::FrameworkElement const& node,x::DependencyProperty const& property,
                         f::IInspectable const& value) {
    if (value==x::DependencyProperty::UnsetValue()) node.ClearValue(property);
    else node.SetValue(property,value);
}
static x::Data::Binding SourceBinding(f::IInspectable const& source,const wchar_t* path) {
    x::Data::Binding binding;
    binding.Source(source); binding.Path(x::PropertyPath(path));
    binding.Mode(x::Data::BindingMode::OneWay);
    return binding;
}

struct Badge : std::enable_shared_from_this<Badge> {
    bool active=true;
    winrt::weak_ref<x::FrameworkElement> owner,paint,backdrop,feedback;
    winrt::weak_ref<c::Grid> host;
    winrt::weak_ref<c::StackPanel> expanded;
    winrt::weak_ref<c::TextBlock> sourceLocation;
    winrt::weak_ref<c::TextBlock> sourceCopyright,sourcePrompt;
    winrt::weak_ref<x::FrameworkElement> copyrightContainer;
    winrt::weak_ref<c::Button> title;
    c::Grid badge{nullptr};
    x::Shapes::Ellipse circle{nullptr};
    c::Canvas locationOverlay{nullptr};
    c::HyperlinkButton locationLink{nullptr};
    c::TextBlock locationText{nullptr};
    c::TextBlock copyrightText{nullptr};
    c::StackPanel headerBlock{nullptr},captionBlock{nullptr};
    x::Shapes::Line separator{nullptr};
    f::IInspectable oldCopyrightVisibility{nullptr};
    x::Data::Binding oldCopyrightVisibilityBinding{nullptr};
    f::IInspectable oldPaintOpacity{nullptr},oldFeedbackMargin{nullptr};
    x::Data::Binding oldMarginBinding{nullptr};
    x::Thickness baselineMargin{},appliedMargin{};
    bool changedMargin=false;
    comp::CompositionPropertySet gate{nullptr};
    comp::Visual circleVisual{nullptr},locationVisual{nullptr};
    bool circleAnimation=false,locationAnimation=false;
    int64_t visibilityToken=0,textToken=0;
    bool watchingVisibility=false,watchingText=false;
    int64_t copyrightToken=0;
    bool watchingCopyright=false,changedCopyrightVisibility=false;
    winrt::event_token layoutToken{},clickToken{};

    void UpdateGate() noexcept {
        if (!active) return;
        try {
            auto node=backdrop.get();
            gate.InsertScalar(L"Visible",node && node.Visibility()==x::Visibility::Visible ? 1.0f : 0.0f);
        } catch (...) {}
    }
    void PositionLocation() noexcept {
        if (!active || !locationOverlay || !headerBlock) return;
        try {
            auto panel=expanded.get(); if (!panel) return;
            // Windows 10 starts this block immediately after the heading text,
            // not after the separate Windows 11 title button's bottom inset.
            double top=-12;
            if (auto prompt=sourcePrompt.get(); prompt && prompt.ActualHeight()>0)
                top=prompt.TransformToVisual(panel).TransformPoint({0,0}).Y+prompt.ActualHeight();
            double desired=top-locationOverlay.TransformToVisual(panel).TransformPoint({0,0}).Y;
            double current=c::Canvas::GetTop(headerBlock);
            if (std::isfinite(desired) && (!std::isfinite(current) || std::abs(current-desired)>0.01))
                c::Canvas::SetTop(headerBlock,desired);
            if (auto presenter=feedback.get()) {
                auto margin=baselineMargin;
                if (headerBlock.Visibility()==x::Visibility::Visible)
                    margin.Top+=std::max(0.0,top+headerBlock.DesiredSize().Height-panel.Padding().Top);
                if (presenter.Margin()!=margin) presenter.Margin(margin);
                appliedMargin=margin; changedMargin=true;
            }
        } catch (...) {}
    }
    void UpdateLocation() noexcept {
        if (!active || !headerBlock) return;
        try {
            auto text=sourceLocation.get();
            auto credit=sourceCopyright.get();
            bool hasLocation=text && !text.Text().empty(),hasCopyright=credit && !credit.Text().empty();
            locationText.Visibility(hasLocation ? x::Visibility::Visible : x::Visibility::Collapsed);
            copyrightText.Visibility(hasCopyright ? x::Visibility::Visible : x::Visibility::Collapsed);
            headerBlock.Visibility(hasLocation || hasCopyright ? x::Visibility::Visible : x::Visibility::Collapsed);
            headerBlock.Measure({276,std::numeric_limits<float>::infinity()});
            PositionLocation();
        } catch (...) {}
    }
    void InvokeLocation() noexcept {
        if (!active) return;
        try {
            auto button=title.get();
            if (!button || !button.IsEnabled()) return;
            auto peer=x::Automation::Peers::FrameworkElementAutomationPeer::FromElement(button);
            if (!peer) peer=x::Automation::Peers::ButtonAutomationPeer(button);
            auto provider=peer.GetPattern(x::Automation::Peers::PatternInterface::Invoke)
                .try_as<x::Automation::Provider::IInvokeProvider>();
            if (provider) provider.Invoke();
        } catch (winrt::hresult_error const& e) {
            ModLog(L"Windows 10 location: native title action unavailable (%08X)",e.code());
        } catch (...) {}
    }
    void Dispose() noexcept {
        if (!active) return;
        active=false; // Already-copied event delegates become harmless.
        try { if (auto node=backdrop.get(); node && watchingVisibility)
            node.UnregisterPropertyChangedCallback(x::UIElement::VisibilityProperty(),visibilityToken);
        } catch (...) {}
        try { if (auto text=sourceLocation.get(); text && watchingText)
            text.UnregisterPropertyChangedCallback(c::TextBlock::TextProperty(),textToken);
        } catch (...) {}
        try { if (auto text=sourceCopyright.get(); text && watchingCopyright)
            text.UnregisterPropertyChangedCallback(c::TextBlock::TextProperty(),copyrightToken);
        } catch (...) {}
        try { if (locationOverlay && layoutToken.value) locationOverlay.LayoutUpdated(layoutToken); } catch (...) {}
        try { if (locationLink && clickToken.value) locationLink.Click(clickToken); } catch (...) {}
        try { if (circleVisual && circleAnimation) circleVisual.StopAnimation(L"Opacity"); } catch (...) {}
        try { if (locationVisual && locationAnimation) locationVisual.StopAnimation(L"Opacity"); } catch (...) {}
        try { if (locationText) locationText.ClearValue(c::TextBlock::TextProperty()); } catch (...) {}
        try { if (copyrightText) copyrightText.ClearValue(c::TextBlock::TextProperty()); } catch (...) {}
        try { if (locationLink) locationLink.ClearValue(c::Control::IsEnabledProperty()); } catch (...) {}
        try { if (auto node=paint.get(); node && oldPaintOpacity)
            RestoreValue(node,x::UIElement::OpacityProperty(),oldPaintOpacity);
        } catch (...) {}
        try { if (auto presenter=feedback.get(); presenter && changedMargin && presenter.Margin()==appliedMargin) {
            if (oldMarginBinding) presenter.SetBinding(x::FrameworkElement::MarginProperty(),oldMarginBinding);
            else RestoreValue(presenter,x::FrameworkElement::MarginProperty(),oldFeedbackMargin);
        }} catch (...) {}
        try { if (auto container=copyrightContainer.get(); container && changedCopyrightVisibility &&
                container.Visibility()==x::Visibility::Collapsed) {
            if (oldCopyrightVisibilityBinding) container.SetBinding(x::UIElement::VisibilityProperty(),oldCopyrightVisibilityBinding);
            else RestoreValue(container,x::UIElement::VisibilityProperty(),oldCopyrightVisibility);
        }} catch (...) {}
        try { if (auto panel=expanded.get(); panel && locationOverlay) {
            uint32_t i; if (panel.Children().IndexOf(locationOverlay,i)) panel.Children().RemoveAt(i);
        }} catch (...) {}
        try { if (auto grid=host.get(); grid && badge) {
            uint32_t i; if (grid.Children().IndexOf(badge,i)) grid.Children().RemoveAt(i);
        }} catch (...) {}
        locationVisual=nullptr; circleVisual=nullptr; gate=nullptr;
        locationText=nullptr; copyrightText=nullptr; locationLink=nullptr; locationOverlay=nullptr;
        captionBlock=nullptr; headerBlock=nullptr; separator=nullptr;
        circle=nullptr; badge=nullptr;
    }
    ~Badge() { Dispose(); }

    static std::shared_ptr<Badge> Create(x::FrameworkElement const& owner,c::Grid const& host,
        x::FrameworkElement const& paint,x::FrameworkElement const& background,
        c::StackPanel const& panel=nullptr,c::TextBlock const& location=nullptr,
        c::Button const& title=nullptr,x::FrameworkElement const& feedback=nullptr,
        c::TextBlock const& copyright=nullptr,c::TextBlock const& prompt=nullptr,
        x::FrameworkElement const& creditGroup=nullptr) {
        auto state=std::make_shared<Badge>();
        state->owner=owner; state->host=host; state->paint=paint; state->backdrop=background;
        state->oldPaintOpacity=paint.ReadLocalValue(x::UIElement::OpacityProperty());
        state->badge=c::Grid(); state->badge.Name(L"Win10SpotlightBadge");
        state->badge.Width(32); state->badge.Height(32);
        state->badge.HorizontalAlignment(x::HorizontalAlignment::Left);
        state->badge.VerticalAlignment(x::VerticalAlignment::Top);
        state->badge.IsHitTestVisible(false);
        c::Canvas::SetZIndex(state->badge,10);
        state->circle=x::Shapes::Ellipse(); state->circle.Name(L"Win10SpotlightCircle");
        state->circle.Width(32); state->circle.Height(32);
        state->circle.Fill(m::SolidColorBrush(winrt::Windows::UI::Color{255,23,23,23}));
        state->badge.Children().Append(state->circle);
        c::TextBlock glyph;
        glyph.Text(title ? L"\uE722" : L"\uE721");
        glyph.FontFamily(m::FontFamily(L"/Assets/LockMDL2.ttf#Lock MDL2 Assets"));
        glyph.FontSize(16); glyph.LineHeight(16); glyph.Width(16); glyph.Height(16);
        glyph.Foreground(m::SolidColorBrush(winrt::Windows::UI::Color{255,255,255,255}));
        glyph.HorizontalAlignment(x::HorizontalAlignment::Center);
        glyph.VerticalAlignment(x::VerticalAlignment::Center);
        glyph.TextAlignment(x::TextAlignment::Center);
        state->badge.Children().Append(glyph);

        auto backgroundVisual=ElementCompositionPreview::GetElementVisual(background);
        auto compositor=backgroundVisual.Compositor();
        state->gate=compositor.CreatePropertySet(); state->UpdateGate();
        state->circleVisual=ElementCompositionPreview::GetElementVisual(state->circle);
        auto fade=compositor.CreateExpressionAnimation(
            L"idle + (hover-idle) * Clamp(background.Opacity,0.0,1.0) * state.Visible");
        fade.SetScalarParameter(L"idle",77.0f/255.0f);
        fade.SetScalarParameter(L"hover",153.0f/255.0f);
        fade.SetReferenceParameter(L"background",backgroundVisual);
        fade.SetReferenceParameter(L"state",state->gate);
        state->circleVisual.StartAnimation(L"Opacity",fade);
        state->circleAnimation=true;
        std::weak_ptr<Badge> weak=state;
        state->visibilityToken=background.RegisterPropertyChangedCallback(x::UIElement::VisibilityProperty(),
            [weak](auto const&,auto const&) noexcept { if (auto self=weak.lock()) self->UpdateGate(); });
        state->watchingVisibility=true;

        if (panel && location && title && feedback) {
            state->expanded=panel; state->sourceLocation=location; state->title=title; state->feedback=feedback;
            state->sourceCopyright=copyright; state->sourcePrompt=prompt;
            state->baselineMargin=feedback.Margin();
            state->oldFeedbackMargin=feedback.ReadLocalValue(x::FrameworkElement::MarginProperty());
            if (auto binding=feedback.GetBindingExpression(x::FrameworkElement::MarginProperty()))
                state->oldMarginBinding=binding.ParentBinding();
            state->locationOverlay=c::Canvas(); state->locationOverlay.Name(L"Win10SpotlightLocationOverlay");
            state->locationOverlay.Width(276); state->locationOverlay.Height(0);
            state->locationOverlay.HorizontalAlignment(x::HorizontalAlignment::Left);
            state->locationOverlay.VerticalAlignment(x::VerticalAlignment::Top);
            c::Canvas::SetZIndex(state->locationOverlay,10);
            state->locationText=c::TextBlock(); state->locationText.Name(L"Win10SpotlightLocationText");
            state->locationText.FontFamily(m::FontFamily(L"Segoe UI"));
            state->locationText.FontSize(24); state->locationText.LineHeight(0);
            state->locationText.FontWeight(winrt::Windows::UI::Text::FontWeights::Light());
            state->locationText.Margin({0,2,0,0});
            state->locationText.TextWrapping(x::TextWrapping::WrapWholeWords);
            state->locationText.TextAlignment(x::TextAlignment::Left);
            state->locationText.TextDecorations(winrt::Windows::UI::Text::TextDecorations::None);
            state->locationText.SetBinding(c::TextBlock::TextProperty(),SourceBinding(location,L"Text"));
            state->copyrightText=c::TextBlock(); state->copyrightText.Name(L"Win10SpotlightCopyrightText");
            state->copyrightText.FontFamily(m::FontFamily(L"Segoe UI"));
            state->copyrightText.FontSize(12); state->copyrightText.FontWeight(winrt::Windows::UI::Text::FontWeights::Normal());
            state->copyrightText.Margin({0,5,0,0});
            state->copyrightText.TextWrapping(x::TextWrapping::WrapWholeWords);
            state->copyrightText.TextAlignment(x::TextAlignment::Left);
            state->copyrightText.Foreground(m::SolidColorBrush(winrt::Windows::UI::Color{153,255,255,255}));
            if (copyright) state->copyrightText.SetBinding(c::TextBlock::TextProperty(),SourceBinding(copyright,L"Text"));
            state->captionBlock=c::StackPanel();
            state->captionBlock.Children().Append(state->locationText);
            state->captionBlock.Children().Append(state->copyrightText);
            state->locationLink=c::HyperlinkButton(); state->locationLink.Name(L"Win10SpotlightLocationLink");
            state->locationLink.MaxWidth(276);
            state->locationLink.HorizontalAlignment(x::HorizontalAlignment::Left);
            state->locationLink.VerticalAlignment(x::VerticalAlignment::Top);
            state->locationLink.MinWidth(0); state->locationLink.MinHeight(0);
            state->locationLink.Padding({8,4,8,4});
            state->locationLink.Foreground(m::SolidColorBrush(winrt::Windows::UI::Color{255,255,255,255}));
            state->locationLink.Template(x::Markup::XamlReader::Load(LR"(<ControlTemplate
                xmlns="http://schemas.microsoft.com/winfx/2006/xaml/presentation"
                xmlns:x="http://schemas.microsoft.com/winfx/2006/xaml" TargetType="HyperlinkButton">
                <Border x:Name="HeaderBackdrop" Background="Transparent" Padding="{TemplateBinding Padding}">
                  <VisualStateManager.VisualStateGroups>
                    <VisualStateGroup x:Name="CommonStates">
                      <VisualState x:Name="Normal"/>
                      <VisualState x:Name="PointerOver"><VisualState.Setters>
                        <Setter Target="HeaderBackdrop.Background" Value="#33FFFFFF"/>
                      </VisualState.Setters></VisualState>
                      <VisualState x:Name="Pressed"><VisualState.Setters>
                        <Setter Target="HeaderBackdrop.Background" Value="#33FFFFFF"/>
                      </VisualState.Setters></VisualState>
                      <VisualState x:Name="Disabled"/>
                    </VisualStateGroup>
                  </VisualStateManager.VisualStateGroups>
                  <ContentPresenter Content="{TemplateBinding Content}" Foreground="{TemplateBinding Foreground}"
                      HorizontalAlignment="Left" VerticalAlignment="Top"/>
                </Border>
                </ControlTemplate>)").as<c::ControlTemplate>());
            state->locationLink.Content(state->captionBlock);
            state->locationLink.SetBinding(c::Control::IsEnabledProperty(),SourceBinding(title,L"IsEnabled"));
            state->separator=x::Shapes::Line(); state->separator.Name(L"Win10SpotlightSeparator");
            state->separator.X1(0); state->separator.X2(255);
            state->separator.Stroke(m::SolidColorBrush(winrt::Windows::UI::Color{255,255,255,255}));
            state->separator.StrokeThickness(1); state->separator.Opacity(0.7);
            state->separator.Margin({0,25,0,0});
            state->headerBlock=c::StackPanel(); state->headerBlock.Name(L"Win10SpotlightHeader");
            state->headerBlock.Width(276);
            state->headerBlock.Children().Append(state->locationLink);
            state->headerBlock.Children().Append(state->separator);
            state->locationOverlay.Children().Append(state->headerBlock);
            panel.Children().Append(state->locationOverlay); // native children keep their indices
            if (copyright) {
                auto container=creditGroup;
                uint32_t nativeIndex;
                if (container && panel.Children().IndexOf(container,nativeIndex)) {
                    state->copyrightContainer=container;
                    state->oldCopyrightVisibility=container.ReadLocalValue(x::UIElement::VisibilityProperty());
                    if (auto binding=container.GetBindingExpression(x::UIElement::VisibilityProperty()))
                        state->oldCopyrightVisibilityBinding=binding.ParentBinding();
                    state->changedCopyrightVisibility=true;
                    container.Visibility(x::Visibility::Collapsed);
                }
            }
            auto contentVisual=ElementCompositionPreview::GetElementVisual(panel);
            state->locationVisual=ElementCompositionPreview::GetElementVisual(state->headerBlock);
            // The parent already contributes E. Avoid a squared fade: output=min(B,E).
            auto locationFade=compositor.CreateExpressionAnimation(
                L"state.Visible * Clamp(background.Opacity / Max(content.Opacity,0.0001),0.0,1.0)");
            locationFade.SetReferenceParameter(L"state",state->gate);
            locationFade.SetReferenceParameter(L"background",backgroundVisual);
            locationFade.SetReferenceParameter(L"content",contentVisual);
            state->locationVisual.StartAnimation(L"Opacity",locationFade);
            state->locationAnimation=true;
            state->textToken=location.RegisterPropertyChangedCallback(c::TextBlock::TextProperty(),
                [weak](auto const&,auto const&) noexcept { if (auto self=weak.lock()) self->UpdateLocation(); });
            state->watchingText=true;
            if (copyright) {
                state->copyrightToken=copyright.RegisterPropertyChangedCallback(c::TextBlock::TextProperty(),
                    [weak](auto const&,auto const&) noexcept { if (auto self=weak.lock()) self->UpdateLocation(); });
                state->watchingCopyright=true;
            }
            state->layoutToken=state->locationOverlay.LayoutUpdated(
                [weak](auto const&,auto const&) noexcept { if (auto self=weak.lock()) self->PositionLocation(); });
            state->clickToken=state->locationLink.Click(
                [weak](auto const&,auto const&) noexcept { if (auto self=weak.lock()) self->InvokeLocation(); });
            state->UpdateLocation();
        }
        paint.Opacity(0);
        host.Children().Append(state->badge);
        return state;
    }
};

// A text glyph retains the installed MDL2 font's metrics and rendering. Append
// it after both native PathIcons, preserving their indices and native actions.
struct FeedbackIcon {
    winrt::weak_ref<c::Grid> host;
    c::TextBlock glyph{nullptr};
    struct Original {
        winrt::weak_ref<c::PathIcon> icon;
        f::IInspectable visibility{nullptr};
        x::Data::Binding binding{nullptr};
    };
    std::vector<Original> originals;
    void Dispose() noexcept {
        auto saved=std::move(originals);
        for (auto const& value:saved) try {
            if (auto icon=value.icon.get(); icon && icon.Visibility()==x::Visibility::Collapsed) {
                if (value.binding) icon.SetBinding(x::UIElement::VisibilityProperty(),value.binding);
                else RestoreValue(icon,x::UIElement::VisibilityProperty(),value.visibility);
            }
        } catch (...) {}
        try { if (auto grid=host.get(); grid && glyph) {
            uint32_t i; if (grid.Children().IndexOf(glyph,i)) grid.Children().RemoveAt(i);
        }} catch (...) {}
        glyph=nullptr;
    }
    ~FeedbackIcon() { Dispose(); }
    static std::unique_ptr<FeedbackIcon> Create(c::Grid const& grid,bool dislike) {
        auto state=std::make_unique<FeedbackIcon>(); state->host=grid;
        for (auto child:grid.Children()) if (auto icon=child.try_as<c::PathIcon>()) {
            Original original; original.icon=icon;
            original.visibility=icon.ReadLocalValue(x::UIElement::VisibilityProperty());
            if (auto expression=icon.GetBindingExpression(x::UIElement::VisibilityProperty()))
                original.binding=expression.ParentBinding();
            state->originals.push_back(std::move(original));
            icon.Visibility(x::Visibility::Collapsed);
        }
        if (state->originals.empty()) return nullptr;
        state->glyph=c::TextBlock(); state->glyph.Name(L"Win10FeedbackGlyph");
        state->glyph.Text(dislike ? L"\uEA92" : L"\uE006");
        state->glyph.FontFamily(m::FontFamily(L"Segoe MDL2 Assets"));
        state->glyph.FontSize(16); state->glyph.LineHeight(18);
        state->glyph.Width(16); state->glyph.Height(18);
        state->glyph.Foreground(m::SolidColorBrush(winrt::Windows::UI::Color{255,204,204,204}));
        state->glyph.HorizontalAlignment(x::HorizontalAlignment::Center);
        state->glyph.VerticalAlignment(x::VerticalAlignment::Center);
        state->glyph.IsHitTestVisible(false);
        grid.Children().Append(state->glyph);
        return state;
    }
};

struct Fade {
    winrt::weak_ref<x::FrameworkElement> target,source;
    comp::Visual visual{nullptr};
    bool started=false;
    void Dispose() noexcept {
        try { if (visual && started) {
            visual.StopAnimation(L"Opacity");
            if (auto node=target.get()) visual.Opacity(static_cast<float>(node.Opacity()));
        }} catch (...) {}
        started=false; visual=nullptr;
    }
    ~Fade() { Dispose(); }
};
struct Context : std::enable_shared_from_this<Context> {
    bool spotlight=false,fade=false,busy=false,stopping=false;
    unsigned attempts=0;
    x::DispatcherTimer timer{nullptr};
    winrt::event_token tick{};
    std::unordered_map<InstanceHandle,winrt::weak_ref<x::FrameworkElement>> nodes;
    std::unordered_map<InstanceHandle,std::shared_ptr<Badge>> badges;
    std::unordered_map<InstanceHandle,std::unique_ptr<Fade>> fades;
    std::unordered_map<InstanceHandle,std::unique_ptr<FeedbackIcon>> feedbackIcons;
    static std::shared_ptr<Context> Create(bool spotlight,bool fade) {
        auto self=std::make_shared<Context>(); self->spotlight=spotlight; self->fade=fade;
        self->timer=x::DispatcherTimer(); self->timer.Interval(std::chrono::milliseconds(250));
        std::weak_ptr<Context> weak=self;
        self->tick=self->timer.Tick([weak](auto const&,auto const&) noexcept {
            if (auto locked=weak.lock()) locked->Update();
        });
        return self;
    }
    void Stop() noexcept {
        if (stopping) return;
        stopping=true;
        try { timer.Stop(); timer.Tick(tick); } catch (...) {}
        // Detach containers before restoring XAML can re-enter diagnostics.
        auto oldBadges=std::move(badges); auto oldFades=std::move(fades); nodes.clear();
        auto oldIcons=std::move(feedbackIcons);
        for (auto& [_,state]:oldBadges) state->Dispose();
        for (auto& [_,state]:oldFades) state->Dispose();
        for (auto& [_,state]:oldIcons) state->Dispose();
    }
    ~Context() { Stop(); }
    void Schedule() { if (!busy && !stopping) { attempts=0; timer.Start(); } }
    bool Remove(InstanceHandle handle) {
        auto badge=badges.extract(handle); auto fade=fades.extract(handle);
        bool hadNode=nodes.erase(handle)>0;
        auto icon=feedbackIcons.extract(handle);
        if (badge) badge.mapped()->Dispose();
        if (fade) fade.mapped()->Dispose();
        if (icon) icon.mapped()->Dispose();
        return hadNode || !badge.empty() || !fade.empty() || !icon.empty();
    }
    bool InstallFeedbackIcon(InstanceHandle handle,x::FrameworkElement const& owner) {
        auto root=Child(owner,0).try_as<c::Grid>(); if (!root) return false;
        c::Grid host{nullptr};
        for (auto child:root.Children()) if (auto grid=child.try_as<c::Grid>()) {
            for (auto entry:grid.Children()) if (entry.try_as<c::PathIcon>()) { host=grid; break; }
            if (host) break;
        }
        if (!host) return false;
        if (auto it=feedbackIcons.find(handle); it!=feedbackIcons.end()) {
            if (it->second->host.get()==host) return true;
            auto old=feedbackIcons.extract(it); old.mapped()->Dispose();
        }
        auto state=FeedbackIcon::Create(host,owner.Name()==L"DislikeButton");
        if (!state) return false;
        if (stopping) { state->Dispose(); return true; }
        feedbackIcons.emplace(handle,std::move(state));
        return true;
    }
    bool InstallBadge(InstanceHandle handle,x::FrameworkElement const& owner) {
        auto host=Child(owner,0).try_as<c::Grid>(); if (!host) return false;
        if (auto it=badges.find(handle); it!=badges.end()) {
            if (it->second->host.get()==host && it->second->paint.get()) return true;
            auto old=badges.extract(it); old.mapped()->Dispose();
        }
        auto spot=Find(host,L"Spot"),background=Find(host,L"ExpandoBackground");
        if (!spot || !background) return false;
        bool info=winrt::get_class_name(owner)==L"LockApp.InfoHotspot";
        auto paint=info ? m::VisualTreeHelper::GetParent(spot).try_as<x::FrameworkElement>() : Child(Child(spot,0),0);
        if (!paint) return false;
        auto panel=info ? Find(host,L"ExpandedContentParent").try_as<c::StackPanel>() : nullptr;
        auto location=info ? Find(host,L"TitleText").try_as<c::TextBlock>() : nullptr;
        auto title=info ? Find(host,L"Title").try_as<c::Button>() : nullptr;
        auto feedback=info ? Find(host,L"FeedbackSpotArea") : nullptr;
        if (info && (!panel || !location || !title || !feedback)) return false;
        c::TextBlock copyright{nullptr},prompt{nullptr};
        x::FrameworkElement creditGroup{nullptr};
        if (info) {
            for (auto child:panel.Children()) if (auto stack=child.try_as<c::StackPanel>())
                for (auto entry:stack.Children()) if (auto text=entry.try_as<c::TextBlock>()) { copyright=text; creditGroup=stack; break; }
            auto header=m::VisualTreeHelper::GetParent(location).try_as<c::StackPanel>();
            if (header) for (auto child:header.Children())
                if (auto text=child.try_as<c::TextBlock>(); text && text!=location) { prompt=text; break; }
        }
        auto state=Badge::Create(owner,host,paint,background,panel,location,title,feedback,copyright,prompt,creditGroup);
        if (stopping) { state->Dispose(); return true; }
        badges.emplace(handle,std::move(state));
        ModLog(L"Windows 10 animated Spotlight attached: %s",owner.Name().c_str());
        return true;
    }
    bool InstallFade(InstanceHandle handle,x::FrameworkElement const& target) {
        if (stopping) return false;
        auto clock=Find(Ancestor(target,L"LockScreenTextContent"),L"TimeAndDatePanel");
        if (!clock) return false;
        if (auto it=fades.find(handle); it!=fades.end()) {
            if (it->second->source.get()==clock && it->second->target.get()==target) return true;
            auto old=fades.extract(it); old.mapped()->Dispose();
        }
        auto state=std::make_unique<Fade>();
        auto source=ElementCompositionPreview::GetElementVisual(clock);
        state->visual=ElementCompositionPreview::GetElementVisual(target);
        state->source=clock; state->target=target;
        auto animation=state->visual.Compositor().CreateExpressionAnimation(L"clock.Opacity");
        animation.SetReferenceParameter(L"clock",source);
        state->visual.StartAnimation(L"Opacity",animation); state->started=true;
        if (stopping) { state->Dispose(); return true; }
        fades.emplace(handle,std::move(state)); return true;
    }
    void Update() noexcept {
        if (busy || stopping) return;
        busy=true; bool pending=false;
        try {
            auto snapshot=nodes;
            for (auto const& [handle,weak]:snapshot) {
                if (stopping) break;
                auto node=weak.get(); if (!node) { Remove(handle); continue; }
                try {
                    auto type=winrt::get_class_name(node);
                    if (spotlight && (type==L"LockApp.Hotspot" || type==L"LockApp.InfoHotspot"))
                        pending|=!InstallBadge(handle,node);
                    if (spotlight && type==L"LockApp.LikeDislikeButton" &&
                        (node.Name()==L"LikeButton" || node.Name()==L"DislikeButton"))
                        pending|=!InstallFeedbackIcon(handle,node);
                    if (stopping) break;
                    auto name=node.Name();
                    if (fade && (name==L"WidgetCanvasPanel" || name==L"MediaControlsContainer"))
                        pending|=!InstallFade(handle,node);
                } catch (winrt::hresult_error const& e) {
                    pending=true;
                    if (!attempts) ModLog(L"Windows 10 helper waiting: %08X",e.code());
                }
            }
        } catch (...) { pending=true; }
        busy=false;
        if (!pending || stopping || ++attempts>=80) try { timer.Stop(); } catch (...) {}
    }
};
thread_local std::shared_ptr<Context> context;
} // namespace win10lock

void Win10Initialize() {
    bool spotlight=Wh_GetIntSetting(L"win10Spotlight")!=0;
    bool fade=Wh_GetIntSetting(L"syncDismissalFade")!=0;
    if (spotlight || fade) win10lock::context=win10lock::Context::Create(spotlight,fade);
}
void Win10Uninitialize() {
    auto old=std::move(win10lock::context); if (old) old->Stop();
}
void Win10TrackElement(InstanceHandle handle,winrt::Windows::UI::Xaml::FrameworkElement element) {
    auto ctx=win10lock::context; if (!ctx || ctx->stopping) return;
    auto type=winrt::get_class_name(element); auto name=element.Name();
    if (type==L"LockApp.Hotspot" || type==L"LockApp.InfoHotspot" || type==L"LockApp.LikeDislikeButton" ||
        name==L"WidgetCanvasPanel" || name==L"MediaControlsContainer") {
        ctx->nodes[handle]=element;
        ctx->Schedule();
    }
}
void Win10RemoveElement(InstanceHandle handle) {
    auto ctx=win10lock::context; if (!ctx || ctx->stopping) return;
    if (ctx->Remove(handle)) ctx->Schedule();
}



void UninitializeForCurrentThread() {
    Win10Uninitialize();
    // Clear failed image brushes list for this thread (revokers will
    // automatically unregister).
    g_failedImageBrushesForThread.failedImageBrushes.clear();
    g_failedImageBrushesForThread.dispatcher = nullptr;

    for (const auto& [handle, elementCustomizationState] :
         g_elementsCustomizationState) {
        auto element = elementCustomizationState.element.get();

        for (const auto& [visualStateGroupOptionalWeakPtrIter, stateIter] :
             elementCustomizationState.perVisualStateGroup) {
            RestoreCustomizationsForVisualStateGroup(
                element, visualStateGroupOptionalWeakPtrIter, stateIter);
        }
    }

    g_elementsCustomizationState.clear();

    g_elementsCustomizationRules.clear();

    UninitializeResourceVariables();

    g_initializedForThread = false;
    {
        std::lock_guard<std::mutex> lock(g_initializedThreadsMutex);
        g_initializedThreadIds.erase(GetCurrentThreadId());
    }
}

void UninitializeSettingsAndTapOnCurrentThread() {
    winrt::com_ptr<VisualTreeWatcher> watcher;
    {
        std::lock_guard<std::mutex> lock(g_visualTreeWatcherMutex);
        watcher = std::move(g_visualTreeWatcher);
    }
    if (watcher) {
        watcher->UnadviseVisualTreeChange();
    }

    g_initialized = false;
}

bool UninitializeSettingsAndTap() {
    const DWORD uiTid = g_tapUiThreadId.load(std::memory_order_acquire);
    if (uiTid == 0 || uiTid == GetCurrentThreadId()) {
        UninitializeSettingsAndTapOnCurrentThread();
        return false;
    }

    // VisualTreeWatcher lives on the CoreWindow UI STA; never invoke
    // UnadviseVisualTreeChange cross-apartment from the unload thread.
    winrt::com_ptr<VisualTreeWatcher> watcher;
    {
        std::lock_guard<std::mutex> lock(g_visualTreeWatcherMutex);
        watcher = std::move(g_visualTreeWatcher);
    }
    bool pinned = false;
    if (watcher) {
        g_hookDrain.PinCurrentModule(
            reinterpret_cast<const void*>(&UninitializeSettingsAndTap));
        ModLog(
            L"Skipping cross-apartment UnadviseVisualTreeChange on tid=%lu (uiTid=%lu); pinning module",
            GetCurrentThreadId(), uiTid);
        // Detach so ~VisualTreeWatcher() is not invoked cross-apartment.
        watcher.detach();
        pinned = true;
    }

    g_initialized = false;
    return pinned;
}

void InitializeForCurrentThread() {
    if (g_initializedForThread) {
        return;
    }

    ProcessAllStylesFromSettings();
    ProcessResourceVariablesFromSettings();
    Win10Initialize();

    g_initializedForThread = true;
    {
        std::lock_guard<std::mutex> lock(g_initializedThreadsMutex);
        g_initializedThreadIds.insert(GetCurrentThreadId());
    }
}

void InitializeSettingsAndTap() {
    if (g_initialized.exchange(true)) {
        return;
    }

    HRESULT hr = InjectWindhawkTAP();
    if (FAILED(hr)) {
        g_initialized = false;
        ModLog(L"Error %08X", hr);
    }
}

using RunFromWindowThreadProc_t = void(WINAPI*)(PVOID parameter);

bool RunFromWindowThread(HWND hWnd,
                         RunFromWindowThreadProc_t proc,
                         PVOID procParam) {
    static const UINT runFromWindowThreadRegisteredMsg =
        RegisterWindowMessage(L"Windhawk_RunFromWindowThread_" WH_MOD_ID);

    struct RUN_FROM_WINDOW_THREAD_PARAM {
        RunFromWindowThreadProc_t proc;
        PVOID procParam;
    };

    static std::mutex pendingCallsMutex;
    static std::unordered_map<ULONG_PTR,
                              std::shared_ptr<RUN_FROM_WINDOW_THREAD_PARAM>>
        pendingCalls;
    static std::atomic<ULONG_PTR> nextCallId{1};

    DWORD dwThreadId = GetWindowThreadProcessId(hWnd, nullptr);
    if (dwThreadId == 0) {
        return false;
    }

    if (dwThreadId == GetCurrentThreadId()) {
        proc(procParam);
        return true;
    }

    auto param = std::make_shared<RUN_FROM_WINDOW_THREAD_PARAM>();
    param->proc = proc;
    param->procParam = procParam;
    const ULONG_PTR callId = nextCallId.fetch_add(1, std::memory_order_relaxed);
    {
        std::lock_guard<std::mutex> lock(pendingCallsMutex);
        pendingCalls.emplace(callId, param);
    }

    HHOOK hook = SetWindowsHookEx(
        WH_CALLWNDPROC,
        [](int nCode, WPARAM wParam, LPARAM lParam) -> LRESULT {
            ScopedInFlightCall inFlightGuard(g_inFlightHookCalls);
            if (nCode == HC_ACTION) {
                const CWPSTRUCT* cwp = (const CWPSTRUCT*)lParam;
                if (cwp->message == runFromWindowThreadRegisteredMsg) {
                    std::shared_ptr<RUN_FROM_WINDOW_THREAD_PARAM> claimed;
                    {
                        std::lock_guard<std::mutex> lock(pendingCallsMutex);
                        auto it = pendingCalls.find(
                            static_cast<ULONG_PTR>(cwp->lParam));
                        if (it != pendingCalls.end()) {
                            claimed = std::move(it->second);
                            pendingCalls.erase(it);
                        }
                    }
                    if (claimed) {
                        claimed->proc(claimed->procParam);
                    }
                }
            }

            return CallNextHookEx(nullptr, nCode, wParam, lParam);
        },
        nullptr, dwThreadId);
    if (!hook) {
        std::lock_guard<std::mutex> lock(pendingCallsMutex);
        pendingCalls.erase(callId);
        return false;
    }

    DWORD_PTR result = 0;
    bool sent = SendMessageTimeoutW(hWnd, runFromWindowThreadRegisteredMsg, 0,
                                    static_cast<LPARAM>(callId),
                                    SMTO_ABORTIFHUNG | SMTO_NORMAL, 2000,
                                    &result) != 0;

    UnhookWindowsHookEx(hook);

    {
        std::lock_guard<std::mutex> lock(pendingCallsMutex);
        pendingCalls.erase(callId);
    }

    return sent;
}

struct RUN_FROM_WINDOW_THREAD_POST_PARAM {
    RunFromWindowThreadProc_t proc;
    PVOID procParam;
    HHOOK hook;
};

std::mutex g_postMessageHooksMutex;
std::unordered_map<HHOOK, std::unique_ptr<RUN_FROM_WINDOW_THREAD_POST_PARAM>>
    g_postMessageHooks;

bool RunFromWindowThreadViaPostMessage(HWND hWnd,
                                       RunFromWindowThreadProc_t proc,
                                       PVOID procParam) {
    static const UINT runFromWindowThreadRegisteredMsgViaPostMessage =
        RegisterWindowMessage(
            L"Windhawk_RunFromWindowThreadViaPostMessage_" WH_MOD_ID);

    if (g_hookDrain.IsUnloading()) {
        return false;
    }

    DWORD dwThreadId = GetWindowThreadProcessId(hWnd, nullptr);
    if (dwThreadId == 0) {
        return false;
    }

    HHOOK hook = SetWindowsHookEx(
        WH_GETMESSAGE,
        [](int nCode, WPARAM wParam, LPARAM lParam) -> LRESULT {
            ScopedInFlightCall inFlightGuard(g_inFlightHookCalls);
            if (!g_hookDrain.IsUnloading() &&
                nCode == HC_ACTION && wParam == PM_REMOVE) {
                MSG* msg = (MSG*)lParam;
                if (msg->message ==
                    runFromWindowThreadRegisteredMsgViaPostMessage) {
                    auto* rawParam =
                        (RUN_FROM_WINDOW_THREAD_POST_PARAM*)msg->lParam;
                    if (rawParam) {
                        msg->lParam = 0;
                        std::unique_ptr<RUN_FROM_WINDOW_THREAD_POST_PARAM>
                            ownedParam;
                        {
                            std::lock_guard<std::mutex> lock(
                                g_postMessageHooksMutex);
                            for (auto it = g_postMessageHooks.begin();
                                 it != g_postMessageHooks.end(); ++it) {
                                if (it->second.get() == rawParam) {
                                    ownedParam = std::move(it->second);
                                    g_postMessageHooks.erase(it);
                                    break;
                                }
                            }
                        }
                        if (ownedParam) {
                            UnhookWindowsHookEx(ownedParam->hook);
                            ownedParam->proc(ownedParam->procParam);
                        }
                    }
                }
            }

            return CallNextHookEx(nullptr, nCode, wParam, lParam);
        },
        nullptr, dwThreadId);
    if (!hook) {
        return false;
    }

    auto ownedParam = std::make_unique<RUN_FROM_WINDOW_THREAD_POST_PARAM>(
        RUN_FROM_WINDOW_THREAD_POST_PARAM{
            .proc = proc,
            .procParam = procParam,
            .hook = hook,
        });
    auto* rawParam = ownedParam.get();
    {
        std::lock_guard<std::mutex> lock(g_postMessageHooksMutex);
        g_postMessageHooks.emplace(hook, std::move(ownedParam));
    }

    if (!PostMessage(hWnd, runFromWindowThreadRegisteredMsgViaPostMessage, 0,
                     (LPARAM)rawParam)) {
        std::unique_ptr<RUN_FROM_WINDOW_THREAD_POST_PARAM> failedParam;
        {
            std::lock_guard<std::mutex> lock(g_postMessageHooksMutex);
            auto it = g_postMessageHooks.find(hook);
            if (it != g_postMessageHooks.end()) {
                failedParam = std::move(it->second);
                g_postMessageHooks.erase(it);
            }
        }
        if (failedParam) {
            UnhookWindowsHookEx(hook);
        }
        return false;
    }

    return true;
}

void OnWindowCreated(HWND hWnd, LPCWSTR lpClassName, PCSTR funcName) {
    if (g_hookDrain.IsUnloading()) {
        return;
    }

    BOOL bTextualClassName = ((ULONG_PTR)lpClassName & ~(ULONG_PTR)0xffff) != 0;

    if (bTextualClassName &&
        _wcsicmp(lpClassName, L"Windows.UI.Core.CoreWindow") == 0) {
        ModLog(L"Initializing - Created core window: %08X via %S",
               (DWORD)(ULONG_PTR)hWnd, funcName);
        InitializeForCurrentThread();
        InitializeSettingsAndTap();
    }
}

using CreateWindowInBand_t = HWND(WINAPI*)(DWORD dwExStyle,
                                           LPCWSTR lpClassName,
                                           LPCWSTR lpWindowName,
                                           DWORD dwStyle,
                                           int X,
                                           int Y,
                                           int nWidth,
                                           int nHeight,
                                           HWND hWndParent,
                                           HMENU hMenu,
                                           HINSTANCE hInstance,
                                           PVOID lpParam,
                                           DWORD dwBand);
CreateWindowInBand_t CreateWindowInBand_Original;
HWND WINAPI CreateWindowInBand_Hook(DWORD dwExStyle,
                                    LPCWSTR lpClassName,
                                    LPCWSTR lpWindowName,
                                    DWORD dwStyle,
                                    int X,
                                    int Y,
                                    int nWidth,
                                    int nHeight,
                                    HWND hWndParent,
                                    HMENU hMenu,
                                    HINSTANCE hInstance,
                                    PVOID lpParam,
                                    DWORD dwBand) {
    ScopedInFlightCall inFlightGuard(g_inFlightHookCalls);
    HWND hWnd = CreateWindowInBand_Original(
        dwExStyle, lpClassName, lpWindowName, dwStyle, X, Y, nWidth, nHeight,
        hWndParent, hMenu, hInstance, lpParam, dwBand);
    if (!hWnd || g_hookDrain.IsUnloading()) {
        return hWnd;
    }

    OnWindowCreated(hWnd, lpClassName, __FUNCTION__);

    return hWnd;
}

using CreateWindowInBandEx_t = HWND(WINAPI*)(DWORD dwExStyle,
                                             LPCWSTR lpClassName,
                                             LPCWSTR lpWindowName,
                                             DWORD dwStyle,
                                             int X,
                                             int Y,
                                             int nWidth,
                                             int nHeight,
                                             HWND hWndParent,
                                             HMENU hMenu,
                                             HINSTANCE hInstance,
                                             PVOID lpParam,
                                             DWORD dwBand,
                                             DWORD dwTypeFlags);
CreateWindowInBandEx_t CreateWindowInBandEx_Original;
HWND WINAPI CreateWindowInBandEx_Hook(DWORD dwExStyle,
                                      LPCWSTR lpClassName,
                                      LPCWSTR lpWindowName,
                                      DWORD dwStyle,
                                      int X,
                                      int Y,
                                      int nWidth,
                                      int nHeight,
                                      HWND hWndParent,
                                      HMENU hMenu,
                                      HINSTANCE hInstance,
                                      PVOID lpParam,
                                      DWORD dwBand,
                                      DWORD dwTypeFlags) {
    ScopedInFlightCall inFlightGuard(g_inFlightHookCalls);
    HWND hWnd = CreateWindowInBandEx_Original(
        dwExStyle, lpClassName, lpWindowName, dwStyle, X, Y, nWidth, nHeight,
        hWndParent, hMenu, hInstance, lpParam, dwBand, dwTypeFlags);
    if (!hWnd || g_hookDrain.IsUnloading()) {
        return hWnd;
    }

    OnWindowCreated(hWnd, lpClassName, __FUNCTION__);

    return hWnd;
}

std::vector<HWND> GetCoreWnds() {
    struct ENUM_WINDOWS_PARAM {
        std::vector<HWND>* hWnds;
    };

    std::vector<HWND> hWnds;
    ENUM_WINDOWS_PARAM param = {&hWnds};
    EnumWindows(
        [](HWND hWnd, LPARAM lParam) -> BOOL {
            ENUM_WINDOWS_PARAM& param = *(ENUM_WINDOWS_PARAM*)lParam;

            DWORD dwProcessId = 0;
            if (!GetWindowThreadProcessId(hWnd, &dwProcessId) ||
                dwProcessId != GetCurrentProcessId()) {
                return TRUE;
            }

            WCHAR szClassName[32];
            if (GetClassName(hWnd, szClassName, ARRAYSIZE(szClassName)) == 0) {
                return TRUE;
            }

            if (_wcsicmp(szClassName, L"Windows.UI.Core.CoreWindow") == 0) {
                param.hWnds->push_back(hWnd);
            }

            return TRUE;
        },
        (LPARAM)&param);

    return hWnds;
}

static HMODULE g_user32Module = nullptr;

// ---------------------------------------------------------------------------
// Windhawk Lifecycle
// ---------------------------------------------------------------------------

BOOL Wh_ModInit() {
    LoadFileLoggerSettings();
    g_fileLogger.Logf(__LINE__, __func__, L"Wh_ModInit: file logging active");
    ModLog(L">");
    g_hookDrain.Reset();

    g_user32Module =
        LoadLibraryEx(L"user32.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
    if (g_user32Module) {
        void* pCreateWindowInBand =
            (void*)GetProcAddress(g_user32Module, "CreateWindowInBand");
        if (pCreateWindowInBand) {
            if (!Wh_SetFunctionHook(pCreateWindowInBand,
                                    (void*)CreateWindowInBand_Hook,
                                    (void**)&CreateWindowInBand_Original)) {
                ModLog(L"Wh_SetFunctionHook(CreateWindowInBand) failed");
            }
        }

        void* pCreateWindowInBandEx =
            (void*)GetProcAddress(g_user32Module, "CreateWindowInBandEx");
        if (pCreateWindowInBandEx) {
            if (!Wh_SetFunctionHook(pCreateWindowInBandEx,
                                    (void*)CreateWindowInBandEx_Hook,
                                    (void**)&CreateWindowInBandEx_Original)) {
                ModLog(L"Wh_SetFunctionHook(CreateWindowInBandEx) failed");
            }
        }
    }


    return TRUE;
}

void Wh_ModAfterInit() {
    ModLog(L">");

    bool initialize = false;

    for (auto hCoreWnd : GetCoreWnds()) {
        ModLog(L"Initializing for %08X", (DWORD)(ULONG_PTR)hCoreWnd);
        RunFromWindowThread(
            hCoreWnd, [](PVOID) { InitializeForCurrentThread(); }, nullptr);
        initialize = true;
    }

    if (initialize) {
        InitializeSettingsAndTap();
    }
}

void MarshalUninitializeTapToUiThread() {
    const DWORD uiTid = g_tapUiThreadId.load(std::memory_order_acquire);
    if (uiTid == 0) {
        return;
    }
    for (auto hCoreWnd : GetCoreWnds()) {
        if (GetWindowThreadProcessId(hCoreWnd, nullptr) == uiTid &&
            RunFromWindowThread(
                hCoreWnd,
                [](PVOID) { UninitializeSettingsAndTapOnCurrentThread(); },
                nullptr)) {
            break;
        }
    }
}

void Wh_ModBeforeUninit() {
    ModLog(L">");
    g_hookDrain.BeginUnloading();
    // Join m_adviseThread on the non-UI uninit thread before marshaling
    // UnadviseVisualTreeChange onto LockApp's CoreWindow UI thread so
    // AdviseVisualTreeChange's RunOnUIThread cannot deadlock against the
    // UI thread waiting on m_adviseThread.
    {
        winrt::com_ptr<VisualTreeWatcher> watcher;
        {
            std::lock_guard<std::mutex> lock(g_visualTreeWatcherMutex);
            watcher = g_visualTreeWatcher;
        }
        if (watcher) {
            watcher->JoinAdviseThread();
        }
    }
    // Marshal UnadviseVisualTreeChange onto the CoreWindow UI thread after
    // marking unload so callbacks and new initializations stop immediately.
    MarshalUninitializeTapToUiThread();
}

void Wh_ModUninit() {
    g_fileLogger.Logf(__LINE__, __func__, L"Wh_ModUninit");
    ModLog(L">");
    g_hookDrain.BeginUnloading();

    {
        std::unordered_map<HHOOK,
                           std::unique_ptr<RUN_FROM_WINDOW_THREAD_POST_PARAM>>
            pendingHooks;
        {
            std::lock_guard<std::mutex> lock(g_postMessageHooksMutex);
            pendingHooks.swap(g_postMessageHooks);
        }
        for (auto& [hook, param] : pendingHooks) {
            UnhookWindowsHookEx(hook);
        }
    }

    DrainInFlightCounter(g_inFlightHookCalls);

    const bool tapPinned = UninitializeSettingsAndTap();

    bool uninitFailed = false;
    for (auto hCoreWnd : GetCoreWnds()) {
        ModLog(L"Uninitializing for %08X", (DWORD)(ULONG_PTR)hCoreWnd);
        if (!RunFromWindowThread(
                hCoreWnd, [](PVOID) { UninitializeForCurrentThread(); },
                nullptr)) {
            ModLog(L"RunFromWindowThread failed while uninitializing %08X",
                   (DWORD)(ULONG_PTR)hCoreWnd);
            uninitFailed = true;
        }
    }

    bool hasRemainingTrackedThreads = false;
    {
        std::lock_guard<std::mutex> lock(g_initializedThreadsMutex);
        hasRemainingTrackedThreads = !g_initializedThreadIds.empty();
    }

    // Unregister global network status change handler.
    winrt::event_token networkToken{};
    {
        std::lock_guard<std::mutex> lock(g_networkStatusMutex);
        networkToken = g_networkStatusChangedToken;
        g_networkStatusChangedToken = {};
    }
    if (networkToken) {
        try {
            winrt::Windows::Networking::Connectivity::NetworkInformation::
                NetworkStatusChanged(networkToken);
            ModLog(L"Unregistered global network status change handler");
        } catch (winrt::hresult_error const& ex) {
            ModLog(L"Error unregistering network status handler %08X: %s",
                   ex.code(), ex.message().c_str());
        }
    }
    DrainInFlightCounter(g_inFlightNetworkCallbacks);
    DrainInFlightCounter(g_inFlightColorCallbacks);
    DrainInFlightCounter(g_inFlightHookCalls);

    const bool hooksStillInFlight =
        g_inFlightHookCalls.load(std::memory_order_acquire) > 0;
    const bool networkStillInFlight =
        g_inFlightNetworkCallbacks.load(std::memory_order_acquire) > 0;
    const bool colorStillInFlight =
        g_inFlightColorCallbacks.load(std::memory_order_acquire) > 0;
    const bool moduleLockNonZero = (winrt::get_module_lock() != 0);
    bool modulePinned = tapPinned || g_hookDrain.IsModulePinned();
    if (uninitFailed || hasRemainingTrackedThreads || hooksStillInFlight ||
        networkStillInFlight || colorStillInFlight || moduleLockNonZero) {
        if (!modulePinned) {
            g_hookDrain.PinCurrentModule(
                reinterpret_cast<const void*>(&Wh_ModUninit));
            modulePinned = true;
        }
        ModLog(
            L"Pinning module during uninit (runFailed=%d remainingThreads=%d hooksInFlight=%d networkInFlight=%d colorInFlight=%d moduleLock=%d tapPinned=%d)",
            uninitFailed ? 1 : 0, hasRemainingTrackedThreads ? 1 : 0,
            hooksStillInFlight ? 1 : 0, networkStillInFlight ? 1 : 0,
            colorStillInFlight ? 1 : 0, moduleLockNonZero ? 1 : 0,
            tapPinned ? 1 : 0);
    }

    // Clear the dispatcher registry.
    {
        std::lock_guard<std::mutex> lock(g_failedImageBrushesRegistryMutex);
        g_failedImageBrushesRegistry.clear();
    }

    if (g_user32Module && !modulePinned) {
        FreeLibrary(g_user32Module);
        g_user32Module = nullptr;
    }
}

void Wh_ModSettingsChanged() {
    LoadFileLoggerSettings();
    g_fileLogger.Logf(__LINE__, __func__, L"Wh_ModSettingsChanged: reloaded file logger settings");
    ModLog(L">");
    if (g_hookDrain.IsUnloading()) {
        return;
    }

    {
        winrt::com_ptr<VisualTreeWatcher> watcher;
        {
            std::lock_guard<std::mutex> lock(g_visualTreeWatcherMutex);
            watcher = g_visualTreeWatcher;
        }
        if (watcher) {
            watcher->JoinAdviseThread();
        }
    }

    MarshalUninitializeTapToUiThread();
    UninitializeSettingsAndTap();

    {
        std::lock_guard<std::mutex> lock(g_visualTreeWatcherMutex);
        if (g_visualTreeWatcher) {
            ModLog(L"Previous VisualTreeWatcher did not finish teardown; skipping duplicate reinitialization");
            return;
        }
    }

    bool initialize = false;

    for (auto hCoreWnd : GetCoreWnds()) {
        ModLog(L"Reinitializing for %08X", (DWORD)(ULONG_PTR)hCoreWnd);
        RunFromWindowThread(
            hCoreWnd,
            [](PVOID) {
                UninitializeForCurrentThread();
                InitializeForCurrentThread();
            },
            nullptr);
        initialize = true;
    }

    if (initialize) {
        InitializeSettingsAndTap();
    }
}
