// ==WindhawkMod==
// @id              four-finger-touch-probe
// @name            Four-Finger Touchscreen Hold Probe
// @description     Diagnostic: hotkey injects four stationary touchscreen contacts to test the native Windows 11 preview.
// @version         0.2.0
// @author          ChatGPT
// @include         explorer.exe
// @architecture    x86-64
// @compilerOptions -luser32
// ==/WindhawkMod==

// ==WindhawkModReadme==
/*
# Four-Finger Touchscreen Hold Probe

This is a diagnostic, **not yet a Precision Touchpad integration**.

Press **Ctrl+Alt+Shift+F9** to inject four stationary *touchscreen* contacts
near the center of the primary display for approximately two seconds.
Watch for the desktop to shrink / blur while they are held.

- Enable **Settings > Bluetooth & devices > Touch > Three- and four-finger
  touch gestures** before testing.
- Run this in a local, unlocked Windows session, not on the secure desktop.
- Look at the Windhawk mod's **Logs** tab for API successes or errors.
- The code does not read the touchpad, hook shell functions, intercept native
  gestures, or modify Windows settings. Hotkey registration is the only
  persistent behavior while the mod is enabled.
- Disabling the mod aborts the test and attempts to release all contacts.
- Save work before trying; injected touches may reach the foreground app.

Report the log lines and whether the zoomed-out effect appears on DOWN.

**Experimental:** the code has not been run against a real Windows shell here.
*/
// ==/WindhawkModReadme==

#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0A00
#endif
#define WIN32_LEAN_AND_MEAN
#include <windows.h>

namespace {

constexpr UINT kHotkeyId = 0x4F01;
constexpr UINT32 kContactCount = 4;
constexpr DWORD kHoldMs = 2000;
constexpr DWORD kFrameMs = 16;

HANDLE g_stopEvent = nullptr;
HANDLE g_initEvent = nullptr;
HANDLE g_thread = nullptr;
volatile LONG g_hotkeyRegistered = 0;

// Called only on the dedicated worker thread, never in Wh_ModInit.
void RunTouchProbe(bool& touchInitialized) {
    if (!touchInitialized) {
        if (!InitializeTouchInjection(kContactCount, TOUCH_FEEDBACK_NONE)) {
            Wh_Log(L"InitializeTouchInjection failed: error=%lu", GetLastError());
            return;
        }
        touchInitialized = true;
        Wh_Log(L"InitializeTouchInjection succeeded");
    }

    // Primary monitor, not the whole virtual desktop; avoid contacts split
    // between monitors or positioned outside an actual display.
    const int width = GetSystemMetrics(SM_CXSCREEN);
    const int height = GetSystemMetrics(SM_CYSCREEN);
    if (width < 400 || height < 200) {
        Wh_Log(L"Unexpected primary monitor size: %d x %d", width, height);
        return;
    }

    const int cx = width / 2;
    const int cy = height / 2;
    const int spacing = width / 10 < 75 ? width / 10 : 75;
    POINTER_TOUCH_INFO contacts[kContactCount] = {};

    for (UINT32 i = 0; i < kContactCount; ++i) {
        auto& c = contacts[i];
        const int x = cx + (static_cast<int>(i) * 2 - 3) * spacing / 2;
        const int y = cy + ((i % 2) ? 14 : -14);

        c.pointerInfo.pointerType = PT_TOUCH;
        c.pointerInfo.pointerId = i;
        c.pointerInfo.pointerFlags =
            POINTER_FLAG_DOWN | POINTER_FLAG_INRANGE | POINTER_FLAG_INCONTACT;
        c.pointerInfo.ptPixelLocation.x = x;
        c.pointerInfo.ptPixelLocation.y = y;
        c.touchFlags = TOUCH_FLAG_NONE;
        c.touchMask = TOUCH_MASK_CONTACTAREA |
                      TOUCH_MASK_ORIENTATION | TOUCH_MASK_PRESSURE;
        c.rcContact = {x - 3, y - 3, x + 3, y + 3};
        c.orientation = 90;
        c.pressure = 32000;  // Value used by Microsoft's InjectTouch sample.
    }

    Wh_Log(L"Probe DOWN: 4 contacts at primary-monitor center (%d,%d)",
           cx, cy);
    if (!InjectTouchInput(kContactCount, contacts)) {
        Wh_Log(L"InjectTouchInput(DOWN) failed: error=%lu", GetLastError());
        return;
    }
    Wh_Log(L"InjectTouchInput(DOWN) succeeded; holding ~2 seconds");

    // Keep the stationary hold active with UPDATE frames; Win32 specifies
    // repeated updates for a press-and-hold injection sequence.
    bool updatesOk = true;
    for (DWORD elapsed = 0; elapsed < kHoldMs; elapsed += kFrameMs) {
        if (WaitForSingleObject(g_stopEvent, kFrameMs) != WAIT_TIMEOUT) {
            Wh_Log(L"Probe interrupted: mod is stopping");
            break;
        }

        for (auto& c : contacts) {
            c.pointerInfo.pointerFlags = POINTER_FLAG_UPDATE |
                                         POINTER_FLAG_INRANGE |
                                         POINTER_FLAG_INCONTACT;
        }

        if (!InjectTouchInput(kContactCount, contacts)) {
            Wh_Log(L"InjectTouchInput(UPDATE) failed: error=%lu", GetLastError());
            updatesOk = false;
            break;
        }
    }

    // Always attempt UP after DOWN, including on cancellation and update error.
    // Keep the same coordinates as the preceding frame (required by Win32).
    for (auto& c : contacts) {
        c.pointerInfo.pointerFlags = POINTER_FLAG_UP;
    }
    if (!InjectTouchInput(kContactCount, contacts)) {
        Wh_Log(L"InjectTouchInput(UP) failed: error=%lu", GetLastError());
    } else {
        Wh_Log(L"InjectTouchInput(UP) succeeded");
    }
    Wh_Log(L"Probe complete (updatesOk=%d). Did the desktop shrink/blur?",
           updatesOk ? 1 : 0);
}

DWORD WINAPI WorkerThread(LPVOID) {
    // RegisterHotKey with a NULL window receives WM_HOTKEY on this thread.
    // No shell hooks, keyboard hooks, or touchpad gesture overrides.
    if (!RegisterHotKey(nullptr, kHotkeyId,
                        MOD_CONTROL | MOD_ALT | MOD_SHIFT | MOD_NOREPEAT,
                        VK_F9)) {
        Wh_Log(L"RegisterHotKey(Ctrl+Alt+Shift+F9) failed: error=%lu",
               GetLastError());
        InterlockedExchange(&g_hotkeyRegistered, 0);
        if (g_initEvent) {
            SetEvent(g_initEvent);
        }
        return 0;
    }
    InterlockedExchange(&g_hotkeyRegistered, 1);
    if (g_initEvent) {
        SetEvent(g_initEvent);
    }
    Wh_Log(L"Ready: press Ctrl+Alt+Shift+F9 for a four-finger HOLD probe");

    bool touchInitialized = false;
    MSG msg;
    for (;;) {
        const DWORD wait = MsgWaitForMultipleObjectsEx(
            1, &g_stopEvent, INFINITE, QS_ALLINPUT, MWMO_INPUTAVAILABLE);
        if (wait == WAIT_OBJECT_0) {
            break;
        }
        if (wait != WAIT_OBJECT_0 + 1) {
            Wh_Log(L"Message wait failed: status=%lu, error=%lu",
                   wait, GetLastError());
            break;
        }
        while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) {
            if (msg.message == WM_QUIT) {
                goto cleanup;
            }
            if (msg.message == WM_HOTKEY && msg.wParam == kHotkeyId) {
                if (WaitForSingleObject(g_stopEvent, 0) == WAIT_OBJECT_0) {
                    goto cleanup;
                }
                RunTouchProbe(touchInitialized);
            }
        }
    }

cleanup:
    UnregisterHotKey(nullptr, kHotkeyId);
    Wh_Log(L"Probe worker stopped");
    return 0;
}

}  // namespace

