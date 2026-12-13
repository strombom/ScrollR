#pragma once

#include <windows.h>

namespace scrollr {
constexpr bool isWheelMessage(WPARAM message) {
    return message == WM_MOUSEWHEEL || message == WM_MOUSEHWHEEL;
}

// True only if the caller should suppress the original input.
bool redirectWheel(UINT message, POINT position, SHORT delta, WORD keys);
LRESULT CALLBACK mouseHook(int code, WPARAM message, LPARAM data);
}
