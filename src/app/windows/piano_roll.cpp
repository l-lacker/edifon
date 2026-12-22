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
#include <cstring>
#include <map>
#include <vector>

#include "app/live_input.h"
#include "app/tr.h"
#include "app/windows/markers/song_ruler.h"
#include "app/windows/voice/voice_give.h"
#include "app/windows/piano_roll/roll_chord.h"
#include "app/windows/piano_roll/roll_model.h"
#include "app/windows/piano_roll/roll_tools.h"
#include "app/windows/piano_roll/roll_view.h"
#include "core/model/edit.h"
#include "core/target.h"
#include "imgui.h"
#include "imgui_internal.h"
#include "ui/draw.h"
#include "ui/editor.h"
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
    int button = 0;     // the mouse button that began the drag
};

struct State {
    std::map<int, ChannelView> views;  // by channel, for the tune of generation below
    std::uint64_t generation = 0;      // the document's generation the views belong to
    std::vector<std::uint8_t> sel;     // one flag per note of the part shown
    int pattern = -1, channel = -1;
    std::uint64_t revision = 0;        // the document's revision after the last change made here
    Tick lastLength = 0;               // of the note last added or touched; 0 = one snap step
    int lastVelocity = 100;
    bool ghosts = true;
    markers::RulerState ruler;
    roll::Chord chord = roll::Chord::Single;  // what the pencil draws on the clicked key
    bool stayInKey = false;                   // drawn and moved notes go to the nearest note of the tune's key
    LaneKind lane = LaneKind::Velocity;
    float laneHeight100 = 84.0f;
    Drag drag;
    std::vector<Note> clipboard;       // starts relative to the first note
    const char* gridHint = nullptr;    // the hint of the grid when the drag began, kept while it lasts
    // the note tool whose settings are open, with a live preview: the song is changed by a gesture as the
    // settings change, OK keeps it and Cancel takes it back
    struct Panel {
        int kind = 0;                  // a PanelKind; 0 = none
        bool request = false;          // open the box this frame
        Notes base;                    // the notes as they were when it opened
        bool applied = false;
        float values[4] = {0, 0, 0, 0};
        float shown[4] = {-1, -1, -1, -1};  // the values of the preview on screen
        int choice = 0, shownChoice = -1;
        bool flag = false, shownFlag = false;
    } panel;
    bool openContext = false;          // a right click on empty grid: open its menu
    Tick contextTick = 0;
    ImRect gridRect;                   // where the grid was last drawn, for "Zoom to fit" and the tool box
};

enum PanelKind { PanelNone, PanelQuantize, PanelTranspose, PanelVelScale, PanelVelSet, PanelVelRamp, PanelVelRandom, PanelStretch, PanelStrum, PanelArpeggio };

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
    Tick bar = 1920, beat = 480;  // at the start of the pattern
    Tick snap = 0;                // the snap step at the start (a bar's length when snapping to bars): for steps
    ui::MeterGrid meter;          // where the bars are
    ui::Snapper snapper;          // what placing and dragging snap to
    Tick patternLength = 0;
};

// The player's position is in the time of what plays: the pattern's own, or in Song mode the song's, where the pattern
// lies somewhere in the playlist.
struct PlayPlace {
    bool songTime = false;
    markers::Place place;
    Tick position = 0;   // in the pattern's time
    bool inside = true;  // the position lies in the pattern
};

PlayPlace playPlace(const App& app, const core::Song& song, int pattern) {
    PlayPlace p;
    p.songTime = app.player.playing() ? app.player.playingSong() : app.view.songMode;
    const Tick at = app.player.position();
    p.place = markers::placeOf(song, pattern, p.songTime ? at : -1);
    p.position = at - (p.songTime ? p.place.shift : 0);
    p.inside = !p.songTime || p.place.under;
    return p;
}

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
    // a pattern is drawn with the song's meter as if it started at the start of the song
    c.meter.clear();
    for (const core::MeterChange& m : song.time.meters()) ui::addMeter(c.meter, m.tick, m.numerator, m.denominator);
    c.bar = std::max<Tick>(1, ui::barLength(c.meter, 0));
    c.beat = std::max<Tick>(1, ui::beatLength(c.meter, 0));
    c.snapper.grid = &c.meter;
    c.snapper.bars = app.view.snap < 0;
    c.snapper.step = app.view.snap < 0 ? 0 : app.view.snap;
    c.snap = c.snapper.stepAt(0);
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
    bool lineBefore;  // a separator before it in the list
};

const SnapChoice kSnaps[] = {
    {"Bar", 1, 1, true, false},
    {"Beat", 1, 1, false, false},
    {"1/2 beat", 1, 2, false, false},
    {"1/4 beat", 1, 4, false, false},
    {"1/8 beat", 1, 8, false, false},
    {"1/3 beat (triplet)", 1, 3, false, true},
    {"1/6 beat (triplet)", 1, 6, false, false},
    {"1/12 beat (triplet)", 1, 12, false, false},
    {"3/4 beat (dotted)", 3, 4, false, true},
    {"3/8 beat (dotted)", 3, 8, false, false},
    {"None", 0, 1, false, true},
};

