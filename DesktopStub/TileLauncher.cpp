// Transient static-tile launcher. No providers, tray, Startup, registration,
// accounts, or resident loop. Prefer the profile's existing resident IPC.
#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <appmodel.h>
#include <shobjidl.h>
#include <shellapi.h>
#include <string>
#include <vector>
#include <map>
#include <algorithm>
#include <cstdint>
#include <cstring>
#include "../dependencies/baseline_app.h"
#include "../dependencies/tile_registration.h"
#include "../dependencies/tile_registration_binding_win32.inc"

static bool ValidTileId(const std::wstring& id) {
    return !id.empty() && id.size() <= 54 && std::all_of(id.begin(),id.end(),[](wchar_t c) {
        return (c >= L'a' && c <= L'z') || (c >= L'0' && c <= L'9') || c == L'-' || c == L'_';
    });
}
static bool AbsolutePath(const std::wstring& path) {
    return path.size() > 3 && ((path[1] == L':' && (path[2] == L'\\' || path[2] == L'/')) || path.compare(0,2,L"\\\\") == 0) &&
        aip::tile_registration::Text(path,32767) && path.find(L'\"') == std::wstring::npos;
}
static bool ExistingResident(const std::wstring& profile,const std::wstring& product,const std::wstring& id,bool& found) {
    const auto identity = aip::BuildPathScopedInstanceIdentity(product,product+L".RestoreRunningInstance",L"DesktopStubTrayWnd",product,profile);
    const auto window = FindWindowW(L"DesktopStubTrayWnd",identity.windowTitle.c_str()); found = window != nullptr;
    if (!window) return false;
    const auto payload = L"0:" + id;
    COPYDATASTRUCT data{0x41495054,static_cast<DWORD>((payload.size()+1)*sizeof(wchar_t)),const_cast<wchar_t*>(payload.c_str())};
    DWORD_PTR accepted = 0;
    return SendMessageTimeoutW(window,WM_COPYDATA,0,reinterpret_cast<LPARAM>(&data),SMTO_ABORTIFHUNG|SMTO_BLOCK,3000,&accepted) && accepted == TRUE;
}
static bool ActivateCanonical(const std::wstring& aumid,const std::wstring& arguments) {
    if (aumid.empty()) return false;
    const auto initialized = CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED);
    if (FAILED(initialized) && initialized != RPC_E_CHANGED_MODE) return false;
    IApplicationActivationManager* manager = nullptr;
    auto result = CoCreateInstance(CLSID_ApplicationActivationManager,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&manager));
    if (SUCCEEDED(result)) {
        DWORD process = 0;
        result = manager->ActivateApplication(aumid.c_str(),arguments.c_str(),AO_NONE,&process);
        manager->Release();
    }
    if (SUCCEEDED(initialized)) CoUninitialize();
    return SUCCEEDED(result);
}
static bool StartUnpackagedCanonicalHost(const std::wstring& host,const std::wstring& arguments) {
    const auto attributes = GetFileAttributesW(host.c_str());
    if (attributes == INVALID_FILE_ATTRIBUTES || (attributes & FILE_ATTRIBUTE_DIRECTORY)) return false;
    SIZE_T size = 0; InitializeProcThreadAttributeList(nullptr,1,0,&size);
    if (!size) return false;
    std::vector<BYTE> buffer(size);
    auto* list = reinterpret_cast<LPPROC_THREAD_ATTRIBUTE_LIST>(buffer.data());
    if (!InitializeProcThreadAttributeList(list,1,0,&size)) return false;
    // OVERRIDE forces the immediate child inside the package environment. Do
    // not use it here; verify the suspended child's actual identity as well.
    DWORD policy = PROCESS_CREATION_DESKTOP_APP_BREAKAWAY_ENABLE_PROCESS_TREE;
    bool ok = UpdateProcThreadAttribute(list,0,PROC_THREAD_ATTRIBUTE_DESKTOP_APP_POLICY,&policy,sizeof(policy),nullptr,nullptr) != FALSE;
    STARTUPINFOEXW startup{}; startup.StartupInfo.cb = sizeof(startup); startup.lpAttributeList = list;
    PROCESS_INFORMATION process{};
    auto command = aip::tile_registration::Quote(host) + L" " + arguments;
    if (ok) ok = CreateProcessW(host.c_str(),command.data(),nullptr,nullptr,FALSE,EXTENDED_STARTUPINFO_PRESENT|CREATE_SUSPENDED,
        nullptr,nullptr,&startup.StartupInfo,&process) != FALSE;
    DeleteProcThreadAttributeList(list);
    if (!ok) return false;
    UINT32 length = 0;
    const auto identity = GetPackageFullName(process.hProcess,&length,nullptr);
    if (identity != APPMODEL_ERROR_NO_PACKAGE || ResumeThread(process.hThread) == static_cast<DWORD>(-1)) {
        TerminateProcess(process.hProcess,2); ok = false;
    }
    CloseHandle(process.hThread); CloseHandle(process.hProcess); return ok;
}
std::wstring ReadUiString(const std::wstring& profilePath, const wchar_t* key, const wchar_t* fallback) {
    if (profilePath.empty() || !key || !*key) return std::wstring(fallback);
    HANDLE file = CreateFileW(profilePath.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
        nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE) return std::wstring(fallback);
    LARGE_INTEGER fileSize{};
    std::string raw;
    if (GetFileSizeEx(file, &fileSize) && fileSize.QuadPart > 0 && fileSize.QuadPart <= 4 * 1024 * 1024) {
        raw.resize(static_cast<size_t>(fileSize.QuadPart));
        DWORD readBytes = 0;
        if (!ReadFile(file, raw.data(), static_cast<DWORD>(raw.size()), &readBytes, nullptr)) raw.clear();
        else raw.resize(readBytes);
    }
    CloseHandle(file);
    if (raw.empty()) return std::wstring(fallback);

    std::wstring text;
    if (raw.size() >= 2 && static_cast<unsigned char>(raw[0]) == 0xFF && static_cast<unsigned char>(raw[1]) == 0xFE) {
        const size_t chars = (raw.size() - 2) / sizeof(wchar_t);
        text.resize(chars);
        if (chars > 0) std::memcpy(text.data(), raw.data() + 2, chars * sizeof(wchar_t));
    } else if (raw.size() >= 2 && static_cast<unsigned char>(raw[0]) == 0xFE && static_cast<unsigned char>(raw[1]) == 0xFF) {
        const size_t chars = (raw.size() - 2) / 2;
        text.resize(chars);
        for (size_t i = 0; i < chars; ++i) {
            const auto hi = static_cast<unsigned char>(raw[2 + i * 2]);
            const auto lo = static_cast<unsigned char>(raw[2 + i * 2 + 1]);
            text[i] = static_cast<wchar_t>((static_cast<unsigned int>(hi) << 8) | lo);
        }
    } else {
        const bool hasUtf8Bom = raw.size() >= 3 && static_cast<unsigned char>(raw[0]) == 0xEF &&
            static_cast<unsigned char>(raw[1]) == 0xBB && static_cast<unsigned char>(raw[2]) == 0xBF;
        const size_t offset = hasUtf8Bom ? 3 : 0;
        const int byteCount = static_cast<int>(raw.size() - offset);
        UINT codePage = CP_UTF8;
        DWORD flags = MB_ERR_INVALID_CHARS;
        int needed = MultiByteToWideChar(codePage, flags, raw.data() + offset, byteCount, nullptr, 0);
        if (needed <= 0 && !hasUtf8Bom) {
            codePage = CP_ACP;
            flags = 0;
            needed = MultiByteToWideChar(codePage, flags, raw.data() + offset, byteCount, nullptr, 0);
        }
        if (needed > 0) {
            text.resize(static_cast<size_t>(needed));
            if (MultiByteToWideChar(codePage, flags, raw.data() + offset, byteCount, text.data(), needed) != needed)
                text.clear();
        }
    }
    if (text.empty()) return std::wstring(fallback);

    auto trim = [](std::wstring s) {
        const auto a = s.find_first_not_of(L" \t\r\n");
        if (a == std::wstring::npos) return std::wstring{};
        return s.substr(a, s.find_last_not_of(L" \t\r\n") - a + 1);
    };
    bool inStrings = false;
    size_t pos = 0;
    while (pos <= text.size()) {
        const auto end = text.find(L'\n', pos);
        std::wstring line = trim(text.substr(pos, end == std::wstring::npos ? end : end - pos));
        pos = end == std::wstring::npos ? text.size() + 1 : end + 1;
        if (line.empty() || line[0] == L';' || line[0] == L'#') continue;
        if (line.front() == L'[' && line.back() == L']') {
            inStrings = _wcsicmp(trim(line.substr(1, line.size() - 2)).c_str(), L"Strings") == 0;
            continue;
        }
        if (!inStrings) continue;
        const auto eq = line.find(L'=');
        if (eq == std::wstring::npos) continue;
        if (_wcsicmp(trim(line.substr(0, eq)).c_str(), key) != 0) continue;
        std::wstring val = trim(line.substr(eq + 1));
        if (val.size() >= 2 && val.front() == L'"' && val.back() == L'"') {
            std::wstring unq;
            for (size_t i = 1; i + 1 < val.size(); ++i) {
                if (val[i] == L'\\' && i + 2 < val.size()) {
                    const wchar_t next = val[i + 1];
                    if (next == L'\\' || next == L'"') { unq.push_back(next); ++i; continue; }
                    if (next == L'n') { unq.push_back(L'\n'); ++i; continue; }
                    if (next == L'r') { unq.push_back(L'\r'); ++i; continue; }
                    if (next == L't') { unq.push_back(L'\t'); ++i; continue; }
                }
                unq.push_back(val[i]);
            }
            val = std::move(unq);
        }
        return val.empty() ? std::wstring(fallback) : val;
    }
    return std::wstring(fallback);
}
int WINAPI wWinMain(HINSTANCE,HINSTANCE,LPWSTR,int) {
    int count = 0; auto** argv = CommandLineToArgvW(GetCommandLineW(),&count);
    if (!argv) return 2;
    std::map<std::wstring,std::wstring> values; bool validateOnly = false, valid = true;
    if(count==1){
        aip::tile_registration::ActivationBinding binding;std::wstring error;
        if(!aip::tile_registration::binding_native::Load(binding,error)){
            LocalFree(argv);
            const std::wstring errTitle = ReadUiString(binding.profile, L"TileLauncherTitle", L"DesktopStub tile");
            const std::wstring errHint = ReadUiString(binding.profile, L"TileLauncherRefreshSetupHint",
                L"Open DesktopStub and refresh this Registration tile's setup.");
            MessageBoxW(nullptr,(error+L"\n"+errHint).c_str(),errTitle.c_str(),MB_OK|MB_ICONWARNING);
            return 2;
        }
        values={{L"--host",binding.hostPath},{L"--profile",binding.profile},{L"--tile-id",binding.tileId},
            {L"--product",binding.hostProduct},{L"--activate-aumid",binding.hostAumid}};
    }
    for (int index = 1; index < count; ++index) {
        const std::wstring key = argv[index];
        if (key == L"--validate-only") { if (validateOnly) valid = false; validateOnly = true; continue; }
        if ((key != L"--host" && key != L"--profile" && key != L"--tile-id" && key != L"--product" && key != L"--activate-aumid") ||
            index+1 >= count || values.count(key)) { valid = false; break; }
        values[key] = argv[++index];
    }
    LocalFree(argv);
    const auto host = values[L"--host"], profile = values[L"--profile"], tile = values[L"--tile-id"], product = values[L"--product"], aumid = values[L"--activate-aumid"];
    valid = valid && AbsolutePath(host) && AbsolutePath(profile) && ValidTileId(tile) && aip::tile_registration::Text(product,128) &&
        (aumid.empty() || aip::tile_registration::Aumid(aumid));
    if (!valid) return 2;
    if (validateOnly) return 0; // Deterministic inert binary validation only.
    bool residentFound = false;
    if (ExistingResident(profile,product,tile,residentFound)) return 0;
    if (residentFound) {
        const std::wstring errTitle = ReadUiString(profile, L"TileLauncherTitle", L"DesktopStub tile");
        const std::wstring errMsg = ReadUiString(profile, L"TileLauncherBusy",
            L"DesktopStub is currently busy or closing. Try opening this tile again in a moment.");
        MessageBoxW(nullptr, errMsg.c_str(), errTitle.c_str(), MB_OK|MB_ICONINFORMATION);
        return 2; // Do not start a duplicate while its UI is busy.
    }
    const auto arguments = L"--ini " + aip::tile_registration::Quote(profile) + L" --tile-setup " + tile;
    if (ActivateCanonical(aumid,arguments) || StartUnpackagedCanonicalHost(host,arguments)) return 0;
    const std::wstring errTitle = ReadUiString(profile, L"TileLauncherTitle", L"DesktopStub tile");
    const std::wstring errMsg = ReadUiString(profile, L"TileLauncherOpenFailed",
        L"DesktopStub could not open this tile. Open the main DesktopStub app and retry. No tile configuration was changed.");
    MessageBoxW(nullptr, errMsg.c_str(), errTitle.c_str(), MB_OK|MB_ICONWARNING); return 2;
}
