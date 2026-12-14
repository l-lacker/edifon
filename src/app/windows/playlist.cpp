// The playlist: time from left to right, where the tune is arranged from patterns, the way old FL Studio does it
// (see docs/design/ui.md). The arithmetic lives in playlist/arrange_model.h and ui/time_grid.h, the drawing in
// playlist/arrange_paint.cpp; this file lays the window out and turns the mouse and the keys into edits.
//
// Clips sit on rows; the whole area of rows is one interactive item. Every change goes through the Document, a
// drag as one gesture. The selection is view state, one flag per clip, carried along by the edits made here and
// dropped when the song changes in another way. Row names live only in this window for now: the song model has
// no place for them yet, so they are not saved with the tune.
#include "app/windows.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <map>
#include <string>
#include <vector>

#include "app/tr.h"
#include "app/windows/playlist/arrange_model.h"
#include "app/windows/playlist/arrange_view.h"
#include "core/model/edit.h"
#include "imgui.h"
#include "imgui_internal.h"
#include "ui/draw.h"
#include "ui/editor.h"
#include "ui/icons.h"
#include "ui/theme.h"
#include "ui/widgets.h"

namespace edifon::app {

using namespace edifon::ui;
using arrange::Clips;
using arrange::Layout;
using arrange::Lengths;
using core::Clip;
using core::Tick;

namespace {

const double kMinPxPerTick100 = 0.002;
const double kMaxPxPerTick100 = 0.5;
const float kMinRow100 = 24.0f;
const float kMaxRow100 = 96.0f;

enum class DragKind { None, Move, Resize, Trim, Paint, Erase, Rect, Pan, Seek, StartMarker, StopMarker, Headers, Tempo };

struct Drag {
    DragKind kind = DragKind::None;
    bool gesture = false;
    bool moved = false;
    bool changed = false;
    bool isNew = false;
    bool copy = false;
    bool add = false;
    bool wasSelected = false;
    Clips base;   // Move, Resize, Trim: as the drag began, with a new clip or the copies in
    Clips work;   // Paint, Erase: as they are now
    std::vector<std::uint8_t> before;
    int anchor = -1;
    int hitIndex = -1;
    double pressTick = 0.0, lastTick = 0.0;
    double pressCoord = 0.0, lastCoord = 0.0;  // row coordinates
    int pressRow = 0;
    ImVec2 pressMouse, lastMouse;
    bool applied = false;
    Tick appliedTicks = 0;
    int appliedRows = 0;
    Tick paintAnchor = 0, paintSlot = 1, paintLast = 0;
    int paintRow = 0;
    bool painted = false;
    double viewOrigin = 0.0, viewTop = 0.0;
    // Tempo: the change in the hand, and whether the drag moves it in time (1) or changes its value (2); 0 until
    // the mouse has gone far enough to tell
    Tick tempoTick = 0;
    double tempoBpm = 120.0;
    int tempoAxis = 0;
    int button = 0;  // the mouse button that began the drag
};

// The small boxes of the tempo lane: typing a tempo, choosing a meter, and the lane's menu.
struct TempoEdit {
    bool open = false;
    bool adding = false;   // a new change (else the one at tick)
    Tick tick = 0;
    char text[32] = {0};
};

struct MeterEdit {
    bool open = false;
    Tick tick = 0;
    int numerator = 4;
    int denominator = 4;
};

struct TempoMenu {
    bool open = false;
    Tick tick = 0;          // where the right click was, snapped
    int meter = -1;         // the meter change under it, if any
};

struct State {
    // the view
    bool placed = false;
    double origin = 0.0;
    double top = 0.0;
    double pxPerTick100 = 20.0 / 480.0;  // a beat 20 pixels wide at 100 %
    float rowHeight100 = 44.0f;
    // what is selected and being done
    std::vector<std::uint8_t> sel;
    std::uint64_t revision = 0;
    Drag drag;
    std::vector<Clip> clipboard;
    const char* gridHint = nullptr;
    // names of rows, kept here until the song has a place for them
    std::map<int, std::string> rowNames;
    int renameRow = -1;
    char renameText[96] = {0};
    bool renameFocus = false;
    // the clip menu and the pattern rename that it can open
    int menuClip = -1;
    std::uint64_t menuRevision = 0;
    bool openMenu = false;
    int renamePattern = -1;
    char patternText[96] = {0};
    bool openPatternRename = false;
    bool focusPianoRoll = false;
    TempoEdit tempoEdit;
    MeterEdit meterEdit;
    TempoMenu tempoMenu;
    bool openContext = false;  // a right click on empty rows: open their menu
    Tick contextTick = 0;
    ImRect rowsRect;           // where the rows were last drawn, for "Zoom to fit"
    // what is worked out once per change of the song
    std::uint64_t cacheRevision = 0;
    Lengths lengths;
    std::vector<arrange::PatternLook> looks;
    std::vector<arrange::Span> lampSpans, motorSpans;
};

State& state() {
    static State s;
    return s;
}

struct Ctx {
    App* app = nullptr;
    const core::Song* song = nullptr;
    const std::vector<Clip>* clips = nullptr;
    const Lengths* lengths = nullptr;
    Tick bar = 1920, beat = 480;  // at the start of the song
    Tick snap = 1920;             // the snap step at the start (a bar's length when snapping to bars): for steps
    ui::MeterGrid meter;          // where the bars are
    ui::Snapper snapper;          // what placing and dragging snap to
    Tick songLength = 0;
};

struct Pointer {
    ImVec2 mouse;
    double tick = 0.0;
    double coord = 0.0;
    int row = 0;
    bool ctrl = false, shift = false, alt = false;
};

void refreshCache(State& st, const core::Song& song, std::uint64_t revision) {
    if (st.cacheRevision == revision && !st.looks.empty() == !song.patterns.empty()) return;
    st.cacheRevision = revision;
    st.lengths = arrange::patternLengths(song);
    st.looks.assign(song.patterns.size(), arrange::PatternLook());
    for (std::size_t i = 0; i < song.patterns.size(); i++) {
        const core::Pattern* p = song.patterns[i].get();
        arrange::PatternLook& look = st.looks[i];
        if (p == nullptr) continue;
        look.contentEnd = p->contentEnd();
        look.longest.assign(p->parts.size(), 0);
        bool any = false;
        for (std::size_t ch = 0; ch < p->parts.size(); ch++) {
            const core::Part* part = p->parts[ch].get();
            if (part == nullptr) continue;
            for (const core::Note& n : part->notes) {
                look.longest[ch] = std::max(look.longest[ch], n.length);
                if (!any) look.low = look.high = n.key;
                look.low = std::min(look.low, (int)n.key);
                look.high = std::max(look.high, (int)n.key);
                any = true;
            }
        }
    }
    const std::vector<core::FlatChannel> flat = core::flatten(song);
    st.lampSpans = arrange::signalSpans(flat, song.channels, false);
    st.motorSpans = arrange::signalSpans(flat, song.channels, true);
}

void fillCtx(Ctx& c, App& app, const core::Song& song, const State& st) {
    c.app = &app;
    c.song = &song;
    c.clips = &song.playlist;
    c.lengths = &st.lengths;
    c.meter.clear();
    for (const core::MeterChange& m : song.time.meters()) ui::addMeter(c.meter, m.tick, m.numerator, m.denominator);
    c.bar = std::max<Tick>(1, ui::barLength(c.meter, 0));
    c.beat = std::max<Tick>(1, ui::beatLength(c.meter, 0));
    c.snapper.grid = &c.meter;
    c.snapper.bars = app.view.playlistSnap < 0;
    c.snapper.step = app.view.playlistSnap < 0 ? 0 : app.view.playlistSnap;
    c.snap = c.snapper.stepAt(0);
    c.songLength = core::songLength(song);
}

// --- snap choices -------------------------------------------------------------------------------------------------

struct SnapChoice {
    const char* name;
    int num, den;  // of a beat
    bool bar;
};

const SnapChoice kSnaps[] = {{"Bar", 1, 1, true},  {"Beat", 1, 1, false},
                             {"1/2 beat", 1, 2, false}, {"1/3 beat (triplet)", 1, 3, false},
                             {"1/4 beat", 1, 4, false}, {"None", 0, 1, false}};

Tick snapValue(const SnapChoice& s, Tick beat) {  // what app.view.playlistSnap holds for the choice
    if (s.bar) return -1;
    if (s.num == 0) return 0;
    return beat * s.num / s.den;
}

// --- changing the song --------------------------------------------------------------------------------------------

void commit(State& st, const Ctx& c, const char* label, const Clips& n) {
    c.app->doc.edit(label, [&](core::Song& s) { s.playlist = n.clips; });
    st.sel = arrange::keepFlags(n.flags, arrange::kSelected);
    st.revision = c.app->doc.revision();
}

void gestureClips(State& st, const Ctx& c, const Clips& n) {
    c.app->doc.gestureEdit([&](core::Song& s) { s.playlist = n.clips; });
    st.sel = arrange::keepFlags(n.flags, arrange::kSelected);
    st.revision = c.app->doc.revision();
}

void abandonDrag(State& st, App& app) {
    if (st.drag.gesture && app.doc.inGesture()) {
        app.doc.cancelGesture();
        st.sel = st.drag.before;
    } else if (st.drag.kind == DragKind::Rect) st.sel = st.drag.before;
    st.revision = app.doc.revision();
    st.drag = Drag();
}

std::vector<std::uint8_t> zeros(std::size_t n) {
    return std::vector<std::uint8_t>(n, 0);
}

Tick minClipLength(const Ctx& c) {
    return c.snap > 0 ? c.snap : std::max<Tick>(1, c.beat / 4);
}

void showPianoRoll(App& app, State& st) {
    app.view.showPianoRoll = true;
    st.focusPianoRoll = true;
}

// --- the tool row -------------------------------------------------------------------------------------------------

void toolRow(State& st, const Ctx& c) {
    App& app = *c.app;
    const Theme& t = theme();
    const float gap = px(3.0f);
    struct ToolButton {
        Tool tool;
        Icon icon;
        const char* id;
        const char* hint;
    };
    static const ToolButton tools[] = {
        {Tool::Draw, Icon::Pencil, "##draw", "Draw (P): click to place the pattern, drag a clip to move it, drag its ends to trim it"},
        {Tool::Paint, Icon::Brush, "##paint", "Paint (B): drag to lay the pattern end to end"},
        {Tool::Erase, Icon::Eraser, "##erase", "Erase (D): click or drag over clips to delete them"},
        {Tool::Select, Icon::Select, "##select", "Select (E): drag a rectangle around clips to select them"},
    };
    for (int i = 0; i < 4; i++) {
        if (i > 0) ImGui::SameLine(0, gap);
        if (iconButton(tools[i].id, tools[i].icon, app.view.playlistTool == tools[i].tool)) app.view.playlistTool = tools[i].tool;
        hint(TR(tools[i].hint));
    }
    ImGui::SameLine(0, gap);
    toolbarDivider();

    ImGui::SameLine(0, gap);
    rowLabel(TR("Snap"));
    ImGui::SameLine(0, px(5.0f));
    const char* snapText = nullptr;
    char other[32];
    for (const SnapChoice& s : kSnaps)
        if (snapValue(s, c.beat) == app.view.playlistSnap) snapText = TR(s.name);
    if (snapText == nullptr) {
        std::snprintf(other, sizeof other, TC("%d {#tick|ticks}", {(long long)c.snap}).c_str(), (int)c.snap);
        snapText = other;
    }
    ImVec2 at;
    if (chooser("##snapchooser", 0, snapText, 84, &at)) ImGui::OpenPopup("##snapmenu");
    hint(TR("The grid that clips snap to. Hold Alt while dragging to place them freely"));
    ImGui::SetNextWindowPos(at, ImGuiCond_Appearing);
    if (ImGui::BeginPopup("##snapmenu")) {
        for (const SnapChoice& s : kSnaps)
            if (ImGui::Selectable(TR(s.name), snapValue(s, c.beat) == app.view.playlistSnap, 0, ImVec2(px(110.0f), 0))) app.view.playlistSnap = snapValue(s, c.beat);
        ImGui::EndPopup();
    }
    ImGui::SameLine(0, px(8.0f));
    toolbarDivider();

    // the pattern that a click places
    ImGui::SameLine(0, gap);
    rowLabel(TR("Pattern"));
    ImGui::SameLine(0, px(5.0f));
    const core::Pattern* current = c.song->pattern(app.view.pattern);
    const std::string currentName = current != nullptr ? current->name : std::string();
    if (chooser("##patternchooser", arrange::patternInk(*c.song, app.view.pattern), currentName.c_str(), 150, &at)) ImGui::OpenPopup("##patternmenu");
    hint(TR("The pattern a click places. It is also the one the piano roll shows"));
    ImGui::SetNextWindowPos(at, ImGuiCond_Appearing);
    if (ImGui::BeginPopup("##patternmenu")) {
        for (int i = 0; i < (int)c.song->patterns.size(); i++) {
            ImGui::PushID(i);
            const core::Pattern* p = c.song->pattern(i);
            if (swatchItem("##p", arrange::patternInk(*c.song, i), p != nullptr ? p->name.c_str() : "", i == app.view.pattern, false, px(170.0f))) app.view.pattern = i;
            ImGui::PopID();
        }
        ImGui::Separator();
        if (ImGui::Selectable(TR("New pattern"), false, 0, ImVec2(px(170.0f), 0))) {
            int index = -1;
            app.doc.edit("New pattern", [&](core::Song& s) { index = core::addPattern(s, arrange::freeName(s, "Pattern", false)); });
            st.revision = app.doc.revision();
            if (index >= 0) app.view.pattern = index;
        }
        hint(TR("Add an empty pattern and choose it, to write it in the piano roll"));
        ImGui::EndPopup();
    }

    // what the song is, in words, at the right end when there is room
    char what[96];
    const int bars = c.songLength > 0 ? ui::barNumber(c.meter, (double)(c.songLength - 1)) + 1 : 0;
    const std::int64_t ms = c.song->time.ticksToMicros(c.songLength) / 1000;
    const int seconds = (int)((ms + 500) / 1000);
    if (bars == 1) std::snprintf(what, sizeof what, TR("1 bar, %d:%02d"), seconds / 60, seconds % 60);
    else std::snprintf(what, sizeof what, TC("%d {#bar|bars}, %d:%02d", {bars}).c_str(), bars, seconds / 60, seconds % 60);
    int selected = 0;
    for (std::uint8_t f : st.sel)
        if (f & arrange::kSelected) selected++;
    char selText[64] = {0};
    if (selected == 1) std::snprintf(selText, sizeof selText, "%s", TR("1 clip selected"));
    else if (selected > 1) std::snprintf(selText, sizeof selText, TC("%d {#clip|clips} selected", {selected}).c_str(), selected);
    ImGui::SameLine(0, px(12.0f));
    const float avail = ImGui::GetContentRegionAvail().x;
    const float sw = selText[0] != 0 ? ImGui::CalcTextSize(selText).x + px(14.0f) : 0.0f;
    const float tw = ImGui::CalcTextSize(what).x;
    const bool bothFit = sw + tw <= avail;
    if (bothFit || (sw > 0.0f && sw <= avail)) {
        ImGui::SetCursorPosX(ImGui::GetCursorPosX() + avail - (bothFit ? sw + tw : sw - px(14.0f)));
        if (sw > 0.0f) {
            ImGui::PushStyleColor(ImGuiCol_Text, t.c.text);
            ImGui::AlignTextToFramePadding();
            ImGui::TextUnformatted(selText);
            ImGui::PopStyleColor();
            hint(TR("How many clips are selected; Delete, Ctrl+C and Ctrl+D act on them"));
            if (bothFit) ImGui::SameLine(0, px(14.0f));
        }
        if (bothFit) {
            rowLabel(what);
            hint(TR("How long the tune is, in bars and in minutes and seconds"));
        }
    } else ImGui::NewLine();
    (void)t;
}

// --- the rows: pressing, dragging, letting go ---------------------------------------------------------------------

void eraseAlong(State& st, const Ctx& c, const Pointer& p) {
    Drag& d = st.drag;
    const float dist = std::sqrt((p.mouse.x - d.lastMouse.x) * (p.mouse.x - d.lastMouse.x) + (p.mouse.y - d.lastMouse.y) * (p.mouse.y - d.lastMouse.y));
    const int samples = 2 + (int)(dist / std::max(1.0f, (float)px(2.0f)));
    arrange::flagAlong(d.work.clips, d.work.flags, *c.lengths, d.lastTick, d.lastCoord, p.tick, p.coord, samples, arrange::kHit);
    if (!arrange::anyFlag(d.work.flags, arrange::kHit)) return;
    d.work = arrange::removeFlagged(d.work, arrange::kHit);
    gestureClips(st, c, d.work);
    d.changed = true;
}

void startErase(State& st, const Ctx& c, const Pointer& p) {
    Drag& d = st.drag;
    d.kind = DragKind::Erase;
    d.work = arrange::withFlags(*c.clips, st.sel);
    c.app->doc.beginGesture("Delete clips");
    d.gesture = true;
    eraseAlong(st, c, p);
}

void paintAt(State& st, const Ctx& c, const Pointer& p) {
    Drag& d = st.drag;
    const Tick s = ui::paintSlot(d.paintAnchor, d.paintSlot, p.tick);
    if (s < 0 || (d.painted && s == d.paintLast)) return;
    Tick from = s, step = d.paintSlot;
    if (d.painted) {
        step = s > d.paintLast ? d.paintSlot : -d.paintSlot;
        from = d.paintLast + step;
    }
    bool changed = false;
    for (int guard = 0; guard < 512; guard++) {
        const Tick q = from + step * guard;
        if (q >= 0 && !arrange::rowBusy(d.work.clips, *c.lengths, d.paintRow, q, q + d.paintSlot)) {
            Clip clip;
            clip.pattern = c.app->view.pattern;
            clip.start = q;
            clip.row = d.paintRow;
            arrange::insertClip(d.work, clip, 0);
            changed = true;
        }
        if (q == s) break;
    }
    d.paintLast = s;
    d.painted = true;
    if (changed) {
        gestureClips(st, c, d.work);
        d.changed = true;
    }
}

void startClipDrag(State& st, const Ctx& c, const arrange::ClipHit& hit, const Pointer& p) {
    Drag& d = st.drag;
    App& app = *c.app;
    const std::vector<Clip>& clips = *c.clips;
    std::vector<std::uint8_t> flags = st.sel;
    flags.resize(clips.size(), 0);
    d.wasSelected = (flags[(std::size_t)hit.index] & arrange::kSelected) != 0;
    bool selected = d.wasSelected;
    if (app.view.playlistTool == Tool::Select && !selected) {
        flags = zeros(clips.size());
        flags[(std::size_t)hit.index] = arrange::kSelected;
        selected = true;
        st.sel = flags;
    }
    d.before = st.sel;
    for (std::size_t i = 0; i < clips.size(); i++)
        if (selected ? (flags[i] & arrange::kSelected) != 0 : (int)i == hit.index) flags[i] |= arrange::kMoving;
    Clips base = arrange::withFlags(clips, flags);
    const Clip grabbed = clips[(std::size_t)hit.index];
    d.copy = p.shift && hit.part == arrange::ClipPart::Body;
    if (d.copy) base = arrange::withCopies(base, arrange::kMoving);
    d.anchor = -1;
    for (std::size_t i = 0; i < base.clips.size(); i++) {
        const Clip& x = base.clips[i];
        if ((base.flags[i] & arrange::kMoving) && x.start == grabbed.start && x.row == grabbed.row && x.pattern == grabbed.pattern && x.offset == grabbed.offset) {
            d.anchor = (int)i;
            break;
        }
    }
    if (d.anchor < 0) {
        st.drag = Drag();
        return;
    }
    d.base = base;
    d.kind = hit.part == arrange::ClipPart::Right ? DragKind::Resize : (hit.part == arrange::ClipPart::Left ? DragKind::Trim : DragKind::Move);
    app.doc.beginGesture(d.kind == DragKind::Resize ? "Change clip length" : d.kind == DragKind::Trim ? "Trim clip start" : (d.copy ? "Copy clips" : "Move clips"));
    d.gesture = true;
    // the pattern of the clip in hand becomes the current one, as in FL Studio: the piano roll shows it
    if (grabbed.pattern >= 0 && grabbed.pattern < (int)c.song->patterns.size()) app.view.pattern = grabbed.pattern;
}

void startPlace(State& st, const Ctx& c, const Pointer& p) {
    Drag& d = st.drag;
    App& app = *c.app;
    if (c.song->pattern(app.view.pattern) == nullptr) {
        st.drag = Drag();
        return;
    }
    Tick start = p.alt ? (Tick)std::floor(p.tick) : c.snapper.floor(p.tick);
    if (start < 0) start = 0;
    Clip clip;
    clip.pattern = app.view.pattern;
    clip.start = start;
    clip.row = std::max(0, std::min(arrange::kMaxRow, p.row));
    Clips base = arrange::withFlags(*c.clips, zeros(c.clips->size()));
    d.before = base.flags;
    d.anchor = arrange::insertClip(base, clip, arrange::kMoving);
    d.base = base;
    d.kind = DragKind::Move;
    d.isNew = true;
    d.changed = true;
    d.applied = true;
    app.doc.beginGesture("Place pattern");
    d.gesture = true;
    gestureClips(st, c, base);
}

void pressRows(State& st, const Ctx& c, int button, const Pointer& p, float edgeTicks, const arrange::PaintFrame& f) {
    Drag& d = st.drag;
    App& app = *c.app;
    d = Drag();
    d.pressTick = d.lastTick = p.tick;
    d.pressCoord = d.lastCoord = p.coord;
    d.pressRow = p.row;
    d.pressMouse = d.lastMouse = p.mouse;
    d.before = st.sel;
    d.button = button;
    if (button == ImGuiMouseButton_Middle) {
        d.kind = DragKind::Pan;
        d.viewOrigin = st.origin;
        d.viewTop = st.top;
        return;
    }
    const arrange::ClipHit hit = arrange::hitClip(*c.clips, *c.lengths, p.tick, p.row, edgeTicks);
    d.hitIndex = hit.index;
    const Tool tool = app.view.playlistTool;
    if (button == ImGuiMouseButton_Right || (button == ImGuiMouseButton_Left && tool == Tool::Erase)) {
        startErase(st, c, p);
        return;
    }
    if (button != ImGuiMouseButton_Left) return;
    // a double click on a clip opens its pattern in the piano roll
    if (hit.index >= 0 && ImGui::GetIO().MouseClickedCount[0] >= 2) {
        app.view.pattern = (*c.clips)[(std::size_t)hit.index].pattern;
        // the rack shows the pattern; the piano roll shows a channel that plays in it
        app.view.channel = arrange::channelToShow(*c.song, app.view.pattern, app.view.channel);
        showPianoRoll(app, st);
        return;
    }
    // the small arrow on a clip's title opens its menu
    if (hit.index >= 0 && !p.ctrl) {
        const ImRect arrow = arrange::menuArrowRect(f, (*c.clips)[(std::size_t)hit.index], (float)f.time.pxPerTick * (float)edgeTicks);
        if (arrow.Contains(p.mouse)) {
            st.menuClip = hit.index;
            st.menuRevision = app.doc.revision();
            st.openMenu = true;
            app.view.pattern = (*c.clips)[(std::size_t)hit.index].pattern;
            return;
        }
    }
    if (p.ctrl) {
        d.kind = DragKind::Rect;
        d.add = true;
        return;
    }
    if (hit.index >= 0) {
        startClipDrag(st, c, hit, p);
        return;
    }
    if (tool == Tool::Select) {
        d.kind = DragKind::Rect;
        return;
    }
    if (tool == Tool::Paint) {
        if (c.song->pattern(app.view.pattern) == nullptr) {
            st.drag = Drag();
            return;
        }
        d.kind = DragKind::Paint;
        d.work = arrange::withFlags(*c.clips, st.sel);
        d.paintSlot = std::max<Tick>(1, arrange::wholeOf(*c.lengths, app.view.pattern));
        d.paintAnchor = std::max<Tick>(0, p.alt ? (Tick)std::floor(p.tick) : c.snapper.floor(p.tick));
        d.paintRow = std::max(0, std::min(arrange::kMaxRow, p.row));
        app.doc.beginGesture("Paint clips");
        d.gesture = true;
        paintAt(st, c, p);
        return;
    }
    startPlace(st, c, p);
}

void dragRows(State& st, const Ctx& c, const Pointer& p, const ui::TimeAxis& ta, const arrange::RowAxis& ra) {
    Drag& d = st.drag;
    const float dx = p.mouse.x - d.pressMouse.x, dy = p.mouse.y - d.pressMouse.y;
    if (!d.moved && dx * dx + dy * dy >= px(3.0f) * px(3.0f)) d.moved = true;
    const double raw = p.tick - d.pressTick;
    switch (d.kind) {
        case DragKind::Pan:
            st.origin = d.viewOrigin - (double)dx / ta.pxPerTick;
            st.top = d.viewTop - (double)dy / ra.rowHeight;
            break;
        case DragKind::Move: {
            if (!d.moved && !d.isNew) break;
            const Clip& a = d.base.clips[(std::size_t)d.anchor];
            Tick dt = p.alt ? (Tick)std::floor(raw + 0.5) : c.snapper.delta(a.start, raw);
            int dr = (int)std::floor(p.coord) - d.pressRow;
            arrange::clampMove(d.base, arrange::kMoving, &dt, &dr);
            if (d.applied && dt == d.appliedTicks && dr == d.appliedRows) break;
            gestureClips(st, c, arrange::moveClips(d.base, arrange::kMoving, dt, dr));
            d.applied = true;
            d.appliedTicks = dt;
            d.appliedRows = dr;
            d.changed = d.isNew || dt != 0 || dr != 0;
            break;
        }
        case DragKind::Resize: {
            if (!d.moved) break;
            const Clip& a = d.base.clips[(std::size_t)d.anchor];
            const Tick dl = p.alt ? (Tick)std::floor(raw + 0.5) : c.snapper.delta(arrange::clipEnd(a, *c.lengths), raw);
            if (d.applied && dl == d.appliedTicks) break;
            const Clips r = arrange::resizeClips(d.base, arrange::kMoving, dl, *c.lengths, minClipLength(c));
            gestureClips(st, c, r);
            d.applied = true;
            d.appliedTicks = dl;
            d.changed = !arrange::sameClips(r.clips, d.base.clips);
            break;
        }
        case DragKind::Trim: {
            if (!d.moved) break;
            const Clip& a = d.base.clips[(std::size_t)d.anchor];
            const Tick dt = p.alt ? (Tick)std::floor(raw + 0.5) : c.snapper.delta(a.start, raw);
            if (d.applied && dt == d.appliedTicks) break;
            const Clips r = arrange::trimClips(d.base, arrange::kMoving, dt, *c.lengths, minClipLength(c));
            gestureClips(st, c, r);
            d.applied = true;
            d.appliedTicks = dt;
            d.changed = !arrange::sameClips(r.clips, d.base.clips);
            break;
        }
        case DragKind::Paint: paintAt(st, c, p); break;
        case DragKind::Erase: eraseAlong(st, c, p); break;
        case DragKind::Rect: {
            if (!d.moved) break;
            std::vector<std::uint8_t> s = d.add ? arrange::keepFlags(d.before, arrange::kSelected) : zeros(c.clips->size());
            s.resize(c.clips->size(), 0);
            arrange::flagRect(*c.clips, s, *c.lengths, d.pressTick, p.tick, (int)std::floor(d.pressCoord), (int)std::floor(p.coord), arrange::kSelected);
            st.sel = s;
            break;
        }
        default: break;
    }
    d.lastTick = p.tick;
    d.lastCoord = p.coord;
    d.lastMouse = p.mouse;
}

void releaseRows(State& st, const Ctx& c) {
    Drag& d = st.drag;
    App& app = *c.app;
    switch (d.kind) {
        case DragKind::Move:
        case DragKind::Resize:
        case DragKind::Trim:
            if (d.changed) app.doc.endGesture();
            else {
                app.doc.cancelGesture();
                st.sel = d.before;
                if (!d.moved && app.view.playlistTool == Tool::Select && d.wasSelected && d.hitIndex >= 0 && d.hitIndex < (int)c.clips->size()) {
                    st.sel = zeros(c.clips->size());
                    st.sel[(std::size_t)d.hitIndex] = arrange::kSelected;
                }
            }
            break;
        case DragKind::Paint:
        case DragKind::Erase:
            if (d.changed) app.doc.endGesture();
            else {
                app.doc.cancelGesture();
                st.sel = d.before;
                // a right click that deleted nothing, on empty rows: their menu
                if (d.kind == DragKind::Erase && d.button == ImGuiMouseButton_Right && !d.moved && d.hitIndex < 0) {
                    st.openContext = true;
                    st.contextTick = std::max<Tick>(0, c.snapper.floor(d.pressTick));
                }
            }
            break;
        case DragKind::Rect:
            if (!d.moved) {
                st.sel.resize(c.clips->size(), 0);
                if (d.add) {
                    if (d.hitIndex >= 0 && d.hitIndex < (int)st.sel.size()) st.sel[(std::size_t)d.hitIndex] ^= arrange::kSelected;
                } else st.sel = zeros(c.clips->size());
            }
            break;
        default: break;
    }
    st.revision = app.doc.revision();
    st.drag = Drag();
}

const char* rowsHint(const State& st, const Ctx& c, const arrange::ClipHit& hit, bool onArrow, bool ctrl) {
    const Tool tool = c.app->view.playlistTool;
    if (ctrl) return TR("Drag to add clips to the selection, click a clip to add or remove it");
    if (tool == Tool::Erase) return TR("Click or drag over clips to delete them");
    if (hit.index >= 0) {
        if (onArrow) return TR("Click for the clip's menu: mute, make unique, rename, colour, delete");
        const bool selected = hit.index < (int)st.sel.size() && (st.sel[(std::size_t)hit.index] & arrange::kSelected) != 0;
        if (hit.part == arrange::ClipPart::Right) return TR("Drag to change where the clip ends, right-click deletes");
        if (hit.part == arrange::ClipPart::Left) return TR("Drag to trim the start of the clip, right-click deletes");
        // the pattern's name first: a narrow clip has no room to show it
        const core::Pattern* p = hit.index < (int)c.clips->size() ? c.song->pattern((*c.clips)[(std::size_t)hit.index].pattern) : nullptr;
        static char text[400];
        std::snprintf(text, sizeof text, selected ? TR("%s: drag to move the selected clips (Shift copies), double-click opens the pattern, right-click deletes")
                                                  : TR("%s: drag to move the clip (Shift copies), double-click opens the pattern, right-click deletes"),
                      p != nullptr && !p->name.empty() ? p->name.c_str() : TR("Pattern"));
        return text;
    }
    switch (tool) {
        case Tool::Paint: return TR("Drag to lay the pattern end to end, right-drag deletes");
        case Tool::Select: return TR("Drag to select clips, click to clear the selection");
        default: return TR("Click to place the pattern, right-drag deletes, Ctrl+drag selects");
    }
}

// Shows the whole song, as large as it fits, and the rows in use.
void zoomToFit(State& st, const Ctx& c) {
    if (st.rowsRect.GetWidth() < 10.0f || st.rowsRect.GetHeight() < 10.0f) return;
    const Theme& t = theme();
    const double to = (double)std::max<Tick>(ui::barCeil(c.meter, (double)c.songLength), c.bar);
    st.pxPerTick100 = ui::clampD((double)st.rowsRect.GetWidth() / to / (double)t.scale, kMinPxPerTick100, kMaxPxPerTick100);
    st.origin = 0.0;
    int used = 1;
    for (const Clip& clip : *c.clips) used = std::max(used, (int)clip.row + 1);
    st.rowHeight100 = std::max(kMinRow100, std::min(kMaxRow100, (float)((double)st.rowsRect.GetHeight() / (double)used / (double)t.scale)));
    st.top = 0.0;
    st.placed = true;
}

void rowsMenu(State& st, const Ctx& c) {
    if (st.openContext) {
        ImGui::OpenPopup("##rowsmenu");
        st.openContext = false;
    }
    if (!ImGui::BeginPopup("##rowsmenu")) return;
    if (ImGui::MenuItem(TR("Paste here"), "Ctrl+V", false, !st.clipboard.empty()))
        commit(st, c, "Paste clips", arrange::pasteAt(arrange::withFlags(*c.clips, st.sel), st.clipboard, st.contextTick, (int)c.song->patterns.size()));
    hint(TR("Put the copied clips here"));
    if (ImGui::MenuItem(TR("Select all"), "Ctrl+A", false, !c.clips->empty())) st.sel.assign(c.clips->size(), arrange::kSelected);
    hint(TR("Select every clip"));
    if (ImGui::MenuItem(TR("Zoom to fit"), "Ctrl+F")) zoomToFit(st, c);
    hint(TR("Show the whole tune, as large as it fits"));
    ImGui::EndPopup();
}

// --- the keys -----------------------------------------------------------------------------------------------------

void shortcuts(State& st, const Ctx& c) {
    if (!ImGui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows)) return;
    ImGuiIO& io = ImGui::GetIO();
    if (io.WantTextInput) return;
    if (st.drag.kind != DragKind::None) {
        if (ImGui::IsKeyPressed(ImGuiKey_Escape, false)) abandonDrag(st, *c.app);
        return;
    }
    App& app = *c.app;
    const bool any = arrange::anyFlag(st.sel, arrange::kSelected);
    const Clips cur = arrange::withFlags(*c.clips, st.sel);  // the playlist is short: copying it is cheap
    if (io.KeyCtrl && !io.KeyAlt) {
        if (ImGui::IsKeyPressed(ImGuiKey_A, false)) st.sel.assign(c.clips->size(), arrange::kSelected);
        if (ImGui::IsKeyPressed(ImGuiKey_F, false)) zoomToFit(st, c);
        if (ImGui::IsKeyPressed(ImGuiKey_C, false) && any) st.clipboard = arrange::copyFlagged(cur, arrange::kSelected);
        if (ImGui::IsKeyPressed(ImGuiKey_X, false) && any) {
            st.clipboard = arrange::copyFlagged(cur, arrange::kSelected);
            commit(st, c, "Cut clips", arrange::removeFlagged(cur, arrange::kSelected));
        }
        if (ImGui::IsKeyPressed(ImGuiKey_V, false) && !st.clipboard.empty())
            commit(st, c, "Paste clips", arrange::pasteAt(cur, st.clipboard, app.view.songMode ? app.player.position() : 0, (int)c.song->patterns.size()));
        if (ImGui::IsKeyPressed(ImGuiKey_D, false) && any) commit(st, c, "Repeat clips", arrange::repeatFlagged(cur, arrange::kSelected, c.snap, *c.lengths));
        return;
    }
    if (io.KeyAlt) return;
    if ((ImGui::IsKeyPressed(ImGuiKey_Delete, false) || ImGui::IsKeyPressed(ImGuiKey_Backspace, false)) && any)
        commit(st, c, "Delete clips", arrange::removeFlagged(cur, arrange::kSelected));
    if (ImGui::IsKeyPressed(ImGuiKey_Escape, false)) st.sel = zeros(c.clips->size());
    if (any) {
        Tick dt = 0;
        int dr = 0;
        const Tick step = c.snap > 0 ? c.snap : c.beat;
        if (ImGui::IsKeyPressed(ImGuiKey_UpArrow, true)) dr = -1;
        if (ImGui::IsKeyPressed(ImGuiKey_DownArrow, true)) dr = 1;
        if (ImGui::IsKeyPressed(ImGuiKey_RightArrow, true)) dt = step;
        if (ImGui::IsKeyPressed(ImGuiKey_LeftArrow, true)) dt = -step;
        if (dt != 0 || dr != 0) arrange::clampMove(cur, arrange::kSelected, &dt, &dr);
        if (dt != 0 || dr != 0) commit(st, c, "Move clips", arrange::moveClips(cur, arrange::kSelected, dt, dr));
    }
    if (!io.KeyShift) {
        if (ImGui::IsKeyPressed(ImGuiKey_P, false)) app.view.playlistTool = Tool::Draw;
        if (ImGui::IsKeyPressed(ImGuiKey_B, false)) app.view.playlistTool = Tool::Paint;
        if (ImGui::IsKeyPressed(ImGuiKey_D, false)) app.view.playlistTool = Tool::Erase;
        if (ImGui::IsKeyPressed(ImGuiKey_E, false)) app.view.playlistTool = Tool::Select;
    }
}

// --- the clip menu and the small dialogs --------------------------------------------------------------------------

void clipMenu(State& st, const Ctx& c) {
    App& app = *c.app;
    if (st.openMenu) {
        ImGui::OpenPopup("##clipmenu");
        st.openMenu = false;
    }
    if (!ImGui::BeginPopup("##clipmenu")) return;
    // the menu belongs to the song as it was when it opened
    if (st.menuRevision != app.doc.revision() || st.menuClip < 0 || st.menuClip >= (int)c.clips->size()) {
        ImGui::CloseCurrentPopup();
        ImGui::EndPopup();
        return;
    }
    const int index = st.menuClip;
    const Clip clip = (*c.clips)[(std::size_t)index];
    // Mute and Delete act on the whole selection when the clip belongs to it
    const bool inSelection = index < (int)st.sel.size() && (st.sel[(std::size_t)index] & arrange::kSelected) != 0;
    std::vector<std::uint8_t> targets = inSelection ? arrange::keepFlags(st.sel, arrange::kSelected) : zeros(c.clips->size());
    if (!inSelection) targets[(std::size_t)index] = arrange::kSelected;
    if (ImGui::MenuItem(clip.muted ? TR("Unmute") : TR("Mute"))) {
        Clips n = arrange::withFlags(*c.clips, st.sel);
        for (std::size_t i = 0; i < n.clips.size(); i++)
            if (targets[i]) n.clips[i].muted = !clip.muted;
        commit(st, c, clip.muted ? "Unmute clip" : "Mute clip", n);
    }
    hint(clip.muted ? TR("Let the clip play again") : TR("Keep the clip where it is but do not play it"));
    if (ImGui::MenuItem(TR("Make unique"))) {
        int fresh = -1;
        app.doc.edit("Make pattern unique", [&](core::Song& s) { fresh = arrange::makeUnique(s, index); });
        st.revision = app.doc.revision();
        if (fresh >= 0) app.view.pattern = fresh;
    }
    hint(TR("Give this clip a copy of the pattern, so that editing it changes only this clip"));
    if (ImGui::MenuItem(TR("Rename pattern..."))) {
        const core::Pattern* p = c.song->pattern(clip.pattern);
        st.renamePattern = clip.pattern;
        std::snprintf(st.patternText, sizeof st.patternText, "%s", p != nullptr ? p->name.c_str() : "");
        st.openPatternRename = true;
    }
    hint(TR("Give the pattern of this clip another name; every clip of it shows the new name"));
    if (ImGui::BeginMenu(TR("Colour"))) {
        const core::Pattern* p = c.song->pattern(clip.pattern);
        const std::uint32_t now = p != nullptr ? p->color : 0;
        auto setColor = [&](std::uint32_t argb) {
            const int pi = clip.pattern;
            app.doc.edit("Change pattern colour", [&](core::Song& s) {
                if (s.pattern(pi) != nullptr) core::editPattern(s, pi).color = argb;
            });
            st.revision = app.doc.revision();
        };
        if (swatchItem("##auto", arrange::patternInk(*c.song, clip.pattern), TR("Automatic"), now == 0, false, px(140.0f)) && p != nullptr) setColor(0);
        hint(TR("The colour that goes with the pattern's number"));
        for (int i = 0; i < 16; i++) {
            ImGui::PushID(i);
            const ImU32 col = channelColor(i);
            char name[32];
            std::snprintf(name, sizeof name, TR("Colour %d"), i + 1);
            if (swatchItem("##c", col, name, now == arrange::toArgb(col), false, px(140.0f))) setColor(arrange::toArgb(col));
            ImGui::PopID();
        }
        ImGui::EndMenu();
    }
    hint(TR("The colour of the pattern's clips"));
    ImGui::Separator();
    if (ImGui::MenuItem(TR("Delete"))) commit(st, c, "Delete clips", arrange::removeFlagged(arrange::withFlags(*c.clips, targets), arrange::kSelected));
    hint(TR("Take the clip out of the playlist; the pattern stays"));
    ImGui::EndPopup();
}

void patternRename(State& st, const Ctx& c) {
    App& app = *c.app;
    if (st.openPatternRename) {
        ImGui::OpenPopup("##renamepattern");
        st.openPatternRename = false;
        st.renameFocus = true;
    }
    if (!ImGui::BeginPopup("##renamepattern")) return;
    label(TR("Name of the pattern"));
    if (st.renameFocus) {
        ImGui::SetKeyboardFocusHere();
        st.renameFocus = false;
    }
    ImGui::SetNextItemWidth(px(200.0f));
    const bool enter = ImGui::InputText("##name", st.patternText, sizeof st.patternText, ImGuiInputTextFlags_EnterReturnsTrue | ImGuiInputTextFlags_AutoSelectAll);
    hint(TR("Type the name and press Enter"));
    if (enter) {
        const int pi = st.renamePattern;
        const std::string name = st.patternText;
        const core::Pattern* p = c.song->pattern(pi);
        if (p != nullptr && p->name != name) {
            app.doc.edit("Rename pattern", [&](core::Song& s) {
                if (s.pattern(pi) != nullptr) core::editPattern(s, pi).name = name;
            });
            st.revision = app.doc.revision();
        }
        ImGui::CloseCurrentPopup();
    }
    ImGui::EndPopup();
}

void rowRename(State& st) {
    if (st.renameRow < 0) return;
    if (!ImGui::IsPopupOpen("##renamerow")) {
        ImGui::OpenPopup("##renamerow");
        st.renameFocus = true;
    }
    if (!ImGui::BeginPopup("##renamerow")) {
        st.renameRow = -1;
        return;
    }
    char caption[64];
    std::snprintf(caption, sizeof caption, TR("Name of row %d"), st.renameRow + 1);
    label(caption);
    if (st.renameFocus) {
        ImGui::SetKeyboardFocusHere();
        st.renameFocus = false;
    }
    ImGui::SetNextItemWidth(px(200.0f));
    const bool enter = ImGui::InputText("##name", st.renameText, sizeof st.renameText, ImGuiInputTextFlags_EnterReturnsTrue | ImGuiInputTextFlags_AutoSelectAll);
    hint(TR("Type the name and press Enter; an empty name shows the number again"));
    if (enter) {
        if (st.renameText[0] == 0) st.rowNames.erase(st.renameRow);
        else st.rowNames[st.renameRow] = st.renameText;
        st.renameRow = -1;
        ImGui::CloseCurrentPopup();
    }
    ImGui::EndPopup();
}

// --- the tempo lane's boxes ---------------------------------------------------------------------------------------

void tempoBoxes(State& st, const Ctx& c) {
    App& app = *c.app;
    const Theme& t = theme();
    // the lane's menu
    if (st.tempoMenu.open) {
        ImGui::OpenPopup("##tempomenu");
        st.tempoMenu.open = false;
    }
    if (ImGui::BeginPopup("##tempomenu")) {
        const Tick at = st.tempoMenu.tick;
        if (ImGui::MenuItem(TR("Add a tempo change here..."))) {
            st.tempoEdit.open = true;
            st.tempoEdit.adding = true;
            st.tempoEdit.tick = at;
            arrange::tempoText(c.song->time.bpmAt(at), st.tempoEdit.text, sizeof st.tempoEdit.text);
        }
        hint(TR("From here on the tune goes at another tempo"));
        if (ImGui::MenuItem(TR("Change meter here..."))) {
            st.meterEdit.open = true;
            st.meterEdit.tick = at;
            const std::vector<core::MeterChange>& m = c.song->time.meters();
            int num = 4, den = 4;
            for (const core::MeterChange& x : m)
                if (x.tick <= at) {
                    num = x.numerator;
                    den = x.denominator;
                }
            st.meterEdit.numerator = num;
            st.meterEdit.denominator = den;
        }
        hint(TR("From here on bars have another number of beats; a new bar starts here"));
        if (st.tempoMenu.meter > 0) {
            ImGui::Separator();
            if (ImGui::MenuItem(TR("Remove this meter change"))) {
                app.doc.edit("Remove meter change", [&](core::Song& s) { s.time.removeMeter(at); });
                st.revision = app.doc.revision();
            }
            hint(TR("The bars go on in the meter before this change"));
        }
        ImGui::EndPopup();
    }
    // typing a tempo
    if (st.tempoEdit.open) {
        ImGui::OpenPopup("##tempoedit");
        st.tempoEdit.open = false;
        st.renameFocus = true;
    }
    if (ImGui::BeginPopup("##tempoedit")) {
        label(TR("Tempo in beats per minute"));
        if (st.renameFocus) {
            ImGui::SetKeyboardFocusHere();
            st.renameFocus = false;
        }
        ImGui::SetNextItemWidth(px(120.0f));
        const bool enter = ImGui::InputText("##bpm", st.tempoEdit.text, sizeof st.tempoEdit.text, ImGuiInputTextFlags_EnterReturnsTrue | ImGuiInputTextFlags_AutoSelectAll | ImGuiInputTextFlags_CharsScientific);
        hint(TR("Type the tempo and press Enter, from 20 to 400"));
        double bpm = 0.0;
        const bool valid = arrange::parseNumber(st.tempoEdit.text, &bpm) && bpm >= arrange::kMinBpm && bpm <= arrange::kMaxBpm;
        if (!valid) {
            ImGui::PushStyleColor(ImGuiCol_Text, t.c.bad);
            ImGui::TextUnformatted(TR("A number from 20 to 400, please."));
            ImGui::PopStyleColor();
        }
        if (enter && valid) {
            const Tick at = st.tempoEdit.tick;
            app.doc.edit(st.tempoEdit.adding ? "Add tempo change" : "Change tempo", [&](core::Song& s) { s.time.setTempoBpm(at, bpm); });
            st.revision = app.doc.revision();
            ImGui::CloseCurrentPopup();
        }
        ImGui::EndPopup();
    }
    // choosing a meter
    if (st.meterEdit.open) {
        ImGui::OpenPopup("##meteredit");
        st.meterEdit.open = false;
    }
    if (ImGui::BeginPopup("##meteredit")) {
        label(TR("Beats in a bar, and what a beat is"));
        ImGui::SetNextItemWidth(px(90.0f));
        ImGui::InputInt("##num", &st.meterEdit.numerator, 1, 1);
        st.meterEdit.numerator = std::max(1, std::min(32, st.meterEdit.numerator));
        hint(TR("How many beats a bar has"));
        ImGui::SameLine(0, px(6.0f));
        static const int dens[] = {2, 4, 8, 16};
        for (int d : dens) {
            char text[8];
            std::snprintf(text, sizeof text, "/%d", d);
            bool on = st.meterEdit.denominator == d;
            ImGui::PushID(d);
            if (toggleButton(text, &on)) st.meterEdit.denominator = d;
            ImGui::PopID();
            hint(d == 4 ? TR("A beat is a quarter note") : d == 8 ? TR("A beat is an eighth note") : d == 2 ? TR("A beat is a half note") : TR("A beat is a sixteenth note"));
            ImGui::SameLine(0, px(2.0f));
        }
        ImGui::NewLine();
        if (primaryButton(TR("OK"))) {
            const Tick at = st.meterEdit.tick;
            const int num = st.meterEdit.numerator, den = st.meterEdit.denominator;
            if (arrange::meterDenominatorOk(den)) {
                app.doc.edit("Change meter", [&](core::Song& s) { s.time.setMeter(at, num, den); });
                st.revision = app.doc.revision();
            }
            ImGui::CloseCurrentPopup();
        }
        hint(TR("Change the meter from here on"));
        ImGui::SameLine(0, px(6.0f));
        if (button(TR("Cancel"))) ImGui::CloseCurrentPopup();
        hint(TR("Leave the meter as it is"));
        ImGui::EndPopup();
    }
}

// --- what an empty playlist says ----------------------------------------------------------------------------------

bool anyNotes(const core::Song& song) {
    for (const auto& p : song.patterns)
        if (p)
            for (const auto& part : p->parts)
                if (part && !part->notes.empty()) return true;
    return false;
}

// In the middle of the rows when there is nothing to arrange yet: how it works, and the control that does it.
void emptyHelp(State& st, const Ctx& c, const ImRect& rows) {
    App& app = *c.app;
    const Theme& t = theme();
    const bool notes = anyNotes(*c.song);
    const Tool tool = app.view.playlistTool;
    const bool placing = tool == Tool::Draw || tool == Tool::Paint;
    const char* text = !notes ? TR("Patterns are written in the piano roll and placed here.")
                     : placing ? TR("Click on a row to place the pattern.")
                               : TR("Nothing is placed yet.");
    const char* action = !notes ? TR("Open the piano roll") : TR("Place patterns");
    const bool button = !notes || !placing;
    const float pad = px(12.0f), icon = px(16.0f), gap = px(8.0f);
    const ImVec2 ts = ImGui::CalcTextSize(text);
    float buttonW = 0.0f;
    if (button) {
        ImGui::PushFont(t.f.bold, 0.0f);  // the main action is written in bold
        buttonW = ImGui::CalcTextSize(action).x + ImGui::GetStyle().FramePadding.x * 2.0f + px(12.0f);
        ImGui::PopFont();
    }
    const float w = std::floor(pad + icon + gap + ts.x + (button ? gap + buttonW : 0.0f) + pad);
    const float h = std::floor(t.rowHeight + px(14.0f));
    if (w > rows.GetWidth() - px(8.0f) || h > rows.GetHeight() - px(8.0f)) return;
    const ImVec2 a(std::floor(rows.GetCenter().x - w * 0.5f), std::floor(rows.GetCenter().y - h * 0.5f)), b(a.x + w, a.y + h);
    ImDrawList* dl = ImGui::GetWindowDrawList();
    drawShadow(dl, a, b, px(4.0f), px(6.0f), 0.45f);
    drawSurface(dl, a, b, Surface::Raised, t.c.panel, px(4.0f));
    const float cy = std::floor((a.y + b.y) * 0.5f);
    drawIcon(dl, !notes ? Icon::Keys : Icon::Playlist, ImVec2(a.x + pad + icon * 0.5f, cy + 0.5f), icon, t.c.accent);
    const ImVec2 ta(a.x + pad + icon + gap, a.y), tb(ta.x + ts.x + 1.0f, b.y);
    drawTextIn(dl, ta + ImVec2(0, 1), tb + ImVec2(0, 1), t.c.textShade, text, ImVec2(0.0f, 0.5f));
    drawTextIn(dl, ta, tb, t.c.textBright, text, ImVec2(0.0f, 0.5f));
    if (button) {
        ImGui::SetCursorScreenPos(ImVec2(tb.x + gap, std::floor(cy - t.rowHeight * 0.5f)));
        if (primaryButton(action, ImVec2(buttonW, t.rowHeight))) {
            if (!notes) showPianoRoll(app, st);
            else app.view.playlistTool = Tool::Draw;
        }
        hint(!notes ? TR("Show the piano roll to write the notes of a pattern") : TR("Take the Draw tool to place patterns"));
    }
}

// --- the editor ---------------------------------------------------------------------------------------------------

Layout layoutEditor(ImVec2 origin, ImVec2 avail) {
    const float hw = px(64.0f), rulerH = px(24.0f), laneH = px(16.0f), tempoH = px(20.0f);
    const float sb = std::floor(ImGui::GetStyle().ScrollbarSize);
    const float x0 = std::floor(origin.x), y0 = std::floor(origin.y);
    const float x1 = std::floor(origin.x + avail.x), y1 = std::floor(origin.y + avail.y);
    const float gx0 = x0 + hw, gx1 = x1 - sb;
    const float gy0 = y0 + rulerH + tempoH;
    const float motorY = y1 - sb - laneH, lampY = motorY - laneH;
    Layout L;
    L.corner = ImRect(x0, y0, gx0, y0 + rulerH);
    L.ruler = ImRect(gx0, y0, gx1, y0 + rulerH);
    L.tempoSide = ImRect(x0, y0 + rulerH, gx0, gy0);
    L.tempo = ImRect(gx0, y0 + rulerH, gx1, gy0);
    L.headers = ImRect(x0, gy0, gx0, lampY);
    L.rows = ImRect(gx0, gy0, gx1, lampY);
    L.vscroll = ImRect(gx1, gy0, x1, lampY);
    L.lampSide = ImRect(x0, lampY, gx0, motorY);
    L.lamp = ImRect(gx0, lampY, gx1, motorY);
    L.motorSide = ImRect(x0, motorY, gx0, y1 - sb);
    L.motor = ImRect(gx0, motorY, gx1, y1 - sb);
    L.hscroll = ImRect(gx0, y1 - sb, gx1, y1);
    L.scrollCorner = ImRect(gx1, lampY, x1, y1);
    return L;
}

void editor(State& st, Ctx c) {
    App& app = *c.app;
    const Theme& t = theme();
    ImGuiIO& io = ImGui::GetIO();
    const ImVec2 origin = ImGui::GetCursorScreenPos();
    const ImVec2 avail = ImGui::GetContentRegionAvail();
    if (avail.x < px(64.0f) + px(120.0f) || avail.y < px(24.0f) + px(32.0f) + ImGui::GetStyle().ScrollbarSize + px(60.0f)) {
        label(TR("Make the window larger to see the arrangement."));
        return;
    }
    const Layout L = layoutEditor(origin, avail);
    st.rowsRect = L.rows;
    ui::TimeAxis ta;
    arrange::RowAxis ra;
    auto axes = [&]() {
        ta.origin = st.origin;
        ta.pxPerTick = st.pxPerTick100 * (double)t.scale;
        ta.left = L.rows.Min.x;
        ra.top = st.top;
        ra.rowHeight = std::max(12.0f, (float)px(st.rowHeight100));
        ra.y0 = L.rows.Min.y;
    };
    axes();
    const int rowCount = arrange::rowsShown(*c.clips);

    arrange::PaintFrame f;
    f.L = L;
    f.time = ta;
    f.rows = ra;
    f.rowCount = rowCount;
    f.song = c.song;
    f.lengths = c.lengths;

    Pointer p;
    p.mouse = io.MousePos;
    p.tick = ta.tickAt(p.mouse.x);
    p.coord = ra.coordAt(p.mouse.y);
    p.row = (int)std::floor(p.coord);
    p.ctrl = io.KeyCtrl;
    p.shift = io.KeyShift;
    p.alt = io.KeyAlt;
    const float edgePx = (float)px(6.0f);
    const float edgeTicks = (float)ta.ticksFor(edgePx);
    arrange::ClipHit hover;
    bool hoverArrow = false;
    int hoverRow = -1;
    const char* rowsHintText = nullptr;

    // the ruler: the play position and the start and stop flags
    const Tick stopAt = arrange::stopTick(c.song->markers, c.songLength);
    int hotMarker = 0;
    ImGui::SetCursorScreenPos(L.ruler.Min);
    ImGui::InvisibleButton("##ruler", L.ruler.GetSize());
    const bool rulerHovered = ImGui::IsItemHovered();
    {
        const float sx = ta.xPixel((double)c.song->markers.start), ex = ta.xPixel((double)stopAt);
        const float grab = (float)px(6.0f);
        int near = 0;
        if (std::fabs(p.mouse.x - (sx + px(4.0f))) <= grab) near = 1;
        else if (std::fabs(p.mouse.x - (ex - px(4.0f))) <= grab) near = 2;
        if (ImGui::IsItemActivated()) {
            st.drag = Drag();
            if (near == 1 || near == 2) {
                st.drag.kind = near == 1 ? DragKind::StartMarker : DragKind::StopMarker;
                app.doc.beginGesture(near == 1 ? "Move start marker" : "Move stop marker");
                st.drag.gesture = true;
            } else {
                st.drag.kind = DragKind::Seek;
                app.view.songMode = true;  // the ruler of the playlist is the song's: a click there plays the song
            }
        }
        if (ImGui::IsItemActive()) {
            Tick tick = p.alt ? (Tick)std::floor(p.tick) : c.snapper.nearest(p.tick);
            if (tick < 0) tick = 0;
            if (st.drag.kind == DragKind::Seek) app.player.seek(p.alt ? tick : std::max<Tick>(0, c.snapper.floor(p.tick)));
            else if (st.drag.kind == DragKind::StartMarker || st.drag.kind == DragKind::StopMarker) {
                const bool start = st.drag.kind == DragKind::StartMarker;
                const Tick len = c.songLength;
                core::Markers m = c.song->markers;
                if (start) arrange::setStart(m, tick, len);
                else arrange::setStop(m, tick, len);
                if (m.start != c.song->markers.start || m.stop != c.song->markers.stop || !st.drag.changed) {
                    app.doc.gestureEdit([&](core::Song& s) { s.markers.start = m.start; s.markers.stop = m.stop; });
                    st.revision = app.doc.revision();
                    st.drag.changed = st.drag.changed || m.start != c.song->markers.start || m.stop != c.song->markers.stop;
                }
                hotMarker = start ? 1 : 2;
            }
        }
        if (ImGui::IsItemDeactivated()) {
            if (st.drag.gesture) {
                if (st.drag.changed) app.doc.endGesture();
                else app.doc.cancelGesture();
                st.revision = app.doc.revision();
            }
            st.drag = Drag();
        }
        if (rulerHovered && st.drag.kind == DragKind::None) {
            hotMarker = near;
            if (near != 0) ImGui::SetMouseCursor(ImGuiMouseCursor_ResizeEW);
        }
        if (near == 1) hint(TR("The start marker: a phone starts playing here. Drag it to move it"));
        else if (near == 2) hint(TR("The stop marker: a phone stops here. Drag it to move it"));
        else if (app.view.songMode) hint(TR("Click or drag to move the play position. A phone plays between the two flags"));
        else hint(TR("Press Song in the toolbar to play the arrangement. A click here does that too"));
    }

    // the tempo lane: tempo changes as flags, meter changes beside them
    bool wheelTaken = false;
    int hotTempo = -1, hotMeter = -1;
    {
        arrange::PaintFrame g = f;
        g.L = L;
        g.time = ta;
        g.meter = &c.meter;
        const std::vector<core::TempoChange>& tempos = c.song->time.tempos();
        const std::vector<core::MeterChange>& meters = c.song->time.meters();
        ImGui::SetCursorScreenPos(L.tempo.Min);
        ImGui::InvisibleButton("##tempo", L.tempo.GetSize(), ImGuiButtonFlags_MouseButtonLeft | ImGuiButtonFlags_MouseButtonRight);
        const bool hovered = ImGui::IsItemHovered();
        int underTempo = -1, underMeter = -1;
        if (hovered || ImGui::IsItemActivated()) {
            for (int i = (int)tempos.size() - 1; i >= 0 && underTempo < 0; i--)
                if (arrange::tempoMarkRect(g, i).Contains(p.mouse)) underTempo = i;
            for (int i = (int)meters.size() - 1; i >= 0 && underMeter < 0 && underTempo < 0; i--)
                if (arrange::meterMarkRect(g, i).Contains(p.mouse)) underMeter = i;
        }
        const Tick snapped = std::max<Tick>(0, p.alt ? (Tick)std::floor(p.tick) : c.snapper.nearest(p.tick));
        if (ImGui::IsItemActivated()) {
            const int button = GImGui->ActiveIdMouseButton;
            st.drag = Drag();
            st.drag.pressMouse = p.mouse;
            st.drag.pressTick = p.tick;
            if (button == ImGuiMouseButton_Right) {
                if (underTempo > 0) {
                    const Tick at = tempos[(std::size_t)underTempo].tick;
                    app.doc.edit("Remove tempo change", [&](core::Song& s) { s.time.removeTempo(at); });
                    st.revision = app.doc.revision();
                } else {
                    st.tempoMenu.open = true;
                    st.tempoMenu.tick = underMeter >= 0 ? meters[(std::size_t)underMeter].tick : snapped;
                    st.tempoMenu.meter = underMeter;
                }
            } else if (ImGui::GetIO().MouseClickedCount[0] >= 2) {
                // a double click types a value: of the change under the mouse, or of a new one here
                if (underMeter >= 0) {
                    st.meterEdit.open = true;
                    st.meterEdit.tick = meters[(std::size_t)underMeter].tick;
                    st.meterEdit.numerator = meters[(std::size_t)underMeter].numerator;
                    st.meterEdit.denominator = meters[(std::size_t)underMeter].denominator;
                } else {
                    st.tempoEdit.open = true;
                    st.tempoEdit.adding = underTempo < 0;
                    st.tempoEdit.tick = underTempo >= 0 ? tempos[(std::size_t)underTempo].tick : snapped;
                    arrange::tempoText(c.song->time.bpmAt(st.tempoEdit.tick), st.tempoEdit.text, sizeof st.tempoEdit.text);
                }
            } else if (underTempo >= 0) {
                st.drag.kind = DragKind::Tempo;
                st.drag.tempoTick = tempos[(std::size_t)underTempo].tick;
                st.drag.tempoBpm = core::bpmFromMicros(tempos[(std::size_t)underTempo].microsPerQuarter);
                app.doc.beginGesture("Change tempo");
                st.drag.gesture = true;
            }
        }
        if (ImGui::IsItemActive() && st.drag.kind == DragKind::Tempo) {
            Drag& d = st.drag;
            const float dx = p.mouse.x - d.pressMouse.x, dy = p.mouse.y - d.pressMouse.y;
            if (d.tempoAxis == 0 && dx * dx + dy * dy >= px(4.0f) * px(4.0f))
                d.tempoAxis = (std::fabs(dx) > std::fabs(dy) && d.tempoTick > 0) ? 1 : 2;
            const Tick from = d.tempoTick;
            const double bpm0 = d.tempoBpm;
            if (d.tempoAxis == 1) {
                const Tick to = p.alt ? (Tick)std::floor(d.tempoTick + (p.tick - d.pressTick)) : c.snapper.delta(from, p.tick - d.pressTick) + from;
                app.doc.gestureEdit([&](core::Song& s) { arrange::moveTempo(s.time, from, to); });
                d.changed = arrange::clampTempoMove(c.song->time, from, to) != from || d.changed;
            } else if (d.tempoAxis == 2) {
                const double step = io.KeyShift ? 0.1 : 0.5;  // beats per minute per pixel
                double bpm = arrange::clampBpm(bpm0 - (double)dy * step);
                bpm = io.KeyShift ? std::floor(bpm * 10.0 + 0.5) / 10.0 : std::floor(bpm + 0.5);
                app.doc.gestureEdit([&](core::Song& s) { s.time.setTempoBpm(from, bpm); });
                d.changed = true;
            }
            st.revision = app.doc.revision();
        }
        if (ImGui::IsItemDeactivated()) {
            if (st.drag.kind == DragKind::Tempo) {
                if (st.drag.changed) app.doc.endGesture();
                else app.doc.cancelGesture();
                st.revision = app.doc.revision();
            }
            st.drag = Drag();
        }
        // the wheel over a tempo change turns it, a beat per minute a notch
        if (hovered && underTempo >= 0 && io.MouseWheel != 0.0f && !io.KeyCtrl) {
            const Tick at = tempos[(std::size_t)underTempo].tick;
            const double bpm = arrange::clampBpm(std::floor(core::bpmFromMicros(tempos[(std::size_t)underTempo].microsPerQuarter) + 0.5) + (io.MouseWheel > 0.0f ? std::max(1.0, std::floor((double)io.MouseWheel + 0.5)) : std::min(-1.0, std::floor((double)io.MouseWheel + 0.5))));
            app.doc.edit("Change tempo", [&](core::Song& s) { s.time.setTempoBpm(at, bpm); });
            st.revision = app.doc.revision();
            wheelTaken = true;
        }
        hotTempo = st.drag.kind == DragKind::Tempo ? -2 : underTempo;
        hotMeter = underMeter;
        if (st.drag.kind == DragKind::Tempo) {
            for (int i = 0; i < (int)tempos.size(); i++)
                if (tempos[(std::size_t)i].tick == st.drag.tempoTick) hotTempo = i;
            ImGui::SetMouseCursor(st.drag.tempoAxis == 2 ? ImGuiMouseCursor_ResizeNS : ImGuiMouseCursor_ResizeEW);
        } else if (underTempo >= 0 || underMeter >= 0) ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
        if (underTempo == 0) hint(TR("The tempo at the start: drag up or down or turn the wheel to change it, double-click to type it"));
        else if (underTempo > 0) hint(TR("A tempo change: drag sideways to move it, up or down to change it, right-click removes it"));
        else if (underMeter >= 0) hint(TR("A change of meter: double-click to change it, right-click for its menu"));
        else hint(TR("Tempo changes: double-click to add one. A ringtone stores only times, so this tempo is for writing and for MIDI export"));
    }

    // the row headers: a double click names a row
    ImGui::SetCursorScreenPos(L.headers.Min);
    ImGui::InvisibleButton("##headers", L.headers.GetSize());
    char headerHint[96];
    headerHint[0] = 0;
    if (ImGui::IsItemHovered()) {
        const int row = ra.rowAt(p.mouse.y);
        if (row >= 0 && row < rowCount) {
            hoverRow = row;
            std::snprintf(headerHint, sizeof headerHint, TR("Row %d. Double-click to give it a name"), row + 1);
            if (ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left)) {
                st.renameRow = row;
                auto it = st.rowNames.find(row);
                std::snprintf(st.renameText, sizeof st.renameText, "%s", it != st.rowNames.end() ? it->second.c_str() : "");
            }
        }
    }
    surfaceHint(headerHint);

