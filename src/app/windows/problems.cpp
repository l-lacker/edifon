// The Problems window and the toolbar's light: what would stop the tune from playing, or from sounding as written,
// on its chip. The checks are core/check; what is decided without drawing (when they run, the wording of a place,
// where a double click goes) is in problems/problems_model.h. See docs/design/ui.md.
//
// For development there is a switch: EDIFON_PROBLEMS_DEMO=errors, warnings or advice replaces the document with a
// tune that has problems of that worst kind, so that the window can be looked at (tests/ui-scripts/problems).
#include <cstdio>
#include <string>
#include <vector>

#include "app/tr.h"
#include "app/windows.h"
#include "app/windows/browser/browser_system.h"
#include "app/windows/problems/problems_model.h"
#include "core/model/edit.h"
#include "imgui.h"
#include "imgui_internal.h"
#include "ui/draw.h"
#include "ui/script_items.h"
#include "ui/theme.h"
#include "ui/widgets.h"

namespace edifon::app {

using namespace edifon::ui;

namespace {

problems::Cache g_cache;
bool g_showErrors = true, g_showWarnings = true, g_showAdvice = true;
int g_selected = -1;                   // the row clicked last
std::uint64_t g_selectedRevision = 0;  // the result it belongs to

// --- a song with problems, for looking at the window ------------------------------------------------------------

core::Song problemSong(const std::string& kind) {
    using namespace core;
    Song s = makeDemoSong();
    const Tick q = kTicksPerQuarter;
    auto put = [&](int channel, Tick start, Tick length, int key) {
        Note n;
        n.start = start;
        n.length = length;
        n.key = (std::uint8_t)key;
        addNote(editPart(s, 0, channel), n);
    };
    s.time.setTempoBpm(0, 125.0);  // one tick is one millisecond, so that the demo's times sit on the grid
    if (kind == "clean") {
        s.target.chip = Chip::MA3;
        return s;
    }
    if (kind == "advice") {
        s.target.chip = Chip::MA3;
        s.time.setTempoBpm(0, 120.0);  // off the 4 ms grid
        return s;
    }
    if (kind == "warnings") {
        s.target.chip = Chip::MA3;
        put(3, 4 * q, q, 60);
        put(3, 4 * q + q / 2, q, 60);       // the same key twice at once
        s.channels[6].lamp = true;          // a lamp on a channel that never plays
        put(4, 8 * q, 2, 70);               // shorter than the timebase
        return s;
    }
    s.target.chip = Chip::MA2;
    for (int k = 0; k < 17; k++) put(3, 6 * q, 2 * q, 40 + k);  // more notes than the chip has
    put(0, 7 * q, q / 2, 5);                                     // a key the chip cannot play
    setControl(editPart(s, 0, 1), kControlExpression, q, 80);    // a controller it does not keep
    s.channels[6].lamp = true;
    s.channels[7].bendRange = 30;
    put(4, 8 * q, 2, 70);
    s.time.setTempoBpm(0, 120.0);
    return s;
}

bool g_devDone = false;

void developmentSong(App& app) {
    if (g_devDone || !app.haveDocument) return;
    g_devDone = true;
    const std::string kind = browser::environmentValue("EDIFON_PROBLEMS_DEMO");
    if (kind.empty()) return;
    app.doc.reset(problemSong(kind), "");
}

// Brings the cache up to date, once per frame however many places ask.
void refresh(App& app) {
    static int lastFrame = -1;
    if (ImGui::GetFrameCount() == lastFrame) return;
    lastFrame = ImGui::GetFrameCount();
    developmentSong(app);
    if (!app.haveDocument) return;
    g_cache.update(app.doc.song(), app.doc.revision(), app.doc.inGesture(), ImGui::GetTime());
    if (g_selectedRevision != g_cache.result().revision) {
        g_selected = -1;
        g_selectedRevision = g_cache.result().revision;
    }
}

std::string sentenceOf(const core::Issue& issue) {
    return problems::sentence(issue, [](const char* s) { return ui::T(s); });
}

ImU32 severityColor(core::CheckSeverity s) {
    const Theme& t = theme();
    switch (s) {
        case core::CheckSeverity::Error: return t.c.bad;
        case core::CheckSeverity::Warning: return t.c.warn;
        default: return t.c.info;
    }
}

std::string placeText(const core::Song& song, const core::Place& place) {
    const problems::PlaceParts p = problems::placeParts(song, place);
    char buf[96];
    std::string channel;
    if (p.hasChannel) {
        if (!p.name.empty()) channel = p.name;
        else {
            std::snprintf(buf, sizeof buf, TR("Channel %d"), p.channel);
            channel = buf;
        }
    }
    if (p.hasChannel && p.hasTime) {
        std::snprintf(buf, sizeof buf, TR("bar %d"), p.bar);
        return channel + ", " + buf;
    }
    if (p.hasChannel) return channel;
    if (p.hasTime) {
        std::snprintf(buf, sizeof buf, TR("Bar %d"), p.bar);
        return buf;
    }
    return TR("The whole tune");
}

void goTo(App& app, const core::Issue& issue) {
    const problems::Destination d = problems::destination(issue.place, app.view.songMode);
    if (d.channel >= 0 && d.channel < (int)app.doc.song().channels.size()) app.view.channel = d.channel;
    if (d.pattern >= 0 && d.pattern < (int)app.doc.song().patterns.size()) app.view.pattern = d.pattern;
    if (d.tick >= 0) app.player.seek(d.tick);
    app.view.showPianoRoll = true;
}

// --- the rows ---------------------------------------------------------------------------------------------------

struct RowAction {
    int fix = -1;     // an issue whose fix button was pressed
    int go = -1;      // an issue that was double-clicked
};

// One issue: a lamp for its severity, the sentence, where it is in the dim colour, and the fix as a button at the
// right (below the text when the window is too narrow for it beside).
void drawRow(App& app, const problems::Result& res, int index, RowAction* action) {
    const Theme& t = theme();
    const core::Issue& issue = res.issues[(size_t)index];
    ImGuiWindow* window = ImGui::GetCurrentWindow();
    if (window->SkipItems) return;

    const float pad = px(8.0f);
    const float markW = px(22.0f);
    const float width = ImGui::GetContentRegionAvail().x;
    const bool hasFix = issue.fix.valid();
    const std::string fixLabel = hasFix ? ui::T(issue.fix.description.c_str()) : "";
    const float fixW = hasFix ? ImGui::CalcTextSize(fixLabel.c_str()).x + px(24.0f) : 0.0f;
    const bool fixBeside = hasFix && fixW <= width * 0.42f;
    const float textW = std::max(px(80.0f), width - markW - pad - (fixBeside ? fixW + pad : 0.0f));

    const std::string text = sentenceOf(issue);
    const std::string where = placeText(app.doc.song(), issue.place);
    const float textH = ImGui::CalcTextSize(text.c_str(), nullptr, false, textW).y;
    const float lineH = ImGui::GetTextLineHeight();
    float contentH = textH + px(2.0f) + lineH;
    float rowH = std::max(contentH, fixBeside ? t.rowHeight : 0.0f) + px(10.0f);
    if (hasFix && !fixBeside) rowH += t.rowHeight + px(4.0f);

    char idText[32];
    std::snprintf(idText, sizeof idText, "##row%d", index);
    const ImGuiID id = window->GetID(idText);
    const ImVec2 origin = window->DC.CursorPos;
    const ImRect bb(origin, ImVec2(origin.x + width, origin.y + rowH));
    ImGui::SetNextItemAllowOverlap();
    ImGui::ItemSize(bb.GetSize());
    if (!ImGui::ItemAdd(bb, id)) return;
    bool hovered = false, held = false;
    ImGui::ButtonBehavior(bb, id, &hovered, &held);
    ImDrawList* dl = window->DrawList;
    if (g_selected == index) dl->AddRectFilled(bb.Min, bb.Max, withAlpha(t.c.accent, 0.16f));
    else if (hovered) dl->AddRectFilled(bb.Min, bb.Max, withAlpha(t.c.raisedHover, 0.55f));
    if (ImGui::IsItemClicked()) g_selected = index;
    if (hovered && ImGui::IsMouseDoubleClicked(0)) action->go = index;

    drawLamp(dl, ImVec2(bb.Min.x + pad + px(5.0f), bb.Min.y + px(5.0f) + lineH * 0.5f), px(4.5f), severityColor(issue.severity), 1.0f);
    const float tx = bb.Min.x + markW + pad * 0.5f;
    float ty = bb.Min.y + px(5.0f);
    dl->AddText(ImGui::GetFont(), ImGui::GetFontSize(), ImVec2(tx, ty), t.c.text, text.c_str(), nullptr, textW);
    ty += textH + px(2.0f);
    dl->AddText(ImGui::GetFont(), ImGui::GetFontSize(), ImVec2(tx, ty), t.c.textDim, where.c_str());
    drawEtchedH(dl, bb.Min.x, bb.Max.x, bb.Max.y - 1.0f);

    static std::vector<std::string> hints;  // hint copies the text at once, but the buffer lives to the end of the call
    char tip[256];
    std::snprintf(tip, sizeof tip, TR("Double-click to go to it in the piano roll. Its technical name is %s."), issue.code.c_str());
    hint(tip);

    if (hasFix) {
        const float bx = bb.Max.x - pad - fixW;
        const float by = fixBeside ? bb.Min.y + std::floor((rowH - t.rowHeight) * 0.5f) : bb.Max.y - t.rowHeight - px(6.0f);
        const ImVec2 after(bb.Min.x, bb.Max.y);
        ImGui::SetCursorScreenPos(ImVec2(bx, by));
        char label[256];
        std::snprintf(label, sizeof label, "%s###fix%d", fixLabel.c_str(), index);
        if (button(label, ImVec2(fixW, t.rowHeight))) action->fix = index;
        hint(TR("Makes this change to the tune. Ctrl+Z takes it back."));
        ImGui::SetCursorScreenPos(after);
    }
}

// --- the window -------------------------------------------------------------------------------------------------

void dimWrapped(const char* text) {
    ImGui::PushStyleColor(ImGuiCol_Text, theme().c.textDim);
    ImGui::PushTextWrapPos(0.0f);
    ImGui::TextUnformatted(text);
    ImGui::PopTextWrapPos();
    ImGui::PopStyleColor();
}

void emptyState(App& app, const problems::Result& res) {
    char text[160];
    if (app.doc.song().target.isMidi()) std::snprintf(text, sizeof text, "%s", TR("Nothing is wrong with this tune."));
    else std::snprintf(text, sizeof text, TR("Nothing stands in the way of this tune on %s."), core::chipName(app.doc.song().target.chip));
    // a tick in the lamp's green, so that "all is well" is seen before it is read
    {
        const float side = px(16.0f);
        const ImVec2 at = ImGui::GetCursorScreenPos();
        ImGui::Dummy(ImVec2(side + px(6.0f), side));
        drawIcon(ImGui::GetWindowDrawList(), Icon::Check, ImVec2(at.x + side * 0.5f, at.y + side * 0.5f), side, theme().c.good);
        ImGui::SameLine(0.0f, 0.0f);
    }
    ImGui::PushFont(theme().f.bold, 0.0f);
    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted(text);
    ImGui::PopFont();
    ImGui::Dummy(ImVec2(0, px(4.0f)));
    if (res.polyphony.total == 0) {
        dimWrapped(TR("The tune has no notes yet."));
        return;
    }
    const int bar = app.doc.song().time.barBeatAt(res.polyphony.totalAt).bar;
    std::snprintf(text, sizeof text, TR("Most notes at once: %d, at bar %d."), res.polyphony.total, bar);
    dimWrapped(text);
    std::snprintf(text, sizeof text, TC("Busiest moment: %d {#byte|bytes} of events a second.", {(long long)(res.density.peakBytesPerSecond + 0.5)}).c_str(), (int)(res.density.peakBytesPerSecond + 0.5));
    dimWrapped(text);
}

void filterRow(App& app, const problems::Result& res) {
    char label[64];
    std::snprintf(label, sizeof label, TR("Errors (%d)"), res.errors);
    toggleButton(label, &g_showErrors, ImVec2(0, toolRowHeight()));
    hint(TR("Show or hide the problems that stop the tune from playing on this chip"));
    ImGui::SameLine(0, px(4.0f));
    std::snprintf(label, sizeof label, TR("Warnings (%d)"), res.warnings);
    toggleButton(label, &g_showWarnings, ImVec2(0, toolRowHeight()));
    hint(TR("Show or hide the problems where the tune plays, but not as written"));
    ImGui::SameLine(0, px(4.0f));
    std::snprintf(label, sizeof label, TR("Advice (%d)"), res.advice);
    toggleButton(label, &g_showAdvice, ImVec2(0, toolRowHeight()));
    hint(TR("Show or hide advice that does not change how the tune plays"));

    if (res.fixable > 1) {
        char all[96];
        std::snprintf(all, sizeof all, TR("Fix all that can be fixed (%d)"), res.fixable);
        const float w = ImGui::CalcTextSize(all).x + px(24.0f);
        if (ImGui::GetContentRegionAvail().x > w + px(12.0f)) {
            ImGui::SameLine(0, px(12.0f));
            ImGui::SetCursorPosX(ImGui::GetCursorPosX() + ImGui::GetContentRegionAvail().x - w);
        }
        if (button(all, ImVec2(w, toolRowHeight()))) {
            const problems::Result copy = res;  // the edit replaces the song, and the result is made again after it
            app.doc.edit("Fix problems", [&](core::Song& s) { int n = 0; s = problems::applyAllFixes(s, copy, &n); });
            g_cache.refresh(app.doc.song(), app.doc.revision());
        }
        hint(TR("Make every change on the list in one step; Ctrl+Z takes them all back"));
    }
}

// What a list of one place after another cannot do well: bring the whole tune under the limits at once.
bool wantsOptimizing(const problems::Result& res) {
    for (const core::Issue& i : res.issues) {
        if (i.code == "check.voices.count" || i.code == "check.size.file" || i.code.compare(0, 14, "check.density.") == 0) return true;
        // two notes on a channel of an opened MA-2 file are for the person to part, the optimiser counts the whole tune
        if (i.code.compare(0, 16, "check.polyphony.") == 0 && i.code != "check.polyphony.channel") return true;
    }
    return false;
}

void optimizeRow(App& app, const problems::Result& res) {
    if (!wantsOptimizing(res)) return;
    if (iconTextButton(TR("Optimise for the chip..."), Icon::Chip, ImVec2(0, toolRowHeight()))) {
        app.view.tuneTool = 0;
        app.view.showTuneTools = true;
    }
    hint(TR("Brings the whole tune under the chip's limits at once: shows what would change, and changes nothing until you agree"));
}

void windowBody(App& app) {
    const Theme& t = theme();
    if (!app.haveDocument) {
        dimWrapped(TR("Open or start a tune and what stands in its way on its chip is listed here."));
        return;
    }
    refresh(app);
    const problems::Result& res = g_cache.result();
    if (!res.valid) return;
    if (res.issues.empty()) {
        emptyState(app, res);
        return;
    }
    filterRow(app, res);
    optimizeRow(app, res);
    ImGui::Dummy(ImVec2(0, px(2.0f)));
    const std::vector<int> rows = problems::visibleRows(res, g_showErrors, g_showWarnings, g_showAdvice);
    if (rows.empty()) {
        dimWrapped(TR("No problems of the kinds chosen above."));
        return;
    }
    // the list sits in an inset, like the other lists of the program
    const ImVec2 origin = ImGui::GetCursorScreenPos();
    const ImVec2 size(ImGui::GetContentRegionAvail().x, std::max(px(60.0f), ImGui::GetContentRegionAvail().y));
    drawSurface(ImGui::GetWindowDrawList(), origin, origin + size, Surface::Inset, t.c.inset, t.rounding);
    ImGui::SetCursorScreenPos(origin + ImVec2(1.0f, 1.0f));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.0f, 0.0f));
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(0.0f, 0.0f));
    RowAction action;
    if (ImGui::BeginChild("##problemlist", size - ImVec2(2.0f, 2.0f), ImGuiChildFlags_None, ImGuiWindowFlags_NoBackground)) {
        for (int index : rows) drawRow(app, res, index, &action);
    }
    ImGui::EndChild();
    ImGui::PopStyleVar(2);

    if (action.go >= 0) goTo(app, res.issues[(size_t)action.go]);
    if (action.fix >= 0) {
        const core::Issue issue = res.issues[(size_t)action.fix];  // a copy: the edit and the new result replace the list
        app.doc.edit(issue.fix.description.c_str(), [&](core::Song& s) { s = issue.fix.apply(s); });
        g_cache.refresh(app.doc.song(), app.doc.revision());
    }
}

}  // namespace

