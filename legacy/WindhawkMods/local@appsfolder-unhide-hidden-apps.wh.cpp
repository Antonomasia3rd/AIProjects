// ==WindhawkMod==
// @id              appsfolder-unhide-hidden-apps
// @name            AppsFolder Unhide Hidden Apps
// @description     Adds selected hidden AppUserModelIDs to shell:AppsFolder enumeration
// @version         1.1
// @author          Antonomasia
// @github          https://github.com/Antonomasia3rd
// @include         explorer.exe
// @include         powershell.exe
// @include         pwsh.exe
// ==/WindhawkMod==

#include <windows.h>
#include <shlobj.h>
#include <shlwapi.h>
#include <strsafe.h>
#include <algorithm>
#include <atomic>
#include <new>
#include <vector>

using EnumObjects_t = HRESULT(STDMETHODCALLTYPE*)(
    IShellFolder* self,
    HWND hwndOwner,
    DWORD grfFlags,
    IEnumIDList** ppenumIDList
);

using SHBindToObject_t = HRESULT(WINAPI*)(
    IShellFolder* psf,
    PCUIDLIST_RELATIVE pidl,
    IBindCtx* pbc,
    REFIID riid,
    void** ppv
);

EnumObjects_t EnumObjects_Original = nullptr;
SHBindToObject_t SHBindToObject_Original = nullptr;

void* g_enumObjectsPtr = nullptr;
bool g_enumHookQueued = false;
bool g_enumHookInstalled = false;
bool g_enumHookInstalling = false;
bool g_bindHookInstalled = false;
HMODULE g_loadedShell32 = nullptr;
SRWLOCK g_enumHookLock = SRWLOCK_INIT;
std::atomic<LONG> g_liveShellFolderWrappers{0};
std::atomic<bool> g_hookDrainTimedOut{false};
std::atomic<bool> g_unloading{false};
std::atomic<LONG> g_activeHookCalls{0};
std::atomic<LONG> g_activeWrapperCalls{0};

struct ActiveHookGuard
{
    ActiveHookGuard()
    {
        g_activeHookCalls.fetch_add(1, std::memory_order_acq_rel);
    }
    ~ActiveHookGuard()
    {
        g_activeHookCalls.fetch_sub(1, std::memory_order_acq_rel);
    }
    ActiveHookGuard(const ActiveHookGuard&) = delete;
    ActiveHookGuard& operator=(const ActiveHookGuard&) = delete;
};

struct ActiveWrapperCallGuard
{
    ActiveWrapperCallGuard()
    {
        g_activeWrapperCalls.fetch_add(1, std::memory_order_acq_rel);
    }
    ~ActiveWrapperCallGuard()
    {
        g_activeWrapperCalls.fetch_sub(1, std::memory_order_acq_rel);
    }
    ActiveWrapperCallGuard(const ActiveWrapperCallGuard&) = delete;
    ActiveWrapperCallGuard& operator=(const ActiveWrapperCallGuard&) = delete;
};

static const GUID IID_IUnknown_Local =
    {0x00000000, 0x0000, 0x0000, {0xC0, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x46}};

static const GUID IID_IEnumIDList_Local =
    {0x000214F2, 0x0000, 0x0000, {0xC0, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x46}};

static const GUID IID_IShellFolder_Local =
    {0x000214E6, 0x0000, 0x0000, {0xC0, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x46}};

static const GUID IID_IShellFolder2_Local =
    {0x93F2F68C, 0x1D1B, 0x11D3, {0xA3, 0x0E, 0x00, 0xC0, 0x4F, 0x79, 0xAB, 0xD1}};

static const GUID IID_IPersistFolder2_Local =
    {0x1AC3D9F0, 0x175C, 0x11D1, {0x95, 0xBE, 0x00, 0x60, 0x97, 0x97, 0xEA, 0x4F}};

static const GUID FOLDERID_AppsFolder_Local =
    {0x1E87508D, 0x89C2, 0x42F0, {0x8A, 0x7E, 0x64, 0x5A, 0x0F, 0x50, 0xCA, 0x58}};

static bool GuidEqual(REFIID a, REFGUID b)
{
    return IsEqualGUID(a, b);
}

static bool PidlsCompareEqual(
    IShellFolder* folder,
    PCUIDLIST_RELATIVE first,
    PCUIDLIST_RELATIVE second)
{
    if (!folder || !first || !second)
    {
        return false;
    }

    HRESULT result = folder->CompareIDs(0, first, second);
    return SUCCEEDED(result) &&
        static_cast<short>(HRESULT_CODE(result)) == 0;
}

static const wchar_t* g_extraAumids[] = {
    L"c5e2524a-ea46-4f67-841f-6a9465d9d515_cw5n1h2txyewy!App",
    L"Microsoft.Windows.PrintQueueActionCenter_cw5n1h2txyewy!App",
};

class EnumIDListWithExtras final : public IEnumIDList
{
private:
    LONG m_ref = 1;
    IShellFolder* m_folder = nullptr;
    IEnumIDList* m_inner = nullptr;
    std::vector<LPITEMIDLIST> m_extras;
    std::vector<bool> m_extraSuppressed;
    size_t m_extraIndex = 0;
    bool m_innerDone = false;
    bool m_valid = true;

