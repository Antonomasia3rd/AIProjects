// ==WindhawkMod==
// @id              soft-lock-screen-native
// @name            Native Soft Lock Screen Trigger (research candidate)
// @description     Requests the Windows-owned dismissible lock screen with Ctrl+Shift+L on one exact Windows 11 x64 shell build.
// @version         0.1.0
// @author          Codex research candidate
// @include         explorer.exe
// @architecture    amd64
// @compilerOptions -lole32
// ==/WindhawkMod==
//
// This candidate uses the ImmersiveShell service path observed in the exact
// matching LockController/twinui.pcshell binaries. It does not create a
// VisualsController or call VisualsController::Show directly.
//
// Ctrl+Shift+L asks the native controller to present the lock screen. It never
// changes whether credentials are required: that is authentication policy and
// stays with Windows. The result is therefore dismissible only when Windows
// already treats the session that way, and this is not a security boundary.
// Win+L and CAD are left to Windows.
//
// Build-only candidate: the x64 source compiles but has not been loaded or
// runtime validated. Keep it uninstalled until process-handle ownership, host
// creation, and native credentials/LogonUI lifecycle are confirmed on a
// disposable matching system.

#include <windows.h>
#include <objbase.h>
#include <servprov.h>

#include <atomic>
#include <cstdint>
#include <cstring>
#include <cwchar>