BOOL Wh_ModInit() {
    InterlockedExchange(&g_hotkeyRegistered, 0);
    g_stopEvent = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    if (!g_stopEvent) {
        Wh_Log(L"CreateEvent(stop) failed: error=%lu", GetLastError());
        return FALSE;
    }

    g_initEvent = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    if (!g_initEvent) {
        Wh_Log(L"CreateEvent(init) failed: error=%lu", GetLastError());
        CloseHandle(g_stopEvent);
        g_stopEvent = nullptr;
        return FALSE;
    }

    g_thread = CreateThread(nullptr, 0, WorkerThread, nullptr, 0, nullptr);
    if (!g_thread) {
        Wh_Log(L"CreateThread failed: error=%lu", GetLastError());
        CloseHandle(g_initEvent);
        g_initEvent = nullptr;
        CloseHandle(g_stopEvent);
        g_stopEvent = nullptr;
        return FALSE;
    }

    HANDLE waitHandles[2] = {g_initEvent, g_thread};
    const DWORD waitResult =
        WaitForMultipleObjects(2, waitHandles, FALSE, 5000);
    if (waitResult != WAIT_OBJECT_0 ||
        InterlockedCompareExchange(&g_hotkeyRegistered, 0, 0) == 0) {
        Wh_Log(L"WorkerThread hotkey initialization failed (wait=%lu)",
               waitResult);
        SetEvent(g_stopEvent);
        bool timedOut = false;
        if (WaitForSingleObject(g_thread, 5000) != WAIT_OBJECT_0) {
            timedOut = true;
            HMODULE pinned = nullptr;
            GetModuleHandleExW(
                GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS |
                    GET_MODULE_HANDLE_EX_FLAG_PIN,
                reinterpret_cast<LPCWSTR>(&Wh_ModInit), &pinned);
            Wh_Log(L"Timed out waiting for probe worker during init failure; pinning module");
        }
        CloseHandle(g_thread);
        g_thread = nullptr;
        if (!timedOut) {
            CloseHandle(g_initEvent);
            g_initEvent = nullptr;
            CloseHandle(g_stopEvent);
            g_stopEvent = nullptr;
        }
        return FALSE;
    }
    return TRUE;
}

void Wh_ModBeforeUninit() {
    if (g_stopEvent) {
        SetEvent(g_stopEvent);
    }
}

void Wh_ModUninit() {
    // The probe checks this event every 16 ms, releases touches, then exits.
    if (g_stopEvent) {
        SetEvent(g_stopEvent);
    }
    bool timedOut = false;
    if (g_thread) {
        if (WaitForSingleObject(g_thread, 5000) != WAIT_OBJECT_0) {
            timedOut = true;
            HMODULE pinned = nullptr;
            GetModuleHandleExW(
                GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS |
                    GET_MODULE_HANDLE_EX_FLAG_PIN,
                reinterpret_cast<LPCWSTR>(&Wh_ModUninit), &pinned);
            Wh_Log(L"Timed out waiting for probe worker during uninit; pinning module");
        }
        CloseHandle(g_thread);
        g_thread = nullptr;
    }
    if (g_initEvent && !timedOut) {
        CloseHandle(g_initEvent);
        g_initEvent = nullptr;
    }
    if (g_stopEvent && !timedOut) {
        CloseHandle(g_stopEvent);
        g_stopEvent = nullptr;
    }
}