    // the rows
    const bool emptyButton = !anyNotes(*c.song) || (c.clips->empty() && app.view.playlistTool != Tool::Draw && app.view.playlistTool != Tool::Paint);
    ImGui::SetCursorScreenPos(L.rows.Min);
    ImGui::InvisibleButton("##rows", L.rows.GetSize(), ImGuiButtonFlags_MouseButtonMask_ | (emptyButton ? ImGuiButtonFlags_AllowOverlap : 0));
    const ImGuiID rowsId = ImGui::GetItemID();
    const bool rowsHovered = ImGui::IsItemHovered();
    if (ImGui::IsItemActivated()) {
        st.placed = true;
        pressRows(st, c, GImGui->ActiveIdMouseButton, p, edgeTicks, f);
    }
    if (ImGui::IsItemActive() && st.drag.kind != DragKind::None) dragRows(st, c, p, ta, ra);
    if (ImGui::IsItemDeactivated() && st.drag.kind != DragKind::None) releaseRows(st, c);
    if (rowsHovered && st.drag.kind == DragKind::None) {
        hover = arrange::hitClip(*c.clips, *c.lengths, p.tick, p.row, edgeTicks);
        if (hover.index >= 0) hoverArrow = arrange::menuArrowRect(f, (*c.clips)[(std::size_t)hover.index], edgePx).Contains(p.mouse);
        rowsHintText = rowsHint(st, c, hover, hoverArrow, p.ctrl);
        st.gridHint = rowsHintText;
    } else if (ImGui::IsItemActive()) rowsHintText = st.gridHint;
    if (ImGui::IsItemActive() && io.KeyAlt) ImGui::SetKeyOwner(ImGuiMod_Alt, rowsId);
    if (rowsHovered || st.drag.kind == DragKind::Move || st.drag.kind == DragKind::Paint) hoverRow = p.row >= 0 && p.row < rowCount ? p.row : -1;
    if (rowsHintText != nullptr) surfaceHint(rowsHintText);
    if (st.drag.kind != DragKind::None) ImGui::SetKeyOwner(ImGuiKey_Escape, rowsId);