void problemsWindow(App& app, bool* open) {
    if (beginWindow(WindowTitle("Problems", "problems"), open)) windowBody(app);
    ImGui::End();
}

// The lamp in the toolbar: its colour is the worst kind of problem; the words beside it when there is room.
void problemsLight(App& app, bool allowWords) {
    const Theme& t = theme();
    refresh(app);
    const problems::Result& res = g_cache.result();
    const problems::Light light = app.haveDocument ? problems::lightOf(res) : problems::Light::Off;
    ImU32 color = t.c.textDisabled;
    float level = 0.0f;
    if (light == problems::Light::Good) { color = t.c.good; level = 1.0f; }
    else if (light == problems::Light::Amber) { color = t.c.warn; level = 1.0f; }
    else if (light == problems::Light::Red) { color = t.c.bad; level = 1.0f; }

    char words[48] = "";
    const int count = res.errors + res.warnings;  // advice is in the list, not in the count
    // the toolbar says whether there is room for the words (it leaves them out when the window is narrow)
    if (allowWords && (light == problems::Light::Amber || light == problems::Light::Red)) std::snprintf(words, sizeof words, TC("%d {#problem|problems}", {count}).c_str(), count);
    const float textW = words[0] != 0 ? ImGui::CalcTextSize(words).x + px(4.0f) : 0.0f;

    ImGuiWindow* window = ImGui::GetCurrentWindow();
    if (window->SkipItems) return;
    const float lampW = px(4.5f) * 2.0f + px(10.0f);
    const ImVec2 size(lampW + textW, t.rowHeight + px(2.0f));  // as high as the toolbar's buttons
    const ImVec2 pos = window->DC.CursorPos;
    const ImRect bb(pos, pos + size);
    const ImGuiID id = window->GetID("##problems");
    ImGui::ItemSize(size, ImGui::GetStyle().FramePadding.y);
    if (!ImGui::ItemAdd(bb, id)) return;
    ui::scriptItemLabel(id, "##problems");  // a script clicks it as "problems"
    bool hovered = false, held = false;
    const bool pressed = ImGui::ButtonBehavior(bb, id, &hovered, &held);
    ImDrawList* dl = window->DrawList;
    if (hovered || held) drawSurface(dl, bb.Min, bb.Max, held ? Surface::Pressed : Surface::RaisedHover, t.c.raisedHover, t.rounding);
    ImGui::RenderNavCursor(bb, id);
    drawLamp(dl, ImVec2(bb.Min.x + px(8.0f), bb.GetCenter().y), px(4.5f), color, level);
    if (textW > 0.0f) drawTextIn(dl, ImVec2(bb.Min.x + lampW - px(2.0f), bb.Min.y), bb.Max, hovered ? t.c.textBright : t.c.text, words, ImVec2(0.0f, 0.5f));
    if (pressed) app.view.showProblems = true;

    char tip[400];
    if (!app.haveDocument || light == problems::Light::Off) {
        std::snprintf(tip, sizeof tip, "%s", TR("Open a tune and it is checked for its chip here."));
    } else if (light == problems::Light::Good) {
        if (res.advice > 0) std::snprintf(tip, sizeof tip, "%s", TR("Nothing is wrong with the tune for its chip, and the list has advice. Click to open it."));
        else std::snprintf(tip, sizeof tip, "%s", TR("Nothing is wrong with the tune for its chip. Click to open the list."));
    } else {
        const std::string worst = sentenceOf(*problems::worstIssue(res));
        std::snprintf(tip, sizeof tip, TR("%s Click to see all of them."), worst.c_str());
    }
    hint(tip);
}

}  // namespace edifon::app