// What app.view.snap holds for a choice: -1 for bars (they follow the meter), else ticks, 0 for none.
Tick snapTicks(const SnapChoice& s, Tick beat) {
    if (s.bar) return -1;
    if (s.num == 0) return 0;
    return beat * s.num / s.den;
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

// --- note tools -------------------------------------------------------------------------------------------------

// The chip's range of keys for this channel, when the documents give one.
bool chipRange(const Ctx& c, int* lo, int* hi) {
    const core::TargetLimits limits = core::limitsOf(c.song->target);
    const bool drums = c.song->channels[(std::size_t)c.channel].role == core::ChannelRole::Drums;
    *lo = drums ? limits.drumKeyMin : limits.melodyKeyMin;
    *hi = drums ? limits.drumKeyMax : limits.melodyKeyMax;
    return *lo != core::kUnknown && *hi != core::kUnknown && *lo <= *hi;
}

// The step quantize and chop use: the snap, or a quarter beat when there is none.
Tick toolStep(const Ctx& c) {
    return c.snap > 0 ? c.snap : std::max<Tick>(1, c.beat / 4);
}

Tick arpStep(const Ctx& c, int choice) {
    static const int dens[] = {2, 4, 6, 8};
    return std::max<Tick>(1, c.beat / dens[choice < 0 || choice > 3 ? 1 : choice]);
}

const char* panelLabel(int kind) {  // English: the name of the undo step
    switch (kind) {
        case PanelQuantize: return "Quantize notes";
        case PanelTranspose: return "Transpose notes";
        case PanelVelScale: return "Scale velocities";
        case PanelVelSet: return "Set velocities";
        case PanelVelRamp: return "Ramp velocities";
        case PanelVelRandom: return "Randomize velocities";
        case PanelStretch: return "Stretch notes";
        case PanelStrum: return "Strum chords";
        case PanelArpeggio: return "Arpeggiate chords";
        default: return "Edit notes";
    }
}

Notes applyPanel(const State::Panel& pn, const Ctx& c) {
    const float* v = pn.values;
    switch (pn.kind) {
        case PanelQuantize: return roll::quantize(pn.base, toolStep(c), (int)v[0], pn.flag);
        case PanelTranspose: {
            int lo = 0, hi = 127;
            const bool known = chipRange(c, &lo, &hi);
            return roll::transpose(pn.base, (int)v[0] + 12 * (int)v[1], pn.flag && known, lo, hi);
        }
        case PanelVelScale: return roll::scaleVelocities(pn.base, (int)v[0]);
        case PanelVelSet: return roll::setVelocities(pn.base, (int)v[0]);
        case PanelVelRamp: return roll::rampVelocities(pn.base, (int)v[0], (int)v[1]);
        case PanelVelRandom: return roll::randomizeVelocities(pn.base, (int)v[0], (std::uint32_t)v[1]);
        case PanelStretch: return roll::stretch(pn.base, (int)v[0]);
        case PanelStrum: return roll::strum(pn.base, (Tick)v[0], pn.flag);
        case PanelArpeggio: return roll::arpeggio(pn.base, arpStep(c, pn.choice), (int)v[0] == 1 ? roll::ArpMode::Down : ((int)v[0] == 2 ? roll::ArpMode::UpDown : roll::ArpMode::Up));
        default: return pn.base;
    }
}

// Opens the box of a tool that has settings; the preview starts at once.
void openTool(State& st, const Ctx& c, int kind) {
    if (c.notes->empty() || st.drag.kind != DragKind::None) return;
    State::Panel pn;
    pn.kind = kind;
    pn.request = true;
    pn.base = roll::withFlags(*c.notes, st.sel);
    float* v = pn.values;
    switch (kind) {
        case PanelQuantize: v[0] = 100.0f; break;
        case PanelTranspose: pn.flag = true; break;
        case PanelVelScale: v[0] = 80.0f; break;
        case PanelVelSet: v[0] = 100.0f; break;
        case PanelVelRamp: v[0] = 40.0f; v[1] = 110.0f; break;
        case PanelVelRandom: v[0] = 10.0f; v[1] = 1.0f; break;
        case PanelStretch: v[0] = 200.0f; break;
        case PanelStrum: v[0] = 20.0f; break;
        case PanelArpeggio: pn.choice = 1; break;
        default: break;
    }
    st.panel = pn;
    c.app->doc.beginGesture(panelLabel(kind));
}

// A tool without settings: one edit at once.
void runTool(State& st, const Ctx& c, const char* label, Notes (*fn)(const Notes&)) {
    if (c.notes->empty() || st.drag.kind != DragKind::None) return;
    commit(st, c, label, fn(roll::withFlags(*c.notes, st.sel)));
}

Notes doubleLengths(const Notes& n) { return roll::scaleLengths(n, 2, 1); }
Notes halveLengths(const Notes& n) { return roll::scaleLengths(n, 1, 2); }

void toolsMenu(State& st, const Ctx& c) {
    if (!ImGui::BeginPopup("##toolsmenu")) return;
    const bool any = !c.notes->empty();
    const bool sel = roll::anyFlag(st.sel, roll::kSelected);
    ImGui::BeginDisabled(!any);
    if (ImGui::MenuItem(TR("Quantize..."), "Ctrl+Q")) openTool(st, c, PanelQuantize);
    hint(TR("Move note starts to the snap grid, by a strength"));
    if (ImGui::MenuItem(TR("Legato"))) runTool(st, c, "Legato", roll::legato);
    hint(TR("Lengthen every note to the start of the next one"));
    if (ImGui::MenuItem(TR("Cut overlaps"))) runTool(st, c, "Cut overlaps", roll::cutOverlaps);
    hint(TR("Shorten notes that last past the start of the next one"));
    if (ImGui::MenuItem(TR("Transpose..."))) openTool(st, c, PanelTranspose);
    hint(TR("Move the notes up or down by semitones and octaves"));
    ImGui::Separator();
    if (ImGui::BeginMenu(TR("Velocities"))) {
        if (ImGui::MenuItem(TR("Scale..."))) openTool(st, c, PanelVelScale);
        hint(TR("Make the notes louder or softer by a percentage"));
        if (ImGui::MenuItem(TR("Set..."))) openTool(st, c, PanelVelSet);
        hint(TR("Give the notes one velocity"));
        if (ImGui::MenuItem(TR("Crescendo..."))) openTool(st, c, PanelVelRamp);
        hint(TR("Velocities from one value at the first note to another at the last"));
        if (ImGui::MenuItem(TR("Randomize..."))) openTool(st, c, PanelVelRandom);
        hint(TR("A little randomness in the velocities, repeatable by its seed"));
        ImGui::EndMenu();
    }
    if (ImGui::BeginMenu(TR("Lengths"))) {
        if (ImGui::MenuItem(TR("Double"))) runTool(st, c, "Double lengths", doubleLengths);
        hint(TR("Make every note twice as long"));
        if (ImGui::MenuItem(TR("Halve"))) runTool(st, c, "Halve lengths", halveLengths);
        hint(TR("Make every note half as long"));
        if (ImGui::MenuItem(TR("Set to the snap step"))) {
            const Tick step = toolStep(c);
            if (any && st.drag.kind == DragKind::None) commit(st, c, "Set lengths", roll::setLengths(roll::withFlags(*c.notes, st.sel), step));
        }
        hint(TR("Make every note one snap step long"));
        if (ImGui::MenuItem(TR("Stretch..."))) openTool(st, c, PanelStretch);
        hint(TR("Stretch or squeeze the notes in time"));
        ImGui::EndMenu();
    }
    if (ImGui::MenuItem(TR("Strum..."))) openTool(st, c, PanelStrum);
    hint(TR("Let the notes of each chord start one after another, as on a guitar"));
    if (ImGui::MenuItem(TR("Arpeggio..."))) openTool(st, c, PanelArpeggio);
    hint(TR("Turn each chord into a run of its notes"));
    {
        const Tick step = toolStep(c);
        const bool tooMany = roll::chopCount(roll::withFlags(*c.notes, st.sel), step) > roll::kMaxToolNotes;
        if (ImGui::MenuItem(TR("Chop to the snap step"), nullptr, false, !tooMany)) {
            if (any && st.drag.kind == DragKind::None) commit(st, c, "Chop notes", roll::chop(roll::withFlags(*c.notes, st.sel), step));
        }
        hint(tooMany ? TR("Too many pieces: choose a longer snap step or select fewer notes") : TR("Cut every note into pieces one snap step long"));
    }
    if (ImGui::BeginMenu(TR("Flip"))) {
        if (ImGui::MenuItem(TR("In time"))) runTool(st, c, "Flip in time", roll::flipTime);
        hint(TR("Play the notes backwards: the first becomes the last"));
        if (ImGui::MenuItem(TR("In pitch"))) runTool(st, c, "Flip in pitch", roll::flipPitch);
        hint(TR("Turn the notes upside down: the highest becomes the lowest"));
        ImGui::EndMenu();
    }
    ImGui::EndDisabled();
    ImGui::Separator();
    label(sel ? TR("The tools change the selected notes.") : TR("Nothing is selected: the tools change every note."));
    ImGui::EndPopup();
}

void finishPanel(State& st, const Ctx& c, bool keep) {
    State::Panel& pn = st.panel;
    App& app = *c.app;
    if (app.doc.inGesture()) {
        if (keep && pn.applied) app.doc.endGesture();
        else {
            app.doc.cancelGesture();
            st.sel = roll::keepFlags(pn.base.flags, roll::kSelected);
        }
    }
    st.revision = app.doc.revision();
    pn = State::Panel();
}

// The box of a tool with settings: a sentence, the settings, OK and Cancel. What the settings do shows in the
// grid at once.
void toolPanel(State& st, const Ctx& c) {
    State::Panel& pn = st.panel;
    if (pn.kind == PanelNone) return;
    if (!c.app->doc.inGesture()) {  // undone from outside, or the song was replaced
        pn = State::Panel();
        return;
    }
    if (pn.request) {
        ImGui::OpenPopup("##notetool");
        pn.request = false;
    }
    ImGui::SetNextWindowPos(ImVec2(st.gridRect.Max.x - px(10.0f), st.gridRect.Min.y + px(10.0f)), ImGuiCond_Appearing, ImVec2(1.0f, 0.0f));
    ImGui::PushStyleColor(ImGuiCol_ModalWindowDimBg, IM_COL32(0, 0, 0, 0));  // the grid stays visible: it is the preview
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(px(12.0f), px(10.0f)));
    const bool open = ImGui::BeginPopupModal("##notetool", nullptr, ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoSavedSettings);
    ImGui::PopStyleVar();
    ImGui::PopStyleColor();
    if (!open) {
        finishPanel(st, c, false);
        return;
    }
    float* v = pn.values;
    const float gap = px(6.0f);
    auto number = [&](const char* id, float* value, float lo, float hi, float perPixel, const char* fmt, const char* caption, const char* help) {
        lcdDrag(id, value, lo, hi, perPixel, fmt, 58, caption);
        *value = std::floor(*value + 0.5f);
        hint(help);
    };
    auto choice = [&](const char* text, bool on, const char* help) {
        bool b = on;
        const bool pressed = toggleButton(text, &b);
        hint(help);
        return pressed;
    };
    const char* title = "";
    const char* sentence = "";
    switch (pn.kind) {
        case PanelQuantize: title = TR("Quantize"); sentence = TR("Moves note starts towards the snap grid."); break;
        case PanelTranspose: title = TR("Transpose"); sentence = TR("Moves the notes up or down."); break;
        case PanelVelScale: title = TR("Scale velocities"); sentence = TR("Makes the notes louder or softer."); break;
        case PanelVelSet: title = TR("Set velocities"); sentence = TR("Gives every note the same velocity."); break;
        case PanelVelRamp: title = TR("Crescendo"); sentence = TR("From one velocity at the first note to another at the last."); break;
        case PanelVelRandom: title = TR("Randomize velocities"); sentence = TR("The same seed gives the same result again."); break;
        case PanelStretch: title = TR("Stretch"); sentence = TR("Stretches the notes in time from the first one."); break;
        case PanelStrum: title = TR("Strum"); sentence = TR("The notes of each chord start one after another."); break;
        case PanelArpeggio: title = TR("Arpeggio"); sentence = TR("Each chord becomes a run of its notes."); break;
        default: break;
    }
    section(title);
    label(sentence);
    ImGui::Dummy(ImVec2(0, px(2.0f)));
    switch (pn.kind) {
        case PanelQuantize:
            number("##strength", &v[0], 0, 100, 0.5f, "%.0f %%", TR("STRENGTH"), TR("Drag up or down: at 100% (the most) the starts land on the grid"));
            ImGui::SameLine(0, gap);
            if (choice(TR("Ends too"), pn.flag, TR("Move the ends of the notes to the grid as well"))) pn.flag = !pn.flag;
            break;
        case PanelTranspose: {
            number("##semis", &v[0], -12, 12, 0.1f, "%+.0f", TR("SEMITONES"), TR("Semitones up (more) or down (less)"));
            ImGui::SameLine(0, gap);
            number("##octaves", &v[1], -4, 4, 0.05f, "%+.0f", TR("OCTAVES"), TR("Octaves up (more) or down (less)"));
            int lo = 0, hi = 127;
            const bool known = chipRange(c, &lo, &hi);
            ImGui::BeginDisabled(!known);
            if (choice(TR("Keep inside the chip's range"), pn.flag && known, known ? TR("Notes that would leave the keys the chip plays are moved back by octaves") : TR("The range of this chip is not known"))) pn.flag = !pn.flag;
            ImGui::EndDisabled();
            if (known) {
                char a[16], b[16], text[64];
                roll::keyName(lo, a, sizeof a);
                roll::keyName(hi, b, sizeof b);
                std::snprintf(text, sizeof text, TR("The chip plays %s to %s."), a, b);
                ImGui::SameLine(0, gap);
                ImGui::AlignTextToFramePadding();
                label(text);
            }
            break;
        }
        case PanelVelScale: number("##pct", &v[0], 0, 200, 0.5f, "%.0f %%", TR("PERCENT"), TR("Drag up or down: below 100% (no change) the notes get softer")); break;
        case PanelVelSet: number("##vel", &v[0], 1, 127, 0.5f, "%.0f", TR("VELOCITY"), TR("The velocity every note gets, from 1 to 127")); break;
        case PanelVelRamp:
            number("##from", &v[0], 1, 127, 0.5f, "%.0f", TR("FROM"), TR("The velocity of the first note"));
            ImGui::SameLine(0, gap);
            number("##to", &v[1], 1, 127, 0.5f, "%.0f", TR("TO"), TR("The velocity of the last note"));
            break;
        case PanelVelRandom:
            number("##amount", &v[0], 0, 64, 0.25f, "%.0f", TR("AMOUNT"), TR("How far a velocity may move either way"));
            ImGui::SameLine(0, gap);
            number("##seed", &v[1], 1, 999, 0.5f, "%.0f", TR("SEED"), TR("Another seed gives other random numbers; the same seed the same ones"));
            break;
        case PanelStretch: number("##stretch", &v[0], 25, 400, 1.0f, "%.0f %%", TR("PERCENT"), TR("Drag up or down: 200% (twice as slow) or 50% (twice as fast)")); break;
        case PanelStrum:
            number("##delay", &v[0], 1, 240, 0.5f, "%.0f", TR("TICKS"), TR("How much later each next note of a chord starts (480 ticks are a beat)"));
            ImGui::SameLine(0, gap);
            if (choice(TR("Downwards"), pn.flag, TR("Start from the highest note instead of the lowest"))) pn.flag = !pn.flag;
            break;
        case PanelArpeggio: {
            static const char* const steps[] = {"1/2 beat", "1/4 beat", "1/6 beat", "1/8 beat"};
            for (int i = 0; i < 4; i++) {
                if (i > 0) ImGui::SameLine(0, px(2.0f));
                ImGui::PushID(i);
                if (choice(TR(steps[i]), pn.choice == i, TR("How long each note of the run is"))) pn.choice = i;
                ImGui::PopID();
            }
            static const char* const modes[] = {"Up", "Down", "Up and down"};
            for (int i = 0; i < 3; i++) {
                if (i > 0) ImGui::SameLine(0, px(2.0f));
                ImGui::PushID(10 + i);
                if (choice(TR(modes[i]), (int)v[0] == i, TR("The order the notes of the chord are played in"))) v[0] = (float)i;
                ImGui::PopID();
            }
            if (roll::arpeggioCount(pn.base, arpStep(c, pn.choice)) > roll::kMaxToolNotes) {
                ImGui::PushStyleColor(ImGuiCol_Text, theme().c.bad);
                ImGui::TextUnformatted(TR("Too many notes: choose a longer step or select fewer chords."));
                ImGui::PopStyleColor();
            }
            break;
        }
        default: break;
    }
    // the preview: the song as these settings would make it
    if (std::memcmp(pn.values, pn.shown, sizeof pn.values) != 0 || pn.choice != pn.shownChoice || pn.flag != pn.shownFlag) {
        gestureNotes(st, c, applyPanel(pn, c));
        std::memcpy(pn.shown, pn.values, sizeof pn.values);
        pn.shownChoice = pn.choice;
        pn.shownFlag = pn.flag;
        pn.applied = true;
    }
    ImGui::Dummy(ImVec2(0, px(4.0f)));
    const bool ok = primaryButton(TR("OK"), ImVec2(px(80.0f), 0)) || ImGui::IsKeyPressed(ImGuiKey_Enter, false);
    hint(TR("Keep the change (Enter)"));
    ImGui::SameLine(0, gap);
    const bool cancel = button(TR("Cancel"), ImVec2(px(80.0f), 0)) || ImGui::IsKeyPressed(ImGuiKey_Escape, false);
    hint(TR("Put the notes back as they were (Escape)"));
    if (ok || cancel) {
        finishPanel(st, c, ok);
        ImGui::CloseCurrentPopup();
    }
    ImGui::EndPopup();
}

