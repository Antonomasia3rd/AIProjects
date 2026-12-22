#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <pdh.h>
#include <pdhmsg.h>
#include "service.h"
#include "protocol.h"
#include <cmath>
#include <limits>
#include <memory>

namespace aip { namespace asus {
namespace {
struct DeviceHandle {
    HANDLE value = INVALID_HANDLE_VALUE;
    ~DeviceHandle() { if (value != INVALID_HANDLE_VALUE) CloseHandle(value); }
};
struct IoData {
    std::shared_ptr<DeviceHandle> device;
    OVERLAPPED overlapped{};
    std::array<unsigned char, 16> input{};
    std::array<unsigned char, 16> output{};
    ~IoData() { if (overlapped.hEvent) CloseHandle(overlapped.hEvent); }
};
// Created before an IOCTL is issued. If cancellation or timeout occurs while
// the driver still owns the IRP, this one-shot threadpool wait keeps the device
// handle, OVERLAPPED struct, and buffers alive until the event signals.
struct CompletionWait {
    std::shared_ptr<IoData> data;
    PTP_WAIT wait = nullptr;
    explicit CompletionWait(std::shared_ptr<IoData> value) : data(std::move(value)) {
        wait = CreateThreadpoolWait(Completed, this, nullptr);
    }
    ~CompletionWait() { if (wait) CloseThreadpoolWait(wait); }
    static void CALLBACK Completed(PTP_CALLBACK_INSTANCE, void* context, PTP_WAIT, TP_WAIT_RESULT) {
        delete static_cast<CompletionWait*>(context);
    }
};
class NativeBackend final : public Backend {
    std::shared_ptr<DeviceHandle> device_;
    PDH_HQUERY query_ = nullptr;
    PDH_HCOUNTER disk_ = nullptr;
    ULONGLONG lastSample_ = 0;
    std::uint64_t lastBytes_ = 0;
public:
    ~NativeBackend() override {
        if (device_) CancelIoEx(device_->value, nullptr);
        device_.reset();
        if (query_) PdhCloseQuery(query_);
    }
    bool Apply(Device device, int state, const Cancel& cancel, std::wstring& error) override {
        if (cancel()) { error = L"ASUS request cancelled."; return false; }
        if ((device != Device::Mic && device != Device::Keyboard) || state < 0 || state > (device == Device::Mic ? 1 : 255)) {
            error = L"Invalid ASUS output device/state."; return false;
        }
        // Device access occurs only from an explicitly enabled hardware action.
        if (!device_) {
            auto handle = std::make_shared<DeviceHandle>();
            handle->value = CreateFileW(L"\\\\.\\ATKACPI", GENERIC_READ | GENERIC_WRITE,
                FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL | FILE_FLAG_OVERLAPPED, nullptr);
            if (handle->value == INVALID_HANDLE_VALUE) { error = L"Cannot open ASUS ATKACPI (error " + std::to_wstring(GetLastError()) + L")."; return false; }
            device_ = std::move(handle);
        }
        auto data = std::make_shared<IoData>();
        data->device = device_;
        data->input = SetRequest(device, state);
        data->overlapped.hEvent = CreateEventW(nullptr, TRUE, FALSE, nullptr);
        if (!data->overlapped.hEvent) { error = L"Cannot create ASUS request completion event."; return false; }
        auto completion = std::make_unique<CompletionWait>(data);
        if (!completion->wait) { error = L"Cannot create ASUS request completion wait."; return false; }
        DWORD bytes = 0;
        BOOL ok = DeviceIoControl(device_->value, ControlCode, data->input.data(), static_cast<DWORD>(data->input.size()), data->output.data(),
            static_cast<DWORD>(data->output.size()), &bytes, &data->overlapped);
        DWORD failure = ok ? ERROR_SUCCESS : GetLastError();
        if (ok) {
            ok = GetOverlappedResult(device_->value, &data->overlapped, &bytes, FALSE);
            if (!ok) failure = GetLastError();
        } else if (failure == ERROR_IO_PENDING) {
            auto parkPending = [&]() noexcept {
                CancelIoEx(device_->value, &data->overlapped);
                auto* retained = completion.release();
                SetThreadpoolWait(retained->wait, data->overlapped.hEvent, nullptr);
                device_.reset();
            };
            try {
                for (;;) {
                    DWORD wait = WaitForSingleObject(data->overlapped.hEvent, 50);
                    if (wait == WAIT_OBJECT_0) {
                        ok = GetOverlappedResult(device_->value, &data->overlapped, &bytes, FALSE);
                        if (!ok) failure = GetLastError();
                        break;
                    }
                    if (wait == WAIT_FAILED || cancel()) {
                        parkPending();
                        error = L"ASUS device request failed (error " + std::to_wstring(ERROR_OPERATION_ABORTED) + L").";
                        return false;
                    }
                }
            } catch (...) {
                parkPending();
                throw;
            }
        }
        if (!ok) {
            device_.reset();
            error = L"ASUS device request failed (error " + std::to_wstring(failure) + L").";
            return false;
        }
        if (!AcceptedResponse(data->output.data(), bytes)) { error = L"ASUS firmware returned a truncated or rejected response."; return false; }
        error.clear(); return true;
    }
    bool ReadDiskBytes(std::uint64_t& bytes, const Cancel& cancel, std::wstring& error) override {
        if (cancel()) { error = L"Disk sample cancelled."; return false; }
        if (!query_) {
            if (PdhOpenQueryW(nullptr, 0, &query_) != ERROR_SUCCESS ||
                PdhAddEnglishCounterW(query_, L"\\PhysicalDisk(_Total)\\Disk Bytes/sec", 0, &disk_) != ERROR_SUCCESS) {
                if (query_) PdhCloseQuery(query_); query_ = nullptr;
                error = L"Disk activity performance counter is unavailable."; return false;
            }
            if (PdhCollectQueryData(query_) != ERROR_SUCCESS) {
                PdhCloseQuery(query_); query_ = nullptr; disk_ = nullptr;
                error = L"Disk activity performance counter is unavailable."; return false;
            }
            lastSample_ = GetTickCount64(); bytes = 0; return true;
        }
        if (GetTickCount64() - lastSample_ < 200) { bytes = lastBytes_; return true; }
        PDH_FMT_COUNTERVALUE value{};
        if (PdhCollectQueryData(query_) != ERROR_SUCCESS || PdhGetFormattedCounterValue(disk_, PDH_FMT_DOUBLE, nullptr, &value) != ERROR_SUCCESS ||
            (value.CStatus != PDH_CSTATUS_VALID_DATA && value.CStatus != PDH_CSTATUS_NEW_DATA) || !std::isfinite(value.doubleValue) || value.doubleValue < 0) {
            PdhCloseQuery(query_); query_ = nullptr; disk_ = nullptr;
            error = L"Disk activity sample failed."; return false;
        }
        lastSample_ = GetTickCount64();
        lastBytes_ = value.doubleValue >= 18446744073709551616.0 ? std::numeric_limits<std::uint64_t>::max() : static_cast<std::uint64_t>(value.doubleValue);
        bytes = lastBytes_; error.clear(); return true;
    }
};
}
std::unique_ptr<Backend> CreateNativeBackend() { return std::unique_ptr<Backend>(new NativeBackend()); }
} }
