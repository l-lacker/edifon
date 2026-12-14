// "Find the patterns" (Tools menu): cuts a tune that is one long pattern, as an imported MIDI file or ringtone is,
// into the patterns it repeats, and the reverse, "Make it one pattern". The work is core::patternize and
// core::onePattern (src/core/convert/patternize.h), which keep the sound exactly; the names the patterns get are in
// patternize/pattern_names.h. The dialog shows the options in plain words, the tune as a strip of coloured blocks
// (one colour per pattern, the same colours the playlist gives them) and the numbers, and splits as one undo step.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

#include "app/files.h"
#include "app/tr.h"
#include "app/windows.h"
#include "app/windows/patternize/pattern_names.h"
#include "app/windows/browser/browser_system.h"
#include "app/windows/playlist/arrange_view.h"
#include "core/convert/patternize.h"
#include "core/model/edit.h"
#include "imgui.h"
#include "imgui_internal.h"
#include "ui/draw.h"
#include "ui/theme.h"
#include "ui/widgets.h"

namespace edifon::app {

using namespace edifon::ui;

namespace {

struct State {
    bool opened = false;
    core::PatternizeOptions options;
    core::PatternizeResult result;
    core::PatternizeOptions resultOptions;
    std::uint64_t resultRevision = 0;
    bool resultValid = false;
    std::string notice;
    double noticeTime = -100.0;
    std::string pendingNotice;        // said when the dialog opens: a join from the Tools menu that failed
    float contentH = 0.0f;            // the height the body's content took at the last frame, to size the dialog to it
    float extraH = 0.0f;              // what the dialog needs besides the body: title, padding, the buttons
    std::uint64_t splitRevision = 0;  // the tune's revision right after a split, and the options it was split with
    core::PatternizeOptions splitOptions;
    bool split = false;
};
State g;

void say(const std::string& text) {
    g.notice = text;
    g.noticeTime = ImGui::GetTime();
}

void wrapped(const char* text, bool dim) {
    if (dim) ImGui::PushStyleColor(ImGuiCol_Text, theme().c.textDim);
    ImGui::PushTextWrapPos(0.0f);
    ImGui::TextUnformatted(text);
    ImGui::PopTextWrapPos();
    if (dim) ImGui::PopStyleColor();
}

void heading(const char* text) {
    ImGui::PushFont(theme().f.bold, ImGui::GetFontSize() * 1.15f);
    ImGui::TextUnformatted(text);
    ImGui::PopFont();
    ImGui::Dummy(ImVec2(0, px(2.0f)));
}

bool sameOptions(const core::PatternizeOptions& a, const core::PatternizeOptions& b) {
    return a.sectionBars == b.sectionBars && a.splitDrums == b.splitDrums && a.joinUnique == b.joinUnique && a.smallestBars == b.smallestBars;
}

bool hasNotes(const core::Song& song) {
    for (const std::shared_ptr<const core::Pattern>& p : song.patterns)
        if (p)
            for (const std::shared_ptr<const core::Part>& part : p->parts)
                if (part && !part->notes.empty()) return true;
    return false;
}

bool hasDrums(const core::Song& song) {
    for (const core::Channel& c : song.channels)
        if (c.role == core::ChannelRole::Drums) return true;
    return false;
}

patternize::NameWords words() {
    patternize::NameWords w;
    w.part = TR("Part %s");
    w.drumPart = TR("Drums %s");
    w.intro = TR("Intro");
    w.drumIntro = TR("Drum intro");
    w.ending = TR("Ending");
    w.drumEnding = TR("Drum ending");
    w.bar = TR("Bar %d");
    w.bars = TR("Bars %d to %d");
    w.drumBar = TR("Drums, bar %d");
    w.drumBars = TR("Drums, bars %d to %d");
    w.whole = TR("The whole tune");
    w.silence = TR("Silence at the end");
    return w;
}

void refresh(App& app) {
    if (g.resultValid && g.resultRevision == app.doc.revision() && sameOptions(g.resultOptions, g.options)) return;
    g.result = core::patternize(app.doc.song(), g.options);
    if (g.result.ok) {
        const std::vector<std::string> names = patternize::patternNames(g.result, words());
        for (std::size_t i = 0; i < names.size() && i < g.result.song.patterns.size(); i++) {
            core::Pattern& p = core::editPattern(g.result.song, (int)i);
            p.name = names[i];
            p.color = arrange::toArgb(channelColor(patternize::patternPaletteIndex((int)i)));
        }
    }
    g.resultRevision = app.doc.revision();
    g.resultOptions = g.options;
    g.resultValid = true;
}

// --- the strip: the tune as blocks, one colour per pattern ----------------------------------------------------------

void strip(const core::PatternizeResult& r, float width) {
    const Theme& t = theme();
    const core::Song& song = r.song;
    const bool twoRows = g.options.splitDrums && std::any_of(r.blocks.begin(), r.blocks.end(), [](const core::PatternBlock& b) { return b.group == 1; }) &&
                         std::any_of(r.blocks.begin(), r.blocks.end(), [](const core::PatternBlock& b) { return b.group == 0; });
    const float rulerH = px(16.0f);
    const float rowH = px(twoRows ? 26.0f : 40.0f);
    const float labelW = twoRows ? px(64.0f) : 0.0f;
    const float height = rulerH + px(2.0f) + rowH * (twoRows ? 2.0f : 1.0f) + px(6.0f);
    const ImVec2 origin = ImGui::GetCursorScreenPos();
    ImGui::InvisibleButton("##strip", ImVec2(width, height));
    const bool hovered = ImGui::IsItemHovered();
    const ImVec2 mouse = ImGui::GetIO().MousePos;

    const core::Tick length = std::max<core::Tick>(1, core::songLength(song));
    const float x0 = origin.x + labelW, w = width - labelW;
    const double perTick = (double)w / (double)length;
    auto xOf = [&](core::Tick tick) { return x0 + (float)((double)tick * perTick); };
    ImDrawList* dl = ImGui::GetWindowDrawList();
    const ImVec2 end(origin.x + width, origin.y + height);
    drawSurface(dl, ImVec2(x0, origin.y), ImVec2(end.x, origin.y + rulerH), Surface::Raised);
    const float areaTop = origin.y + rulerH + px(2.0f);
    drawSurface(dl, ImVec2(x0, areaTop), end, Surface::Inset, t.c.lcdBack, t.rounding);

    // the bars, numbered where there is room
    int bars = 0;
    while (bars < 100000 && song.time.tickOfBar(bars + 1) < length) bars++;
    const float barW = (float)(song.time.ticksPerBarAt(0) * perTick);
    int every = 1;
    while (barW * (float)every < px(30.0f)) every *= 2;
    ImGui::PushFont(nullptr, t.f.smallSize);
    dl->PushClipRect(ImVec2(x0, origin.y), ImVec2(end.x, origin.y + rulerH), true);
    for (int bar = 1; bar <= bars + 1; bar++) {
        const float x = std::floor(xOf(song.time.tickOfBar(bar))) + 0.5f;
        const bool labelled = (bar - 1) % every == 0;
        dl->AddLine(ImVec2(x, origin.y + rulerH - (labelled ? px(6.0f) : px(3.0f))), ImVec2(x, origin.y + rulerH - 1.0f), labelled ? t.c.textDim : t.c.textDisabled);
        if (labelled && bar <= bars) {
            char n[16];
            std::snprintf(n, sizeof n, "%d", bar);
            dl->AddText(ImVec2(x + px(3.0f), origin.y + px(1.0f)), t.c.textDim, n);
        }
    }
    dl->PopClipRect();
    // the row names
    if (twoRows) {
        drawTextIn(dl, ImVec2(origin.x, areaTop + px(3.0f)), ImVec2(x0 - px(6.0f), areaTop + px(3.0f) + rowH), t.c.textDim, TR("Melody"), ImVec2(1.0f, 0.5f));
        drawTextIn(dl, ImVec2(origin.x, areaTop + px(3.0f) + rowH), ImVec2(x0 - px(6.0f), areaTop + px(3.0f) + rowH * 2.0f), t.c.textDim, TR("Drums"), ImVec2(1.0f, 0.5f));
    }
    ImGui::PopFont();

    // the blocks
    const core::PatternBlock* hot = nullptr;
    dl->PushClipRect(ImVec2(x0, areaTop), end, true);
    for (const core::PatternBlock& b : r.blocks) {
        const float top = areaTop + px(3.0f) + (twoRows && b.group == 1 ? rowH : 0.0f);
        const ImVec2 a(std::floor(xOf(b.start)) + 1.0f, top + 1.0f);
        const ImVec2 z(std::max(a.x + 2.0f, std::floor(xOf(b.end))), top + rowH - px(2.0f));
        const ImU32 ink = arrange::patternInk(song, b.pattern);
        const bool isHot = hovered && mouse.x >= a.x && mouse.x < z.x && mouse.y >= a.y && mouse.y < z.y;
        if (isHot) hot = &b;
        dl->AddRectFilled(a, z, darken(ink, 0.45f), px(2.0f));
        dl->AddRectFilled(a + ImVec2(1, 1), z - ImVec2(1, 1), isHot ? lighten(ink, 0.2f) : ink, px(2.0f));
        const core::Pattern* p = song.pattern(b.pattern);
        if (p != nullptr && z.x - a.x > px(18.0f)) {
            ImGui::PushFont(nullptr, t.f.smallSize);
            drawTextIn(dl, a + ImVec2(px(4.0f), 0), z - ImVec2(px(3.0f), 0), darken(ink, 0.75f), p->name.c_str(), ImVec2(0.0f, 0.5f));
            ImGui::PopFont();
        }
    }
    dl->PopClipRect();
    if (hot != nullptr) {
        const core::Pattern* p = song.pattern(hot->pattern);
        const int uses = hot->pattern < (int)r.patternUses.size() ? r.patternUses[(std::size_t)hot->pattern] : 1;
        char text[300];
        std::snprintf(text, sizeof text, uses == 1 ? TR("%s: plays once, from bar %d") : TR("%s: plays %d times; this one from bar %d"), p != nullptr ? p->name.c_str() : "",
                      uses == 1 ? hot->bar : uses, hot->bar);
        hint(text);
    } else {
        hint(TR("The tune as it would be split: each colour is one pattern, and a colour seen twice is a pattern that repeats"));
    }
}

// --- the options and the numbers -------------------------------------------------------------------------------------

void options(const core::Song& song) {
    core::PatternizeOptions& o = g.options;
    const float labelW = px(150.0f);
    ImGui::AlignTextToFramePadding();
    label(TR("Section length"));
    ImGui::SameLine(labelW);
    bool find = o.sectionBars == 0;
    if (toggleButton(TR("Find it"), &find, ImVec2(px(90.0f), 0)) && find) o.sectionBars = 0;
    hint(TR("Tries 1, 2, 4 and 8 bars and takes the length that explains most of the tune with the fewest patterns"));
    const int lengths[4] = {1, 2, 4, 8};
    for (int L : lengths) {
        ImGui::SameLine(0, px(4.0f));
        char name[32];
        std::snprintf(name, sizeof name, L == 1 ? TR("%d bar") : TR("%d bars"), L);
        bool on = o.sectionBars == L;
        if (toggleButton(name, &on, ImVec2(px(70.0f), 0)) && on) o.sectionBars = L;
        hint(TR("Cuts the tune into sections of this many bars"));
    }
    ImGui::BeginDisabled(o.sectionBars != 0);
    ImGui::AlignTextToFramePadding();
    label(TR("Shortest section"));
    ImGui::SameLine(labelW);
    for (int i = 0; i < 4; i++) {
        if (i > 0) ImGui::SameLine(0, px(4.0f));
        char name[32];
        std::snprintf(name, sizeof name, lengths[i] == 1 ? TR("%d bar") : TR("%d bars"), lengths[i]);
        bool on = o.smallestBars == lengths[i];
        ImGui::PushID(i);
        if (toggleButton(name, &on, ImVec2(px(70.0f), 0)) && on) o.smallestBars = lengths[i];
        ImGui::PopID();
        hint(TR("When the length is found: sections shorter than this are not tried"));
    }
    ImGui::EndDisabled();
    ImGui::Dummy(ImVec2(0, px(2.0f)));
    ImGui::BeginDisabled(!hasDrums(song));
    ImGui::Checkbox(TR("Drums in patterns of their own"), &o.splitDrums);
    ImGui::EndDisabled();
    hint(hasDrums(song) ? TR("Compares the drums and the other channels apart, so that a beat that repeats is one pattern even under a melody that does not")
                        : TR("Not here: this tune has no drum channel"));
    ImGui::SameLine(0, px(24.0f));
    ImGui::Checkbox(TR("Join passages that play once"), &o.joinUnique);
    hint(TR("Makes one pattern of the bars in a row that do not repeat, instead of one pattern for each section"));
}

void numbers(const core::Song& song, const core::PatternizeResult& r) {
    const Theme& t = theme();
    char text[400];
    // the four numbers side by side, on a second line only when the dialog is too narrow for them
    const float left = ImGui::GetCursorPosX();
    const float right = left + ImGui::GetContentRegionAvail().x;
    bool first = true;
    auto line = [&](const char* name, const char* value, const char* tip) {
        ImGui::PushFont(t.f.bold, 0.0f);
        const float valueW = ImGui::CalcTextSize(value).x;
        ImGui::PopFont();
        const float w = ImGui::CalcTextSize(name).x + px(6.0f) + valueW;
        if (!first) {
            ImGui::SameLine(0, px(24.0f));
            if (ImGui::GetCursorPosX() + w > right) ImGui::NewLine();
        }
        first = false;
        ImGui::BeginGroup();
        ImGui::PushStyleColor(ImGuiCol_Text, t.c.textDim);
        ImGui::TextUnformatted(name);
        ImGui::PopStyleColor();
        ImGui::SameLine(0, px(6.0f));
        ImGui::PushFont(t.f.bold, 0.0f);
        ImGui::TextUnformatted(value);
        ImGui::PopFont();
        ImGui::EndGroup();
        hint(tip);
    };
    std::snprintf(text, sizeof text, "%d", r.patterns);
    line(TR("Patterns"), text, TR("How many patterns the tune would be made of"));
    std::snprintf(text, sizeof text, r.sectionBars == 1 ? TR("%d bar") : TR("%d bars"), r.sectionBars);
    std::string len = text;
    if (g.options.sectionBars == 0) len += std::string(" ") + TR("(found)");
    line(TR("Section length"), len.c_str(), TR("How many bars each section has before sections that play once are joined"));
    std::snprintf(text, sizeof text, TR("%d of %d sections (%d %%)"), r.repeatedSections, r.sections, (int)(r.repeatedShare * 100.0 + 0.5));
    line(TR("Repeats"), text, TR("How many sections play the same as another one and so share its pattern"));
    std::snprintf(text, sizeof text, "%d", (int)r.song.playlist.size());
    line(TR("Clips"), text, TR("How many clips the playlist would show, one for each time a pattern plays"));
    ImGui::Dummy(ImVec2(0, px(4.0f)));
    if (r.repeatedSections == 0) {
        wrapped(TR("No section plays exactly like another, so nothing would be shared. Try a shorter section, or the drums in patterns of their own."), false);
    }
    if (r.stateDiffers > 0) {
        std::snprintf(text, sizeof text, TR("%d sections have the same notes as another but start with another voice, volume, pan or bend; they keep patterns of their own so that each sounds right wherever it plays."),
                      r.stateDiffers);
        wrapped(text, true);
    }
    if (r.heldAcross > 0) {
        std::snprintf(text, sizeof text, r.heldAcross == 1 ? TR("%d note is held across a bar line; it stays whole in the pattern where it starts.") : TR("%d notes are held across a bar line; they stay whole in the patterns where they start."), r.heldAcross);
        wrapped(text, true);
    }
    if (r.mutedClips > 0 || r.unplayedPatterns > 0) {
        std::snprintf(text, sizeof text, TR("Muted clips (%d) and patterns that no clip plays (%d) do not sound, so they are left out."), r.mutedClips, r.unplayedPatterns);
        ImGui::PushStyleColor(ImGuiCol_Text, t.c.warn);
        wrapped(text, false);
        ImGui::PopStyleColor();
    }
    if (song.patterns.size() > 1 || song.playlist.size() > 1) {
        std::snprintf(text, sizeof text, TR("The tune has %d patterns and %d clips now. Splitting starts from what it plays and replaces them."), (int)song.patterns.size(),
                      (int)song.playlist.size());
        wrapped(text, true);
    }
}

// --- doing it --------------------------------------------------------------------------------------------------------

void split(App& app) {
    if (!g.result.ok) return;
    core::Song result = g.result.song;
    app.doc.edit("Split into patterns", [&](core::Song& s) { s = result; });
    app.view.pattern = 0;
    app.view.songMode = true;
    app.view.showPlaylist = true;
    g.resultValid = false;
    g.split = true;
    g.splitRevision = app.doc.revision();
    g.splitOptions = g.options;
    char text[200];
    std::snprintf(text, sizeof text, TR("Split into %d patterns. Undo (Ctrl+Z) takes it back."), g.result.patterns);
    say(text);
}

// A disabled button of ours does not fade by itself.
void veil() {
    ImGui::GetWindowDrawList()->AddRectFilled(ImGui::GetItemRectMin(), ImGui::GetItemRectMax(), withAlpha(theme().c.panel, 0.55f), theme().rounding);
}

// For development (EDIFON_PATTERNIZE_DEMO=1, tests/ui-scripts/patterns): a tune as an import gives it, one long
// pattern, with the form intro, A, A, B, A, ending and a drum beat that repeats under all of it but the ending.
core::Song makeDemo() {
    core::Song s = core::makeEmptySong(core::Target());
    s.channels[9].role = core::ChannelRole::Drums;
    const core::Tick bar = 1920, q = 480;
    auto note = [&](int ch, core::Tick start, core::Tick length, int key, int velocity) {
        core::Note n;
        n.start = start;
        n.length = length;
        n.key = (std::uint8_t)key;
        n.velocity = (std::uint8_t)velocity;
        core::addNote(core::editPart(s, 0, ch), n);
    };
    const int verse[16] = {67, 69, 71, 67, 72, 71, 69, 67, 65, 67, 69, 65, 64, 62, 60, 62};
    const int chorus[16] = {72, 72, 74, 76, 77, 76, 74, 72, 71, 72, 74, 71, 72, 69, 67, 67};
    const char* form = "IAABAE";
    for (int part = 0; part < 6; part++) {
        const core::Tick at = part == 0 ? 0 : bar + (core::Tick)(part - 1) * 4 * bar;
        const int bars = (part == 0 || part == 5) ? 1 : 4;
        for (int b = 0; b < bars; b++) {
            const core::Tick t0 = at + b * bar;
            if (form[part] == 'I') {
                for (int i = 0; i < 4; i++) note(0, t0 + i * q, q - 40, 60 + i * 4, 90);
            } else if (form[part] == 'E') {
                note(0, t0, bar - 60, 60, 100);
                note(1, t0, bar - 60, 36, 100);
            } else {
                const int* m = form[part] == 'A' ? verse : chorus;
                for (int i = 0; i < 4; i++) note(0, t0 + i * q, q - 40, m[b * 4 + i], 100);
                note(1, t0, 2 * q - 40, form[part] == 'A' ? 43 : 41, 100);
                note(1, t0 + 2 * q, 2 * q - 40, form[part] == 'A' ? 48 : 45, 100);
            }
            if (form[part] != 'E')
                for (int i = 0; i < 8; i++) note(9, t0 + i * (q / 2), 100, i % 4 == 2 ? 38 : (i % 2 == 0 ? 36 : 42), i % 2 == 0 ? 110 : 80);
        }
    }
    core::editPattern(s, 0).name = "Imported tune";
    return s;
}

bool canJoin(const core::Song& song) {
    return song.patterns.size() > 1 || song.playlist.size() > 1;
}

}  // namespace

bool joinIntoOnePattern(App& app) {
    core::Song out;
    std::string problem;
    if (!core::onePattern(app.doc.song(), &out, &problem)) {
        // from the Tools menu nothing else would say so: the dialog opens and says it
        g.pendingNotice = TR("The tune could not be joined without a change of sound, so it was left as it is.");
        app.view.showPatternize = true;
        return false;
    }
    app.doc.edit("Join into one pattern", [&](core::Song& s) { s = out; });
    app.view.pattern = 0;
    return true;
}

void patternizeDialog(App& app, bool* open) {
    if (open == nullptr) return;
    const Theme& t = theme();
    const char* title = WindowTitle("Find the patterns", "patternize");
    static bool devDone = false;
    if (!devDone) {
        devDone = true;
        if (!browser::environmentValue("EDIFON_PATTERNIZE_DEMO").empty()) {
            app.doc.reset(makeDemo(), std::string());
            app.view.pattern = 0;
        }
    }
    if (!g.opened) {
        const std::string pending = g.pendingNotice;
        g = State();
        g.opened = true;
        if (!pending.empty()) say(pending);
        ImGui::OpenPopup(title);
    }
    const ImGuiViewport* vp = ImGui::GetMainViewport();
    // as high as what it shows (measured at the frame before), so that it scrolls only when the screen is too low
    const float wanted = g.contentH > 0.0f ? g.contentH + g.extraH : px(540.0f);
    ImGui::SetNextWindowSize(ImVec2(std::min(px(820.0f), vp->WorkSize.x - px(20.0f)), std::min(std::max(wanted, px(300.0f)), vp->WorkSize.y - px(20.0f))), ImGuiCond_Always);
    ImGui::SetNextWindowPos(vp->GetCenter(), ImGuiCond_Always, ImVec2(0.5f, 0.5f));
    if (!ImGui::BeginPopupModal(title, nullptr, ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoMove)) {
        g.opened = false;
        *open = false;
        return;
    }
    const bool empty = !hasNotes(app.doc.song());
    if (!empty) refresh(app);
    const core::Song& song = app.doc.song();
    const float footerH = t.rowHeight * 2.0f + px(30.0f);
    const float bodyH = ImGui::GetContentRegionAvail().y - footerH;
    g.extraH = ImGui::GetWindowHeight() - bodyH;
    bool closeNow = false;

    ImGui::BeginChild("##body", ImVec2(0, bodyH), ImGuiChildFlags_None);
    if (empty) {
        heading(TR("Nothing to split yet"));
        wrapped(TR("This tune has no notes yet, so there is nothing to split. Write some in the piano roll, or open a ringtone or a MIDI file."), false);
        ImGui::Dummy(ImVec2(0, px(8.0f)));
        if (primaryButton(TR("Open a ringtone..."))) {
            const std::string path = askOpenPath(false);
            if (!path.empty()) {
                requestOpen(path);
                closeNow = true;
            }
        }
        hint(TR("Chooses a ringtone, a MIDI file or a project to open instead of this tune"));
    } else {
        wrapped(TR("Cuts the tune at bar lines into sections, finds the sections that play the same, and makes one pattern of each. The tune sounds exactly as before; the playlist then shows where each pattern plays."), true);
        ImGui::Dummy(ImVec2(0, px(6.0f)));
        options(song);
        ImGui::Dummy(ImVec2(0, px(8.0f)));
        if (g.result.ok) {
            strip(g.result, ImGui::GetContentRegionAvail().x - px(2.0f));
            ImGui::Dummy(ImVec2(0, px(6.0f)));
            numbers(song, g.result);
        } else {
            ImGui::PushStyleColor(ImGuiCol_Text, t.c.warn);
            wrapped(TR(g.result.problem.c_str()), false);
            ImGui::PopStyleColor();
        }
    }
    g.contentH = ImGui::GetCursorPosY() + px(4.0f);
    ImGui::EndChild();

    // the buttons
    {
        const ImVec2 p = ImGui::GetCursorScreenPos();
        drawEtchedH(ImGui::GetWindowDrawList(), p.x, p.x + ImGui::GetContentRegionAvail().x, std::floor(p.y + px(4.0f)));
        ImGui::Dummy(ImVec2(0, px(10.0f)));
        const float bh = t.rowHeight + px(2.0f);
        const float bw = px(130.0f);
        const float gap = px(6.0f);
        ImGui::AlignTextToFramePadding();
        if (ImGui::GetTime() - g.noticeTime < 8.0 && !g.notice.empty()) label(g.notice.c_str());
        else if (!empty) label(TR("Nothing is changed until you press Split the tune."));
        else ImGui::Dummy(ImVec2(0, ImGui::GetFrameHeight()));
        ImGui::SetCursorPosY(ImGui::GetCursorPosY() + px(4.0f));
        const bool join = canJoin(song);
        ImGui::BeginDisabled(!join);
        const bool joinNow = button(TR("Make it one pattern"), ImVec2(px(190.0f), bh));
        ImGui::EndDisabled();
        if (!join) veil();
        hint(join ? TR("Joins the whole tune into one long pattern again, as one step that Undo takes back") : TR("Not needed: the tune is one pattern already"));
        if (joinNow && join) {
            if (joinIntoOnePattern(app)) say(TR("The tune is one pattern now. Undo (Ctrl+Z) takes it back."));
            else say(TR("The tune could not be joined without a change of sound, so it was left as it is."));
            g.pendingNotice.clear();
            g.resultValid = false;
        }
        ImGui::SameLine(0, 0);
        ImGui::SetCursorPosX(ImGui::GetCursorPosX() + ImGui::GetContentRegionAvail().x - bw * 2.0f - gap);
        if (!empty) {
            const bool done = g.split && g.splitRevision == app.doc.revision() && sameOptions(g.splitOptions, g.options);
            const bool can = !done && g.result.ok && (g.result.patterns > 1 || g.result.repeatedSections > 0);
            ImGui::BeginDisabled(!can);
            const bool go = primaryButton(TR("Split the tune"), ImVec2(bw, bh));
            ImGui::EndDisabled();
            if (!can) veil();
            hint(can ? TR("Makes the patterns and places their clips, as one step that Undo takes back")
                    : done ? TR("Done: the tune is split this way already") : TR("Not yet: with these settings the tune would stay one pattern"));
            if (go && can) split(app);
        } else {
            ImGui::Dummy(ImVec2(bw, bh));
        }
        ImGui::SameLine(0, gap);
        if (button(TR("Close"), ImVec2(bw, bh))) closeNow = true;
        hint(TR("Closes this dialog and keeps the tune as it is"));
        if (!ImGui::IsAnyItemActive() && ImGui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows) && ImGui::IsKeyPressed(ImGuiKey_Escape, false)) closeNow = true;
    }
    if (closeNow) {
        g.opened = false;
        g.resultValid = false;
        *open = false;
        ImGui::CloseCurrentPopup();
    }
    ImGui::EndPopup();
}

}  // namespace edifon::app