// Fits the notes (or the pattern when it has none) into the grid, in time and in keys.
void zoomToFit(State& st, const Ctx& c) {
    if (st.gridRect.GetWidth() < 10.0f || st.gridRect.GetHeight() < 10.0f) return;
    const Theme& t = theme();
    ChannelView& cv = st.views[c.channel];
    const roll::NoteBounds b = roll::noteBounds(*c.notes);
    double from = 0.0, to = (double)std::max<Tick>(c.patternLength, 1);
    if (b.any) {
        from = (double)ui::barFloor(c.meter, (double)b.first);
        to = (double)std::max<Tick>(ui::barCeil(c.meter, (double)b.last), (Tick)from + 1);
    }
    cv.pxPerTick100 = ui::clampD((double)st.gridRect.GetWidth() / (to - from) / (double)t.scale, kMinPxPerTick100, kMaxPxPerTick100);
    cv.origin = from;
    const int low = b.any ? b.low - 1 : 54, high = b.any ? b.high + 1 : 78;
    const double rows = (double)(high - low + 1);
    cv.rowHeight100 = std::max(kMinRow100, std::min(kMaxRow100, (float)((double)st.gridRect.GetHeight() / rows / (double)t.scale)));
    const double visible = (double)st.gridRect.GetHeight() / std::max(3.0, (double)px(cv.rowHeight100));
    cv.top = ui::clampTop((double)(low + high + 1) * 0.5 + visible * 0.5, visible);
    cv.touched = true;
    cv.placed = true;
}

