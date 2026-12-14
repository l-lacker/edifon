#include "app/windows/inspector/inspector_system.h"

#include <windows.h>

namespace edifon::app::inspector {

bool clientCursor(void* window, float* x, float* y) {
    HWND hwnd = (HWND)window;
    POINT p;
    if (hwnd == nullptr || !GetCursorPos(&p) || !ScreenToClient(hwnd, &p)) return false;
    *x = (float)p.x;
    *y = (float)p.y;
    return true;
}

}  // namespace edifon::app::inspector