    void ObserveInnerItems(LPITEMIDLIST* items, ULONG count)
    {
        if (!m_folder || !items)
        {
            return;
        }

        for (ULONG itemIndex = 0; itemIndex < count; ++itemIndex)
        {
            if (!items[itemIndex])
            {
                continue;
            }
            for (size_t extraIndex = 0;
                 extraIndex < m_extras.size();
                 ++extraIndex)
            {
                if (!m_extraSuppressed[extraIndex] &&
                    PidlsCompareEqual(
                        m_folder,
                        items[itemIndex],
                        m_extras[extraIndex]))
                {
                    m_extraSuppressed[extraIndex] = true;
                    Wh_Log(
                        L"AppsFolder already returned configured extra item %u; suppressing duplicate.",
                        static_cast<UINT>(extraIndex));
                }
            }
        }
    }

public:
    EnumIDListWithExtras(
        IShellFolder* folder,
        IEnumIDList* inner,
        const std::vector<LPITEMIDLIST>& extras)
        : m_folder(folder), m_inner(inner)
    {
        g_liveShellFolderWrappers.fetch_add(1, std::memory_order_relaxed);
        try
        {
            m_extras.reserve(extras.size());
            for (auto pidl : extras)
            {
                if (!pidl)
                {
                    continue;
                }

                LPITEMIDLIST clone = ILClone(pidl);
                if (!clone)
                {
                    m_valid = false;
                    break;
                }
                m_extras.push_back(clone);
            }
            m_extraSuppressed.assign(m_extras.size(), false);
        }
        catch (...)
        {
            m_valid = false;
        }

        if (!m_valid)
        {
            for (auto pidl : m_extras)
            {
                ILFree(pidl);
            }
            m_extras.clear();
            m_extraSuppressed.clear();
            m_folder = nullptr;
            m_inner = nullptr;
            return;
        }

        if (m_folder)
        {
            m_folder->AddRef();
        }
        if (m_inner)
        {
            m_inner->AddRef();
        }
    }

    bool IsValid() const
    {
        return m_valid;
    }

    ~EnumIDListWithExtras()
    {
        if (m_folder)
        {
            m_folder->Release();
        }
        if (m_inner)
        {
            m_inner->Release();
        }

        for (auto pidl : m_extras)
        {
            ILFree(pidl);
        }
    }

    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID riid, void** ppvObject) override
    {
        ActiveWrapperCallGuard callGuard;
        if (!ppvObject)
        {
            return E_POINTER;
        }

        *ppvObject = nullptr;

        if (GuidEqual(riid, IID_IUnknown_Local) ||
            GuidEqual(riid, IID_IEnumIDList_Local))
        {
            *ppvObject = static_cast<IEnumIDList*>(this);
            AddRef();
            return S_OK;
        }

        return E_NOINTERFACE;
    }

    ULONG STDMETHODCALLTYPE AddRef() override
    {
        ActiveWrapperCallGuard callGuard;
        return InterlockedIncrement(&m_ref);
    }

    ULONG STDMETHODCALLTYPE Release() override
    {
        ActiveWrapperCallGuard callGuard;
        ULONG ref = InterlockedDecrement(&m_ref);

        if (ref == 0)
        {
            delete this;
            g_liveShellFolderWrappers.fetch_sub(1, std::memory_order_release);
        }

        return ref;
    }

    HRESULT STDMETHODCALLTYPE Next(
        ULONG celt,
        LPITEMIDLIST* rgelt,
        ULONG* pceltFetched) override
    {
        ActiveWrapperCallGuard callGuard;
        if (!rgelt || (celt != 1 && !pceltFetched))
        {
            return E_POINTER;
        }
        if (pceltFetched)
        {
            *pceltFetched = 0;
        }

        ULONG fetched = 0;

        while (fetched < celt && !m_innerDone && m_inner)
        {
            ULONG innerFetched = 0;

            HRESULT hr = m_inner->Next(
                celt - fetched,
                rgelt + fetched,
                &innerFetched
            );

            if (SUCCEEDED(hr) && innerFetched > 0)
            {
                ObserveInnerItems(rgelt + fetched, innerFetched);
            }
            fetched += innerFetched;

            if (FAILED(hr))
            {
                for (ULONG i = 0; i < fetched; i++)
                {
                    if (rgelt[i])
                    {
                        ILFree(rgelt[i]);
                        rgelt[i] = nullptr;
                    }
                }
                if (pceltFetched)
                {
                    *pceltFetched = 0;
                }

                return hr;
            }

            if (hr == S_FALSE || innerFetched == 0)
            {
                m_innerDone = true;
                break;
            }
        }

        while (fetched < celt && m_extraIndex < m_extras.size())
        {
            if (m_extraSuppressed[m_extraIndex])
            {
                m_extraIndex++;
                continue;
            }

            rgelt[fetched] = ILClone(m_extras[m_extraIndex]);
            if (!rgelt[fetched])
            {
                for (ULONG i = 0; i < fetched; i++)
                {
                    if (rgelt[i])
                    {
                        ILFree(rgelt[i]);
                        rgelt[i] = nullptr;
                    }
                }
                if (pceltFetched)
                {
                    *pceltFetched = 0;
                }
                return E_OUTOFMEMORY;
            }
            fetched++;
            m_extraIndex++;
        }

        if (pceltFetched)
        {
            *pceltFetched = fetched;
        }

        return fetched == celt ? S_OK : S_FALSE;
    }

    HRESULT STDMETHODCALLTYPE Skip(ULONG celt) override
    {
        ActiveWrapperCallGuard callGuard;
        ULONG skipped = 0;

        while (skipped < celt)
        {
            LPITEMIDLIST pidl = nullptr;
            ULONG fetched = 0;

            HRESULT hr = Next(1, &pidl, &fetched);

            if (pidl)
            {
                ILFree(pidl);
            }

            if (FAILED(hr))
            {
                return hr;
            }

            if (hr != S_OK || fetched == 0)
            {
                return S_FALSE;
            }

            skipped++;
        }

        return S_OK;
    }

    HRESULT STDMETHODCALLTYPE Reset() override
    {
        ActiveWrapperCallGuard callGuard;
        m_extraIndex = 0;
        m_innerDone = false;
        std::fill(
            m_extraSuppressed.begin(),
            m_extraSuppressed.end(),
            false);

        if (m_inner)
        {
            return m_inner->Reset();
        }

        return S_OK;
    }

    HRESULT STDMETHODCALLTYPE Clone(IEnumIDList** ppenum) override
    {
        ActiveWrapperCallGuard callGuard;
        if (!ppenum)
        {
            return E_POINTER;
        }

        *ppenum = nullptr;

        IEnumIDList* clonedInner = nullptr;

        if (m_inner)
        {
            HRESULT hr = m_inner->Clone(&clonedInner);

            if (FAILED(hr))
            {
                return hr;
            }
        }

        auto clone = new (std::nothrow) EnumIDListWithExtras(
            m_folder,
            clonedInner,
            m_extras);

        if (clonedInner)
        {
            clonedInner->Release();
        }
        if (!clone || !clone->IsValid())
        {
            if (clone)
            {
                clone->Release();
            }
            return E_OUTOFMEMORY;
        }

        clone->m_extraIndex = m_extraIndex;
        clone->m_innerDone = m_innerDone;
        try
        {
            clone->m_extraSuppressed = m_extraSuppressed;
        }
        catch (...)
        {
            clone->Release();
            return E_OUTOFMEMORY;
        }

        *ppenum = clone;
        return S_OK;
    }
};

