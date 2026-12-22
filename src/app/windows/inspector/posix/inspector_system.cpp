#include "app/windows/inspector/inspector_system.h"

#include "imgui.h"

namespace edifon::app::inspector {

bool clientCursor(void*, float* x, float* y) {
    const ImVec2 p = ImGui::GetIO().MousePos;
    if (!ImGui::IsMousePosValid(&p)) return false;
    *x = p.x;
    *y = p.y;
    return true;
}

}  // namespace edifon::app::inspector