namespace {

// Exact identities reviewed on the current x64 installation.
constexpr DWORD kLockControllerTimestamp = 0x823859CD;
constexpr DWORD kLockControllerSizeOfImage = 0x000AA000;
constexpr DWORD kLockControllerPdbAge = 1;
const GUID kLockControllerPdbGuid = {
    0x41CF54E0, 0x9A56, 0x5649,
    {0x4A, 0x0C, 0x7D, 0x21, 0x80, 0x9B, 0xAD, 0x38}
};

constexpr DWORD kPcshellTimestamp = 0x6A6F7B81;
constexpr DWORD kPcshellSizeOfImage = 0x0091E000;
constexpr DWORD kPcshellPdbAge = 1;
const GUID kPcshellPdbGuid = {
    0x01E019DF, 0x9560, 0x0CDC,
    {0x17, 0xCC, 0x1B, 0x4E, 0x93, 0x27, 0x92, 0x55}
};

const GUID kClsidImmersiveShell = {
    0xC2F03A33, 0x21F5, 0x47FA,
    {0xB4, 0xBB, 0x15, 0x63, 0x62, 0xA2, 0xF2, 0x39}
};

const GUID kIidServiceProvider = {
    0x6D5140C1, 0x7436, 0x11CE,
    {0x80, 0x34, 0x00, 0xAA, 0x00, 0x60, 0x09, 0xFA}
};

// Service GUID and public interface IID are the same on this exact build.
const GUID kIidLockScreenDirector = {
    0x6119BCC6, 0xCAC2, 0x4D37,
    {0x9B, 0xBF, 0x76, 0xA3, 0x46, 0x97, 0xE7, 0xFB}
};

const GUID kIidLockScreenDirectorPrivate = {
    0xA2AA05AA, 0x47AF, 0x4B4A,
    {0x8E, 0x77, 0x6C, 0xD6, 0xEF, 0xE3, 0x5C, 0xDA}
};

// The methods below are private C++/COM interfaces. Their signatures and
// vtable positions were recovered from the matching PDB and disassembly.
struct ILockScreenDirector : IUnknown {
    virtual HRESULT STDMETHODCALLTYPE GetController(IUnknown** outHost) = 0;
};

struct ILockScreenDirectorPrivate : IUnknown {
    virtual HRESULT STDMETHODCALLTYPE CreateController(
        INT64 processLifetimeHandle,
        IUnknown** outHost) = 0;
};

constexpr UINT kHotkeyId = 0x534C;
constexpr DWORD kHotkeyModifiers = MOD_CONTROL | MOD_SHIFT | MOD_NOREPEAT;
constexpr UINT kHotkeyKey = 'L';

std::atomic<bool> g_unloading{false};
std::atomic<bool> g_controllerCreationAttempted{false};
HANDLE g_workerThread = nullptr;
HANDLE g_workerReady = nullptr;
DWORD g_workerThreadId = 0;

bool GuidEqual(const GUID& left, const GUID& right) {
    return std::memcmp(&left, &right, sizeof(GUID)) == 0;
}

bool ValidateLoadedModule(
    HMODULE module,
    DWORD expectedTimestamp,
    DWORD expectedSizeOfImage,
    const GUID& expectedPdbGuid,
    DWORD expectedPdbAge)
{
    if (!module) {
        return false;
    }

    const auto* base = reinterpret_cast<const BYTE*>(module);
    const auto* dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(base);
    if (dos->e_magic != IMAGE_DOS_SIGNATURE || dos->e_lfanew <= 0 ||
        dos->e_lfanew > 0x100000) {
        return false;
    }

    const auto* nt = reinterpret_cast<const IMAGE_NT_HEADERS64*>(
        base + dos->e_lfanew);
    if (nt->Signature != IMAGE_NT_SIGNATURE ||
        nt->FileHeader.Machine != IMAGE_FILE_MACHINE_AMD64 ||
        nt->OptionalHeader.Magic != IMAGE_NT_OPTIONAL_HDR64_MAGIC ||
        nt->FileHeader.TimeDateStamp != expectedTimestamp ||
        nt->OptionalHeader.SizeOfImage != expectedSizeOfImage) {
        return false;
    }

    const auto& directory = nt->OptionalHeader
        .DataDirectory[IMAGE_DIRECTORY_ENTRY_DEBUG];
    if (!directory.VirtualAddress ||
        directory.VirtualAddress >= expectedSizeOfImage ||
        directory.Size < sizeof(IMAGE_DEBUG_DIRECTORY) ||
        directory.Size > expectedSizeOfImage - directory.VirtualAddress) {
        return false;
    }

    const auto* entries = reinterpret_cast<const IMAGE_DEBUG_DIRECTORY*>(
        base + directory.VirtualAddress);
    const size_t count = directory.Size / sizeof(IMAGE_DEBUG_DIRECTORY);
    for (size_t i = 0; i < count; ++i) {
        const auto& entry = entries[i];
        if (entry.Type != IMAGE_DEBUG_TYPE_CODEVIEW ||
            !entry.AddressOfRawData || entry.SizeOfData < 24 ||
            entry.AddressOfRawData >= expectedSizeOfImage ||
            entry.SizeOfData > expectedSizeOfImage - entry.AddressOfRawData) {
            continue;
        }

        const BYTE* codeView = base + entry.AddressOfRawData;
        if (std::memcmp(codeView, "RSDS", 4) != 0) {
            continue;
        }

        GUID pdbGuid{};
        std::memcpy(&pdbGuid, codeView + 4, sizeof(pdbGuid));
        DWORD pdbAge = 0;
        std::memcpy(&pdbAge, codeView + 20, sizeof(pdbAge));
        return GuidEqual(pdbGuid, expectedPdbGuid) &&
               pdbAge == expectedPdbAge;
    }

    return false;
}

void* FindExactSymbol(HMODULE module, PCWSTR decoratedName) {
    WH_FIND_SYMBOL_OPTIONS options{};
    options.optionsSize = sizeof(options);
    options.noUndecoratedSymbols = TRUE;

    WH_FIND_SYMBOL symbol{};
    HANDLE search = Wh_FindFirstSymbol(module, &options, &symbol);
    if (!search) {
        return nullptr;
    }

    void* address = nullptr;
    do {
        if (symbol.symbolDecorated &&
            wcscmp(symbol.symbolDecorated, decoratedName) == 0) {
            address = symbol.address;
            break;
        }
    } while (Wh_FindNextSymbol(search, &symbol));

    Wh_FindCloseSymbol(search);
    return address;
}

bool IsExpectedDefaultInputDesktop() {
    HDESK desktop = OpenInputDesktop(0, FALSE, DESKTOP_READOBJECTS);
    if (!desktop) {
        Wh_Log(L"[native-soft-lock] OpenInputDesktop failed err=%lu",
               GetLastError());
        return false;
    }

    wchar_t name[128]{};
    DWORD needed = 0;
    const BOOL ok = GetUserObjectInformationW(
        desktop, UOI_NAME, name, sizeof(name), &needed);
    const DWORD error = ok ? ERROR_SUCCESS : GetLastError();
    CloseDesktop(desktop);

    if (!ok) {
        Wh_Log(L"[native-soft-lock] cannot read input desktop err=%lu",
               error);
        return false;
    }

    if (_wcsicmp(name, L"Default") != 0) {
        Wh_Log(L"[native-soft-lock] refusing non-Default input desktop: %s",
               name);
        return false;
    }

    return true;
}

bool IsThisTheShellOwner() {
    HWND tray = FindWindowW(L"Shell_TrayWnd", nullptr);
    if (!tray) {
        return false;
    }

    DWORD trayPid = 0;
    GetWindowThreadProcessId(tray, &trayPid);
    return trayPid == GetCurrentProcessId();
}

template<typename T>
class ComOwner {
public:
    ComOwner() = default;
    ~ComOwner() { Reset(); }