static std::vector<LPITEMIDLIST> BuildExtraPidls(IShellFolder* appsFolder)
{
    std::vector<LPITEMIDLIST> result;

    if (!appsFolder)
    {
        return result;
    }

    for (const wchar_t* aumid : g_extraAumids)
    {
        wchar_t parseName[512];

        HRESULT copyHr = StringCchCopyW(
            parseName,
            ARRAYSIZE(parseName),
            aumid
        );

        if (FAILED(copyHr))
        {
            Wh_Log(
                L"StringCchCopyW failed for AUMID: %s, hr=0x%08X",
                aumid,
                copyHr
            );

            continue;
        }

        ULONG eaten = 0;
        SFGAOF attrs = 0;
        LPITEMIDLIST childPidl = nullptr;

        HRESULT hr = appsFolder->ParseDisplayName(
            nullptr,
            nullptr,
            parseName,
            &eaten,
            &childPidl,
            &attrs
        );

        if (SUCCEEDED(hr) && childPidl)
        {
            bool duplicate = false;
            for (LPITEMIDLIST existing : result)
            {
                if (PidlsCompareEqual(appsFolder, existing, childPidl))
                {
                    duplicate = true;
                    break;
                }
            }
            if (duplicate)
            {
                Wh_Log(L"Configured hidden AppsFolder item is duplicated; keeping one: %s", aumid);
                ILFree(childPidl);
                continue;
            }

            Wh_Log(L"Parsed hidden AppsFolder item: %s", aumid);
            try
            {
                result.push_back(childPidl);
            }
            catch (...)
            {
                ILFree(childPidl);
                for (auto pidl : result)
                {
                    ILFree(pidl);
                }
                result.clear();
                Wh_Log(L"Out of memory while collecting hidden AppsFolder items.");
                break;
            }
        }
        else
        {
            Wh_Log(
                L"Failed to parse hidden AppsFolder item: %s, hr=0x%08X",
                aumid,
                hr
            );
        }
    }

    return result;
}