    // the lamp and motor lanes only show; their hints say what they mean
    ImGui::SetCursorScreenPos(L.lampSide.Min);
    ImGui::InvisibleButton("##lamplane", ImVec2(L.lamp.Max.x - L.lampSide.Min.x, L.lamp.GetHeight()));
    hint(TR("When the handset's lamp lights as the tune plays: while a channel set to drive the lamp sounds"));
    ImGui::SetCursorScreenPos(L.motorSide.Min);
    ImGui::InvisibleButton("##motorlane", ImVec2(L.motor.Max.x - L.motorSide.Min.x, L.motor.GetHeight()));
    hint(TR("When the handset vibrates as the tune plays: while a channel set to drive the motor sounds"));

    // the wheel, anywhere over the editor
    const ImRect whole(L.corner.Min, L.scrollCorner.Max);
    if (!wheelTaken && ImGui::IsWindowHovered() && whole.Contains(p.mouse) && (io.MouseWheel != 0.0f || io.MouseWheelH != 0.0f)) {
        const float wy = io.MouseWheel, wx = io.MouseWheelH;
        const float anchorX = std::max(L.rows.Min.x, std::min(p.mouse.x, L.rows.Max.x));
        st.placed = true;
        if (io.KeyCtrl && wy != 0.0f) {
            ui::zoomTimeAround(ta, anchorX, ui::clampD(st.pxPerTick100 * std::pow(1.25, (double)wy), kMinPxPerTick100, kMaxPxPerTick100) * (double)t.scale);
            st.pxPerTick100 = ta.pxPerTick / (double)t.scale;
            st.origin = ta.origin;
        } else if (io.KeyAlt && wy != 0.0f) {
            ImGui::SetKeyOwner(ImGuiMod_Alt, rowsId);
            const double coord = ra.coordAt(std::max(L.rows.Min.y, std::min(p.mouse.y, L.rows.Max.y)));
            const float y = std::max(L.rows.Min.y, std::min(p.mouse.y, L.rows.Max.y));
            st.rowHeight100 = std::max(kMinRow100, std::min(kMaxRow100, st.rowHeight100 * (float)std::pow(1.15, (double)wy)));
            const float rh = std::max(12.0f, (float)px(st.rowHeight100));
            st.top = coord - (double)(y - L.rows.Min.y) / rh;
        } else if ((io.KeyShift && wy != 0.0f) || wx != 0.0f) {
            st.origin -= (double)(wx != 0.0f ? -wx : wy) * ((double)L.rows.GetWidth() / ta.pxPerTick) * 0.125;
        } else if (wy != 0.0f) {
            st.top -= (double)wy;
        }
        axes();
    }

