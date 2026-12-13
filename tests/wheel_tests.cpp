#include "wheel.h"

#include <richedit.h>
#include <windowsx.h>
#include <cstdio>
#include <cwchar>

#define CHECK(condition) do { \
    if (!(condition)) { \
        std::fprintf(stderr, "Line %d failed: %s\n", __LINE__, #condition); \
        return 1; \
    } \
} while (false)

namespace {
bool didScroll(HWND editor) {
    // Rich Edit animates wheel scrolling on a timer.
    const auto deadline = GetTickCount64() + 1000;
    do {
        MSG msg{};
        while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) DispatchMessageW(&msg);
        if (SendMessageW(editor, EM_GETFIRSTVISIBLELINE, 0, 0) > 0) return true;
        MsgWaitForMultipleObjects(0, nullptr, FALSE, 20, QS_ALLINPUT);
    } while (GetTickCount64() < deadline);
    return false;
}

bool receive(HWND target, UINT message, POINT at, SHORT delta, WORD keys) {
    MSG event{};
    if (!PeekMessageW(&event, nullptr, WM_MOUSEWHEEL, WM_MOUSEHWHEEL, PM_REMOVE)) return false;
    if (event.hwnd != target || event.message != message ||
        GET_X_LPARAM(event.lParam) != at.x || GET_Y_LPARAM(event.lParam) != at.y ||
        GET_WHEEL_DELTA_WPARAM(event.wParam) != delta || LOWORD(event.wParam) != keys) {
        return false;
    }
    DispatchMessageW(&event);
    return !PeekMessageW(&event, nullptr, WM_MOUSEWHEEL, WM_MOUSEHWHEEL, PM_NOREMOVE);
}
}

int main() {
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    wchar_t name[64];
    swprintf_s(name, L"ScrollR.Test.%lu", GetCurrentProcessId());
    HDESK desktop = CreateDesktopW(name, nullptr, nullptr, 0, GENERIC_ALL, nullptr);
    CHECK(desktop && SetThreadDesktop(desktop));
    const HINSTANCE instance = GetModuleHandleW(nullptr);
    CHECK(LoadLibraryW(L"Msftedit.dll"));
    HWND active = CreateWindowExW(0, L"EDIT", nullptr, WS_POPUP | WS_VISIBLE,
        0, 0, 50, 50, nullptr, nullptr, instance, nullptr);
    CHECK(active);
    SetActiveWindow(active);
    SetFocus(active);
    CHECK(GetFocus() == active);
    const HWND foreground = GetForegroundWindow();

    // Test against real inactive controls without moving the mouse or injecting input.
    HWND host = CreateWindowExW(WS_EX_TOPMOST | WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW,
        L"STATIC", nullptr, WS_POPUP, 60, 60, 320, 100, nullptr, nullptr, instance, nullptr);
    CHECK(host);
    const auto editor = [&](int x) {
        return CreateWindowExW(0, MSFTEDIT_CLASS, L"1\r\n2\r\n3\r\n4\r\n5\r\n6\r\n7\r\n8\r\n9\r\n10\r\n11\r\n12",
            WS_CHILD | WS_VISIBLE | WS_VSCROLL | ES_AUTOVSCROLL | ES_MULTILINE, x, 0, 160, 100,
            host, nullptr, instance, nullptr);
    };
    const HWND left = editor(0);
    const HWND right = editor(160);
    CHECK(left && right);
    ShowWindow(host, SW_SHOWNOACTIVATE);
    UpdateWindow(host);
    POINT a{30, 50}, b{100, 25};
    CHECK(ClientToScreen(left, &a) && ClientToScreen(right, &b));
    CHECK(WindowFromPoint(a) == left && WindowFromPoint(b) == right);
    CHECK(!scrollr::redirectWheel(WM_LBUTTONDOWN, a, 0, 0));
    CHECK(!scrollr::redirectWheel(WM_MOUSEWHEEL, {-32000, -32000}, 120, 0));

    MSLLHOOKSTRUCT wheel{};
    wheel.pt = b;
    wheel.mouseData = MAKELONG(0, -120);
    CHECK(scrollr::mouseHook(HC_ACTION, WM_MOUSEWHEEL, reinterpret_cast<LPARAM>(&wheel)) == 1);
    CHECK(receive(right, WM_MOUSEWHEEL, b, -120, 0));
    UINT lines = 0;
    CHECK(SystemParametersInfoW(SPI_GETWHEELSCROLLLINES, 0, &lines, 0));
    if (lines) CHECK(didScroll(right));
    CHECK(SendMessageW(left, EM_GETFIRSTVISIBLELINE, 0, 0) == 0);

    CHECK(scrollr::redirectWheel(WM_MOUSEWHEEL, a, 120, MK_CONTROL));
    CHECK(receive(left, WM_MOUSEWHEEL, a, 120, MK_CONTROL));
    UINT numerator = 0, denominator = 0;
    SendMessageW(left, EM_GETZOOM, reinterpret_cast<WPARAM>(&numerator),
                 reinterpret_cast<LPARAM>(&denominator));
    CHECK(numerator > denominator);

    CHECK(scrollr::redirectWheel(WM_MOUSEHWHEEL, b, -24, MK_SHIFT | MK_XBUTTON1));
    CHECK(receive(right, WM_MOUSEHWHEEL, b, -24, MK_SHIFT | MK_XBUTTON1));
    CHECK(scrollr::redirectWheel(WM_MOUSEWHEEL, a, 15, MK_CONTROL | MK_SHIFT));
    CHECK(receive(left, WM_MOUSEWHEEL, a, 15, MK_CONTROL | MK_SHIFT));

    CHECK(GetForegroundWindow() == foreground && GetFocus() == active);
    DestroyWindow(host);
    DestroyWindow(active);
    return 0;
}