static bool TryParseHiddenAumid(IShellFolder* folder, const wchar_t* aumid)
{
    if (!folder || !aumid)
    {
        return false;
    }

    wchar_t parseName[512];

    HRESULT copyHr = StringCchCopyW(
        parseName,
        ARRAYSIZE(parseName),
        aumid
    );

    if (FAILED(copyHr))
    {
        return false;
    }

    ULONG eaten = 0;
    SFGAOF attrs = 0;
    LPITEMIDLIST childPidl = nullptr;

    HRESULT hr = folder->ParseDisplayName(
        nullptr,
        nullptr,
        parseName,
        &eaten,
        &childPidl,
        &attrs
    );

    if (childPidl)
    {
        ILFree(childPidl);
    }

    return SUCCEEDED(hr);
}

static bool IsAppsFolderObject(IShellFolder* folder)
{
    if (!folder)
    {
        return false;
    }

    // Prefer exact PIDL comparison against FOLDERID_AppsFolder via IPersistFolder2.
    IPersistFolder2* persistFolder = nullptr;
    if (SUCCEEDED(folder->QueryInterface(
            IID_IPersistFolder2_Local,
            reinterpret_cast<void**>(&persistFolder))) &&
        persistFolder)
    {
        PIDLIST_ABSOLUTE curPidl = nullptr;
        HRESULT hrCur = persistFolder->GetCurFolder(&curPidl);
        persistFolder->Release();

        if (SUCCEEDED(hrCur) && curPidl)
        {
            using SHGetKnownFolderIDList_t = HRESULT(WINAPI*)(
                REFKNOWNFOLDERID, DWORD, HANDLE, PIDLIST_ABSOLUTE*);
            HMODULE shell32 = GetModuleHandleW(L"shell32.dll");
            auto pSHGetKnownFolderIDList = shell32
                ? reinterpret_cast<SHGetKnownFolderIDList_t>(
                      reinterpret_cast<void*>(
                          GetProcAddress(shell32, "SHGetKnownFolderIDList")))
                : nullptr;

            PIDLIST_ABSOLUTE appsPidl = nullptr;
            if (pSHGetKnownFolderIDList &&
                SUCCEEDED(pSHGetKnownFolderIDList(
                    FOLDERID_AppsFolder_Local, 0, nullptr, &appsPidl)) &&
                appsPidl)
            {
                const bool matched = ILIsEqual(curPidl, appsPidl) != FALSE;
                ILFree(appsPidl);
                ILFree(curPidl);
                return matched;
            }

            ILFree(curPidl);
        }
    }

    return TryParseHiddenAumid(
        folder,
        L"c5e2524a-ea46-4f67-841f-6a9465d9d515_cw5n1h2txyewy!App"
    );
}

HRESULT STDMETHODCALLTYPE EnumObjects_Hook(
    IShellFolder* self,
    HWND hwndOwner,
    DWORD grfFlags,
    IEnumIDList** ppenumIDList)
{
    ActiveHookGuard activeGuard;
    HRESULT hr = EnumObjects_Original(
        self,
        hwndOwner,
        grfFlags,
        ppenumIDList
    );
    if (g_unloading.load(std::memory_order_acquire))
    {
        return hr;
    }

    if (FAILED(hr) || !ppenumIDList || !*ppenumIDList || !IsAppsFolderObject(self))
    {
        return hr;
    }

    Wh_Log(
        L"Real AppsFolder EnumObjects called, hr=0x%08X, grfFlags=0x%08X",
        hr,
        grfFlags
    );

    auto extras = BuildExtraPidls(self);

    if (extras.empty())
    {
        return hr;
    }

    IEnumIDList* originalEnum = *ppenumIDList;
    auto wrapper = new (std::nothrow) EnumIDListWithExtras(
        self,
        originalEnum,
        extras);

    for (auto pidl : extras)
    {
        ILFree(pidl);
    }
    if (!wrapper || !wrapper->IsValid())
    {
        if (wrapper)
        {
            wrapper->Release();
        }
        Wh_Log(L"Could not allocate AppsFolder enumeration wrapper.");
        return hr;
    }

    *ppenumIDList = wrapper;
    originalEnum->Release();

    Wh_Log(
        L"Real AppsFolder enumeration wrapped with %u extra item(s)",
        (UINT)extras.size()
    );

    return hr;
}