    shortcuts(st, c);

    // the song as it is now, for the drawing
    const core::Song pin = app.doc.song();
    refreshCache(st, pin, app.doc.revision());
    fillCtx(c, app, pin, st);
    if (st.sel.size() != c.clips->size()) st.sel.assign(c.clips->size(), 0);

    // keep the view inside what there is, and let it follow the play position
    const double visibleTicks = (double)L.rows.GetWidth() / ta.pxPerTick;
    const double visibleRows = (double)L.rows.GetHeight() / ra.rowHeight;
    const int rowsNow = arrange::rowsShown(*c.clips);
    const double content = (double)c.songLength + (double)c.bar * 8.0;
    const bool dragging = st.drag.kind == DragKind::Move || st.drag.kind == DragKind::Resize;
    if (!dragging) st.origin = ui::clampD(st.origin, 0.0, std::max(0.0, content - visibleTicks));
    else st.origin = std::max(0.0, st.origin);
    st.top = ui::clampD(st.top, 0.0, std::max(0.0, (double)rowsNow - visibleRows));
    if (app.player.playing() && app.view.songMode && st.drag.kind == DragKind::None) {
        const double pos = (double)app.player.position();
        if (pos < st.origin || pos >= st.origin + visibleTicks) st.origin = std::max(0.0, pos - ta.ticksFor(px(8.0f)));
    }
    if (editorScrollbar("##hscroll", L.hscroll.Min, L.hscroll.Max, false, &st.origin, visibleTicks, std::max(content, st.origin + visibleTicks), 1.0)) st.placed = true;
    hint(TR("Scroll through time (Shift and the wheel)"));
    if (editorScrollbar("##vscroll", L.vscroll.Min, L.vscroll.Max, true, &st.top, visibleRows, std::max((double)rowsNow, visibleRows), 100.0)) st.placed = true;
    hint(TR("Scroll through the rows (the wheel)"));
    axes();