// The menu of a right click on empty grid.
void gridMenu(State& st, const Ctx& c) {
    if (st.openContext) {
        ImGui::OpenPopup("##gridmenu");
        st.openContext = false;
    }
    if (!ImGui::BeginPopup("##gridmenu")) return;
    if (ImGui::MenuItem(TR("Paste here"), "Ctrl+V", false, !st.clipboard.empty()))
        commit(st, c, "Paste notes", roll::pasteAt(roll::withFlags(*c.notes, st.sel), st.clipboard, st.contextTick));
    hint(TR("Put the copied notes here"));
    if (ImGui::MenuItem(TR("Select all"), "Ctrl+A", false, !c.notes->empty())) st.sel.assign(c.notes->size(), roll::kSelected);
    hint(TR("Select every note of the channel"));
    if (ImGui::MenuItem(TR("Zoom to fit"), "Ctrl+F")) zoomToFit(st, c);
    hint(TR("Show all the notes, as large as they fit"));
    ImGui::EndPopup();
}

// --- the tool row -------------------------------------------------------------------------------------------------

// "C major" in the interface's language.
std::string keyLabel(const core::MusicKey& key) {
    static const char* const formats[core::kScaleCount] = {"", "%s major", "%s minor", "%s pentatonic major", "%s pentatonic minor", "%s blues"};
    if (!key.set()) return TR("None");
    char text[96];
    std::snprintf(text, sizeof text, TR(formats[(int)key.scale]), core::pitchName(key.root));
    return text;
}