static bool InstallEnumObjectsHookFromFolder(IShellFolder* appsFolder)
{
    ActiveHookGuard activeGuard;
    if (!appsFolder || g_unloading.load(std::memory_order_acquire))
    {
        return false;
    }

    AcquireSRWLockExclusive(&g_enumHookLock);
    if (g_unloading.load(std::memory_order_acquire) ||
        g_enumHookInstalled || g_enumHookInstalling)
    {
        const bool alreadyInstalled =
            !g_unloading.load(std::memory_order_acquire) && g_enumHookInstalled;
        ReleaseSRWLockExclusive(&g_enumHookLock);
        return alreadyInstalled;
    }

    if (!g_enumHookQueued)
    {
        void** vtbl = *(void***)appsFolder;

        // IShellFolder vtable:
        // 0 QueryInterface
        // 1 AddRef
        // 2 Release
        // 3 ParseDisplayName
        // 4 EnumObjects
        void* enumObjectsPtr = vtbl[4];

        if (!enumObjectsPtr)
        {
            Wh_Log(L"EnumObjects pointer is null");
            ReleaseSRWLockExclusive(&g_enumHookLock);
            return false;
        }

        HMODULE enumObjectsModule = nullptr;
        if (!GetModuleHandleExW(
                GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS |
                    GET_MODULE_HANDLE_EX_FLAG_PIN,
                reinterpret_cast<LPCWSTR>(enumObjectsPtr),
                &enumObjectsModule))
        {
            Wh_Log(L"Failed to pin module containing EnumObjects: %p", enumObjectsPtr);
            ReleaseSRWLockExclusive(&g_enumHookLock);
            return false;
        }

        g_enumObjectsPtr = enumObjectsPtr;

        Wh_Log(
            L"Installing real AppsFolder EnumObjects hook: %p",
            enumObjectsPtr
        );

        if (!Wh_SetFunctionHook(
                enumObjectsPtr,
                reinterpret_cast<void*>(EnumObjects_Hook),
                reinterpret_cast<void**>(&EnumObjects_Original)))
        {
            Wh_Log(L"Wh_SetFunctionHook(EnumObjects) failed.");
            ReleaseSRWLockExclusive(&g_enumHookLock);
            return false;
        }

        g_enumHookQueued = true;
    }

    g_enumHookInstalling = true;
    ReleaseSRWLockExclusive(&g_enumHookLock);

    const bool applied =
        !g_unloading.load(std::memory_order_acquire) &&
        Wh_ApplyHookOperations() != FALSE;

    AcquireSRWLockExclusive(&g_enumHookLock);
    g_enumHookInstalling = false;
    if (applied)
    {
        g_enumHookInstalled = true;
    }
    ReleaseSRWLockExclusive(&g_enumHookLock);

    if (!applied)
    {
        Wh_Log(L"Wh_ApplyHookOperations(EnumObjects) failed or skipped during unload.");
        return false;
    }

    Wh_Log(L"Real AppsFolder EnumObjects hook installed");
    return true;
}

class AppsFolderShellFolderWrapper final : public IShellFolder2
{
private:
    LONG m_ref = 1;
    IShellFolder* m_inner = nullptr;
    IShellFolder2* m_inner2 = nullptr;

public:
    AppsFolderShellFolderWrapper(IShellFolder* inner)
        : m_inner(inner)
    {
        g_liveShellFolderWrappers.fetch_add(1, std::memory_order_relaxed);
        if (m_inner)
        {
            m_inner->AddRef();

            m_inner->QueryInterface(
                IID_IShellFolder2_Local,
                reinterpret_cast<void**>(&m_inner2)
            );

            InstallEnumObjectsHookFromFolder(m_inner);
        }
    }