    // drawing
    f.time = ta;
    f.rows = ra;
    f.rowCount = rowsNow;
    f.song = c.song;
    f.lengths = c.lengths;
    f.selection = &st.sel;
    f.looks = &st.looks;
    f.rowNames = &st.rowNames;
    f.lampSpans = &st.lampSpans;
    f.motorSpans = &st.motorSpans;
    f.meter = &c.meter;
    f.snap = c.snapper.bars ? 0 : c.snapper.step;
    f.songLength = c.songLength;
    f.showPlay = app.view.songMode;
    f.playPos = app.player.position();
    f.hoverClip = st.drag.kind == DragKind::None ? hover.index : -1;
    f.hoverMenu = hoverArrow;
    f.hoverRow = hoverRow;
    f.rect = st.drag.kind == DragKind::Rect && st.drag.moved;
    f.rectA = st.drag.pressMouse;
    f.rectB = p.mouse;
    f.hotMarker = hotMarker;
    f.hotTempo = hotTempo;
    f.hotMeter = hotMeter;
    ImDrawList* dl = ImGui::GetWindowDrawList();
    arrange::paintRows(dl, f);
    arrange::paintHeaders(dl, f);
    ui::paintRuler(dl, L.ruler.Min, L.ruler.Max, ta, c.meter, c.songLength, app.view.songMode, app.player.position());
    arrange::paintMarkers(dl, f);
    arrange::paintTempo(dl, f);
    arrange::paintLanes(dl, f);
    drawShaded(dl, L.corner.Min, L.corner.Max, lighten(t.c.panel, 0.04f), darken(t.c.panel, 0.05f), 0.0f);
    dl->AddRectFilled(ImVec2(L.corner.Min.x, L.corner.Max.y - 1.0f), L.corner.Max, t.c.outline);
    dl->AddRectFilled(ImVec2(L.vscroll.Min.x, L.ruler.Min.y), ImVec2(L.vscroll.Max.x, L.tempo.Max.y), t.c.panel);
    dl->AddRectFilled(L.scrollCorner.Min, L.scrollCorner.Max, t.c.panel);

