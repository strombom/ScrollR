#include "wheel.h"

namespace {
bool down(int key) {
    return (GetAsyncKeyState(key) & 0x8000) != 0;
}

WORD wheelKeys() {
    // GetAsyncKeyState reports physical buttons, while MK_* uses logical buttons.
    const bool swapped = GetSystemMetrics(SM_SWAPBUTTON) != 0;
    WORD keys = 0;
    if (down(VK_CONTROL)) keys |= MK_CONTROL;
    if (down(VK_SHIFT)) keys |= MK_SHIFT;
    if (down(swapped ? VK_RBUTTON : VK_LBUTTON)) keys |= MK_LBUTTON;
    if (down(swapped ? VK_LBUTTON : VK_RBUTTON)) keys |= MK_RBUTTON;
    if (down(VK_MBUTTON)) keys |= MK_MBUTTON;
    if (down(VK_XBUTTON1)) keys |= MK_XBUTTON1;
    if (down(VK_XBUTTON2)) keys |= MK_XBUTTON2;
    return keys;
}
}

namespace scrollr {
bool redirectWheel(UINT message, POINT position, SHORT delta, WORD keys) {
    if (!isWheelMessage(message)) return false;

    GUITHREADINFO gui{};
    gui.cbSize = sizeof(gui);
    if (GetGUIThreadInfo(0, &gui) &&
        (gui.hwndCapture || (gui.flags & (GUI_INMENUMODE | GUI_INMOVESIZE)))) {
        return false;
    }

    const HWND target = WindowFromPoint(position);
    if (!target || target == gui.hwndFocus || target == GetDesktopWindow()) return false;

    // The hook gives physical pixels. Legacy apps may expect scaled coordinates.
    POINT logical = position;
    if (PhysicalToLogicalPointForPerMonitorDPI(target, &logical)) position = logical;

    // Post once to the hit-tested child. DefWindowProc handles parent propagation.
    // Posting avoids waiting on another app or re-entering the input hook.
    return PostMessageW(target, message, MAKEWPARAM(keys, delta),
                        MAKELPARAM(position.x, position.y)) != FALSE;
}

LRESULT CALLBACK mouseHook(int code, WPARAM message, LPARAM data) {
    if (code == HC_ACTION && isWheelMessage(message)) {
        const auto& event = *reinterpret_cast<const MSLLHOOKSTRUCT*>(data);
        const auto delta = static_cast<SHORT>(HIWORD(event.mouseData));
        if (redirectWheel(static_cast<UINT>(message), event.pt, delta, wheelKeys())) return 1;
    }
    return CallNextHookEx(nullptr, code, message, data);
}
}