// Whether drawn and moved notes are pulled onto the key now.
bool pullingToKey(const State& st, const Ctx& c) {
    return st.stayInKey && c.song->markers.key.set();
}

void setKey(const Ctx& c, const core::MusicKey& key) {
    if (key == c.song->markers.key) return;
    c.app->doc.edit("Set the key", [&](core::Song& s) { s.markers.key = key; });
}

core::MusicKey makeKey(int root, core::Scale scale) {
    core::MusicKey k;
    k.root = root;
    k.scale = scale;
    return k;
}

void keyMenu(const Ctx& c) {
    const core::MusicKey now = c.song->markers.key;
    const float w = px(190.0f);
    if (ImGui::Selectable(TR("None"), !now.set(), 0, ImVec2(w, 0))) setKey(c, core::MusicKey());
    ImGui::Separator();
    // the two keys that use only the white keys first: the ones most tunes for beginners are in
    const core::MusicKey cMajor = makeKey(0, core::Scale::Major), aMinor = makeKey(9, core::Scale::Minor);
    if (ImGui::Selectable(keyLabel(cMajor).c_str(), now == cMajor, 0, ImVec2(w, 0))) setKey(c, cMajor);
    if (ImGui::Selectable(keyLabel(aMinor).c_str(), now == aMinor, 0, ImVec2(w, 0))) setKey(c, aMinor);
    ImGui::Separator();
    static const char* const scaleMenus[core::kScaleCount] = {"", "Major", "Minor", "Pentatonic major", "Pentatonic minor", "Blues"};
    for (int s = 1; s < core::kScaleCount; s++) {
        if (!ImGui::BeginMenu(TR(scaleMenus[s]))) continue;
        for (int root = 0; root < 12; root++) {
            const core::MusicKey k = makeKey(root, (core::Scale)s);
            ImGui::PushID(root);
            if (ImGui::Selectable(keyLabel(k).c_str(), now == k, 0, ImVec2(px(170.0f), 0))) setKey(c, k);
            ImGui::PopID();
        }
        ImGui::EndMenu();
    }
    ImGui::Separator();
    // a guess from how long each pitch class sounds in the whole tune
    double weights[12];
    roll::songPitchWeights(*c.song, weights);
    const core::MusicKey guess = core::guessKey(weights);
    std::string text = TR("Guess from the notes");
    if (guess.set()) text += ": " + keyLabel(guess);
    if (ImGui::Selectable((text + "##guess").c_str(), false, guess.set() ? 0 : ImGuiSelectableFlags_Disabled, ImVec2(w, 0))) setKey(c, guess);
    hint(guess.set() ? TR("Set the key that most of the tune's notes belong to") : TR("Draw some notes first; the guess counts them"));
}

