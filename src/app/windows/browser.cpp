// The browser: files, voices and samples to hear and to drag into the tune. A placeholder for now.
#include "app/windows.h"

#include "app/tr.h"
#include "imgui.h"
#include "ui/widgets.h"

namespace edifon::app {

using namespace edifon::ui;

void browserWindow(App&, bool* open) {
    if (beginWindow(WindowTitle("Browser", "browser"), open)) {
        ImGui::SetNextItemOpen(true, ImGuiCond_Once);
        if (ImGui::TreeNode(TR("Voices"))) {
            ImGui::SetNextItemOpen(true, ImGuiCond_Once);
            if (ImGui::TreeNode(TR("Built into the chip"))) {
                ImGui::Selectable("Grand Piano");
                ImGui::Selectable("Bright Piano");
                ImGui::Selectable("Electric Grand");
                ImGui::Selectable("Honky-tonk");
                ImGui::TreePop();
            }
            if (ImGui::TreeNode(TR("My voices"))) ImGui::TreePop();
            ImGui::TreePop();
        }
        if (ImGui::TreeNode(TR("Files"))) ImGui::TreePop();
        if (ImGui::TreeNode(TR("Samples"))) ImGui::TreePop();
    }
    ImGui::End();
}

}  // namespace edifon::app
