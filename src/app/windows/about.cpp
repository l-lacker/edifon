// The About box: the program, where the sound comes from, and the code of others that is inside it.
#include <cstdio>

#include "app/tr.h"
#include "app/windows.h"
#include "core/version.h"
#include "imgui.h"
#include "ui/draw.h"
#include "ui/theme.h"
#include "ui/widgets.h"

namespace edifon::app {

using namespace edifon::ui;

namespace {

struct Library {
    const char* name;
    const char* licence;
    const char* use;
};

}  // namespace

void aboutBox(bool* open) {
    static bool popupOpen = false;
    if (open == nullptr || !*open) {
        popupOpen = false;
        return;
    }
    if (!popupOpen) {
        ImGui::OpenPopup("###about");
        popupOpen = true;
    }
    const ImGuiViewport* vp = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(vp->GetCenter(), ImGuiCond_Always, ImVec2(0.5f, 0.5f));
    char title[96];
    std::snprintf(title, sizeof title, "%s###about", TR("About Edifon"));
    if (ImGui::BeginPopupModal(title, nullptr, ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoSavedSettings)) {
        const Theme& t = theme();
        const float width = px(440.0f);
        ImGui::PushTextWrapPos(ImGui::GetCursorPos().x + width);

        {
            // the mark of the program beside its name, as on its icon
            const float mark = px(40.0f);
            const ImVec2 at = ImGui::GetCursorScreenPos();
            drawAppMark(ImGui::GetWindowDrawList(), ImVec2(at.x + mark * 0.5f, at.y + mark * 0.5f), mark, true);
            ImGui::Dummy(ImVec2(mark, mark));
            ImGui::SameLine(0, px(12.0f));
            ImGui::BeginGroup();
            ImGui::PushFont(t.f.bold, ImGui::GetFontSize() * 1.7f);
            ImGui::TextUnformatted("Edifon");
            ImGui::PopFont();
        }
        char version[48];
        std::snprintf(version, sizeof version, TR("Version %s"), core::versionString());
        label(version);
        ImGui::EndGroup();
        ImGui::Dummy(ImVec2(0, px(4.0f)));
        ImGui::TextUnformatted(TR("Edifon is a workstation for Yamaha SMAF and MMF ringtones: it plays them, shows what is inside, lets you write and edit them, and converts them between formats."));
        ImGui::Dummy(ImVec2(0, px(4.0f)));
        ImGui::TextUnformatted(TR("The sound comes from Yamaha's own emulators of the MA chips, the DLLs of its authoring tools. They are Yamaha's work and are not part of Edifon."));
        ImGui::PopTextWrapPos();

        section(TR("Code of others in Edifon"));
        static const Library libs[] = {
            {"Dear ImGui", "MIT", "the user interface"},
            {"miniaudio", "Public domain or MIT No Attribution", "audio output"},
            {"stb", "Public domain or MIT", "pictures"},
            {"doctest", "MIT", "tests only"},
        };
        if (ImGui::BeginTable("##libraries", 3, ImGuiTableFlags_RowBg | ImGuiTableFlags_BordersInnerH | ImGuiTableFlags_SizingFixedFit, ImVec2(width, 0.0f))) {
            ImGui::TableSetupColumn(TR("Library"), ImGuiTableColumnFlags_WidthFixed, px(90.0f));
            ImGui::TableSetupColumn(TR("Licence"), ImGuiTableColumnFlags_WidthStretch);
            ImGui::TableSetupColumn(TR("Used for"), ImGuiTableColumnFlags_WidthFixed, px(110.0f));
            ImGui::TableHeadersRow();
            for (const Library& lib : libs) {
                ImGui::TableNextRow();
                ImGui::TableNextColumn();
                ImGui::TextUnformatted(lib.name);
                ImGui::TableNextColumn();
                ImGui::TextUnformatted(TR(lib.licence));
                ImGui::TableNextColumn();
                label(TR(lib.use));
            }
            ImGui::EndTable();
        }

        ImGui::Dummy(ImVec2(0, px(8.0f)));
        const float buttonWidth = px(84.0f);
        ImGui::SetCursorPosX(ImGui::GetCursorPosX() + width - buttonWidth);
        bool close = primaryButton(TR("OK"), ImVec2(buttonWidth, 0.0f));
        hint(TR("Closes this box. Enter or Escape does the same."));
        if (ImGui::IsKeyPressed(ImGuiKey_Enter, false) || ImGui::IsKeyPressed(ImGuiKey_KeypadEnter, false) || ImGui::IsKeyPressed(ImGuiKey_Escape, false)) close = true;
        if (close) {
            ImGui::CloseCurrentPopup();
            *open = false;
            popupOpen = false;
        }
        ImGui::EndPopup();
    } else if (popupOpen) {
        *open = false;
        popupOpen = false;
    }
}

}  // namespace edifon::app