    ~AppsFolderShellFolderWrapper()
    {
        if (m_inner2)
        {
            m_inner2->Release();
        }

        if (m_inner)
        {
            m_inner->Release();
        }
    }

    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID riid, void** ppvObject) override
    {
        ActiveWrapperCallGuard callGuard;
        if (!ppvObject)
        {
            return E_POINTER;
        }

        *ppvObject = nullptr;

        if (GuidEqual(riid, IID_IUnknown_Local) ||
            GuidEqual(riid, IID_IShellFolder_Local))
        {
            *ppvObject = static_cast<IShellFolder*>(this);
            AddRef();
            return S_OK;
        }

        if (GuidEqual(riid, IID_IShellFolder2_Local) && m_inner2 != nullptr)
        {
            *ppvObject = static_cast<IShellFolder2*>(this);
            AddRef();
            return S_OK;
        }

        // Forward non-IShellFolder/IShellFolder2 IIDs (e.g. IPersistFolder2,
        // IPropertyStore, IShellFolderViewCB) to m_inner so Explorer views
        // continue functioning when this wrapper is active.
        if (m_inner)
        {
            return m_inner->QueryInterface(riid, ppvObject);
        }

        return E_NOINTERFACE;
    }

    ULONG STDMETHODCALLTYPE AddRef() override
    {
        ActiveWrapperCallGuard callGuard;
        return InterlockedIncrement(&m_ref);
    }

    ULONG STDMETHODCALLTYPE Release() override
    {
        ActiveWrapperCallGuard callGuard;
        ULONG ref = InterlockedDecrement(&m_ref);

        if (ref == 0)
        {
            delete this;
            g_liveShellFolderWrappers.fetch_sub(1, std::memory_order_release);
        }

        return ref;
    }

    HRESULT STDMETHODCALLTYPE ParseDisplayName(
        HWND hwnd,
        IBindCtx* pbc,
        LPWSTR pszDisplayName,
        ULONG* pchEaten,
        PIDLIST_RELATIVE* ppidl,
        ULONG* pdwAttributes) override
    {
        ActiveWrapperCallGuard callGuard;
        return m_inner->ParseDisplayName(
            hwnd,
            pbc,
            pszDisplayName,
            pchEaten,
            ppidl,
            pdwAttributes
        );
    }

    HRESULT STDMETHODCALLTYPE EnumObjects(
        HWND hwnd,
        DWORD grfFlags,
        IEnumIDList** ppenumIDList) override
    {
        ActiveWrapperCallGuard callGuard;
        const bool hookInstalled = InstallEnumObjectsHookFromFolder(m_inner);
        if (!hookInstalled)
        {
            Wh_Log(L"Proxy could not install the real AppsFolder EnumObjects hook; wrapping directly.");
        }

        HRESULT hr = m_inner->EnumObjects(
            hwnd,
            grfFlags,
            ppenumIDList
        );
        if (hookInstalled || g_unloading.load(std::memory_order_acquire) ||
            FAILED(hr) || !ppenumIDList || !*ppenumIDList)
        {
            return hr;
        }

        auto extras = BuildExtraPidls(m_inner);
        if (extras.empty())
        {
            return hr;
        }

        IEnumIDList* originalEnum = *ppenumIDList;
        auto wrapper = new (std::nothrow) EnumIDListWithExtras(
            m_inner,
            originalEnum,
            extras);

        for (auto pidl : extras)
        {
            ILFree(pidl);
        }
        if (!wrapper || !wrapper->IsValid())
        {
            if (wrapper)
            {
                wrapper->Release();
            }
            Wh_Log(L"Could not allocate AppsFolder fallback enumeration wrapper.");
            return hr;
        }

        *ppenumIDList = wrapper;
        originalEnum->Release();

        Wh_Log(
            L"Fallback AppsFolder enumeration wrapped with %u extra item(s)",
            (UINT)extras.size()
        );

        return hr;
    }

    HRESULT STDMETHODCALLTYPE BindToObject(
        PCUIDLIST_RELATIVE pidl,
        IBindCtx* pbc,
        REFIID riid,
        void** ppv) override
    {
        ActiveWrapperCallGuard callGuard;
        return m_inner->BindToObject(
            pidl,
            pbc,
            riid,
            ppv
        );
    }

    HRESULT STDMETHODCALLTYPE BindToStorage(
        PCUIDLIST_RELATIVE pidl,
        IBindCtx* pbc,
        REFIID riid,
        void** ppv) override
    {
        ActiveWrapperCallGuard callGuard;
        return m_inner->BindToStorage(
            pidl,
            pbc,
            riid,
            ppv
        );
    }

    HRESULT STDMETHODCALLTYPE CompareIDs(
        LPARAM lParam,
        PCUIDLIST_RELATIVE pidl1,
        PCUIDLIST_RELATIVE pidl2) override
    {
        ActiveWrapperCallGuard callGuard;
        return m_inner->CompareIDs(
            lParam,
            pidl1,
            pidl2
        );
    }

    HRESULT STDMETHODCALLTYPE CreateViewObject(
        HWND hwndOwner,
        REFIID riid,
        void** ppv) override
    {
        ActiveWrapperCallGuard callGuard;
        Wh_Log(L"Proxy CreateViewObject called; installing real EnumObjects hook");

        InstallEnumObjectsHookFromFolder(m_inner);

        return m_inner->CreateViewObject(
            hwndOwner,
            riid,
            ppv
        );
    }

    HRESULT STDMETHODCALLTYPE GetAttributesOf(
        UINT cidl,
        PCUITEMID_CHILD_ARRAY apidl,
        SFGAOF* rgfInOut) override
    {
        ActiveWrapperCallGuard callGuard;
        return m_inner->GetAttributesOf(
            cidl,
            apidl,
            rgfInOut
        );
    }

    HRESULT STDMETHODCALLTYPE GetUIObjectOf(
        HWND hwndOwner,
        UINT cidl,
        PCUITEMID_CHILD_ARRAY apidl,
        REFIID riid,
        UINT* rgfReserved,
        void** ppv) override
    {
        ActiveWrapperCallGuard callGuard;
        return m_inner->GetUIObjectOf(
            hwndOwner,
            cidl,
            apidl,
            riid,
            rgfReserved,
            ppv
        );
    }

    HRESULT STDMETHODCALLTYPE GetDisplayNameOf(
        PCUITEMID_CHILD pidl,
        SHGDNF uFlags,
        STRRET* pName) override
    {
        ActiveWrapperCallGuard callGuard;
        return m_inner->GetDisplayNameOf(
            pidl,
            uFlags,
            pName
        );
    }

    HRESULT STDMETHODCALLTYPE SetNameOf(
        HWND hwnd,
        PCUITEMID_CHILD pidl,
        LPCWSTR pszName,
        SHGDNF uFlags,
        PITEMID_CHILD* ppidlOut) override
    {
        ActiveWrapperCallGuard callGuard;
        return m_inner->SetNameOf(
            hwnd,
            pidl,
            pszName,
            uFlags,
            ppidlOut
        );
    }

    HRESULT STDMETHODCALLTYPE GetDefaultSearchGUID(GUID* pguid) override
    {
        ActiveWrapperCallGuard callGuard;
        if (!m_inner2)
        {
            return E_NOTIMPL;
        }

        return m_inner2->GetDefaultSearchGUID(pguid);
    }

    HRESULT STDMETHODCALLTYPE EnumSearches(IEnumExtraSearch** ppenum) override
    {
        ActiveWrapperCallGuard callGuard;
        if (!m_inner2)
        {
            return E_NOTIMPL;
        }

        return m_inner2->EnumSearches(ppenum);
    }

    HRESULT STDMETHODCALLTYPE GetDefaultColumn(
        DWORD dwRes,
        ULONG* pSort,
        ULONG* pDisplay) override
    {
        ActiveWrapperCallGuard callGuard;
        if (!m_inner2)
        {
            return E_NOTIMPL;
        }

        return m_inner2->GetDefaultColumn(
            dwRes,
            pSort,
            pDisplay
        );
    }

    HRESULT STDMETHODCALLTYPE GetDefaultColumnState(
        UINT iColumn,
        SHCOLSTATEF* pcsFlags) override
    {
        ActiveWrapperCallGuard callGuard;
        if (!m_inner2)
        {
            return E_NOTIMPL;
        }

        return m_inner2->GetDefaultColumnState(
            iColumn,
            pcsFlags
        );
    }

    HRESULT STDMETHODCALLTYPE GetDetailsEx(
        PCUITEMID_CHILD pidl,
        const SHCOLUMNID* pscid,
        VARIANT* pv) override
    {
        ActiveWrapperCallGuard callGuard;
        if (!m_inner2)
        {
            return E_NOTIMPL;
        }

        return m_inner2->GetDetailsEx(
            pidl,
            pscid,
            pv
        );
    }

    HRESULT STDMETHODCALLTYPE GetDetailsOf(
        PCUITEMID_CHILD pidl,
        UINT iColumn,
        SHELLDETAILS* psd) override
    {
        ActiveWrapperCallGuard callGuard;
        if (!m_inner2)
        {
            return E_NOTIMPL;
        }

        return m_inner2->GetDetailsOf(
            pidl,
            iColumn,
            psd
        );
    }

    HRESULT STDMETHODCALLTYPE MapColumnToSCID(
        UINT iColumn,
        SHCOLUMNID* pscid) override
    {
        ActiveWrapperCallGuard callGuard;
        if (!m_inner2)
        {
            return E_NOTIMPL;
        }

        return m_inner2->MapColumnToSCID(
            iColumn,
            pscid
        );
    }
};