    ComOwner(const ComOwner&) = delete;
    ComOwner& operator=(const ComOwner&) = delete;

    T* Get() const { return value_; }
    T** Put() {
        Reset();
        return &value_;
    }
    T* Detach() {
        T* value = value_;
        value_ = nullptr;
        return value;
    }
    void Reset() {
        if (value_) {
            value_->Release();
            value_ = nullptr;
        }
    }

private:
    T* value_ = nullptr;
};

bool MethodMatches(void* object, size_t slot, void* expected) {
    if (!object || !expected) {
        return false;
    }

    void** vtable = *reinterpret_cast<void***>(object);
    return vtable && vtable[slot] == expected;
}

using HostIntMethod = HRESULT (__fastcall*)(void* self, int value);

HRESULT CallHostIntMethod(void* host, size_t slot, int value) {
    void** vtable = host ? *reinterpret_cast<void***>(host) : nullptr;
    if (!vtable || !vtable[slot]) {
        return E_NOINTERFACE;
    }

    return reinterpret_cast<HostIntMethod>(vtable[slot])(host, value);
}

HRESULT TriggerNativeSoftLock() {
    if (!IsThisTheShellOwner()) {
        Wh_Log(L"[native-soft-lock] this Explorer instance does not own the shell");
        return HRESULT_FROM_WIN32(ERROR_NOT_FOUND);
    }

    if (!IsExpectedDefaultInputDesktop()) {
        return HRESULT_FROM_WIN32(ERROR_ACCESS_DENIED);
    }

    HMODULE pcshell = GetModuleHandleW(L"twinui.pcshell.dll");
    if (!ValidateLoadedModule(
            pcshell,
            kPcshellTimestamp,
            kPcshellSizeOfImage,
            kPcshellPdbGuid,
            kPcshellPdbAge)) {
        Wh_Log(L"[native-soft-lock] unsupported twinui.pcshell.dll identity");
        return HRESULT_FROM_WIN32(ERROR_REVISION_MISMATCH);
    }

    ComOwner<IServiceProvider> shellServices;
    HRESULT hr = CoCreateInstance(
        kClsidImmersiveShell,
        nullptr,
        CLSCTX_LOCAL_SERVER,
        kIidServiceProvider,
        reinterpret_cast<void**>(shellServices.Put()));
    if (FAILED(hr) || !shellServices.Get()) {
        Wh_Log(L"[native-soft-lock] CoCreateInstance(ImmersiveShell) -> 0x%08X",
               static_cast<unsigned int>(hr));
        return FAILED(hr) ? hr : E_NOINTERFACE;
    }

    ComOwner<ILockScreenDirectorPrivate> directorPrivate;
    hr = shellServices.Get()->QueryService(
        kIidLockScreenDirector,
        kIidLockScreenDirectorPrivate,
        reinterpret_cast<void**>(directorPrivate.Put()));
    if (FAILED(hr) || !directorPrivate.Get()) {
        Wh_Log(L"[native-soft-lock] QueryService(ILockScreenDirectorPrivate) -> 0x%08X",
               static_cast<unsigned int>(hr));
        return FAILED(hr) ? hr : E_NOINTERFACE;
    }

    HMODULE lockController = GetModuleHandleW(L"LockController.dll");
    if (!ValidateLoadedModule(
            lockController,
            kLockControllerTimestamp,
            kLockControllerSizeOfImage,
            kLockControllerPdbGuid,
            kLockControllerPdbAge)) {
        Wh_Log(L"[native-soft-lock] unsupported LockController.dll identity");
        return HRESULT_FROM_WIN32(ERROR_REVISION_MISMATCH);
    }

    void* const createController = FindExactSymbol(
        lockController,
        L"?CreateController@LockScreenDirector@@UEAAJ_JPEAPEAUILockAppHost@@@Z");
    void* const getController = FindExactSymbol(
        lockController,
        L"?GetController@LockScreenDirector@@UEAAJPEAPEAUILockAppHost@@@Z");
    void* const proxyLock = FindExactSymbol(
        lockController,
        L"?Lock@LockScreenControllerProxy@@UEAAJH@Z");

    if (!createController || !getController || !proxyLock) {
        Wh_Log(L"[native-soft-lock] required exact-build PDB symbols are missing");
        return E_NOINTERFACE;
    }

    if (!MethodMatches(directorPrivate.Get(), 3, createController)) {
        Wh_Log(L"[native-soft-lock] private director vtable does not match PDB");
        return E_NOINTERFACE;
    }

    ComOwner<ILockScreenDirector> director;
    hr = directorPrivate.Get()->QueryInterface(
        kIidLockScreenDirector,
        reinterpret_cast<void**>(director.Put()));
    if (FAILED(hr) || !director.Get()) {
        Wh_Log(L"[native-soft-lock] QI(ILockScreenDirector) -> 0x%08X",
               static_cast<unsigned int>(hr));
        return FAILED(hr) ? hr : E_NOINTERFACE;
    }

    if (!MethodMatches(director.Get(), 3, getController)) {
        Wh_Log(L"[native-soft-lock] public director vtable does not match PDB");
        return E_NOINTERFACE;
    }

    ComOwner<IUnknown> host;
    hr = director.Get()->GetController(host.Put());
    if (hr == E_ACCESSDENIED && !host.Get()) {
        if (g_controllerCreationAttempted.load(std::memory_order_acquire)) {
            Wh_Log(L"[native-soft-lock] controller creation already attempted; refusing retry");
            return hr;
        }

        HANDLE lifetimeHandle = OpenProcess(
            SYNCHRONIZE, FALSE, GetCurrentProcessId());
        if (!lifetimeHandle) {
            const DWORD error = GetLastError();
            Wh_Log(L"[native-soft-lock] OpenProcess(lifetime) failed err=%lu", error);
            return HRESULT_FROM_WIN32(error);
        }

        bool expected = false;
        if (!g_controllerCreationAttempted.compare_exchange_strong(
                expected, true, std::memory_order_acq_rel)) {
            CloseHandle(lifetimeHandle);
            Wh_Log(L"[native-soft-lock] controller creation already attempted; refusing retry");
            return E_ABORT;
        }

        Wh_Log(L"[native-soft-lock] no current host; requesting native controller creation");
        hr = directorPrivate.Get()->CreateController(
            static_cast<INT64>(reinterpret_cast<intptr_t>(lifetimeHandle)),
            host.Put());

        if (SUCCEEDED(hr) && host.Get()) {
            // LockController's ProcessWaiter owns and closes this handle with
            // the controller lifecycle after a successful CreateController.
            lifetimeHandle = nullptr;
        } else {
            // CreateController may register the process wait before a later
            // initialization failure. Keep this one failed-attempt handle until
            // Explorer exits instead of risking a double close of a reused
            // handle value. Creation is latched to one attempt per process.
            Wh_Log(L"[native-soft-lock] CreateController -> 0x%08X host=%p",
                   static_cast<unsigned int>(hr), host.Get());
            lifetimeHandle = nullptr;
        }
    }

    if (FAILED(hr) || !host.Get()) {
        Wh_Log(L"[native-soft-lock] no usable native controller -> 0x%08X host=%p",
               static_cast<unsigned int>(hr), host.Get());
        return FAILED(hr) ? hr : E_NOINTERFACE;
    }

    if (!MethodMatches(host.Get(), 8, proxyLock)) {
        Wh_Log(L"[native-soft-lock] ILockAppHost vtable does not match PDB");
        return E_NOINTERFACE;
    }

    // Request the presentation only. The host may be the live controller that
    // Windows later promotes for Win+L, and whether it requires credentials is
    // authentication policy, not appearance. This candidate never calls
    // UpdateCredentialsRequired, so a session Windows has marked as requiring
    // sign-in keeps requiring it.
    hr = CallHostIntMethod(host.Get(), 8, 1);
    Wh_Log(L"[native-soft-lock] Lock(1) -> 0x%08X",
           static_cast<unsigned int>(hr));
    return hr;
}

DWORD WINAPI HotkeyThreadProc(void*) {
    MSG queueMessage{};
    PeekMessageW(&queueMessage, nullptr, WM_USER, WM_USER, PM_NOREMOVE);
    if (g_workerReady) {
        SetEvent(g_workerReady);
    }

    if (!RegisterHotKey(
            nullptr,
            kHotkeyId,
            kHotkeyModifiers,
            kHotkeyKey)) {
        Wh_Log(L"[native-soft-lock] RegisterHotKey(Ctrl+Shift+L) failed err=%lu",
               GetLastError());
        return 0;
    }

    Wh_Log(L"[native-soft-lock] Ctrl+Shift+L is registered");

    HRESULT coHr = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    const bool coInitialized = SUCCEEDED(coHr);
    if (FAILED(coHr) && coHr != RPC_E_CHANGED_MODE) {
        Wh_Log(L"[native-soft-lock] CoInitializeEx failed hr=0x%08X",
               static_cast<unsigned int>(coHr));
        UnregisterHotKey(nullptr, kHotkeyId);
        return 0;
    }

    MSG message{};
    while (!g_unloading.load(std::memory_order_acquire)) {
        const BOOL result = GetMessageW(&message, nullptr, 0, 0);
        if (result <= 0) {
            break;
        }

        if (message.message == WM_HOTKEY &&
            message.wParam == kHotkeyId) {
            TriggerNativeSoftLock();
        }
    }

    UnregisterHotKey(nullptr, kHotkeyId);
    if (coInitialized) {
        CoUninitialize();
    }
    return 0;
}

} // namespace