void chordMenu(State& st) {
    for (int i = 0; i < roll::kChordCount; i++) {
        const roll::Chord ch = (roll::Chord)i;
        ImGui::PushID(i);
        const ImVec2 at = ImGui::GetCursorScreenPos();
        if (ImGui::Selectable(TR(roll::chordName(ch)), st.chord == ch, 0, ImVec2(px(190.0f), 0))) st.chord = ch;
        // the chord on C, faint at the right, as a picture of its shape
        const char* example = roll::chordExample(ch);
        const float ew = ImGui::CalcTextSize(example).x;
        ImGui::GetWindowDrawList()->AddText(ImVec2(at.x + px(190.0f) - ew, at.y), theme().c.textDim, example);
        ImGui::PopID();
    }
}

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
    // Starts the next group of the row after a divider, or on a new line when it would not fit: at a large interface
    // size the row wraps instead of hiding its last controls behind the window's edge.
    const float pad = ImGui::GetStyle().FramePadding.x * 2.0f + px(8.0f);
    auto group = [&](float width) {
        ImGui::SameLine(0, gap);
        if (ImGui::GetContentRegionAvail().x < px(9.0f) + gap * 2.0f + width) {
            ImGui::NewLine();
            return;
        }
        toolbarDivider();
        ImGui::SameLine(0, gap);
    };
    for (int i = 0; i < 4; i++) {
        if (i > 0) ImGui::SameLine(0, gap);
        if (iconButton(tools[i].id, tools[i].icon, app.view.tool == tools[i].tool)) app.view.tool = tools[i].tool;
        hint(TR(tools[i].hint));
        if (i == 0) {
            // what the pencil draws, beside it
            ImGui::SameLine(0, gap);
            ImVec2 chordAt;
            if (chooser("##chordchooser", 0, TR(roll::chordName(st.chord)), 136, &chordAt)) ImGui::OpenPopup("##chordmenu");
            hint(TR("Choose what the pencil draws: one note, or a whole chord on the note you click"));
            ImGui::SetNextWindowPos(chordAt, ImGuiCond_Appearing);
            if (ImGui::BeginPopup("##chordmenu")) {
                chordMenu(st);
                ImGui::EndPopup();
            }
        }
    }
    group(ImGui::CalcTextSize(TR("Tools")).x + px(21.0f) + pad);
    if (iconTextButton(TR("Tools"), Icon::Sliders, ImVec2(0, h))) ImGui::OpenPopup("##toolsmenu");
    hint(TR("Quantize, legato, transpose, velocities and more, for the selected notes or all of them"));
    toolsMenu(st, c);

    // snap
    group(ImGui::CalcTextSize(TR("Snap")).x + px(5.0f) + px(84.0f));
    rowLabel(TR("Snap"));
    ImGui::SameLine(0, px(5.0f));
    const char* snapText = nullptr;
    char other[32];
    for (const SnapChoice& s : kSnaps)
        if (snapTicks(s, c.beat) == c.app->view.snap) {
            snapText = TR(s.name);
            break;
        }
    if (snapText == nullptr) {
        std::snprintf(other, sizeof other, TC("%d {#tick|ticks}", {(long long)c.snap}).c_str(), (int)c.snap);
        snapText = other;
    }
    ImVec2 at;
    if (chooser("##snapchooser", 0, snapText, 84, &at)) ImGui::OpenPopup("##snapmenu");
    hint(TR("The grid that notes snap to. Hold Alt while dragging to place them freely"));
    ImGui::SetNextWindowPos(at, ImGuiCond_Appearing);
    if (ImGui::BeginPopup("##snapmenu")) {
        for (const SnapChoice& s : kSnaps) {
            if (s.lineBefore) ImGui::Separator();
            const Tick ticks = snapTicks(s, c.beat);
            if (ImGui::Selectable(TR(s.name), ticks == app.view.snap, 0, ImVec2(px(150.0f), 0))) app.view.snap = ticks;
        }
        ImGui::EndPopup();
    }
    // the key of the tune
    group(ImGui::CalcTextSize(TR("Key")).x + px(5.0f) + px(124.0f) + px(6.0f) + ImGui::CalcTextSize(TR("Stay in key")).x + pad);
    rowLabel(TR("Key"));
    ImGui::SameLine(0, px(5.0f));
    const std::string keyText = keyLabel(c.song->markers.key);
    if (chooser("##keychooser", 0, keyText.c_str(), 124, &at)) ImGui::OpenPopup("##keymenu");
    hint(TR("Choose the key of the tune: the rows outside it are shaded darker"));
    ImGui::SetNextWindowPos(at, ImGuiCond_Appearing);
    if (ImGui::BeginPopup("##keymenu")) {
        keyMenu(c);
        ImGui::EndPopup();
    }
    ImGui::SameLine(0, px(6.0f));
    ImGui::BeginDisabled(!c.song->markers.key.set());
    bool stay = st.stayInKey && c.song->markers.key.set();
    if (toggleButton(TR("Stay in key"), &stay, ImVec2(0, h))) st.stayInKey = stay;
    ImGui::EndDisabled();
    hint(c.song->markers.key.set() ? TR("Pull the notes you draw and move onto the nearest note of the key")
                                   : TR("Choose a key first; then the notes you draw and move stay in it"));

    // channel
    group(ImGui::CalcTextSize(TR("Channel")).x + px(5.0f) + px(150.0f) + px(6.0f) + ImGui::CalcTextSize(TR("Other channels")).x + pad);
    rowLabel(TR("Channel"));
    ImGui::SameLine(0, px(5.0f));
    const std::string name = channelLabel(*c.song, c.channel);
    if (chooser("##channelchooser", roll::channelInk(*c.song, c.channel), name.c_str(), 150, &at)) ImGui::OpenPopup("##channelmenu");
    hint(TR("The channel whose notes are edited here"));
    ImGui::SetNextWindowPos(at, ImGuiCond_Appearing);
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

    // the lane
    group(ImGui::CalcTextSize(TR("Lane")).x + px(5.0f) + px(96.0f));
    if (!c.song->target.isMidi() && (int)st.lane >= roll::kLaneKinds) st.lane = LaneKind::Velocity;
    rowLabel(TR("Lane"));
    ImGui::SameLine(0, px(5.0f));
    if (chooser("##lanechooser", 0, TR(roll::laneName(st.lane)), 96, &at)) ImGui::OpenPopup("##lanemenu");
    hint(TR("What the lane under the notes shows: velocity or a controller"));
    ImGui::SetNextWindowPos(at, ImGuiCond_Appearing);
    if (ImGui::BeginPopup("##lanemenu")) {
        for (int i = 0; i < (c.song->target.isMidi() ? roll::kMidiLaneKinds : roll::kLaneKinds); i++) {
            if (i == 1) ImGui::Separator();
            if (ImGui::Selectable(TR(roll::laneName((LaneKind)i)), st.lane == (LaneKind)i, 0, ImVec2(px(120.0f), 0))) st.lane = (LaneKind)i;
        }
        ImGui::EndPopup();
    }

    // what is selected and what the window shows, in words, at the right end when there is room for them
    int selected = 0;
    for (std::uint8_t f : st.sel)
        if (f & roll::kSelected) selected++;
    char selText[200] = {0};
    if (selected == 1) std::snprintf(selText, sizeof selText, "%s", TR("1 note selected"));
    else if (selected > 1) std::snprintf(selText, sizeof selText, TC("%d {#note|notes} selected", {selected}).c_str(), selected);
    // while recording is armed, what it does is said here instead
    ImU32 selInk = theme().c.text;
    bool refused = false;
    const char* recording = recordStatus(&refused);
    if (recording[0] != 0) {
        std::snprintf(selText, sizeof selText, "%s", recording);
        selInk = stepCursor() >= 0 && !refused ? theme().c.info : theme().c.bad;
    }
    char what[160];
    if (!c.pattern->name.empty()) std::snprintf(what, sizeof what, "%s, %s", c.pattern->name.c_str(), name.c_str());
    else std::snprintf(what, sizeof what, TR("Pattern %d, %s"), c.patternIndex + 1, name.c_str());
    ImGui::SameLine(0, px(12.0f));
    const float avail = ImGui::GetContentRegionAvail().x;
    const float sw = selText[0] != 0 ? ImGui::CalcTextSize(selText).x + px(14.0f) : 0.0f;
    const float tw = ImGui::CalcTextSize(what).x;
    const bool bothFit = sw + tw <= avail;
    if (recording[0] != 0 && sw > avail) {
        // the recording's sentence goes on a line of its own rather than not at all
        ImGui::NewLine();
        ImGui::PushStyleColor(ImGuiCol_Text, selInk);
        ImGui::AlignTextToFramePadding();
        ImGui::TextUnformatted(selText);
        ImGui::PopStyleColor();
        hint(TR("What the recording does now; the Record button in the toolbar ends it"));
    } else if (bothFit || (sw > 0.0f && sw <= avail)) {
        ImGui::SetCursorPosX(ImGui::GetCursorPosX() + avail - (bothFit ? sw + tw : sw - px(14.0f)));
        if (sw > 0.0f) {
            // the selection in the text colour: it matters more than the name of what is shown
            ImGui::PushStyleColor(ImGuiCol_Text, selInk);
            ImGui::AlignTextToFramePadding();
            ImGui::TextUnformatted(selText);
            ImGui::PopStyleColor();
            hint(recording[0] != 0 ? TR("What the recording does now; the Record button in the toolbar ends it")
                                   : TR("How many notes are selected; the tools and the keys act on them"));
            if (bothFit) ImGui::SameLine(0, px(14.0f));
        }
        if (bothFit) rowLabel(what);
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
    Tick start = p.alt ? (Tick)std::floor(p.tick) : c.snapper.floor(p.tick);
    if (start < 0) start = 0;
    Note n;
    n.start = start;
    n.length = newLength(st, c);
    n.velocity = (std::uint8_t)roll::clampVelocity(st.lastVelocity);
    Notes base = roll::withFlags(*c.notes, zeros(c.notes->size()));  // drawing starts a new thought: no selection
    d.before = base.flags;
    // the note, or the chord on it (lowest first, so its root), inside the key when asked; all of it moves with the
    // mouse until the button is let go, and all of it is one undo step
    const std::vector<int> keys = roll::chordKeys(p.key, st.chord, c.song->markers.key, pullingToKey(st, c));
    for (std::size_t i = keys.size(); i-- > 1;) {
        n.key = (std::uint8_t)keys[i];
        roll::insertNote(base, n, roll::kMoving);
    }
    n.key = (std::uint8_t)keys[0];
    d.anchor = roll::insertNote(base, n, roll::kMoving);
    d.base = base;
    d.kind = DragKind::Move;
    d.isNew = true;
    d.changed = true;
    d.applied = true;
    c.app->doc.beginGesture(keys.size() > 1 ? "Draw chord" : "Draw note");
    d.gesture = true;
    gestureNotes(st, c, base);
    sound(st, c, n.key, n.velocity);
}