static bool ShouldWrapRequestedInterface(REFIID riid)
{
    return GuidEqual(riid, IID_IShellFolder_Local) ||
           GuidEqual(riid, IID_IShellFolder2_Local);
}

HRESULT WINAPI SHBindToObject_Hook(
    IShellFolder* psf,
    PCUIDLIST_RELATIVE pidl,
    IBindCtx* pbc,
    REFIID riid,
    void** ppv)
{
    ActiveHookGuard activeGuard;
    HRESULT hr = SHBindToObject_Original(
        psf,
        pidl,
        pbc,
        riid,
        ppv
    );

    if (g_unloading.load(std::memory_order_acquire))
    {
        return hr;
    }

    if (SUCCEEDED(hr) && ppv && *ppv && ShouldWrapRequestedInterface(riid))
    {
        IShellFolder* folder = static_cast<IShellFolder*>(*ppv);

        if (IsAppsFolderObject(folder))
        {
            if (InstallEnumObjectsHookFromFolder(folder))
            {
                Wh_Log(L"SHBindToObject returned AppsFolder; vtable hook installed on real folder");
            }
            else
            {
                Wh_Log(L"SHBindToObject returned AppsFolder; vtable hook failed, falling back to proxy wrapper");

                AppsFolderShellFolderWrapper* wrapper =
                    new (std::nothrow) AppsFolderShellFolderWrapper(folder);
                if (wrapper)
                {
                    folder->Release();

                    if (GuidEqual(riid, IID_IShellFolder2_Local))
                    {
                        *ppv = static_cast<IShellFolder2*>(wrapper);
                    }
                    else
                    {
                        *ppv = static_cast<IShellFolder*>(wrapper);
                    }
                }
                else
                {
                    Wh_Log(L"Could not allocate AppsFolder proxy.");
                }
            }
        }
    }

    return hr;
}

static bool InstallSHBindToObjectHook()
{
    if (g_bindHookInstalled)
    {
        return true;
    }

    HMODULE shell32 = GetModuleHandleW(L"shell32.dll");
    bool loadedHere = false;

    if (!shell32)
    {
        shell32 = LoadLibraryExW(L"shell32.dll", nullptr,
                                 LOAD_LIBRARY_SEARCH_SYSTEM32);
        loadedHere = (shell32 != nullptr);
    }

    if (!shell32)
    {
        Wh_Log(L"Failed to load shell32.dll");
        return false;
    }

    void* target = reinterpret_cast<void*>(
        GetProcAddress(shell32, "SHBindToObject")
    );

    if (!target)
    {
        if (loadedHere)
        {
            FreeLibrary(shell32);
        }
        Wh_Log(L"SHBindToObject not found");
        return false;
    }

    if (!Wh_SetFunctionHook(
            target,
            reinterpret_cast<void*>(SHBindToObject_Hook),
            reinterpret_cast<void**>(&SHBindToObject_Original)))
    {
        if (loadedHere)
        {
            FreeLibrary(shell32);
        }
        Wh_Log(L"Wh_SetFunctionHook(SHBindToObject) failed.");
        return false;
    }

    if (loadedHere)
    {
        g_loadedShell32 = shell32;
    }

    g_bindHookInstalled = true;

    Wh_Log(L"SHBindToObject hook installed: %p", target);
    return true;
}