    const bool empty = !anyNotes(*c.song) || c.clips->empty();
    if (empty && st.drag.kind == DragKind::None) emptyHelp(st, c, L.rows);

    // the cursor says what a drag would do; the badge names the tool
    Icon badge = Icon::None;
    const DragKind k = st.drag.kind;
    if (k == DragKind::Move || k == DragKind::Pan) ImGui::SetMouseCursor(ImGuiMouseCursor_ResizeAll);
    else if (k == DragKind::Resize || k == DragKind::Trim || k == DragKind::StartMarker || k == DragKind::StopMarker) ImGui::SetMouseCursor(ImGuiMouseCursor_ResizeEW);
    else if (k == DragKind::Erase) badge = Icon::Eraser;
    else if (k == DragKind::Paint) badge = Icon::Brush;
    else if (k == DragKind::None && rowsHovered) {
        const Tool tool = app.view.playlistTool;
        if (p.ctrl) badge = Icon::Select;
        else if (tool == Tool::Erase) badge = Icon::Eraser;
        else if (hover.index >= 0 && hoverArrow) ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
        else if (hover.index >= 0) {
            ImGui::SetMouseCursor(hover.part == arrange::ClipPart::Body ? ImGuiMouseCursor_ResizeAll : ImGuiMouseCursor_ResizeEW);
            if (p.shift && hover.part == arrange::ClipPart::Body) badge = Icon::Plus;
        } else if (tool == Tool::Draw) badge = Icon::Pencil;
        else if (tool == Tool::Paint) badge = Icon::Brush;
        else if (tool == Tool::Select) badge = Icon::Select;
    }
    cursorBadge(badge);
    ImGui::SetCursorScreenPos(ImVec2(L.corner.Min.x, L.hscroll.Max.y));
    ImGui::Dummy(ImVec2(0, 0));
}

}  // namespace

