// The "About this tune" window: what the tune is made of. The whole tune in a few plain lines, then the channels as a
// table that sorts by any column; a click on a row chooses the channel. Numbers above what the chip allows are red and
// say why when the mouse rests on them. The numbers are core/stats; what is decided without drawing (when they are made
// again, the words, the sort, the text for the clipboard) is in stats/stats_model.h. See docs/design/ui.md.
#include <cstdio>
#include <string>
#include <vector>

#include "app/tr.h"
#include "app/windows.h"
#include "app/windows/stats/stats_model.h"
#include "imgui.h"
#include "imgui_internal.h"
#include "ui/theme.h"
#include "ui/widgets.h"

namespace edifon::app {

using namespace edifon::ui;

namespace {

stats::Cache g_cache;
int g_sortColumn = stats::CChannel;
bool g_sortAscending = true;

void dimWrapped(const char* text) {
    ImGui::PushStyleColor(ImGuiCol_Text, theme().c.textDim);
    ImGui::PushTextWrapPos(0.0f);
    ImGui::TextUnformatted(text);
    ImGui::PopTextWrapPos();
    ImGui::PopStyleColor();
}

void wholeTune(const core::SongStats& st, const core::Song& song) {
    const Theme& t = theme();
    section(TR("The whole tune"));
    const std::vector<stats::Line> lines = stats::summaryLines(st, song);
    for (const stats::Line& l : lines) {
        if (l.over) ImGui::PushStyleColor(ImGuiCol_Text, t.c.bad);
        ImGui::PushTextWrapPos(0.0f);
        ImGui::TextUnformatted(l.text.c_str());
        ImGui::PopTextWrapPos();
        if (l.over) ImGui::PopStyleColor();
        if (l.over) hint(l.hint.c_str());
    }
    ImGui::Dummy(ImVec2(0, px(4.0f)));
}

void channelTable(App& app, const core::SongStats& st, const core::Song& song, std::vector<int>* shownRows) {
    const Theme& t = theme();
    const ImGuiTableFlags flags = ImGuiTableFlags_ScrollY | ImGuiTableFlags_RowBg | ImGuiTableFlags_BordersInnerV | ImGuiTableFlags_Resizable |
                                  ImGuiTableFlags_Sortable | ImGuiTableFlags_SizingStretchProp | ImGuiTableFlags_NoSavedSettings;
    if (!ImGui::BeginTable("##channelstats", stats::CColumnCount, flags, ImVec2(0.0f, std::max(px(80.0f), ImGui::GetContentRegionAvail().y)))) return;
    ImGui::TableSetupScrollFreeze(0, 1);
    const float weights[stats::CColumnCount] = {1.7f, 1.4f, 0.9f, 1.3f, 1.1f, 0.8f, 0.7f, 0.7f, 1.7f, 1.5f};
    for (int c = 0; c < stats::CColumnCount; c++) {
        ImGuiTableColumnFlags f = ImGuiTableColumnFlags_WidthStretch;
        if (c == g_sortColumn) f |= ImGuiTableColumnFlags_DefaultSort | (g_sortAscending ? ImGuiTableColumnFlags_PreferSortAscending : ImGuiTableColumnFlags_PreferSortDescending);
        else f |= ImGuiTableColumnFlags_PreferSortAscending;
        ImGui::TableSetupColumn(stats::columnTitle((stats::Column)c), f, weights[c], (ImGuiID)c);
    }
    ImGui::TableHeadersRow();
    ImGuiTable* table = ImGui::GetCurrentTable();
    // a hint for the column the mouse is over in the header row
    {
        const int hovered = ImGui::TableGetHoveredColumn();
        const ImVec2 a = table->OuterRect.Min, b(table->OuterRect.Max.x, table->OuterRect.Min.y + ImGui::GetFrameHeight());
        if (hovered >= 0 && hovered < stats::CColumnCount && ImGui::IsMouseHoveringRect(a, b)) surfaceHint(stats::columnHint((stats::Column)hovered));
    }
    if (ImGuiTableSortSpecs* specs = ImGui::TableGetSortSpecs()) {
        if (specs->SpecsCount > 0) {
            g_sortColumn = (int)specs->Specs[0].ColumnUserID;
            g_sortAscending = specs->Specs[0].SortDirection != ImGuiSortDirection_Descending;
        }
        specs->SpecsDirty = false;
    }
    const std::vector<int> rows = stats::order(st, song, (stats::Column)g_sortColumn, g_sortAscending);
    *shownRows = rows;
    for (int index : rows) {
        const core::ChannelStats& ch = st.channels[(size_t)index];
        ImGui::TableNextRow();
        ImGui::PushID(ch.channel);
        for (int c = 0; c < stats::CColumnCount; c++) {
            ImGui::TableSetColumnIndex(c);
            if (c == 0) {
                const bool selected = app.view.channel == ch.channel;
                if (ImGui::Selectable("##row", selected, ImGuiSelectableFlags_SpanAllColumns | ImGuiSelectableFlags_AllowOverlap, ImVec2(0, 0))) app.view.channel = ch.channel;
                hint(TR("Click to choose this channel in the channel rack and the piano roll."));
                ImGui::SameLine(0.0f, 0.0f);
            }
            const std::string text = stats::cellText(st, ch, song, (stats::Column)c);
            std::string reason;
            const bool over = stats::cellOver(ch, (stats::Column)c, &reason);
            ImGui::PushStyleColor(ImGuiCol_Text, over ? t.c.bad : t.c.text);
            ImGui::TextUnformatted(text.c_str());
            ImGui::PopStyleColor();
            if (over) hint(reason.c_str());
        }
        ImGui::PopID();
    }
    ImGui::EndTable();
}

void windowBody(App& app) {
    if (!app.haveDocument) {
        dimWrapped(TR("Open or start a tune and what it is made of is listed here."));
        return;
    }
    const core::Song& song = app.doc.song();
    g_cache.update(song, app.doc.revision(), app.doc.inGesture());
    const core::SongStats& st = g_cache.stats();
    if (st.notes == 0 && st.channels.empty()) {
        emptySay(TR("This tune has no notes yet."));
        if (primaryButton(TR("Open the piano roll"))) app.view.showPianoRoll = true;
        hint(TR("Shows the piano roll, where you draw the first notes."));
        if (app.haveDocument && app.doc.song().target.isMidi()) emptyAbout(TR("When it has notes, this window says how many, how high and how loud."));
        else emptyAbout(TR("When it has notes, this window says how many, how high and how loud, and whether the chip can play them all at once."));
        return;
    }
    wholeTune(st, song);
    section(TR("The channels"));
    // the order the table shows is needed for the copy: it is the order of the last frame
    static std::vector<int> shown;
    if (primaryButton(TR("Copy as text"))) {
        const std::vector<int> rows = shown.empty() ? stats::order(st, song, stats::CChannel, true) : shown;
        ImGui::SetClipboardText(stats::tableText(st, song, rows).c_str());
    }
    hint(TR("Puts the table on the clipboard as text, to paste into a message or a document."));
    ImGui::Dummy(ImVec2(0, px(2.0f)));
    channelTable(app, st, song, &shown);
}

}  // namespace

void statsWindow(App& app, bool* open) {
    // narrower than this the columns of the table are cut to a few letters
    ImGui::SetNextWindowSizeConstraints(ImVec2(px(620.0f), px(320.0f)), ImVec2(FLT_MAX, FLT_MAX));
    if (beginWindow(WindowTitle("About this tune", "stats"), open)) windowBody(app);
    ImGui::End();
}

}  // namespace edifon::app