BOOL Wh_ModInit()
{
    Wh_Log(L"Init");
    AcquireSRWLockExclusive(&g_enumHookLock);
    g_unloading.store(false, std::memory_order_release);
    g_enumHookQueued = false;
    g_enumHookInstalled = false;
    g_enumHookInstalling = false;
    g_enumObjectsPtr = nullptr;
    EnumObjects_Original = nullptr;
    ReleaseSRWLockExclusive(&g_enumHookLock);
    g_activeHookCalls.store(0, std::memory_order_release);
    g_hookDrainTimedOut.store(false, std::memory_order_release);

    return InstallSHBindToObjectHook() ? TRUE : FALSE;
}

static bool DrainActiveHookCalls(const wchar_t* phase)
{
    const ULONGLONG drainDeadline = GetTickCount64() + 2000;
    while (g_activeHookCalls.load(std::memory_order_acquire) > 0 &&
           GetTickCount64() < drainDeadline)
    {
        Sleep(1);
    }

    const LONG remaining = g_activeHookCalls.load(std::memory_order_acquire);
    if (remaining > 0)
    {
        g_hookDrainTimedOut.store(true, std::memory_order_release);
        HMODULE pinnedModule = nullptr;
        static int s_hookPinAnchor = 0;
        GetModuleHandleExW(
            GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS |
                GET_MODULE_HANDLE_EX_FLAG_PIN,
            reinterpret_cast<LPCWSTR>(&s_hookPinAnchor),
            &pinnedModule);
        Wh_Log(
            L"%ls: %ld active hook call(s) still running; pinning module.",
            phase,
            remaining);
        return false;
    }
    return true;
}

void Wh_ModBeforeUninit()
{
    AcquireSRWLockExclusive(&g_enumHookLock);
    g_unloading.store(true, std::memory_order_release);
    ReleaseSRWLockExclusive(&g_enumHookLock);

    DrainActiveHookCalls(L"BeforeUninit");
}

void Wh_ModUninit()
{
    AcquireSRWLockExclusive(&g_enumHookLock);
    g_unloading.store(true, std::memory_order_release);
    ReleaseSRWLockExclusive(&g_enumHookLock);

    // Re-drain after Windhawk removes hooks so any call that entered between
    // Wh_ModBeforeUninit returning and unhooking completing drains safely.
    const bool hooksDrained =
        DrainActiveHookCalls(L"Uninit") &&
        !g_hookDrainTimedOut.load(std::memory_order_acquire);

    AcquireSRWLockExclusive(&g_enumHookLock);
    g_enumHookQueued = false;
    g_enumHookInstalled = false;
    g_enumHookInstalling = false;
    g_enumObjectsPtr = nullptr;
    ReleaseSRWLockExclusive(&g_enumHookLock);

    g_bindHookInstalled = false;

    const LONG liveWrappers =
        g_liveShellFolderWrappers.load(std::memory_order_acquire);
    bool wrappersSafeToUnload = false;
    if (liveWrappers > 0)
    {
        HMODULE pinnedModule = nullptr;
        static int s_modulePinAnchor = 0;
        GetModuleHandleExW(
            GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS |
                GET_MODULE_HANDLE_EX_FLAG_PIN,
            reinterpret_cast<LPCWSTR>(&s_modulePinAnchor),
            &pinnedModule);
        Wh_Log(
            L"Uninit: %ld AppsFolderShellFolderWrapper instance(s) still alive; pinning module.",
            liveWrappers);
    }
    else
    {
        const ULONGLONG wrapperDrainDeadline = GetTickCount64() + 2000;
        while (g_activeWrapperCalls.load(std::memory_order_acquire) > 0 &&
               GetTickCount64() < wrapperDrainDeadline)
        {
            Sleep(1);
        }

        const LONG remainingWrapperCalls =
            g_activeWrapperCalls.load(std::memory_order_acquire);
        if (remainingWrapperCalls > 0)
        {
            HMODULE pinnedModule = nullptr;
            static int s_wrapperPinAnchor = 0;
            GetModuleHandleExW(
                GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS |
                    GET_MODULE_HANDLE_EX_FLAG_PIN,
                reinterpret_cast<LPCWSTR>(&s_wrapperPinAnchor),
                &pinnedModule);
            Wh_Log(
                L"Uninit: %ld active wrapper call(s) still running; pinning module.",
                remainingWrapperCalls);
        }
        else
        {
            wrappersSafeToUnload = true;
            Wh_Log(L"Uninit");
        }
    }

    if (g_loadedShell32 && hooksDrained && liveWrappers == 0 && wrappersSafeToUnload)
    {
        FreeLibrary(g_loadedShell32);
        g_loadedShell32 = nullptr;
    }
}