void playlistWindow(App& app, bool* open) {
    State& st = state();
    if (st.focusPianoRoll && app.view.showPianoRoll) {
        // the piano roll exists by now (it was drawn last frame): bring its tab to the front
        ImGui::SetWindowFocus("###pianoroll");
        st.focusPianoRoll = false;
    }
    const ImGuiWindowFlags flags = ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse | ImGuiWindowFlags_NoNavInputs;
    const bool visible = beginWindow(WindowTitle("Playlist", "playlist"), open, flags);
    if (!visible) {
        if (st.drag.kind != DragKind::None) abandonDrag(st, app);
        ImGui::End();
        return;
    }
    // a change of the song that was not made here may have reordered every clip
    if (app.doc.revision() != st.revision) {
        if (st.drag.gesture && !app.doc.inGesture()) st.drag = Drag();
        st.sel.clear();
        st.revision = app.doc.revision();
    }
    const core::Song pin = app.doc.song();
    refreshCache(st, pin, app.doc.revision());
    Ctx c;
    fillCtx(c, app, pin, st);
    if (st.sel.size() != c.clips->size()) st.sel.assign(c.clips->size(), 0);
    if (app.view.pattern < 0 || app.view.pattern >= (int)pin.patterns.size()) app.view.pattern = pin.patterns.empty() ? 0 : 0;

    toolRow(st, c);
    editor(st, c);
    clipMenu(st, c);
    patternRename(st, c);
    rowRename(st);
    tempoBoxes(st, c);
    {
        const core::Song now = app.doc.song();
        refreshCache(st, now, app.doc.revision());
        Ctx after;
        fillCtx(after, app, now, st);
        if (st.sel.size() != after.clips->size()) st.sel.assign(after.clips->size(), 0);
        rowsMenu(st, after);
    }
    ImGui::End();
}

}  // namespace edifon::app
