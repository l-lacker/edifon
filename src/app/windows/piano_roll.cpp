// The piano roll: the notes of one channel in one pattern, drawn and edited the way old FL Studio does it (see
// docs/design/ui.md). The arithmetic lives in piano_roll/roll_model.h and ui/time_grid.h, the drawing in
// piano_roll/roll_paint.cpp; this file lays the window out and turns the mouse and the keys into edits of the song.
//
// The whole grid is one interactive item, so thousands of notes cost nothing to hit-test: the note under the mouse
// is found by a binary search on the sorted notes. Every change goes through the Document, a drag as one gesture,
// so that one drag is one undo step. The selection is view state: one flag per note, carried along by every edit
// made here and dropped when the song changes in another way (undo, redo, another window).
#include "app/windows.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <map>
#include <vector>

#include "app/tr.h"
#include "app/windows/piano_roll/roll_model.h"
#include "app/windows/piano_roll/roll_view.h"
#include "core/model/edit.h"
#include "imgui.h"
#include "imgui_internal.h"
#include "ui/draw.h"
#include "ui/icons.h"
#include "ui/theme.h"
#include "ui/widgets.h"

namespace edifon::app {

using namespace edifon::ui;
using roll::Notes;
using roll::LaneKind;
using roll::Layout;
using core::Note;
using core::Tick;

namespace {

// Zoom and scroll of one channel, kept while the program runs.
struct ChannelView {
    bool placed = false;                 // centred on its notes the first time it was shown
    bool touched = false;                // scrolled, zoomed or edited since: no more centring
    float placedHeight = 0.0f;           // the grid's height when it was centred
    double origin = 0.0;                 // tick at the left edge
    double top = 84.0;                   // key coordinate at the top edge
    double pxPerTick100 = 64.0 / 480.0;  // at 100 %: a beat is 64 pixels wide
    float rowHeight100 = 14.0f;
};

const double kMinPxPerTick100 = 0.004;
const double kMaxPxPerTick100 = 1.0;
const float kMinRow100 = 5.0f;
const float kMaxRow100 = 40.0f;
const float kMinLane100 = 28.0f;

enum class DragKind { None, Move, Resize, Paint, Erase, Rect, Pan, Seek, Piano, Divider, Velocity, ControlDraw, ControlErase };

struct Drag {
    DragKind kind = DragKind::None;
    bool gesture = false;   // a gesture of the document is open for it
    bool moved = false;     // the mouse went further than a click
    bool changed = false;   // the song differs from how it was when the drag began
    bool isNew = false;     // Move: the note was drawn by this press
    bool copy = false;      // Move: Shift made copies, and the copies move
    bool add = false;       // Rect: Ctrl adds to the selection; Velocity: only the selected notes
    bool wasSelected = false;
    Notes base;                        // Move, Resize: the notes as the drag began, with a new note or copies in
    Notes work;                        // Paint, Erase, Velocity: the notes as they are now
    core::Part workPart;               // ControlDraw, ControlErase: the part as it is now
    std::vector<std::uint8_t> before;  // the selection after the press, to go back to when the drag changes nothing
    int anchor = -1;                   // Move, Resize: the grabbed note in base
    int hitIndex = -1;                 // the note under the press, in the notes as they were
    double pressTick = 0.0, lastTick = 0.0;
    double pressCoord = 0.0, lastCoord = 0.0;  // key coordinates
    int pressKey = 0;
    int lastValue = 0;
    ImVec2 pressMouse, lastMouse;
    bool applied = false;
    Tick appliedTicks = 0;
    int appliedKeys = 0;
    Tick paintAnchor = 0, paintSlot = 1, paintLast = 0;
    bool painted = false;
    double viewOrigin = 0.0, viewTop = 0.0;
    int sounding = -1;  // the key being heard
};

struct State {
    std::map<int, ChannelView> views;  // by channel
    std::vector<std::uint8_t> sel;     // one flag per note of the part shown
    int pattern = -1, channel = -1;
    std::uint64_t revision = 0;        // the document's revision after the last change made here
    Tick lastLength = 0;               // of the note last added or touched; 0 = one snap step
    int lastVelocity = 100;
    bool ghosts = true;
    LaneKind lane = LaneKind::Velocity;
    float laneHeight100 = 84.0f;
    Drag drag;
    std::vector<Note> clipboard;       // starts relative to the first note
    const char* gridHint = nullptr;    // the hint of the grid when the drag began, kept while it lasts
};

State& state() {
    static State s;
    return s;
}

// What the window works on in this frame.
struct Ctx {
    App* app = nullptr;
    const core::Song* song = nullptr;
    const core::Pattern* pattern = nullptr;
    const core::Part* part = nullptr;
    const std::vector<Note>* notes = nullptr;
    Tick longest = 0;
    Tick notesEnd = 0;
    int patternIndex = 0, channel = 0;
    Tick bar = 1920, beat = 480, snap = 0;
    Tick patternLength = 0;
};

// Fills the context from a song the caller keeps alive for as long as the context is used: an edit replaces the
// document's song, and a pointer into the old one would dangle.
void fillCtx(Ctx& c, App& app, const core::Song& song) {
    static const std::vector<Note> none;
    c.app = &app;
    c.song = &song;
    c.patternIndex = app.view.pattern;
    c.channel = app.view.channel;
    c.pattern = song.pattern(c.patternIndex);
    c.part = c.pattern != nullptr ? c.pattern->part(c.channel) : nullptr;
    c.notes = c.part != nullptr ? &c.part->notes : &none;
    c.longest = roll::longestNote(*c.notes);
    c.notesEnd = 0;
    for (const Note& n : *c.notes) c.notesEnd = std::max(c.notesEnd, n.end());
    c.bar = std::max<Tick>(1, song.time.ticksPerBarAt(0));
    c.beat = std::max<Tick>(1, song.time.ticksPerBeatAt(0));
    c.snap = std::max<Tick>(0, app.view.snap);
    c.patternLength = core::patternLength(song, c.patternIndex);
}

// Where the mouse is, in the grid's terms.
struct Pointer {
    ImVec2 mouse;
    double tick = 0.0;
    double coord = 0.0;
    int key = 0;
    bool ctrl = false, shift = false, alt = false;
};

// --- snap choices -------------------------------------------------------------------------------------------------

struct SnapChoice {
    const char* name;
    int num, den;  // of a beat; 0 = none
    bool bar;
};

const SnapChoice kSnaps[] = {
    {"Bar", 1, 1, true},       {"Beat", 1, 1, false},     {"1/2 beat", 1, 2, false}, {"1/3 beat", 1, 3, false},
    {"1/4 beat", 1, 4, false}, {"1/6 beat", 1, 6, false}, {"1/8 beat", 1, 8, false}, {"None", 0, 1, false},
};

Tick snapTicks(const SnapChoice& s, Tick bar, Tick beat) {
    if (s.bar) return bar;
    if (s.num == 0) return 0;
    return beat * s.num / s.den;
}

// --- small controls of the tool row -------------------------------------------------------------------------------

// A text in the tool row, centred on the height of its buttons.
void rowLabel(const char* text) {
    ImGuiWindow* window = ImGui::GetCurrentWindow();
    if (window->SkipItems) return;
    const Theme& t = theme();
    const ImVec2 size(ImGui::CalcTextSize(text).x, t.rowHeight + px(2.0f));
    const ImRect bb(window->DC.CursorPos, window->DC.CursorPos + size);
    ImGui::ItemSize(size, ImGui::GetStyle().FramePadding.y);
    if (!ImGui::ItemAdd(bb, 0)) return;
    drawTextIn(window->DrawList, bb.Min, bb.Max, t.c.textDim, text, ImVec2(0.0f, 0.5f));
}

// A button that opens a list: what is chosen now, an optional colour swatch, and a small arrow.
bool chooser(const char* id, ImU32 swatch, const char* text, float widthAt100, ImRect* out) {
    ImGuiWindow* window = ImGui::GetCurrentWindow();
    if (window->SkipItems) return false;
    const Theme& t = theme();
    const ImGuiID gid = window->GetID(id);
    const ImVec2 size(px(widthAt100), t.rowHeight + px(2.0f));
    const ImRect bb(window->DC.CursorPos, window->DC.CursorPos + size);
    if (out != nullptr) *out = bb;
    ImGui::ItemSize(size, ImGui::GetStyle().FramePadding.y);
    if (!ImGui::ItemAdd(bb, gid)) return false;
    bool hovered = false, held = false;
    const bool pressed = ImGui::ButtonBehavior(bb, gid, &hovered, &held);
    ImDrawList* dl = window->DrawList;
    drawSurface(dl, bb.Min, bb.Max, held ? Surface::Pressed : Surface::Raised, hovered ? t.c.raisedHover : t.c.raised, t.rounding);
    const ImU32 ink = hovered ? t.c.textBright : t.c.text;
    float x = bb.Min.x + px(7.0f);
    const float cy = std::floor(bb.GetCenter().y);
    if (swatch != 0) {
        const float s = px(10.0f);
        const ImVec2 a(x, std::floor(cy - s * 0.5f));
        dl->AddRectFilled(a, a + ImVec2(s, s), t.c.outline, px(2.0f));
        dl->AddRectFilled(a + ImVec2(1, 1), a + ImVec2(s - 1.0f, s - 1.0f), swatch, px(2.0f) - 1.0f);
        x += s + px(6.0f);
    }
    const float chevron = px(16.0f);
    const ImVec2 ta(x, bb.Min.y), tb(bb.Max.x - chevron, bb.Max.y);
    drawTextIn(dl, ta + ImVec2(0, 1), tb + ImVec2(0, 1), t.c.textShade, text, ImVec2(0.0f, 0.5f));
    drawTextIn(dl, ta, tb, ink, text, ImVec2(0.0f, 0.5f));
    drawIcon(dl, Icon::ChevronDown, ImVec2(std::floor(bb.Max.x - chevron * 0.5f - px(2.0f)) + 0.5f, cy + 0.5f), px(12.0f), t.c.textDim);
    return pressed;
}

// A row of a list with a colour swatch in front of its text.
bool swatchItem(const char* id, ImU32 swatch, const char* text, bool selected, bool dim, float width) {
    const Theme& t = theme();
    const bool picked = ImGui::Selectable(id, selected, 0, ImVec2(width, 0));
    const ImVec2 a = ImGui::GetItemRectMin(), b = ImGui::GetItemRectMax();
    ImDrawList* dl = ImGui::GetWindowDrawList();
    const float s = px(10.0f);
    const ImVec2 sa(a.x + px(2.0f), std::floor((a.y + b.y - s) * 0.5f));
    dl->AddRectFilled(sa, sa + ImVec2(s, s), t.c.outline, px(2.0f));
    dl->AddRectFilled(sa + ImVec2(1, 1), sa + ImVec2(s - 1.0f, s - 1.0f), dim ? mix(swatch, t.c.panel, 0.6f) : swatch, px(2.0f) - 1.0f);
    drawTextIn(dl, ImVec2(sa.x + s + px(7.0f), a.y), b, dim ? t.c.textDim : t.c.text, text, ImVec2(0.0f, 0.5f));
    return picked;
}

// --- changing the song --------------------------------------------------------------------------------------------

void setNotes(core::Song& s, int pattern, int channel, const std::vector<Note>& notes) {
    core::Part& p = core::editPart(s, pattern, channel);
    p.notes = notes;
    core::normalize(p);
}

// One undoable step that replaces the notes; the selection follows the flags.
void commit(State& st, const Ctx& c, const char* label, const Notes& n) {
    c.app->doc.edit(label, [&](core::Song& s) { setNotes(s, c.patternIndex, c.channel, n.notes); });
    st.sel = roll::keepFlags(n.flags, roll::kSelected);
    st.revision = c.app->doc.revision();
}

// The notes as they are now in the drag that is going on.
void gestureNotes(State& st, const Ctx& c, const Notes& n) {
    c.app->doc.gestureEdit([&](core::Song& s) { setNotes(s, c.patternIndex, c.channel, n.notes); });
    st.sel = roll::keepFlags(n.flags, roll::kSelected);
    st.revision = c.app->doc.revision();
}

void gestureLanes(State& st, const Ctx& c, const core::Part& part) {
    c.app->doc.gestureEdit([&](core::Song& s) {
        core::Part& p = core::editPart(s, c.patternIndex, c.channel);
        p.lanes = part.lanes;
    });
    st.revision = c.app->doc.revision();
}

void sound(State& st, const Ctx& c, int key, int velocity) {
    if (st.drag.sounding == key) return;
    if (st.drag.sounding >= 0) c.app->player.noteOff(c.channel, st.drag.sounding);
    c.app->player.noteOn(c.channel, key, velocity);
    st.drag.sounding = key;
}

void silence(State& st, App& app, int channel) {
    if (st.drag.sounding >= 0) app.player.noteOff(channel, st.drag.sounding);
    st.drag.sounding = -1;
}

// Ends the drag in progress without keeping what it did (Escape, a change of channel, an undo in the middle).
void abandonDrag(State& st, App& app, int channel) {
    silence(st, app, channel);
    if (st.drag.gesture && app.doc.inGesture()) {
        app.doc.cancelGesture();
        st.sel = st.drag.before;
    } else if (st.drag.kind == DragKind::Rect) st.sel = st.drag.before;
    st.revision = app.doc.revision();
    st.drag = Drag();
}

Tick newLength(const State& st, const Ctx& c) {
    if (st.lastLength > 0) return st.lastLength;
    return c.snap > 0 ? c.snap : std::max<Tick>(1, c.beat / 4);
}

std::vector<std::uint8_t> zeros(std::size_t n) {
    return std::vector<std::uint8_t>(n, 0);
}

int laneDefault(const Ctx& c, LaneKind lane) {
    const core::Channel& ch = c.song->channels[(std::size_t)c.channel];
    switch (lane) {
        case LaneKind::Volume: return ch.volume;
        case LaneKind::Pan: return ch.pan;
        case LaneKind::Expression: return ch.expression;
        default: return core::controlDefault(roll::laneControl(lane));
    }
}

// --- the tool row -------------------------------------------------------------------------------------------------

void toolRow(State& st, const Ctx& c) {
    App& app = *c.app;
    const Theme& t = theme();
    const float gap = px(3.0f);
    const float h = t.rowHeight + px(2.0f);
    struct ToolButton {
        Tool tool;
        Icon icon;
        const char* id;
        const char* hint;
    };
    static const ToolButton tools[] = {
        {Tool::Draw, Icon::Pencil, "##draw", "Draw (P): click to add a note, drag a note to move it, drag its end to lengthen it"},
        {Tool::Paint, Icon::Brush, "##paint", "Paint (B): drag to lay down notes one after another"},
        {Tool::Erase, Icon::Eraser, "##erase", "Erase (D): click or drag over notes to delete them"},
        {Tool::Select, Icon::Select, "##select", "Select (E): drag a rectangle around notes to select them"},
    };
    for (int i = 0; i < 4; i++) {
        if (i > 0) ImGui::SameLine(0, gap);
        if (iconButton(tools[i].id, tools[i].icon, app.view.tool == tools[i].tool)) app.view.tool = tools[i].tool;
        hint(TR(tools[i].hint));
    }
    ImGui::SameLine(0, gap);
    toolbarDivider();

    // snap
    ImGui::SameLine(0, gap);
    rowLabel(TR("Snap"));
    ImGui::SameLine(0, px(5.0f));
    const char* snapText = nullptr;
    char other[32];
    for (const SnapChoice& s : kSnaps)
        if (snapTicks(s, c.bar, c.beat) == c.snap) {
            snapText = TR(s.name);
            break;
        }
    if (snapText == nullptr) {
        std::snprintf(other, sizeof other, TR("%d ticks"), (int)c.snap);
        snapText = other;
    }
    ImRect bb;
    if (chooser("##snapchooser", 0, snapText, 84, &bb)) ImGui::OpenPopup("##snapmenu");
    hint(TR("The grid that notes snap to. Hold Alt while dragging to place them freely"));
    ImGui::SetNextWindowPos(ImVec2(bb.Min.x, bb.Max.y + px(2.0f)), ImGuiCond_Appearing);
    if (ImGui::BeginPopup("##snapmenu")) {
        for (const SnapChoice& s : kSnaps) {
            const Tick ticks = snapTicks(s, c.bar, c.beat);
            if (ImGui::Selectable(TR(s.name), ticks == c.snap, 0, ImVec2(px(110.0f), 0))) app.view.snap = ticks;
        }
        ImGui::EndPopup();
    }
    ImGui::SameLine(0, px(8.0f));
    toolbarDivider();

    // channel
    ImGui::SameLine(0, gap);
    rowLabel(TR("Channel"));
    ImGui::SameLine(0, px(5.0f));
    const std::string name = channelLabel(*c.song, c.channel);
    if (chooser("##channelchooser", roll::channelInk(*c.song, c.channel), name.c_str(), 150, &bb)) ImGui::OpenPopup("##channelmenu");
    hint(TR("The channel whose notes are edited here"));
    ImGui::SetNextWindowPos(ImVec2(bb.Min.x, bb.Max.y + px(2.0f)), ImGuiCond_Appearing);
    if (ImGui::BeginPopup("##channelmenu")) {
        // the channels in use first, then the silent ones
        for (int pass = 0; pass < 2; pass++) {
            bool first = true;
            for (int i = 0; i < (int)c.song->channels.size(); i++) {
                const core::Part* p = c.pattern->part(i);
                const bool used = (p != nullptr && !p->empty()) || !c.song->channels[(std::size_t)i].name.empty() || i == c.channel;
                if (used != (pass == 0)) continue;
                if (pass == 1 && first) ImGui::Separator();
                first = false;
                ImGui::PushID(i);
                const std::string label = channelLabel(*c.song, i);
                if (swatchItem("##ch", roll::channelInk(*c.song, i), label.c_str(), i == c.channel, !used, px(170.0f))) app.view.channel = i;
                ImGui::PopID();
            }
        }
        ImGui::EndPopup();
    }
    ImGui::SameLine(0, px(6.0f));
    toggleButton(TR("Other channels"), &st.ghosts, ImVec2(0, h));
    hint(TR("Show the other channels' notes faintly behind these"));
    ImGui::SameLine(0, px(8.0f));
    toolbarDivider();

    // the lane
    ImGui::SameLine(0, gap);
    rowLabel(TR("Lane"));
    ImGui::SameLine(0, px(5.0f));
    if (chooser("##lanechooser", 0, TR(roll::laneName(st.lane)), 96, &bb)) ImGui::OpenPopup("##lanemenu");
    hint(TR("What the lane under the notes shows: velocity or a controller"));
    ImGui::SetNextWindowPos(ImVec2(bb.Min.x, bb.Max.y + px(2.0f)), ImGuiCond_Appearing);
    if (ImGui::BeginPopup("##lanemenu")) {
        for (int i = 0; i < roll::kLaneKinds; i++) {
            if (i == 1) ImGui::Separator();
            if (ImGui::Selectable(TR(roll::laneName((LaneKind)i)), st.lane == (LaneKind)i, 0, ImVec2(px(120.0f), 0))) st.lane = (LaneKind)i;
        }
        ImGui::EndPopup();
    }

    // what the window shows, in words, at the right end when there is room for it
    char what[160];
    if (!c.pattern->name.empty()) std::snprintf(what, sizeof what, "%s, %s", c.pattern->name.c_str(), name.c_str());
    else std::snprintf(what, sizeof what, TR("Pattern %d, %s"), c.patternIndex + 1, name.c_str());
    ImGui::SameLine(0, px(12.0f));
    const float avail = ImGui::GetContentRegionAvail().x;
    const float tw = ImGui::CalcTextSize(what).x;
    if (tw <= avail) {
        ImGui::SetCursorPosX(ImGui::GetCursorPosX() + avail - tw);
        rowLabel(what);
    } else ImGui::NewLine();
}

// --- the grid: pressing, dragging, letting go ---------------------------------------------------------------------

void startErase(State& st, const Ctx& c);
void eraseAlong(State& st, const Ctx& c, const Pointer& p);

void startNoteDrag(State& st, const Ctx& c, const roll::Hit& hit, const Pointer& p) {
    Drag& d = st.drag;
    const std::vector<Note>& notes = *c.notes;
    std::vector<std::uint8_t> flags = st.sel;
    flags.resize(notes.size(), 0);
    d.wasSelected = (flags[(std::size_t)hit.index] & roll::kSelected) != 0;
    bool selected = d.wasSelected;
    if (c.app->view.tool == Tool::Select && !selected) {
        flags = zeros(notes.size());
        flags[(std::size_t)hit.index] = roll::kSelected;
        selected = true;
        st.sel = flags;
    }
    d.before = st.sel;
    // the selection moves when the note belongs to it, the note alone otherwise
    for (std::size_t i = 0; i < notes.size(); i++)
        if (selected ? (flags[i] & roll::kSelected) != 0 : (int)i == hit.index) flags[i] |= roll::kMoving;
    Notes base = roll::withFlags(notes, flags);
    const Note grabbed = notes[(std::size_t)hit.index];
    d.copy = p.shift && hit.part == roll::HitPart::Body;
    if (d.copy) base = roll::withCopies(base, roll::kMoving);
    d.anchor = -1;
    for (std::size_t i = 0; i < base.notes.size(); i++)
        if ((base.flags[i] & roll::kMoving) && base.notes[i] == grabbed) {
            d.anchor = (int)i;
            break;
        }
    if (d.anchor < 0) {
        st.drag = Drag();
        return;
    }
    d.base = base;
    d.kind = hit.part == roll::HitPart::End ? DragKind::Resize : DragKind::Move;
    c.app->doc.beginGesture(d.kind == DragKind::Resize ? "Change note length" : (d.copy ? "Copy notes" : "Move notes"));
    d.gesture = true;
    st.lastLength = grabbed.length;
    st.lastVelocity = grabbed.velocity;
    sound(st, c, grabbed.key, grabbed.velocity);
}

void startDraw(State& st, const Ctx& c, const Pointer& p) {
    Drag& d = st.drag;
    Tick start = p.alt ? (Tick)std::floor(p.tick) : ui::snapFloor(p.tick, c.snap);
    if (start < 0) start = 0;
    Note n;
    n.start = start;
    n.length = newLength(st, c);
    n.key = (std::uint8_t)roll::clampKey(p.key);
    n.velocity = (std::uint8_t)roll::clampVelocity(st.lastVelocity);
    Notes base = roll::withFlags(*c.notes, zeros(c.notes->size()));  // drawing starts a new thought: no selection
    d.before = base.flags;
    d.anchor = roll::insertNote(base, n, roll::kMoving);
    d.base = base;
    d.kind = DragKind::Move;
    d.isNew = true;
    d.changed = true;
    d.applied = true;
    c.app->doc.beginGesture("Draw note");
    d.gesture = true;
    gestureNotes(st, c, base);
    sound(st, c, n.key, n.velocity);
}

void paintAt(State& st, const Ctx& c, const Pointer& p) {
    Drag& d = st.drag;
    const Tick s = roll::paintSlot(d.paintAnchor, d.paintSlot, p.tick);
    if (s < 0 || (d.painted && s == d.paintLast)) return;
    const int key = roll::clampKey(p.key);
    // a fast stroke can cross several slots in one frame: fill each of them
    Tick from = s, step = d.paintSlot;
    if (d.painted) {
        step = s > d.paintLast ? d.paintSlot : -d.paintSlot;
        from = d.paintLast + step;
    }
    bool changed = false;
    int guard = 0;
    for (Tick q = from; guard < 512; q += step, guard++) {
        if (q >= 0 && !roll::noteStartsAt(d.work.notes, q, key)) {
            Note n;
            n.start = q;
            n.length = newLength(st, c);
            n.key = (std::uint8_t)key;
            n.velocity = (std::uint8_t)roll::clampVelocity(st.lastVelocity);
            roll::insertNote(d.work, n, 0);
            changed = true;
        }
        if (q == s) break;
    }
    d.paintLast = s;
    d.painted = true;
    if (changed) {
        gestureNotes(st, c, d.work);
        d.changed = true;
        sound(st, c, key, st.lastVelocity);
    }
}

void startErase(State& st, const Ctx& c) {
    Drag& d = st.drag;
    d.kind = DragKind::Erase;
    d.work = roll::withFlags(*c.notes, st.sel);
    d.before = st.sel;
    c.app->doc.beginGesture("Delete notes");
    d.gesture = true;
}

void eraseAlong(State& st, const Ctx& c, const Pointer& p) {
    Drag& d = st.drag;
    const float dist = std::sqrt((p.mouse.x - d.lastMouse.x) * (p.mouse.x - d.lastMouse.x) + (p.mouse.y - d.lastMouse.y) * (p.mouse.y - d.lastMouse.y));
    const int samples = 2 + (int)(dist / std::max(1.0f, (float)px(2.0f)));
    roll::flagAlong(d.work.notes, d.work.flags, roll::longestNote(d.work.notes), d.lastTick, d.lastCoord, p.tick, p.coord, samples, roll::kHit);
    if (!roll::anyFlag(d.work.flags, roll::kHit)) return;
    d.work = roll::removeFlagged(d.work, roll::kHit);
    gestureNotes(st, c, d.work);
    d.changed = true;
}

void pressGrid(State& st, const Ctx& c, int button, const Pointer& p, float edgeTicks, const ChannelView& cv) {
    Drag& d = st.drag;
    d = Drag();
    d.pressTick = d.lastTick = p.tick;
    d.pressCoord = d.lastCoord = p.coord;
    d.pressKey = p.key;
    d.pressMouse = d.lastMouse = p.mouse;
    d.before = st.sel;
    if (button == ImGuiMouseButton_Middle) {
        d.kind = DragKind::Pan;
        d.viewOrigin = cv.origin;
        d.viewTop = cv.top;
        return;
    }
    const roll::Hit hit = roll::hitNote(*c.notes, c.longest, p.tick, p.key, edgeTicks);
    d.hitIndex = hit.index;
    if (button == ImGuiMouseButton_Right || (button == ImGuiMouseButton_Left && c.app->view.tool == Tool::Erase)) {
        startErase(st, c);
        eraseAlong(st, c, p);
        return;
    }
    if (button != ImGuiMouseButton_Left) return;
    if (p.ctrl) {
        d.kind = DragKind::Rect;
        d.add = true;
        return;
    }
    if (hit.index >= 0) {
        startNoteDrag(st, c, hit, p);
        return;
    }
    if (c.app->view.tool == Tool::Select) {
        d.kind = DragKind::Rect;
        return;
    }
    if (c.app->view.tool == Tool::Paint) {
        d.kind = DragKind::Paint;
        d.work = roll::withFlags(*c.notes, st.sel);
        d.paintSlot = std::max<Tick>(newLength(st, c), c.snap > 0 ? c.snap : 1);
        d.paintAnchor = p.alt ? (Tick)std::floor(p.tick) : ui::snapFloor(p.tick, c.snap);
        if (d.paintAnchor < 0) d.paintAnchor = 0;
        c.app->doc.beginGesture("Paint notes");
        d.gesture = true;
        paintAt(st, c, p);
        return;
    }
    startDraw(st, c, p);
}

void dragGrid(State& st, const Ctx& c, const Pointer& p, ChannelView& cv, const ui::TimeAxis& ta, const ui::KeyAxis& ka) {
    Drag& d = st.drag;
    const float dx = p.mouse.x - d.pressMouse.x, dy = p.mouse.y - d.pressMouse.y;
    if (!d.moved && dx * dx + dy * dy >= px(3.0f) * px(3.0f)) d.moved = true;
    switch (d.kind) {
        case DragKind::Pan:
            cv.origin = d.viewOrigin - (double)dx / ta.pxPerTick;
            cv.top = d.viewTop + (double)dy / ka.rowHeight;
            break;
        case DragKind::Move: {
            if (!d.moved && !d.isNew) break;
            const Note& a = d.base.notes[(std::size_t)d.anchor];
            const double raw = p.tick - d.pressTick;
            Tick dt = p.alt ? (Tick)std::floor(raw + 0.5) : roll::snapMoveDelta(a.start, raw, c.snap);
            int dk = (int)std::floor(p.coord) - d.pressKey;
            roll::clampMove(d.base, roll::kMoving, &dt, &dk);
            if (d.applied && dt == d.appliedTicks && dk == d.appliedKeys) break;
            gestureNotes(st, c, roll::moveNotes(d.base, roll::kMoving, dt, dk));
            d.applied = true;
            d.appliedTicks = dt;
            d.appliedKeys = dk;
            d.changed = d.isNew || dt != 0 || dk != 0;
            sound(st, c, a.key + dk, a.velocity);
            break;
        }
        case DragKind::Resize: {
            if (!d.moved) break;
            const Note& a = d.base.notes[(std::size_t)d.anchor];
            const double raw = p.tick - d.pressTick;
            Tick dl = p.alt ? std::max<Tick>(1 - a.length, (Tick)std::floor(raw + 0.5)) : roll::snapResizeDelta(a, raw, c.snap);
            if (d.applied && dl == d.appliedTicks) break;
            gestureNotes(st, c, roll::resizeNotes(d.base, roll::kMoving, dl));
            d.applied = true;
            d.appliedTicks = dl;
            d.changed = dl != 0;
            break;
        }
        case DragKind::Paint: paintAt(st, c, p); break;
        case DragKind::Erase: eraseAlong(st, c, p); break;
        case DragKind::Rect: {
            if (!d.moved) break;
            std::vector<std::uint8_t> s = d.add ? roll::keepFlags(d.before, roll::kSelected) : zeros(c.notes->size());
            s.resize(c.notes->size(), 0);
            roll::flagRect(*c.notes, s, c.longest, d.pressTick, p.tick, (int)std::floor(d.pressCoord), (int)std::floor(p.coord), roll::kSelected);
            st.sel = s;
            break;
        }
        default: break;
    }
    d.lastTick = p.tick;
    d.lastCoord = p.coord;
    d.lastMouse = p.mouse;
}

void releaseGrid(State& st, const Ctx& c) {
    Drag& d = st.drag;
    App& app = *c.app;
    silence(st, app, c.channel);
    switch (d.kind) {
        case DragKind::Move:
        case DragKind::Resize:
            if (d.changed) app.doc.endGesture();
            else {
                app.doc.cancelGesture();
                st.sel = d.before;
                // a click on a selected note with the select tool narrows the selection to it
                if (!d.moved && app.view.tool == Tool::Select && d.wasSelected && d.hitIndex >= 0 && d.hitIndex < (int)c.notes->size()) {
                    st.sel = zeros(c.notes->size());
                    st.sel[(std::size_t)d.hitIndex] = roll::kSelected;
                }
            }
            if (d.kind == DragKind::Resize && d.changed) st.lastLength = std::max<Tick>(1, d.base.notes[(std::size_t)d.anchor].length + d.appliedTicks);
            break;
        case DragKind::Paint:
        case DragKind::Erase:
            if (d.changed) app.doc.endGesture();
            else {
                app.doc.cancelGesture();
                st.sel = d.before;
            }
            break;
        case DragKind::Rect:
            if (!d.moved) {
                st.sel.resize(c.notes->size(), 0);
                if (d.add) {
                    if (d.hitIndex >= 0 && d.hitIndex < (int)st.sel.size()) st.sel[(std::size_t)d.hitIndex] ^= roll::kSelected;
                } else st.sel = zeros(c.notes->size());
            }
            break;
        default: break;
    }
    st.revision = app.doc.revision();
    st.drag = Drag();
}

// The sentence for the hint bar: what the buttons do where the mouse is, with the tool in hand.
const char* gridHint(const State& st, const Ctx& c, const roll::Hit& hit, bool ctrl) {
    const Tool tool = c.app->view.tool;
    if (ctrl) return TR("Drag to add notes to the selection, click a note to add or remove it");
    if (tool == Tool::Erase) return TR("Click or drag over notes to delete them");
    if (hit.index >= 0) {
        const bool selected = hit.index < (int)st.sel.size() && (st.sel[(std::size_t)hit.index] & roll::kSelected) != 0;
        if (hit.part == roll::HitPart::End)
            return selected ? TR("Drag to change the length of the selected notes, right-click deletes")
                            : TR("Drag to change the length, right-click deletes");
        return selected ? TR("Drag to move the selected notes (Shift copies), right-click deletes")
                        : TR("Drag to move the note (Shift copies), right-click deletes");
    }
    switch (tool) {
        case Tool::Paint: return TR("Drag to paint notes, right-drag deletes");
        case Tool::Select: return TR("Drag to select notes, click to clear the selection");
        default: return TR("Click to add a note, right-drag deletes, Ctrl+drag selects");
    }
}

// --- the keys of the computer -------------------------------------------------------------------------------------

void shortcuts(State& st, const Ctx& c) {
    if (!ImGui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows)) return;
    ImGuiIO& io = ImGui::GetIO();
    if (io.WantTextInput) return;
    if (st.drag.kind != DragKind::None) {
        if (ImGui::IsKeyPressed(ImGuiKey_Escape, false)) abandonDrag(st, *c.app, c.channel);
        return;
    }
    App& app = *c.app;
    const bool any = roll::anyFlag(st.sel, roll::kSelected);
    // the notes with their flags, copied only when a key needs them
    Notes cur;
    bool haveCur = false;
    auto notes = [&]() -> const Notes& {
        if (!haveCur) {
            cur = roll::withFlags(*c.notes, st.sel);
            haveCur = true;
        }
        return cur;
    };
    if (io.KeyCtrl && !io.KeyAlt) {
        if (ImGui::IsKeyPressed(ImGuiKey_A, false)) st.sel.assign(c.notes->size(), roll::kSelected);
        if (ImGui::IsKeyPressed(ImGuiKey_C, false) && any) st.clipboard = roll::copyFlagged(notes(), roll::kSelected);
        if (ImGui::IsKeyPressed(ImGuiKey_X, false) && any) {
            st.clipboard = roll::copyFlagged(notes(), roll::kSelected);
            commit(st, c, "Cut notes", roll::removeFlagged(notes(), roll::kSelected));
        }
        if (ImGui::IsKeyPressed(ImGuiKey_V, false) && !st.clipboard.empty())
            commit(st, c, "Paste notes", roll::pasteAt(notes(), st.clipboard, app.player.position()));
        if (ImGui::IsKeyPressed(ImGuiKey_D, false) && any) commit(st, c, "Repeat notes", roll::repeatFlagged(notes(), roll::kSelected, c.snap));
        return;
    }
    if (io.KeyAlt) return;
    if ((ImGui::IsKeyPressed(ImGuiKey_Delete, false) || ImGui::IsKeyPressed(ImGuiKey_Backspace, false)) && any)
        commit(st, c, "Delete notes", roll::removeFlagged(notes(), roll::kSelected));
    if (ImGui::IsKeyPressed(ImGuiKey_Escape, false)) st.sel = zeros(c.notes->size());
    if (any) {
        Tick dt = 0;
        int dk = 0;
        const Tick step = c.snap > 0 ? c.snap : std::max<Tick>(1, c.beat / 4);
        if (ImGui::IsKeyPressed(ImGuiKey_UpArrow, true)) dk = io.KeyShift ? 12 : 1;
        if (ImGui::IsKeyPressed(ImGuiKey_DownArrow, true)) dk = io.KeyShift ? -12 : -1;
        if (ImGui::IsKeyPressed(ImGuiKey_RightArrow, true)) dt = step;
        if (ImGui::IsKeyPressed(ImGuiKey_LeftArrow, true)) dt = -step;
        if (dt != 0 || dk != 0) roll::clampMove(notes(), roll::kSelected, &dt, &dk);
        if (dt != 0 || dk != 0) commit(st, c, "Move notes", roll::moveNotes(notes(), roll::kSelected, dt, dk));
    }
    if (!io.KeyShift) {
        if (ImGui::IsKeyPressed(ImGuiKey_P, false)) app.view.tool = Tool::Draw;
        if (ImGui::IsKeyPressed(ImGuiKey_B, false)) app.view.tool = Tool::Paint;
        if (ImGui::IsKeyPressed(ImGuiKey_D, false)) app.view.tool = Tool::Erase;
        if (ImGui::IsKeyPressed(ImGuiKey_E, false)) app.view.tool = Tool::Select;
    }
}

// --- the editor ---------------------------------------------------------------------------------------------------

// What to do in an empty part, in the middle of the grid: one sentence and the control that does it. With a
// drawing tool in hand the grid itself is that control; with another tool a button takes up the Draw tool.
void emptyHelp(App& app, const ImRect& grid) {
    const Theme& t = theme();
    const Tool tool = app.view.tool;
    const bool drawing = tool == Tool::Draw || tool == Tool::Paint;
    const char* text = tool == Tool::Paint ? TR("Drag across the grid to paint notes.")
                     : drawing             ? TR("Click in the grid to draw a note.")
                                           : TR("There are no notes here yet.");
    const char* action = TR("Draw notes");
    const float pad = px(12.0f), icon = px(16.0f), gap = px(8.0f);
    const ImVec2 ts = ImGui::CalcTextSize(text);
    float buttonW = 0.0f;
    if (!drawing) buttonW = ImGui::CalcTextSize(action).x + ImGui::GetStyle().FramePadding.x * 2.0f + px(8.0f) + icon + px(5.0f);
    const float w = std::floor(pad + icon + gap + ts.x + (drawing ? 0.0f : gap + buttonW) + pad);
    const float h = std::floor(t.rowHeight + px(14.0f));
    if (w > grid.GetWidth() - px(8.0f) || h > grid.GetHeight() - px(8.0f)) return;
    const ImVec2 a(std::floor(grid.GetCenter().x - w * 0.5f), std::floor(grid.GetCenter().y - h * 0.5f));
    const ImVec2 b(a.x + w, a.y + h);
    ImDrawList* dl = ImGui::GetWindowDrawList();
    drawShadow(dl, a, b, px(4.0f), px(6.0f), 0.45f);
    drawSurface(dl, a, b, Surface::Raised, t.c.panel, px(4.0f));
    const float cy = std::floor((a.y + b.y) * 0.5f);
    drawIcon(dl, tool == Tool::Paint ? Icon::Brush : Icon::Pencil, ImVec2(a.x + pad + icon * 0.5f, cy + 0.5f), icon, t.c.accent);
    const ImVec2 ta(a.x + pad + icon + gap, a.y), tb(ta.x + ts.x + 1.0f, b.y);
    drawTextIn(dl, ta + ImVec2(0, 1), tb + ImVec2(0, 1), t.c.textShade, text, ImVec2(0.0f, 0.5f));
    drawTextIn(dl, ta, tb, t.c.textBright, text, ImVec2(0.0f, 0.5f));
    if (!drawing) {
        ImGui::SetCursorScreenPos(ImVec2(tb.x + gap, std::floor(cy - t.rowHeight * 0.5f)));
        // the main action of an empty piano roll
        if (primaryButton(action, ImVec2(buttonW, t.rowHeight))) app.view.tool = Tool::Draw;
        hint(TR("Take the Draw tool to add notes"));
    }
}

Layout layoutEditor(ImVec2 origin, ImVec2 avail, float laneH) {
    const float kw = px(64.0f), rulerH = px(20.0f), divH = px(6.0f);
    const float sb = std::floor(ImGui::GetStyle().ScrollbarSize);
    const float x0 = std::floor(origin.x), y0 = std::floor(origin.y);
    const float x1 = std::floor(origin.x + avail.x), y1 = std::floor(origin.y + avail.y);
    const float gx0 = x0 + kw, gx1 = x1 - sb;
    const float gy0 = y0 + rulerH, gy1 = y1 - sb - laneH - divH;
    Layout L;
    L.corner = ImRect(x0, y0, gx0, gy0);
    L.ruler = ImRect(gx0, y0, gx1, gy0);
    L.keys = ImRect(x0, gy0, gx0, gy1);
    L.grid = ImRect(gx0, gy0, gx1, gy1);
    L.vscroll = ImRect(gx1, gy0, x1, gy1);
    L.divider = ImRect(x0, gy1, x1, gy1 + divH);
    L.laneSide = ImRect(x0, gy1 + divH, gx0, y1);
    L.lane = ImRect(gx0, gy1 + divH, gx1, y1 - sb);
    L.hscroll = ImRect(gx0, y1 - sb, gx1, y1);
    L.scrollCorner = ImRect(gx1, gy1 + divH, x1, y1);
    return L;
}

void editor(State& st, Ctx c) {
    App& app = *c.app;
    const Theme& t = theme();
    ImGuiIO& io = ImGui::GetIO();
    const ImVec2 origin = ImGui::GetCursorScreenPos();
    const ImVec2 avail = ImGui::GetContentRegionAvail();
    const float fixedH = px(20.0f) + px(6.0f) + ImGui::GetStyle().ScrollbarSize;
    if (avail.x < px(64.0f) + px(120.0f) || avail.y < fixedH + px(kMinLane100) + px(40.0f)) {
        label(TR("Make the window larger to see the notes."));
        return;
    }
    float laneH = px(st.laneHeight100);
    const float maxLane = std::floor((avail.y - fixedH) * 0.4f);  // the notes keep most of the height
    laneH = std::max((float)px(kMinLane100), std::min(laneH, maxLane));
    const Layout L = layoutEditor(origin, avail, laneH);

    ChannelView& cv = st.views[c.channel];
    ui::TimeAxis ta;
    ui::KeyAxis ka;
    auto axes = [&]() {
        ta.origin = cv.origin;
        ta.pxPerTick = cv.pxPerTick100 * (double)t.scale;
        ta.left = L.grid.Min.x;
        ka.top = cv.top;
        ka.rowHeight = std::max(3.0f, (float)px(cv.rowHeight100));
        ka.y0 = L.grid.Min.y;
    };
    axes();
    const double visibleKeys = (double)L.grid.GetHeight() / ka.rowHeight;
    if (!cv.touched && (!cv.placed || cv.placedHeight != L.grid.GetHeight())) {
        // the first time a channel is shown, its notes are in the middle of the view; while the window still finds
        // its size and nobody has touched the view, it stays so
        cv.placed = true;
        cv.placedHeight = L.grid.GetHeight();
        const roll::NoteBounds b = roll::noteBounds(*c.notes);
        const double mid = b.any ? (double)(b.low + b.high + 1) * 0.5 : 66.0;
        cv.top = ui::clampTop(mid + visibleKeys * 0.5, visibleKeys);
        cv.origin = b.any ? (double)ui::snapFloor((double)b.first, c.bar) : 0.0;
        axes();
    }

    Pointer p;
    p.mouse = io.MousePos;
    p.tick = ta.tickAt(p.mouse.x);
    p.coord = ka.coordAt(p.mouse.y);
    p.key = (int)std::floor(p.coord);
    p.ctrl = io.KeyCtrl;
    p.shift = io.KeyShift;
    p.alt = io.KeyAlt;
    const float edgeTicks = (float)ta.ticksFor(px(6.0f));
    const char* gridHintText = nullptr;
    roll::Hit hover;
    int hoverKey = -1;
    bool dividerHot = false;

    // ruler: moves the play position
    ImGui::SetCursorScreenPos(L.ruler.Min);
    ImGui::InvisibleButton("##ruler", L.ruler.GetSize());
    if (ImGui::IsItemActive()) {
        Tick tick = p.alt ? (Tick)std::floor(p.tick) : ui::snapFloor(p.tick, c.snap);
        app.player.seek(tick < 0 ? 0 : tick);
    }
    hint(TR("Click or drag to move the play position"));

    // keyboard: sounds the keys
    ImGui::SetCursorScreenPos(L.keys.Min);
    ImGui::InvisibleButton("##keys", L.keys.GetSize());
    if (ImGui::IsItemHovered()) hoverKey = roll::clampKey(p.key);
    if (ImGui::IsItemActivated()) {
        st.drag = Drag();
        st.drag.kind = DragKind::Piano;
    }
    if (ImGui::IsItemActive() && st.drag.kind == DragKind::Piano) {
        sound(st, c, roll::clampKey(p.key), 100);
        hoverKey = roll::clampKey(p.key);
    }
    if (ImGui::IsItemDeactivated() && st.drag.kind == DragKind::Piano) {
        silence(st, app, c.channel);
        st.drag = Drag();
    }
    hint(TR("Click a key to hear it"));

    // the grid
    ImGui::SetCursorScreenPos(L.grid.Min);
    // an empty part shows a button over the grid (see emptyHelp): it must be able to take the mouse
    const bool emptyButton = c.notes->empty() && (app.view.tool == Tool::Erase || app.view.tool == Tool::Select);
    ImGui::InvisibleButton("##grid", L.grid.GetSize(), ImGuiButtonFlags_MouseButtonMask_ | (emptyButton ? ImGuiButtonFlags_AllowOverlap : 0));
    const ImGuiID gridId = ImGui::GetItemID();
    const bool gridHovered = ImGui::IsItemHovered();
    if (ImGui::IsItemActivated()) {
        cv.touched = true;
        pressGrid(st, c, GImGui->ActiveIdMouseButton, p, edgeTicks, cv);
    }
    if (ImGui::IsItemActive() && st.drag.kind != DragKind::None) dragGrid(st, c, p, cv, ta, ka);
    if (ImGui::IsItemDeactivated() && st.drag.kind != DragKind::None) releaseGrid(st, c);
    if (gridHovered && st.drag.kind == DragKind::None) {
        hover = roll::hitNote(*c.notes, c.longest, p.tick, p.key, edgeTicks);
        gridHintText = gridHint(st, c, hover, p.ctrl);
        st.gridHint = gridHintText;
    } else if (ImGui::IsItemActive()) gridHintText = st.gridHint;
    // Alt held through a drag must not open the menu when it is let go
    if (ImGui::IsItemActive() && io.KeyAlt) ImGui::SetKeyOwner(ImGuiMod_Alt, gridId);
    if (gridHovered || st.drag.kind == DragKind::Move || st.drag.kind == DragKind::Paint) hoverKey = roll::clampKey(p.key);
    if (gridHintText != nullptr) hint(gridHintText);

    // the divider between grid and lane
    ImGui::SetCursorScreenPos(L.divider.Min);
    ImGui::InvisibleButton("##divider", L.divider.GetSize());
    if (ImGui::IsItemActive()) st.laneHeight100 = std::max(kMinLane100, std::min(400.0f, st.laneHeight100 - io.MouseDelta.y / t.scale));
    if (ImGui::IsItemHovered() || ImGui::IsItemActive()) {
        ImGui::SetMouseCursor(ImGuiMouseCursor_ResizeNS);
        dividerHot = true;
    }
    hint(TR("Drag to make the lane taller or shorter"));

    // the lane: velocities or a controller
    roll::PaintFrame f;
    f.L = L;
    f.lane = st.lane;
    ImGui::SetCursorScreenPos(L.lane.Min);
    ImGui::InvisibleButton("##lane", L.lane.GetSize(), ImGuiButtonFlags_MouseButtonLeft | ImGuiButtonFlags_MouseButtonRight);
    {
        const int value = roll::laneValueAt(f, p.mouse.y);
        Drag& d = st.drag;
        const Tick step = c.snap > 0 ? c.snap : std::max<Tick>(1, (Tick)ta.ticksFor(px(4.0f)));
        const core::ControlId control = roll::laneControl(st.lane);
        if (ImGui::IsItemActivated()) {
            const int button = GImGui->ActiveIdMouseButton;
            d = Drag();
            d.before = st.sel;
            d.lastTick = p.tick;
            d.lastValue = value;
            if (st.lane == LaneKind::Velocity && button == ImGuiMouseButton_Left) {
                d.kind = DragKind::Velocity;
                d.work = roll::withFlags(*c.notes, st.sel);
                d.add = roll::anyFlag(d.work.flags, roll::kSelected);
                app.doc.beginGesture("Change velocity");
                d.gesture = true;
            } else if (st.lane != LaneKind::Velocity) {
                d.kind = button == ImGuiMouseButton_Right ? DragKind::ControlErase : DragKind::ControlDraw;
                d.workPart = c.part != nullptr ? *c.part : core::Part();
                app.doc.beginGesture(d.kind == DragKind::ControlErase ? "Delete controller points" : "Draw controller");
                d.gesture = true;
            }
        }
        if (ImGui::IsItemActive()) {
            if (d.kind == DragKind::Velocity) {
                if (roll::strokeVelocities(d.work, roll::kSelected, d.add, d.lastTick, roll::clampVelocity(d.lastValue), p.tick,
                                           roll::clampVelocity(value), ta.ticksFor(px(4.0f)))) {
                    gestureNotes(st, c, d.work);
                    d.changed = true;
                }
            } else if (d.kind == DragKind::ControlDraw) {
                if (roll::strokeControl(d.workPart, control, d.lastTick, d.lastValue, p.tick, value, step)) {
                    gestureLanes(st, c, d.workPart);
                    d.changed = true;
                }
            } else if (d.kind == DragKind::ControlErase) {
                if (roll::eraseControl(d.workPart, control, d.lastTick, p.tick, step)) {
                    gestureLanes(st, c, d.workPart);
                    d.changed = true;
                }
            }
            d.lastTick = p.tick;
            d.lastValue = value;
        }
        if (ImGui::IsItemDeactivated() && (d.kind == DragKind::Velocity || d.kind == DragKind::ControlDraw || d.kind == DragKind::ControlErase)) {
            if (d.changed) app.doc.endGesture();
            else app.doc.cancelGesture();
            st.revision = app.doc.revision();
            d = Drag();
        }
    }
    if (st.lane == LaneKind::Velocity)
        hint(roll::anyFlag(st.sel, roll::kSelected) ? TR("Drag across the bars to set the velocity of the selected notes")
                                                   : TR("Drag across the bars to set velocities"));
    else hint(TR("Left button draws the curve, right button removes points"));

    // Escape during a drag is ours (it takes the drag back), not Dear ImGui's, which would let go of the item and
    // so keep what the drag did
    if (st.drag.kind != DragKind::None) ImGui::SetKeyOwner(ImGuiKey_Escape, gridId);

    // the wheel, anywhere over the editor
    const ImRect whole(L.corner.Min, L.scrollCorner.Max);
    if (ImGui::IsWindowHovered() && whole.Contains(p.mouse) && (io.MouseWheel != 0.0f || io.MouseWheelH != 0.0f)) {
        const float wy = io.MouseWheel, wx = io.MouseWheelH;
        const float anchorX = std::max(L.grid.Min.x, std::min(p.mouse.x, L.grid.Max.x));
        const float anchorY = std::max(L.grid.Min.y, std::min(p.mouse.y, L.grid.Max.y));
        cv.touched = true;
        if (io.KeyCtrl && wy != 0.0f) {
            ui::zoomTimeAround(ta, anchorX, ui::clampD(cv.pxPerTick100 * std::pow(1.25, (double)wy), kMinPxPerTick100, kMaxPxPerTick100) * (double)t.scale);
            cv.pxPerTick100 = ta.pxPerTick / (double)t.scale;
            cv.origin = ta.origin;
        } else if (io.KeyAlt && wy != 0.0f) {
            // Alt is also the key of the menu: tell Dear ImGui that it was used for something else
            ImGui::SetKeyOwner(ImGuiMod_Alt, gridId);
            cv.rowHeight100 = std::max(kMinRow100, std::min(kMaxRow100, cv.rowHeight100 * (float)std::pow(1.15, (double)wy)));
            ui::zoomKeysAround(ka, anchorY, std::max(3.0f, (float)px(cv.rowHeight100)));
            cv.top = ka.top;
        } else if ((io.KeyShift && wy != 0.0f) || wx != 0.0f) {
            const double visible = (double)L.grid.GetWidth() / ta.pxPerTick;
            cv.origin -= (double)(wx != 0.0f ? -wx : wy) * visible * 0.125;
        } else if (wy != 0.0f) {
            cv.top += (double)wy * 3.0;
        }
        axes();
    }

    shortcuts(st, c);

    // what was done above may have replaced the song: draw the one that is current now
    const core::Song pin = app.doc.song();
    fillCtx(c, app, pin);
    if (st.sel.size() != c.notes->size()) st.sel.assign(c.notes->size(), 0);

    // scroll bars, after everything that may have moved the view
    const double visibleTicks = (double)L.grid.GetWidth() / ta.pxPerTick;
    const double visibleRows = (double)L.grid.GetHeight() / ka.rowHeight;
    const double content = (double)std::max(c.patternLength, c.notesEnd) + (double)c.bar * 4.0;
    const bool dragging = st.drag.kind == DragKind::Move || st.drag.kind == DragKind::Resize;
    if (!dragging) cv.origin = ui::clampD(cv.origin, 0.0, std::max(0.0, content - visibleTicks));
    else cv.origin = std::max(0.0, cv.origin);
    cv.top = ui::clampTop(cv.top, visibleRows);
    // the view follows the play position when it runs off the edge, a page at a time
    if (app.player.playing() && st.drag.kind == DragKind::None) {
        const double pos = (double)app.player.position();
        if (pos < cv.origin || pos >= cv.origin + visibleTicks) {
            cv.origin = std::max(0.0, pos - ta.ticksFor(px(8.0f)));
            cv.touched = true;
        }
    }
    {
        // the theme's scroll bars are made for window edges; inside the editor they need a little more contrast
        ImGui::PushStyleColor(ImGuiCol_ScrollbarBg, darken(t.c.panel, 0.14f));
        ImGui::PushStyleColor(ImGuiCol_ScrollbarGrab, t.c.raisedHover);
        ImGui::PushStyleColor(ImGuiCol_ScrollbarGrabHovered, lighten(t.c.raisedHover, 0.12f));
        ImGui::PushStyleColor(ImGuiCol_ScrollbarGrabActive, t.c.accentDim);
        ImS64 h = (ImS64)std::floor(cv.origin + 0.5);
        const ImS64 before = h;
        ImGui::ScrollbarEx(L.hscroll, ImGui::GetID("##hscroll"), ImGuiAxis_X, &h, (ImS64)visibleTicks, (ImS64)std::max(content, cv.origin + visibleTicks), ImDrawFlags_RoundNone);
        if (h != before) {
            cv.origin = (double)h;
            cv.touched = true;
        }
        hint(TR("Scroll through time (Shift and the wheel)"));
        ImS64 v = (ImS64)std::floor((128.0 - cv.top) * 100.0 + 0.5);
        const ImS64 vBefore = v;
        ImGui::ScrollbarEx(L.vscroll, ImGui::GetID("##vscroll"), ImGuiAxis_Y, &v, (ImS64)(visibleRows * 100.0), 12800, ImDrawFlags_RoundNone);
        if (v != vBefore) {
            cv.top = ui::clampTop(128.0 - (double)v / 100.0, visibleRows);
            cv.touched = true;
        }
        hint(TR("Scroll through the keys (the wheel)"));
        ImGui::PopStyleColor(4);
    }
    axes();

    // drawing
    f.time = ta;
    f.keys = ka;
    f.song = c.song;
    f.pattern = c.pattern;
    f.part = c.part;
    f.notes = c.notes;
    f.selection = &st.sel;
    f.longest = c.longest;
    f.channel = c.channel;
    f.color = roll::channelInk(*c.song, c.channel);
    f.bar = c.bar;
    f.beat = c.beat;
    f.snap = c.snap;
    f.patternLength = c.patternLength;
    f.ghosts = st.ghosts;
    f.laneDefault = laneDefault(c, st.lane);
    f.hoverKey = hoverKey;
    f.pressedKey = st.drag.sounding;
    f.hoverNote = hover.index;
    f.showPlay = true;
    f.playPos = app.player.position();
    f.rect = st.drag.kind == DragKind::Rect && st.drag.moved;
    f.rectA = st.drag.pressMouse;
    f.rectB = p.mouse;
    ImDrawList* dl = ImGui::GetWindowDrawList();
    roll::paintGrid(dl, f);
    roll::paintKeyboard(dl, f);
    roll::paintRuler(dl, f);
    roll::paintCorner(dl, f);
    roll::paintDivider(dl, f, dividerHot);
    roll::paintLane(dl, f);
    dl->AddRectFilled(ImVec2(L.vscroll.Min.x, L.ruler.Min.y), ImVec2(L.vscroll.Max.x, L.ruler.Max.y), t.c.panel);
    dl->AddRectFilled(L.scrollCorner.Min, L.scrollCorner.Max, t.c.panel);

    if (c.notes->empty() && st.drag.kind == DragKind::None) emptyHelp(app, L.grid);

    // the cursor says what a drag would do; a small badge beside the arrow names the tool
    Icon badge = Icon::None;
    const DragKind k = st.drag.kind;
    if (k == DragKind::Move || k == DragKind::Pan) ImGui::SetMouseCursor(ImGuiMouseCursor_ResizeAll);
    else if (k == DragKind::Resize) ImGui::SetMouseCursor(ImGuiMouseCursor_ResizeEW);
    else if (k == DragKind::Erase) badge = Icon::Eraser;
    else if (k == DragKind::Paint) badge = Icon::Brush;
    else if (k == DragKind::None && gridHovered) {
        if (p.ctrl) badge = Icon::Select;
        else if (app.view.tool == Tool::Erase) badge = Icon::Eraser;
        else if (hover.index >= 0) {
            ImGui::SetMouseCursor(hover.part == roll::HitPart::End ? ImGuiMouseCursor_ResizeEW : ImGuiMouseCursor_ResizeAll);
            if (p.shift && hover.part == roll::HitPart::Body) badge = Icon::Plus;
        } else if (app.view.tool == Tool::Draw) badge = Icon::Pencil;
        else if (app.view.tool == Tool::Paint) badge = Icon::Brush;
        else if (app.view.tool == Tool::Select) badge = Icon::Select;
    }
    if (badge != Icon::None) {
        ImDrawList* fg = ImGui::GetForegroundDrawList();
        const float s = px(16.0f);
        const ImVec2 a(std::floor(p.mouse.x + px(12.0f)), std::floor(p.mouse.y + px(16.0f)));
        drawSurface(fg, a, a + ImVec2(s, s), Surface::Raised, t.c.raised, px(3.0f));
        drawIcon(fg, badge, a + ImVec2(s * 0.5f, s * 0.5f), px(12.0f), t.c.text);
    }
    ImGui::SetCursorScreenPos(ImVec2(L.corner.Min.x, L.hscroll.Max.y));
    ImGui::Dummy(ImVec2(0, 0));
}

}  // namespace

