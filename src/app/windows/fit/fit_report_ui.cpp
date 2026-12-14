#include "app/windows/fit/fit_report_ui.h"

#include <algorithm>
#include <cmath>
#include <cfloat>
#include <cstdio>

#include "app/tr.h"
#include "imgui.h"
#include "imgui_internal.h"
#include "ui/draw.h"
#include "ui/icons.h"
#include "ui/theme.h"
#include "ui/widgets.h"

namespace edifon::app::fit {

using namespace edifon::ui;

const char* translate(const char* english) {
    return ui::T(english);
}

void drawReport(const Report& report, float height) {
    const Theme& t = theme();
    ImGui::PushStyleColor(ImGuiCol_ChildBg, t.c.inset);
    // as tall as the rows need, up to the height given; then it scrolls
    ImGui::SetNextWindowSizeConstraints(ImVec2(0, px(40.0f)), ImVec2(FLT_MAX, height > 0.0f ? height : FLT_MAX));
    ImGui::BeginChild("##report", ImVec2(0, 0), ImGuiChildFlags_Borders | ImGuiChildFlags_AutoResizeY | ui::kDialogChild);
    if (report.empty()) {
        ImGui::Dummy(ImVec2(0, px(4.0f)));
        drawIcon(ImGui::GetWindowDrawList(), Icon::Check, ImGui::GetCursorScreenPos() + ImVec2(px(10.0f), ImGui::GetTextLineHeight() * 0.5f), px(16.0f), t.c.good);
        ImGui::SetCursorPosX(ImGui::GetCursorPosX() + px(22.0f));
        ImGui::TextUnformatted(TR("Nothing needs to change."));
        ImGui::Dummy(ImVec2(0, px(4.0f)));
    }
    const float wrap = ImGui::GetContentRegionAvail().x;
    for (std::size_t g = 0; g < report.groups.size(); g++) {
        const ReportGroup& group = report.groups[g];
        ImGui::PushID((int)g);
        char head[200];
        char count[96];
        if (group.rows.size() == 1) std::snprintf(count, sizeof count, "%s", TR("1 change"));
        else std::snprintf(count, sizeof count, TC("%d {#change|changes}", {(long long)group.rows.size()}).c_str(), (int)group.rows.size());
        if (group.affected > (long long)group.rows.size()) std::snprintf(head, sizeof head, TR("%s: %s, %lld affected"), TR(group.kind.c_str()), count, group.affected);
        else std::snprintf(head, sizeof head, "%s: %s", TR(group.kind.c_str()), count);
        ImGui::SetNextItemOpen(true, ImGuiCond_Appearing);
        const bool open = ImGui::TreeNodeEx("##g", ImGuiTreeNodeFlags_SpanAvailWidth, "%s", head);
        hint(TR("A kind of change. Click to fold or unfold its list"));
        if (open) {
            for (std::size_t i = 0; i < group.rows.size(); i++) {
                const ReportRow& row = group.rows[i];
                ImGui::PushTextWrapPos(ImGui::GetCursorPosX() + std::max(px(120.0f), wrap - px(24.0f)));
                ImGui::TextUnformatted(row.sentence.c_str());
                ImGui::PopTextWrapPos();
                if (!row.place.empty()) {
                    ImGui::PushStyleColor(ImGuiCol_Text, t.c.textDim);
                    ImGui::PushFont(nullptr, t.f.smallSize);
                    ImGui::TextUnformatted(row.place.c_str());
                    ImGui::PopFont();
                    ImGui::PopStyleColor();
                }
                ImGui::Dummy(ImVec2(0, px(2.0f)));
            }
            ImGui::TreePop();
        }
        ImGui::PopID();
    }
    ImGui::EndChild();
    ImGui::PopStyleColor();
}

bool detailsFold(core::FitOptions* options, bool* open) {
    const Theme& t = theme();
    bool changed = false;
    if (iconTextButton(TR("Details"), *open ? Icon::ChevronDown : Icon::ChevronRight, ImVec2(0, t.rowHeight))) *open = !*open;
    hint(TR("What Edifon does to fit the tune to the chip, as switches you can turn off"));
    if (!*open) return false;
    // two columns, so that the fold stays short
    if (ImGui::BeginTable("##switches", 2, ImGuiTableFlags_SizingStretchSame)) {
        for (const FitSwitch& s : fitSwitches()) {
            ImGui::TableNextColumn();
            bool on = options->*(s.flag);
            if (ImGui::Checkbox(TR(s.name), &on)) {
                options->*(s.flag) = on;
                changed = true;
            }
            hint(TR(s.hint));
        }
        ImGui::EndTable();
    }
    return changed;
}

}  // namespace edifon::app::fit