BOOL Wh_ModInit() {
    g_unloading.store(false, std::memory_order_release);
    g_controllerCreationAttempted.store(false, std::memory_order_release);

    g_workerReady = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    if (!g_workerReady) {
        Wh_Log(L"[native-soft-lock] CreateEvent(worker-ready) failed err=%lu",
               GetLastError());
        return FALSE;
    }

    g_workerThread = CreateThread(
        nullptr, 0, HotkeyThreadProc, nullptr, 0, &g_workerThreadId);
    if (!g_workerThread) {
        Wh_Log(L"[native-soft-lock] CreateThread failed err=%lu", GetLastError());
        CloseHandle(g_workerReady);
        g_workerReady = nullptr;
        return FALSE;
    }

    Wh_Log(L"[native-soft-lock] Explorer role armed; no lock state was changed");
    return TRUE;
}

void Wh_ModUninit() {
    g_unloading.store(true, std::memory_order_release);

    if (g_workerThread) {
        if (g_workerReady) {
            WaitForSingleObject(g_workerReady, 5000);
        }
        if (g_workerThreadId) {
            PostThreadMessageW(g_workerThreadId, WM_QUIT, 0, 0);
        }
        WaitForSingleObject(g_workerThread, INFINITE);
        CloseHandle(g_workerThread);
        g_workerThread = nullptr;
        g_workerThreadId = 0;
    }

    if (g_workerReady) {
        CloseHandle(g_workerReady);
        g_workerReady = nullptr;
    }
}
