#include "wheel.h"
#include "resource.h"

#include <shellapi.h>
#include <strsafe.h>
#include <windowsx.h>

namespace {
constexpr wchar_t windowClass[] = L"ScrollR.TrayWindow";
constexpr UINT trayEvent = WM_APP + 1;
constexpr UINT blinkEvent = WM_APP + 2;
constexpr UINT_PTR blinkTimer = 1;
constexpr UINT blinkDurationMs = 160;
constexpr UINT blinkIntervalMs = 5000;
constexpr UINT toggle = 1001;
constexpr UINT quit = 1002;
const UINT taskbarCreated = RegisterWindowMessageW(L"TaskbarCreated");

HHOOK hook = nullptr;
NOTIFYICONDATAW icon{};
ULONGLONG nextBlink = 0;

LRESULT CALLBACK trayMouseHook(int code, WPARAM message, LPARAM data) {
    // Keep Explorer calls out of the input hook, even during fast scrolling.
    if (code == HC_ACTION && scrollr::isWheelMessage(message)) {
        const auto now = GetTickCount64();
        if (now >= nextBlink && PostMessageW(icon.hWnd, blinkEvent, 0, 0)) {
            nextBlink = now + blinkIntervalMs;
        }
    }
    return scrollr::mouseHook(code, message, data);
}

bool enable(HWND owner) {
    hook = SetWindowsHookExW(WH_MOUSE_LL, trayMouseHook, GetModuleHandleW(nullptr), 0);
    if (!hook) {
        MessageBoxW(owner, L"ScrollR could not start listening for mouse wheel input.",
                    L"ScrollR", MB_OK | MB_ICONERROR);
    }
    return hook != nullptr;
}

void disable() {
    if (hook) {
        UnhookWindowsHookEx(hook);
        hook = nullptr;
        KillTimer(icon.hWnd, blinkTimer);
        nextBlink = 0;
    }
}

HICON trayImage(int id) {
    return static_cast<HICON>(LoadImageW(GetModuleHandleW(nullptr),
        MAKEINTRESOURCEW(id), IMAGE_ICON, GetSystemMetrics(SM_CXSMICON),
        GetSystemMetrics(SM_CYSMICON), LR_SHARED));
}

bool updateIcon(HWND owner, DWORD action) {
    icon.cbSize = sizeof(icon);
    icon.hWnd = owner;
    icon.uID = 1;
    icon.uFlags = NIF_ICON | NIF_MESSAGE | NIF_TIP | NIF_SHOWTIP;
    icon.uCallbackMessage = trayEvent;
    icon.hIcon = trayImage(hook ? IDI_SCROLLR : IDI_PAUSED);
    StringCchCopyW(icon.szTip, ARRAYSIZE(icon.szTip),
        hook ? L"ScrollR\nWheel to scroll, Ctrl+wheel to zoom" : L"ScrollR is paused");
    if (!icon.hIcon || !Shell_NotifyIconW(action, &icon)) return false;
    if (action == NIM_ADD) {
        icon.uVersion = NOTIFYICON_VERSION_4;
        if (!Shell_NotifyIconW(NIM_SETVERSION, &icon)) return false;
    }
    return true;
}

void showMenu(HWND owner, POINT location) {
    HMENU menu = CreatePopupMenu();
    if (!menu) return;
    AppendMenuW(menu, MF_STRING, toggle, hook ? L"&Pause ScrollR" : L"&Resume ScrollR");
    AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(menu, MF_STRING, quit, L"E&xit ScrollR");

    // Only the user's explicit tray interaction needs foreground menu ownership.
    SetForegroundWindow(owner);
    const UINT command = TrackPopupMenuEx(menu, TPM_RETURNCMD | TPM_RIGHTBUTTON |
        TPM_CENTERALIGN | TPM_BOTTOMALIGN, location.x, location.y, owner, nullptr);
    DestroyMenu(menu);
    PostMessageW(owner, WM_NULL, 0, 0);
    Shell_NotifyIconW(NIM_SETFOCUS, &icon);
    if (command) PostMessageW(owner, WM_COMMAND, command, 0);
}

void iconError(HWND owner) {
    disable();
    MessageBoxW(owner, L"ScrollR could not display its notification icon and will exit.",
                L"ScrollR", MB_OK | MB_ICONERROR);
    DestroyWindow(owner);
}

LRESULT CALLBACK windowProc(HWND window, UINT message, WPARAM wParam, LPARAM lParam) {
    if (taskbarCreated && message == taskbarCreated) {
        if (!updateIcon(window, NIM_MODIFY) && !updateIcon(window, NIM_ADD)) iconError(window);
        return 0;
    }
    switch (message) {
    case blinkEvent: {
        BOOL animate = FALSE;
        if (!hook || !SystemParametersInfoW(SPI_GETCLIENTAREAANIMATION, 0, &animate, 0)
            || !animate) return 0;
        auto frame = icon;
        frame.uFlags = NIF_ICON;
        frame.hIcon = trayImage(IDI_BLINK);
        if (frame.hIcon && SetTimer(window, blinkTimer, blinkDurationMs, nullptr)) {
            Shell_NotifyIconW(NIM_MODIFY, &frame);
        }
        return 0;
    }
    case WM_TIMER:
        if (wParam == blinkTimer) {
            KillTimer(window, blinkTimer);
            if (hook) Shell_NotifyIconW(NIM_MODIFY, &icon);
        }
        return 0;
    case trayEvent:
        switch (LOWORD(lParam)) {
        case NIN_SELECT:
        case NIN_KEYSELECT:
        case WM_CONTEXTMENU: {
            POINT location{GET_X_LPARAM(wParam), GET_Y_LPARAM(wParam)};
            // Version 4 does not define the anchor coordinates for WM_CONTEXTMENU.
            if (LOWORD(lParam) == WM_CONTEXTMENU) GetCursorPos(&location);
            showMenu(window, location);
            break;
        }
        }
        return 0;
    case WM_COMMAND:
        switch (LOWORD(wParam)) {
        case toggle:
            if (hook) disable();
            else enable(window);
            if (!updateIcon(window, NIM_MODIFY)) iconError(window);
            break;
        case quit:
            DestroyWindow(window);
            break;
        }
        return 0;
    case WM_DESTROY:
        disable();
        Shell_NotifyIconW(NIM_DELETE, &icon);
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(window, message, wParam, lParam);
}
}

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, PWSTR, int) {
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    HANDLE singleton = CreateMutexW(nullptr, FALSE, L"Local\\ScrollR.TrayInstance");
    if (!singleton) return 1;
    if (GetLastError() == ERROR_ALREADY_EXISTS) {
        CloseHandle(singleton);
        return 0;
    }

    WNDCLASSW wc{};
    wc.lpfnWndProc = windowProc;
    wc.hInstance = instance;
    wc.lpszClassName = windowClass;
    if (!RegisterClassW(&wc)) return 1;
    // A hidden top-level window receives Explorer's TaskbarCreated broadcast.
    HWND window = CreateWindowExW(WS_EX_TOOLWINDOW, windowClass, L"ScrollR", WS_POPUP,
        0, 0, 0, 0, nullptr, nullptr, instance, nullptr);
    if (!window) return 1;
    if (!enable(window)) {
        DestroyWindow(window);
        return 1;
    }
    if (!updateIcon(window, NIM_ADD)) {
        iconError(window);
        return 1;
    }

    MSG message{};
    int result;
    while ((result = GetMessageW(&message, nullptr, 0, 0)) > 0) {
        TranslateMessage(&message);
        DispatchMessageW(&message);
    }
    CloseHandle(singleton);
    return result < 0 ? 1 : 0;
}