void pianoRollWindow(App& app, bool* open) {
    const ImGuiWindowFlags flags = ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse | ImGuiWindowFlags_NoNavInputs;
    const bool visible = beginWindow(WindowTitle("Piano roll", "pianoroll"), open, flags);
    State& st = state();
    if (!visible) {
        if (st.drag.kind != DragKind::None) abandonDrag(st, app, st.channel);
        ImGui::End();
        return;
    }
    const core::Song& song = app.doc.song();
    if (song.channels.empty() || song.pattern(app.view.pattern) == nullptr) {
        label(TR("There is no pattern to edit."));
        ImGui::End();
        return;
    }
    if (app.view.channel < 0 || app.view.channel >= (int)song.channels.size()) app.view.channel = 0;
    if (st.pattern != app.view.pattern || st.channel != app.view.channel) {
        if (st.drag.kind != DragKind::None) abandonDrag(st, app, st.channel);
        st.sel.clear();
        st.pattern = app.view.pattern;
        st.channel = app.view.channel;
        st.revision = app.doc.revision();
    }
    // a change of the song that was not made here (undo, redo, another window) may have moved any note
    if (app.doc.revision() != st.revision) {
        if (st.drag.gesture && !app.doc.inGesture()) {
            silence(st, app, st.channel);
            st.drag = Drag();
        }
        st.sel.clear();
        st.revision = app.doc.revision();
    }

    // the song as it is at the start of the frame, held so that the pointers into it stay valid through edits
    const core::Song pin = app.doc.song();
    Ctx c;
    fillCtx(c, app, pin);
    if (st.sel.size() != c.notes->size()) st.sel.assign(c.notes->size(), 0);

    toolRow(st, c);
    editor(st, c);
    ImGui::End();
}

}  // namespace edifon::app
