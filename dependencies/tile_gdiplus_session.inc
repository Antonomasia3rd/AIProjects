#pragma once
#include <gdiplus.h>
#include <mutex>

namespace aip { namespace tile_visual {

struct SharedGdiPlusState {
    std::mutex mutex;
    ULONG_PTR token = 0;
    unsigned int useCount = 0;
    bool (*keepLoaded)() = nullptr;
};

inline SharedGdiPlusState& GdiPlusState() {
    static SharedGdiPlusState state;
    return state;
}

inline bool AcquireSharedGdiPlus(Gdiplus::Status* statusOut = nullptr) {
    auto& state = GdiPlusState();
    std::lock_guard<std::mutex> lock(state.mutex);
    if (state.token == 0) {
        Gdiplus::GdiplusStartupInput input{};
        ULONG_PTR token = 0;
        const Gdiplus::Status status = Gdiplus::GdiplusStartup(&token, &input, nullptr);
        if (statusOut) *statusOut = status;
        if (status != Gdiplus::Ok) return false;
        state.token = token;
    } else if (statusOut) {
        *statusOut = Gdiplus::Ok;
    }
    ++state.useCount;
    return true;
}

inline bool ReleaseSharedGdiPlus(bool allowShutdown = true) {
    auto& state = GdiPlusState();
    std::lock_guard<std::mutex> lock(state.mutex);
    if (state.useCount > 0) --state.useCount;
    const bool keep = state.keepLoaded && state.keepLoaded();
    if (allowShutdown && !keep && state.useCount == 0 && state.token != 0) {
        const ULONG_PTR token = state.token;
        state.token = 0;
        Gdiplus::GdiplusShutdown(token);
        return true;
    }
    return false;
}

struct ScopedSharedGdiPlus {
    bool acquired = false;
    ScopedSharedGdiPlus() : acquired(AcquireSharedGdiPlus()) {}
    ~ScopedSharedGdiPlus() {
        if (acquired) ReleaseSharedGdiPlus(true);
    }
    bool ok() const { return acquired; }
    ScopedSharedGdiPlus(const ScopedSharedGdiPlus&) = delete;
    ScopedSharedGdiPlus& operator=(const ScopedSharedGdiPlus&) = delete;
};

} }