void paintAt(State& st, const Ctx& c, const Pointer& p) {
    Drag& d = st.drag;
    const Tick s = roll::paintSlot(d.paintAnchor, d.paintSlot, p.tick);
    if (s < 0 || (d.painted && s == d.paintLast)) return;
    int key = roll::clampKey(p.key);
    if (pullingToKey(st, c)) key = core::nearestInKey(c.song->markers.key, key, false);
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
    d.button = button;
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
        d.paintAnchor = p.alt ? (Tick)std::floor(p.tick) : c.snapper.floor(p.tick);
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
            Tick dt = p.alt ? (Tick)std::floor(raw + 0.5) : c.snapper.delta(a.start, raw);
            int dk = (int)std::floor(p.coord) - d.pressKey;
            roll::clampMove(d.base, roll::kMoving, &dt, &dk);
            if (d.applied && dt == d.appliedTicks && dk == d.appliedKeys) break;
            Notes moved = roll::moveNotes(d.base, roll::kMoving, dt, dk);
            // moved up or down with Stay in key: each note to the key's nearest one, halfway notes the way it went
            int heard = a.key + dk;
            if (pullingToKey(st, c) && dk != 0) {
                moved = roll::pullToKey(moved, roll::kMoving, c.song->markers.key, dk > 0);
                heard = core::nearestInKey(c.song->markers.key, heard, dk > 0);
            }
            gestureNotes(st, c, moved);
            d.applied = true;
            d.appliedTicks = dt;
            d.appliedKeys = dk;
            d.changed = d.isNew || dt != 0 || dk != 0;
            sound(st, c, heard, a.velocity);
            break;
        }
        case DragKind::Resize: {
            if (!d.moved) break;
            const Note& a = d.base.notes[(std::size_t)d.anchor];
            const double raw = p.tick - d.pressTick;
            Tick dl = 0;
            if (p.alt) dl = std::max<Tick>(1 - a.length, (Tick)std::floor(raw + 0.5));
            else {
                // the grabbed note's end lands on the grid, and the note keeps at least one step
                const Tick minEnd = a.start + std::max<Tick>(1, c.snapper.stepAt((double)a.start));
                dl = std::max(c.snapper.nearest((double)a.end() + raw), minEnd) - a.end();
            }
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
                // a right click that deleted nothing, on empty grid: the grid's menu
                if (d.kind == DragKind::Erase && d.button == ImGuiMouseButton_Right && !d.moved && d.hitIndex < 0) {
                    st.openContext = true;
                    st.contextTick = std::max<Tick>(0, c.snapper.floor(d.pressTick));
                }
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
    if (st.ruler.gesture) {
        if (ImGui::IsKeyPressed(ImGuiKey_Escape, false)) markers::abandonRuler(*c.app, st.ruler);
        return;
    }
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
        if (ImGui::IsKeyPressed(ImGuiKey_Q, false)) openTool(st, c, PanelQuantize);
        if (ImGui::IsKeyPressed(ImGuiKey_F, false)) zoomToFit(st, c);
        if (ImGui::IsKeyPressed(ImGuiKey_C, false) && any) st.clipboard = roll::copyFlagged(notes(), roll::kSelected);
        if (ImGui::IsKeyPressed(ImGuiKey_X, false) && any) {
            st.clipboard = roll::copyFlagged(notes(), roll::kSelected);
            commit(st, c, "Cut notes", roll::removeFlagged(notes(), roll::kSelected));
        }
        if (ImGui::IsKeyPressed(ImGuiKey_V, false) && !st.clipboard.empty()) {
            const PlayPlace play = playPlace(app, *c.song, c.patternIndex);
            commit(st, c, "Paste notes", roll::pasteAt(notes(), st.clipboard, play.inside ? play.position : 0));
        }
        if (ImGui::IsKeyPressed(ImGuiKey_D, false) && any) commit(st, c, "Repeat notes", roll::repeatFlagged(notes(), roll::kSelected, c.snap));
        return;
    }
    if (io.KeyAlt) return;
    // with the typing keyboard on, the letter keys play notes; in step entry Backspace takes a step back
    const bool piano = typingKeyboardActive();
    const bool backspaceFree = stepCursor() < 0;
    if ((ImGui::IsKeyPressed(ImGuiKey_Delete, false) || (backspaceFree && ImGui::IsKeyPressed(ImGuiKey_Backspace, false))) && any)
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
    if (!io.KeyShift && !piano) {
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
    if (!drawing) {
        ImGui::PushFont(t.f.bold, 0.0f);  // the main action is written in bold
        buttonW = ImGui::CalcTextSize(action).x + ImGui::GetStyle().FramePadding.x * 2.0f + px(12.0f);
        ImGui::PopFont();
    }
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
    st.gridRect = L.grid;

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
        cv.origin = b.any ? (double)ui::barFloor(c.meter, (double)b.first) : 0.0;
        axes();
        // the notes of the first view in the middle: the middle of their range, or where most of them are when the range
        // is taller than the view (GuitarMan.mmf, channel 8: a low part and a few high notes opened at the edges)
        const double mid = roll::centreKey(*c.notes, (Tick)cv.origin, (Tick)std::ceil(cv.origin + ta.ticksFor(L.grid.GetWidth())), visibleKeys);
        cv.top = ui::clampTop(mid + visibleKeys * 0.5, visibleKeys);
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

    // the ruler: the play position, the tune's start and stop and the loop
    const Tick songLength = core::songLength(*c.song);
    const PlayPlace play = playPlace(app, *c.song, c.patternIndex);
    const markers::Place& place = play.place;
    {
        markers::RulerInput in;
        in.rect = L.ruler;
        in.time = &ta;
        in.snapper = &c.snapper;
        in.songLength = songLength;
        in.shift = place.shift;
        in.placed = place.placed;
        in.seekShift = play.songTime ? place.shift : 0;
        if (markers::ruler(app, st.ruler, in)) st.revision = app.doc.revision();
    }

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
    surfaceHint(TR("Click a key to hear it"));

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
    if (gridHintText != nullptr) surfaceHint(gridHintText);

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
        surfaceHint(roll::anyFlag(st.sel, roll::kSelected) ? TR("Drag across the bars to set the velocity of the selected notes")
                                                   : TR("Drag across the bars to set velocities"));
    else surfaceHint(TR("Left button draws the curve, right button removes points"));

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
    if (app.player.playing() && play.inside && st.drag.kind == DragKind::None && !st.ruler.gesture) {
        const double pos = (double)play.position;
        if (pos < cv.origin || pos >= cv.origin + visibleTicks) {
            cv.origin = std::max(0.0, pos - ta.ticksFor(px(8.0f)));
            cv.touched = true;
        }
    }
    if (editorScrollbar("##hscroll", L.hscroll.Min, L.hscroll.Max, false, &cv.origin, visibleTicks, std::max(content, cv.origin + visibleTicks), 1.0))
        cv.touched = true;
    hint(TR("Scroll through time (Shift and the wheel)"));
    {
        double fromTop = 128.0 - cv.top;
        if (editorScrollbar("##vscroll", L.vscroll.Min, L.vscroll.Max, true, &fromTop, visibleRows, 128.0, 100.0)) {
            cv.top = ui::clampTop(128.0 - fromTop, visibleRows);
            cv.touched = true;
        }
    }
    hint(TR("Scroll through the keys (the wheel)"));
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
    f.meter = &c.meter;
    f.snap = c.snapper.bars ? 0 : c.snapper.step;
    f.patternLength = c.patternLength;
    f.ghosts = st.ghosts;
    f.key = c.song->markers.key;
    f.laneDefault = laneDefault(c, st.lane);
    f.hoverKey = hoverKey;
    f.pressedKey = st.drag.sounding;
    f.liveKeys = liveKeys();
    f.stepCursor = (!app.view.songMode && c.patternIndex == app.view.pattern) ? stepCursor() : -1;
    f.hoverNote = hover.index;
    f.playPos = play.position;
    // in step entry the play position stands at the cursor, which is drawn instead; in Song mode it may be elsewhere
    f.showPlay = f.stepCursor < 0 && play.inside;
    f.rect = st.drag.kind == DragKind::Rect && st.drag.moved;
    f.rectA = st.drag.pressMouse;
    f.rectB = p.mouse;
    ImDrawList* dl = ImGui::GetWindowDrawList();
    roll::paintGrid(dl, f);
    roll::paintKeyboard(dl, f);
    roll::paintRuler(dl, f);
    if (place.placed) {
        markers::paintMarkers(dl, L.ruler, ta, c.song->markers, songLength, place.shift, app.view.loop, st.ruler.hot);
        markers::paintLoopOnGrid(dl, L.grid, ta, c.song->markers, place.shift, app.view.loop);
    }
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
    cursorBadge(badge);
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
        markers::abandonRuler(app, st.ruler);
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
    // another tune (opened, new, imported): the views of the last one say nothing about it, its channels are centred anew
    if (st.generation != app.doc.generation()) {
        st.views.clear();
        st.generation = app.doc.generation();
    }
    if (st.pattern != app.view.pattern || st.channel != app.view.channel) {
        // a channel chosen again shows its notes in the middle, unless its view was scrolled or zoomed by hand
        auto chosen = st.views.find(app.view.channel);
        if (chosen != st.views.end() && !chosen->second.touched) chosen->second.placed = false;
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
    {
        // the boxes and menus work on the song as it is after the editor's changes
        const core::Song now = app.doc.song();
        Ctx after;
        fillCtx(after, app, now);
        if (st.sel.size() != after.notes->size()) st.sel.assign(after.notes->size(), 0);
        toolPanel(st, after);
        gridMenu(st, after);
    }
    voiceui::acceptVoiceDropOnWindow(app, app.view.channel);  // a voice dragged from the browser
    ImGui::End();
}

}  // namespace edifon::app
