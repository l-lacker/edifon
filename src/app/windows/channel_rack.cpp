// The channel rack: one row per channel in use, with the controls a musician reaches for first. A row has a lamp
// that mutes the channel, pan and volume knobs, the channel's name on a strip of its colour, the pattern's notes
// for it as steps or as a small picture, and lamps for the handset's lamp and motor. See docs/design/ui.md.
//
// What the rack decides about the song (steps or picture, what a step click does, mute and solo) is in
// channel_rack/rack_model.h, without Dear ImGui, so that it is tested on its own.
#include "app/windows.h"

#include "app/tr.h"
#include "app/windows/channel_rack/drum_grid.h"
#include "app/windows/channel_rack/rack_model.h"
#include "app/windows/voice/voice_drum_menu.h"
#include "app/windows/voice/voice_edit.h"
#include "app/windows/voice/voice_give.h"
#include "core/model/edit.h"
#include "core/presets.h"
#include "imgui.h"
#include "imgui_internal.h"
#include "ui/draw.h"
#include "ui/icons.h"
#include "ui/script_items.h"
#include "ui/theme.h"
#include "ui/widgets.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <map>
#include <string>
#include <vector>

namespace edifon::app {

using namespace edifon::ui;

namespace {

// --- what the rack remembers between frames ---------------------------------------------------------------------

// A knob being dragged. The song holds whole numbers, so the knob's own fractional position is kept here while the
// mouse moves; otherwise slow drags would round away to nothing every frame.
struct KnobDrag {
    ImGuiID id = 0;
    float value = 0.0f;
    int start = 0;  // the value in the song when the drag began
    std::uint64_t gesture = 0;  // the document's gesture it began
    ImGuiID undone = 0;  // a knob whose drag Ctrl+Z took back: it changes nothing more until it is let go
};

// Steps being set or cleared by dragging across them: one gesture of the document.
struct StepPaint {
    bool active = false;
    int button = 0;  // the mouse button that started it
    int channel = -1;
    int pattern = -1;
    int steps = 0;
    bool value = false;  // what the drag does to the steps it crosses
    int key = 60;
    std::uint64_t gesture = 0;  // the document's gesture it began
    int last = -1;       // the step the mouse was over last frame
    int first = -1;      // the first step the rack showed then (-1: not known yet)
    std::vector<int> done;
};

// A name being typed in place: a channel's (channel >= 0) or the pattern's (pattern >= 0).
struct Rename {
    int channel = -1;
    int pattern = -1;
    int frames = 0;  // frames since it began; the field must take the keyboard within a few
    bool cancel = false;
    char text[128] = {0};
};

// Hits of a drum line being set or cleared by dragging across its steps: one gesture of the document.
struct DrumPaint {
    bool active = false;
    int button = 0;
    int channel = -1, pattern = -1, key = 0, steps = 0;
    bool value = false;
    std::uint64_t gesture = 0;  // the document's gesture it began
    int last = -1;
    int first = -1;  // the first step the rack showed at the last frame (-1: not known yet)
    std::vector<int> done;
};

// The velocity of a hit being changed by Shift and a drag up or down: one gesture.
struct VelocityDrag {
    bool active = false;
    int channel = -1, pattern = -1, key = 0, step = 0;
    int start = 100;     // the velocity when the drag began
    float startY = 0.0f;
    std::uint64_t gesture = 0;  // the document's gesture it began
};

// A drum sound being heard while its name button is held.
struct Audition {
    int channel = -1, key = -1;
};

KnobDrag g_knob;
StepPaint g_paint;
DrumPaint g_drum;
VelocityDrag g_velocity;
Audition g_audition;
std::map<int, bool> g_drumOpen;               // drum channels the user opened or closed; the others follow the selection
// sounds added with "Add a sound" are core::Channel::drumLines, kept with the tune
Rename g_rename;
int g_menuChannel = -1;     // the channel whose right-click menu is open
float g_stepScroll = 0.0f;  // how far the steps are scrolled sideways when they do not fit
// A pattern longer than kMaxSteps is seen through a window of whole bars, paged in the tool row.
int g_windowSteps = 32;      // the Steps choice for such a pattern: how many steps the window holds
int g_firstBar = 0;          // the first bar shown, from 0
bool g_follow = true;        // keep the playing bar in view
int g_windowPattern = -1;    // the pattern the window belongs to; another one starts at its first bar
// Where the play position is in the pattern shown, -1 when it does not play that pattern: the pattern's own time in
// Pattern mode; in Song mode the time inside the clip under the play position, when that clip plays this pattern.
core::Tick g_playIn = -1;
int g_followed = -1;         // the pattern Follow showed last in Song mode; another one chosen by hand stops Follow
int g_followedFrame = -1;    // the frame it was shown at: a rack that was hidden since knows nothing of a choice
rack::StepWindow g_window;   // as worked out at the start of this frame

// --- small helpers ----------------------------------------------------------------------------------------------

// Channel colours are kept in the song as 0xAARRGGBB; Dear ImGui packs them the other way round.
std::uint32_t toArgb(ImU32 c) {
    return 0xFF000000u | ((c & 0xFF) << 16) | (((c >> 8) & 0xFF) << 8) | ((c >> 16) & 0xFF);
}

// the same name and colour as every other window gives the channel
ImU32 rowColor(const core::Song& song, int channel) {
    return channelInk(song, channel);
}

std::string rowLabel(const core::Song& song, int channel) {
    return channelLabel(song, channel);
}

// The longest start of a text that fits a width, with "..." after it when something was cut.
std::string fitText(const std::string& text, float width) {
    if (ImGui::CalcTextSize(text.c_str()).x <= width) return text;
    const float dots = ImGui::CalcTextSize("...").x;
    std::vector<std::size_t> cuts;  // character boundaries of UTF-8
    for (std::size_t i = 1; i < text.size(); i++)
        if (((unsigned char)text[i] & 0xC0) != 0x80) cuts.push_back(i);
    int lo = 0, hi = (int)cuts.size() - 1, best = -1;
    while (lo <= hi) {
        const int mid = (lo + hi) / 2;
        const char* b = text.c_str();
        if (ImGui::CalcTextSize(b, b + cuts[(std::size_t)mid]).x + dots <= width) {
            best = mid;
            lo = mid + 1;
        } else hi = mid - 1;
    }
    if (best < 0) return "...";
    std::string s = text.substr(0, cuts[(std::size_t)best]);
    while (!s.empty() && s.back() == ' ') s.pop_back();
    return s + "...";
}

// Edifon's controls draw with the theme's colours and do not fade by themselves inside BeginDisabled; a veil of
// the panel's colour over the item makes a disabled one look it.
void dimLastItem() {
    ImGui::GetWindowDrawList()->AddRectFilled(ImGui::GetItemRectMin(), ImGui::GetItemRectMax(), withAlpha(theme().c.panel, 0.55f), theme().rounding);
}

bool isLight(ImU32 c) {
    const float r = (float)(c & 0xFF), g = (float)((c >> 8) & 0xFF), b = (float)((c >> 16) & 0xFF);
    return 0.299f * r + 0.587f * g + 0.114f * b > 140.0f;
}

void at(float x, float y) {
    ImGui::SetCursorScreenPos(ImVec2(x, y));
}

const core::Part* partOf(const core::Song& song, int pattern, int channel) {
    const core::Pattern* p = song.pattern(pattern);
    return p != nullptr ? p->part(channel) : nullptr;
}

// --- the controls the rack draws itself -------------------------------------------------------------------------

// A square button with an arrow to the left or the right, as the toolbar's buttons look.
bool arrowButton(const char* strId, bool left) {
    ImGuiWindow* window = ImGui::GetCurrentWindow();
    if (window->SkipItems) return false;
    const Theme& t = theme();
    const ImGuiID id = window->GetID(strId);
    const float side = t.rowHeight + px(2.0f);
    const ImRect bb(window->DC.CursorPos, window->DC.CursorPos + ImVec2(side, side));
    ImGui::ItemSize(bb.GetSize());
    if (!ImGui::ItemAdd(bb, id)) return false;
    scriptItemLabel(id, strId);  // findable by a script (ui/script_items.h)
    bool hovered = false, held = false;
    const bool pressed = ImGui::ButtonBehavior(bb, id, &hovered, &held);
    ImDrawList* dl = window->DrawList;
    drawSurface(dl, bb.Min, bb.Max, held ? Surface::Pressed : Surface::Raised, hovered ? t.c.raisedHover : t.c.raised, t.rounding);
    const bool disabled = (ImGui::GetItemFlags() & ImGuiItemFlags_Disabled) != 0;
    const ImU32 ink = disabled ? t.c.textDisabled : (hovered ? t.c.textBright : t.c.text);
    // the chevron of the icon set, mirrored for the left arrow
    const float u = px(16.0f) / 16.0f;
    const ImVec2 o(std::floor(bb.GetCenter().x - px(16.0f) * 0.5f + 0.5f), std::floor(bb.GetCenter().y - px(16.0f) * 0.5f + 0.5f) + (held ? 1.0f : 0.0f));
    const float x0 = left ? 10.0f : 6.0f, x1 = left ? 5.5f : 10.5f;
    const ImVec2 pts[3] = {o + ImVec2(x0 * u, 4 * u), o + ImVec2(x1 * u, 8 * u), o + ImVec2(x0 * u, 12 * u)};
    const float w = std::max(1.0f, 1.5f * u);
    ImVec2 shade[3] = {pts[0] + ImVec2(0, 1), pts[1] + ImVec2(0, 1), pts[2] + ImVec2(0, 1)};
    dl->AddPolyline(shade, 3, t.c.textShade, w, 0);
    dl->AddPolyline(pts, 3, ink, w, 0);
    return pressed;
}

// The wide button with a channel's name on a strip of its colour. Latched when the channel is selected.
struct NameButtonResult {
    bool clicked = false;
    bool doubleClicked = false;
    bool rightClicked = false;  // a right click, or a click on the small arrow that shows while the mouse is over it
    bool arrowHovered = false;
};

NameButtonResult nameButton(const char* strId, const std::string& name, ImU32 color, bool selected, bool muted, ImVec2 size) {
    NameButtonResult r;
    ImGuiWindow* window = ImGui::GetCurrentWindow();
    if (window->SkipItems) return r;
    const Theme& t = theme();
    const ImGuiID id = window->GetID(strId);
    const ImRect bb(window->DC.CursorPos, window->DC.CursorPos + size);
    ImGui::ItemSize(size);
    if (!ImGui::ItemAdd(bb, id)) return r;
    if (scriptItemsEnabled()) scriptItemLabel(id, (name + "##" + labelId(strId)).c_str());  // a script finds it by the name
    bool hovered = false, held = false;
    r.clicked = ImGui::ButtonBehavior(bb, id, &hovered, &held);
    r.doubleClicked = hovered && ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left);
    r.rightClicked = hovered && ImGui::IsMouseClicked(ImGuiMouseButton_Right);
    // the small arrow at the right end opens the channel's menu, as a right click does
    const float arrowW = std::floor(size.y);
    const ImRect arrow(ImVec2(bb.Max.x - arrowW, bb.Min.y), bb.Max);
    r.arrowHovered = hovered && arrow.Contains(ImGui::GetIO().MousePos);
    if (r.clicked && r.arrowHovered) {
        r.clicked = false;
        r.rightClicked = true;
    }

    ImDrawList* dl = window->DrawList;
    ImU32 face = t.c.raised;
    ImU32 ink = muted ? t.c.textDim : t.c.text;
    if (selected) {
        // latched as every latched button: pressed in, a warm face, lit writing
        face = mix(t.c.raised, t.c.accent, hovered ? 0.26f : 0.18f);
        ink = t.c.accentInk;
    } else if (hovered) {
        face = t.c.raisedHover;
        ink = t.c.textBright;
    }
    drawSurface(dl, bb.Min, bb.Max, (selected || held) ? Surface::Pressed : Surface::Raised, face, t.rounding);
    // the strip of the channel's colour, inside the outline
    const float strip = px(6.0f);
    const ImVec2 s0(bb.Min.x + 1.0f, bb.Min.y + 1.0f), s1(bb.Min.x + 1.0f + strip, bb.Max.y - 1.0f);
    drawShaded(dl, s0, s1, muted ? mix(color, t.c.raised, 0.6f) : lighten(color, 0.08f), muted ? mix(color, t.c.raised, 0.65f) : darken(color, 0.10f),
               std::max(0.0f, t.rounding - 1.0f), ImDrawFlags_RoundLeft);
    dl->AddRectFilled(ImVec2(s1.x, s0.y), ImVec2(s1.x + 1.0f, s1.y), withAlpha(t.c.outline, 0.6f));
    ImGui::RenderNavCursor(bb, id);

    const float pad = px(6.0f);
    const ImVec2 ta(s1.x + 1.0f + pad, bb.Min.y), tb(bb.Max.x - pad - (hovered ? arrowW - pad : 0.0f), bb.Max.y);
    if (hovered) {
        dl->AddRectFilled(ImVec2(arrow.Min.x, arrow.Min.y + px(4.0f)), ImVec2(arrow.Min.x + 1.0f, arrow.Max.y - px(4.0f)), withAlpha(t.c.outline, 0.5f));
        drawIcon(dl, Icon::ChevronDown, arrow.GetCenter(), px(12.0f), r.arrowHovered ? t.c.textBright : t.c.textDim);
    }
    const std::string shown = fitText(name, tb.x - ta.x);
    const ImVec2 nudge = held ? ImVec2(0, 1) : ImVec2(0, 0);
    drawTextIn(dl, ta + nudge + ImVec2(0, 1), tb + nudge + ImVec2(0, 1), t.c.textShade, shown.c_str(), ImVec2(0.0f, 0.5f));
    drawTextIn(dl, ta + nudge, tb + nudge, ink, shown.c_str(), ImVec2(0.0f, 0.5f));
    return r;
}

// A text field typed into in place of a name. Returns true when the user is done; *commit says whether to keep it.
bool renameField(const char* strId, float width, bool* commit) {
    *commit = false;
    if (g_rename.frames == 0) ImGui::SetKeyboardFocusHere();
    if (ImGui::IsKeyPressed(ImGuiKey_Escape, false)) g_rename.cancel = true;
    ImGui::SetNextItemWidth(width);
    const bool enter = ImGui::InputText(strId, g_rename.text, sizeof g_rename.text, ImGuiInputTextFlags_AutoSelectAll | ImGuiInputTextFlags_EnterReturnsTrue);
    hint(TR("Type a name and press Enter. Escape keeps the old one"));
    const bool active = ImGui::IsItemActive();
    g_rename.frames++;
    if (enter) {
        *commit = !g_rename.cancel;
        return true;
    }
    if (ImGui::IsItemDeactivated() || (!active && g_rename.frames > 3)) {
        *commit = !g_rename.cancel;
        return true;
    }
    return false;
}

void startRename(int channel, int pattern, const std::string& current) {
    g_rename = Rename();
    g_rename.channel = channel;
    g_rename.pattern = pattern;
    std::snprintf(g_rename.text, sizeof g_rename.text, "%s", current.c_str());
}

// --- layout -----------------------------------------------------------------------------------------------------

// Where the columns of the rows are. Computed once a frame from the window's width.
struct Layout {
    float x0 = 0, width = 0;
    float rowH = 0, rowGap = 0;
    float arrowW = 0;              // the column of the arrows that open a drum channel's grid
    float lampW = 0, knobD = 0, nameW = 0;
    float nameX = 0;               // where the channels' name buttons start
    float lineH = 0;               // a line of a drum grid
    float stepsX = 0, stepsW = 0;  // the visible part of the steps column
    float flagsX = 0;
    float lampCell = 0, motorCell = 0, playsCell = 0;  // the columns of the lamps at the right, as wide as their captions
    int steps = 0;                 // steps shown: the whole pattern, or the window of a long one
    int first = 0;                 // the first step shown (0 unless the pattern is paged)
    int total = 0;                 // steps of the pattern
    bool paged = false;            // the pattern is longer than the window and has a pager
    bool grid = false;             // there are steps to show
    float stepW = 0, stepGap = 0, groupGap = 0;
    float contentW = 0;            // width of all the steps, which may be more than stepsW
};

float stepX(const Layout& L, int s) {
    return L.stepsX - g_stepScroll + (float)s * (L.stepW + L.stepGap) + (float)(s / 4) * L.groupGap;
}

// The space after a step up to the next one.
float stepPitch(const Layout& L, int s) {
    return L.stepW + L.stepGap + ((s % 4) == 3 ? L.groupGap : 0.0f);
}

// A tick of the pattern as a position in the steps column, so that pictures of notes line up with the steps.
float tickX(const Layout& L, core::Tick tick) {
    if (!L.grid) {
        const core::Tick length = (core::Tick)L.steps * rack::kStepTicks;
        return L.stepsX + (length > 0 ? (float)((double)tick / (double)length) * L.stepsW : 0.0f);
    }
    tick -= (core::Tick)L.first * rack::kStepTicks;  // into the window
    if (tick <= 0) return stepX(L, 0);
    const core::Tick s = tick / rack::kStepTicks;
    if (s >= L.steps) return stepX(L, L.steps - 1) + L.stepW;
    const float frac = (float)(tick - s * rack::kStepTicks) / (float)rack::kStepTicks;
    return stepX(L, (int)s) + frac * stepPitch(L, (int)s);
}

// The step under a position, the nearest one at either end.
int stepAtX(const Layout& L, float x) {
    if (L.steps <= 0) return -1;
    for (int s = 0; s < L.steps; s++)
        if (x < stepX(L, s) + stepPitch(L, s) - L.stepGap * 0.5f) return s;
    return L.steps - 1;
}

Layout computeLayout(const core::Song& song, int pattern) {
    const Theme& t = theme();
    Layout L;
    L.x0 = ImGui::GetCursorScreenPos().x;
    L.width = ImGui::GetContentRegionAvail().x;
    L.knobD = px(24.0f);
    L.rowH = std::max(t.rowHeight, L.knobD) + px(2.0f);
    L.rowGap = px(2.0f);
    L.lampW = px(4.5f) * 2.0f + px(8.0f);  // as ui::lampToggle lays itself out
    L.arrowW = px(16.0f);
    L.lineH = std::max(t.rowHeight - px(2.0f), px(18.0f));
    L.nameW = std::floor(std::min(px(140.0f), std::max(px(64.0f), L.width * 0.2f)));
    L.nameX = L.x0 + L.arrowW + L.lampW + px(2.0f) + L.knobD + px(2.0f) + L.knobD + px(6.0f);
    L.stepsX = L.nameX + L.nameW + px(8.0f);
    ImGui::PushFont(nullptr, t.f.smallSize);
    L.lampCell = std::max(L.lampW, std::floor(ImGui::CalcTextSize(TR("Lamp")).x) + px(6.0f));
    L.motorCell = std::max(L.lampW, std::floor(ImGui::CalcTextSize(TR("Motor")).x) + px(6.0f));
    L.playsCell = std::max(L.lampW, std::floor(ImGui::CalcTextSize(TR("Plays")).x) + px(6.0f));
    ImGui::PopFont();
    if (song.target.isMidi()) L.lampCell = L.motorCell = 0.0f;  // what only a phone has
    const float flagsW = L.lampCell + L.motorCell + L.playsCell;
    L.flagsX = std::max(L.stepsX, L.x0 + L.width - flagsW);
    L.stepsW = std::max(0.0f, L.flagsX - px(8.0f) - L.stepsX);

    (void)pattern;
    L.total = g_window.total;
    L.steps = g_window.count;
    L.first = g_window.first;
    L.paged = g_window.paged;
    L.grid = L.steps > 0;
    if (L.grid) {
        const int groups = (L.steps + 3) / 4;
        L.groupGap = px(5.0f);
        L.stepGap = px(2.0f);
        const float room = L.stepsW - (float)(groups - 1) * L.groupGap - (float)(L.steps - 1) * L.stepGap;
        L.stepW = std::floor(room / (float)L.steps);
        if (L.stepW < px(10.0f)) {
            L.stepGap = 1.0f;
            L.groupGap = px(3.0f);
            L.stepW = std::floor((L.stepsW - (float)(groups - 1) * L.groupGap - (float)(L.steps - 1) * L.stepGap) / (float)L.steps);
        }
        L.stepW = std::max(px(7.0f), std::min(px(18.0f), L.stepW));
        L.contentW = (float)L.steps * L.stepW + (float)(L.steps - 1) * L.stepGap + (float)(groups - 1) * L.groupGap;
    } else {
        L.contentW = L.stepsW;
    }
    // the lamps follow the steps closely when there is room to spare, and stay at the right edge when there is not
    L.flagsX = std::min(L.flagsX, std::floor(L.stepsX + std::min(L.contentW, L.stepsW) + px(8.0f)));
    const float maxScroll = std::max(0.0f, L.contentW - L.stepsW);
    g_stepScroll = std::max(0.0f, std::min(g_stepScroll, maxScroll));
    return L;
}

// --- edits ------------------------------------------------------------------------------------------------------

// A knob of a channel setting kept as 0..127 in the song and shown from vmin to vmax (offset = shown minus kept).
// A drag is one undo step, a drag that ends where it began is none; a double click or the wheel is a step each.
void channelKnob(App& app, const char* strId, int channel, std::uint8_t core::Channel::*field, int offset, float vmin, float vmax,
                 float vdefault, const KnobOptions& opt, const char* undoLabel) {
    const int stored = app.doc.song().channels[(std::size_t)channel].*field;
    const ImGuiID id = ImGui::GetID(strId);
    const bool dragging = g_knob.id == id && ImGui::GetActiveID() == id;
    float v = dragging ? g_knob.value : (float)(stored + offset);
    const bool changed = knob(strId, &v, vmin, vmax, vdefault, opt);
    if (ImGui::IsItemActivated()) {
        g_knob.id = id;
        g_knob.start = stored;
        g_knob.undone = 0;
        g_knob.gesture = app.doc.beginGesture(undoLabel);
    }
    // Ctrl+Z during the drag cancelled its gesture: the rest of the drag is ignored, instead of each frame of it
    // becoming an undo step of its own
    if (g_knob.id == id && ImGui::IsItemActive() && rack::strokeState(true, g_knob.gesture, app.doc.gestureId()) == rack::Stroke::Undone) {
        g_knob.id = 0;
        g_knob.undone = id;
    }
    if (g_knob.undone == id) {
        if (!ImGui::IsItemActive()) g_knob.undone = 0;
        return;
    }
    const bool active = ImGui::IsItemActive() && g_knob.id == id;
    if (active) g_knob.value = v;
    int target = (int)std::floor(v + 0.5f) - offset;
    target = target < 0 ? 0 : (target > 127 ? 127 : target);
    if (changed && target != stored) {
        auto set = [channel, field, target](core::Song& s) { s.channels[(std::size_t)channel].*field = (std::uint8_t)target; };
        if (active && app.doc.gestureId() == g_knob.gesture) app.doc.gestureEdit(set);
        else app.doc.edit(undoLabel, set);
    }
    if (ImGui::IsItemDeactivated() && g_knob.id == id) {
        g_knob.id = 0;
        if (app.doc.gestureId() == g_knob.gesture) {
            if (app.doc.song().channels[(std::size_t)channel].*field == g_knob.start) app.doc.cancelGesture();
            else app.doc.endGesture();
        }
    }
}

void paintStep(App& app, int step) {
    if (!g_paint.active || step < 0 || step >= g_paint.steps) return;
    const core::Part* part = partOf(app.doc.song(), g_paint.pattern, g_paint.channel);
    const std::vector<bool> on = rack::stepStates(part, g_paint.steps);
    if (on[(std::size_t)step] == g_paint.value) return;  // nothing to change: no undo step either
    if (app.doc.gestureId() != g_paint.gesture) return;  // not into another gesture
    g_paint.done.push_back(step);
    const StepPaint p = g_paint;
    app.doc.gestureEdit([&p](core::Song& s) {
        core::Part& part = core::editPart(s, p.pattern, p.channel);
        for (int d : p.done) rack::setStep(part, d, p.value, p.key);
    });
}

void startPaint(App& app, int channel, int pattern, int steps, int button, bool value, int step) {
    g_paint = StepPaint();
    g_paint.active = true;
    g_paint.button = button;
    g_paint.channel = channel;
    g_paint.pattern = pattern;
    g_paint.steps = steps;
    g_paint.value = value;
    g_paint.key = rack::stepKey(app.doc.song(), pattern, channel);
    g_paint.last = step;
    g_paint.gesture = app.doc.beginGesture(value ? "Set steps" : "Clear steps");
    paintStep(app, step);
}

void endPaintIfReleased(App& app) {
    if (!g_paint.active) return;
    const rack::Stroke s = rack::strokeState(ImGui::IsMouseDown(g_paint.button), g_paint.gesture, app.doc.gestureId());
    if (s == rack::Stroke::GoesOn) return;
    g_paint.active = false;  // let go, or undone under the hand (Ctrl+Z): then its gesture is gone, and another is not ours to end
    if (s == rack::Stroke::Released) app.doc.endGesture();
}

void openPianoRoll(App& app, int channel) {
    app.view.channel = channel;
    app.view.showPianoRoll = true;
    ImGui::SetWindowFocus("###pianoroll");
}

void openVoice(App& app, int channel) {
    app.view.channel = channel;
    app.view.showVoice = true;
    ImGui::SetWindowFocus("###voice");
}

bool patternIsSilent(const core::Song& song, int pattern) {
    const core::Pattern* p = song.pattern(pattern);
    if (p == nullptr) return true;
    for (const std::shared_ptr<const core::Part>& part : p->parts)
        if (part && !part->notes.empty()) return false;
    return true;
}

// Small words over the columns of the rows, so that the knobs and lamps say what they are without pointing at
// them. A caption that would run into the one before it is left out.
void columnCaptions(const Layout& L) {
    const Theme& t = theme();
    ImGui::PushFont(nullptr, t.f.smallSize);
    const float y = ImGui::GetCursorScreenPos().y;
    const float h = ImGui::GetTextLineHeight();
    ImDrawList* dl = ImGui::GetWindowDrawList();
    float lastRight = -1e9f;
    // align: 0 = starts at x, 0.5 = centred on x
    auto caption = [&](const char* text, float x, float align) {
        const float w = ImGui::CalcTextSize(text).x;
        // pushed right a little rather than run into the caption before; left out when that is not enough
        const float left = std::max(std::floor(x - w * align), std::max(L.x0, lastRight + px(4.0f)));
        if (left > x + px(6.0f)) return;
        dl->AddText(ImVec2(left, y), t.c.textDim, text);
        lastRight = left + w;
    };
    float x = L.x0 + L.arrowW;
    caption(TR("On"), x + L.lampW * 0.5f, 0.5f);
    x += L.lampW + px(2.0f);
    caption(TR("Pan"), x + L.knobD * 0.5f, 0.5f);
    x += L.knobD + px(2.0f);
    caption(TR("Vol"), x + L.knobD * 0.5f, 0.5f);
    x += L.knobD + px(6.0f);
    caption(TR("Channel"), x + px(13.0f), 0.0f);
    if (L.stepsW > 0.0f) caption(TR("Notes"), L.stepsX, 0.0f);
    if (L.lampCell > 0.0f) {
        caption(TR("Lamp"), L.flagsX + L.lampCell * 0.5f, 0.5f);
        caption(TR("Motor"), L.flagsX + L.lampCell + L.motorCell * 0.5f, 0.5f);
    }
    caption(TR("Plays"), L.flagsX + L.lampCell + L.motorCell + L.playsCell * 0.5f, 0.5f);
    ImGui::PopFont();
    ImGui::Dummy(ImVec2(L.width, h));
}

// --- the header: which pattern, and how long ------------------------------------------------------------------

void headerRow(App& app, int patternCount) {
    const Theme& t = theme();
    const core::Song& song = app.doc.song();
    const int pattern = app.view.pattern;
    const float h = t.rowHeight + px(2.0f);
    const float gap = px(3.0f);

    ImGui::BeginDisabled(pattern <= 0);
    if (arrowButton("##prev", true)) app.view.pattern = pattern - 1;
    ImGui::EndDisabled();
    hint(TR("Go to the previous pattern"));
    ImGui::SameLine(0, gap);
    ImGui::BeginDisabled(pattern + 1 >= patternCount);
    if (arrowButton("##next", false)) app.view.pattern = pattern + 1;
    ImGui::EndDisabled();
    hint(TR("Go to the next pattern"));
    ImGui::SameLine(0, gap);

    // the pattern's number and name in a field; a double click types a new name
    const float fieldW = px(170.0f);
    const core::Pattern* p = song.pattern(pattern);
    const std::string name = p != nullptr ? p->name : std::string();
    if (g_rename.pattern == pattern && g_rename.channel < 0) {
        ImGui::BeginGroup();
        ImGui::Dummy(ImVec2(0, std::floor((h - t.rowHeight) * 0.5f)));
        bool commit = false;
        if (renameField("##patname", fieldW, &commit)) {
            const std::string typed = g_rename.text;
            if (commit && typed != name)
                app.doc.edit("Rename pattern", [pattern, typed](core::Song& s) { core::editPattern(s, pattern).name = typed; });
            g_rename = Rename();
        }
        ImGui::EndGroup();
    } else {
        ImGuiWindow* window = ImGui::GetCurrentWindow();
        const ImGuiID id = window->GetID("##patfield");
        const ImRect bb(window->DC.CursorPos, window->DC.CursorPos + ImVec2(fieldW, h));
        ImGui::ItemSize(bb.GetSize());
        if (ImGui::ItemAdd(bb, id)) {
            bool hovered = false, held = false;
            ImGui::ButtonBehavior(bb, id, &hovered, &held);
            if (hovered && ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left)) startRename(-1, pattern, name);
            ImDrawList* dl = window->DrawList;
            drawSurface(dl, bb.Min, bb.Max, Surface::Inset, hovered ? lighten(t.c.inset, 0.03f) : t.c.inset, t.rounding);
            char number[16];
            std::snprintf(number, sizeof number, "%d", pattern + 1);
            const float pad = px(7.0f);
            const float numW = ImGui::CalcTextSize(number).x;
            drawTextIn(dl, ImVec2(bb.Min.x + pad, bb.Min.y), ImVec2(bb.Min.x + pad + numW + 1.0f, bb.Max.y), t.c.textDim, number, ImVec2(0.0f, 0.5f));
            const float nx = bb.Min.x + pad + numW + px(8.0f);
            const std::string shown = fitText(name, bb.Max.x - pad - nx);
            drawTextIn(dl, ImVec2(nx, bb.Min.y), ImVec2(bb.Max.x - pad, bb.Max.y), t.c.text, shown.c_str(), ImVec2(0.0f, 0.5f));
        }
        hint(TR("The pattern you are editing. Double-click to rename it"));
    }
    ImGui::SameLine(0, gap);
    if (iconTextButton(TR("Patterns"), Icon::ChevronDown, ImVec2(0, h))) ImGui::OpenPopup("##patterns");
    hint(TR("Choose another pattern to edit"));
    if (ImGui::BeginPopup("##patterns")) {
        for (int i = 0; i < patternCount; i++) {
            char item[160];
            std::snprintf(item, sizeof item, "%d   %s##p%d", i + 1, song.patterns[(std::size_t)i]->name.c_str(), i);
            if (ImGui::MenuItem(item, nullptr, i == pattern)) app.view.pattern = i;
            hint(TR("Edit this pattern"));
        }
        ImGui::EndPopup();
    }
    ImGui::SameLine(0, px(8.0f));
    if (iconTextButton(TR("Add pattern"), Icon::Plus, ImVec2(0, h))) {
        char newName[64];
        std::snprintf(newName, sizeof newName, TR("Pattern %d"), patternCount + 1);
        const std::string n = newName;
        const core::Tick length = p != nullptr ? p->length : 0;
        int added = -1;
        app.doc.edit("Add new pattern", [&](core::Song& s) {
            added = core::addPattern(s, n);
            core::editPattern(s, added).length = length;  // as long as the one being edited
        });
        if (added >= 0) app.view.pattern = added;
    }
    hint(TR("Add an empty pattern and edit it"));

    // a long pattern: which bars the steps show
    if (g_window.paged) {
        ImGui::SameLine(0, px(12.0f));
        toolbarDivider();
        ImGui::SameLine(0, px(4.0f));
        const int windowBars = std::max(1, g_window.count / std::max(1, g_window.barSteps));
        ImGui::BeginDisabled(g_window.firstBar <= 0);
        if (arrowButton("##prevbar", true)) {
            g_firstBar = std::max(0, g_window.firstBar - windowBars);
            g_follow = false;
        }
        ImGui::EndDisabled();
        hint(TR("Show the bars before these"));
        ImGui::SameLine(0, gap);
        char bars[64];
        const int lastShown = std::min(g_window.bars, g_window.firstBar + windowBars);
        if (lastShown > g_window.firstBar + 1) std::snprintf(bars, sizeof bars, "%d-%d", g_window.firstBar + 1, lastShown);
        else std::snprintf(bars, sizeof bars, "%d", g_window.firstBar + 1);
        char caption[48];
        std::snprintf(caption, sizeof caption, TR("BARS OF %d"), g_window.bars);
        lcd("##bars", bars, 72, caption);
        hint(TR("The bars the steps show, of all the bars of the pattern"));
        ImGui::SameLine(0, gap);
        ImGui::BeginDisabled(g_window.firstBar + windowBars >= g_window.bars);
        if (arrowButton("##nextbar", false)) {
            g_firstBar = g_window.firstBar + windowBars;
            g_follow = false;
        }
        ImGui::EndDisabled();
        hint(TR("Show the bars after these"));
        ImGui::SameLine(0, gap);
        toggleButton(TR("Follow"), &g_follow, ImVec2(0, h));
        hint(app.view.songMode ? TR("While the tune plays, show the pattern of the clip that plays and keep its playing bar in view")
                               : TR("Keep the playing bar in view while the tune plays"));
    } else if (app.view.songMode) {
        // in Song mode Follow also chooses the pattern, so it is there for short patterns too
        ImGui::SameLine(0, px(12.0f));
        toolbarDivider();
        ImGui::SameLine(0, px(4.0f));
        toggleButton(TR("Follow"), &g_follow, ImVec2(0, h));
        hint(TR("While the tune plays, show the pattern of the clip that plays and keep its playing bar in view"));
    }

    // the length of the pattern in steps, at the right end
    const int stepsNow = rack::patternSteps(song, pattern);
    const core::Tick contentEnd = p != nullptr ? p->contentEnd() : 0;
    static const int choices[3] = {16, 32, 64};
    float choicesW = 0;
    for (int c : choices) {
        char text[8];
        std::snprintf(text, sizeof text, "%d", c);
        choicesW += ImGui::CalcTextSize(text).x + ImGui::GetStyle().FramePadding.x * 2.0f + px(8.0f);
    }
    const char* stepsCaption = TR("Steps");
    const float captionW = ImGui::CalcTextSize(stepsCaption).x;
    const float right = ImGui::GetCurrentWindow()->WorkRect.Max.x;
    float startX = right - choicesW - captionW - px(8.0f);
    {
        // at the right end of the row, or under it when the window is too narrow for both
        const bool fits = startX > ImGui::GetItemRectMax().x + px(16.0f);
        if (fits) ImGui::SameLine(0, 0);
        else {
            ImGui::Dummy(ImVec2(0, px(1.0f)));
            startX = ImGui::GetCursorScreenPos().x;
        }
        const float y = ImGui::GetCursorScreenPos().y;
        at(startX, y + std::floor((h - ImGui::GetTextLineHeight()) * 0.5f));
        label(stepsCaption);
        hint(TR("The length of the pattern in sixteenth notes"));
        at(startX + captionW + px(8.0f), y);
        for (int i = 0; i < 3; i++) {
            const int c = choices[i];
            char text[8];
            std::snprintf(text, sizeof text, "%d", c);
            if (g_window.paged) {
                // a long pattern keeps its length: the choice is how much of it the steps show at a time
                bool on = g_windowSteps == c;
                if (toggleButton(text, &on, ImVec2(0, h))) g_windowSteps = c;
                char h2[96];
                std::snprintf(h2, sizeof h2, TR("Show %d steps of the pattern at a time"), c);
                hint(h2);
                if (i < 2) ImGui::SameLine(0, 0);
                continue;
            }
            bool on = stepsNow == c;
            const core::Tick length = (core::Tick)c * rack::kStepTicks;
            ImGui::BeginDisabled(contentEnd > length);
            if (toggleButton(text, &on, ImVec2(0, h)) && stepsNow != c)
                app.doc.edit("Change pattern length", [pattern, length](core::Song& s) { core::editPattern(s, pattern).length = length; });
            ImGui::EndDisabled();
            if (contentEnd > length) dimLastItem();
            hint(c == 16 ? TR("16 steps: one bar") : (c == 32 ? TR("32 steps: two bars") : TR("64 steps: four bars")));
            if (i < 2) ImGui::SameLine(0, 0);
        }
    }
}

// --- one channel ------------------------------------------------------------------------------------------------

void colourMenu(App& app, int channel) {
    const Theme& t = theme();
    const core::Song& song = app.doc.song();
    const std::uint32_t current = song.channels[(std::size_t)channel].color;
    if (ImGui::MenuItem(TR("Automatic"), nullptr, current == 0))
        app.doc.edit("Change channel colour", [channel](core::Song& s) { s.channels[(std::size_t)channel].color = 0; });
    hint(TR("Use the colour that goes with the channel's number"));
    ImGui::Separator();
    const float side = px(18.0f);
    for (int i = 0; i < 16; i++) {
        ImGui::PushID(i);
        const ImU32 c = channelColor(i);
        const std::uint32_t argb = toArgb(c);
        if (ImGui::Selectable("##swatch", false, 0, ImVec2(side, side)) && argb != current)
            app.doc.edit("Change channel colour", [channel, argb](core::Song& s) { s.channels[(std::size_t)channel].color = argb; });
        hint(TR("Give the channel this colour"));
        const ImVec2 a = ImGui::GetItemRectMin(), b = ImGui::GetItemRectMax();
        ImDrawList* dl = ImGui::GetWindowDrawList();
        drawSurface(dl, a + ImVec2(1, 1), b - ImVec2(1, 1), Surface::Raised, c, px(2.0f));
        if (argb == current || ImGui::IsItemHovered()) dl->AddRect(a, b, argb == current ? t.c.textBright : t.c.text, px(2.0f), px(1.0f));
        ImGui::PopID();
        if (i % 8 != 7) ImGui::SameLine(0, px(3.0f));
    }
}

void channelMenu(App& app, int channel, bool showsSteps, int steps) {
    const core::Song& song = app.doc.song();
    if (channel < 0 || channel >= (int)song.channels.size()) return;
    const core::Channel& ch = song.channels[(std::size_t)channel];
    const int pattern = app.view.pattern;
    const core::Part* part = partOf(song, pattern, channel);

    if (ImGui::MenuItem(TR("Rename"))) startRename(channel, -1, rowLabel(song, channel));
    hint(TR("Type a new name for the channel"));
    if (ImGui::BeginMenu(TR("Colour"))) {
        colourMenu(app, channel);
        ImGui::EndMenu();
    }
    hint(TR("The colour of the channel's strip and of its notes"));
    if (ImGui::MenuItem(song.target.isMidi() ? TR("Choose an instrument...") : TR("Choose a voice..."))) {
        openVoice(app, channel);
        voiceui::askVoiceChooser();
    }
    hint(TR("Open the channel's voice, to choose another one or change it"));
    if (ImGui::MenuItem(TR("Duplicate channel"), nullptr, false, !rack::unusedChannels(song).empty())) {
        char copyName[160];
        std::snprintf(copyName, sizeof copyName, TR("%s, copy"), rowLabel(song, channel).c_str());
        const std::string n = copyName;
        int to = -1;
        app.doc.edit("Duplicate the channel", [channel, n, &to](core::Song& s) { to = rack::duplicateChannel(s, channel, n); });
        if (to >= 0) app.view.channel = to;
    }
    hint(TR("Copy the channel with its notes into a free channel"));
    ImGui::Separator();
    const bool drums = ch.role == core::ChannelRole::Drums;
    if (drums) {
        if (ImGui::MenuItem(TR("Make it a melody channel")))
            app.doc.edit("Make channel a melody", [channel](core::Song& s) {
                s.channels[(std::size_t)channel].role = core::ChannelRole::Melody;
                s.channels[(std::size_t)channel].followsKey = true;
            });
        hint(TR("Play the channel's notes with one voice, each key a pitch"));
    } else {
        if (ImGui::MenuItem(TR("Make it a drum channel")))
            app.doc.edit("Make channel drums", [channel](core::Song& s) {
                s.channels[(std::size_t)channel].role = core::ChannelRole::Drums;
                s.channels[(std::size_t)channel].followsKey = false;
            });
        hint(TR("Play the channel's notes with a drum kit, each key a drum"));
    }
    {
        // what the choice means, in one sentence under it
        const float wrap = px(260.0f);
        ImGui::PushStyleColor(ImGuiCol_Text, theme().c.textDim);
        ImGui::PushFont(nullptr, theme().f.smallSize);
        ImGui::PushTextWrapPos(ImGui::GetCursorPosX() + wrap);
        ImGui::TextUnformatted(drums ? TR("Now each key plays a different drum of the kit, and the rack shows a line of steps for each.")
                                     : TR("Now each key plays the voice at that pitch. A drum channel plays a kit instead, with a line of steps for each drum."));
        ImGui::PopTextWrapPos();
        ImGui::PopFont();
        ImGui::PopStyleColor();
    }
    ImGui::Separator();
    const bool midi = song.target.isMidi();  // no lamp, no motor
    if (!midi && ImGui::MenuItem(TR("Lamp follows this channel"), nullptr, ch.lamp))
        app.doc.edit("Lamp follows channel", [channel](core::Song& s) { s.channels[(std::size_t)channel].lamp = !s.channels[(std::size_t)channel].lamp; });
    if (!midi) hint(TR("The handset's lamp lights with this channel's notes"));
    if (!midi && ImGui::MenuItem(TR("Motor follows this channel"), nullptr, ch.motor))
        app.doc.edit("Motor follows channel", [channel](core::Song& s) { s.channels[(std::size_t)channel].motor = !s.channels[(std::size_t)channel].motor; });
    if (!midi) {
        hint(TR("The handset's vibration motor runs with this channel's notes"));
        ImGui::Separator();
    }
    static const int every[3] = {2, 4, 8};
    static const char* const fillLabels[3] = {"Fill every 2 steps", "Fill every 4 steps", "Fill every 8 steps"};
    for (int i = 0; i < 3; i++) {
        if (ImGui::MenuItem(TR(fillLabels[i]), nullptr, false, showsSteps)) {
            const int n = every[i];
            const int key = rack::stepKey(song, pattern, channel);
            app.doc.edit("Fill steps", [pattern, channel, steps, n, key](core::Song& s) { rack::fillSteps(core::editPart(s, pattern, channel), steps, n, key); });
        }
        hint(TR("Replace the steps with a regular beat"));
    }
    const bool hasNotesHere = part != nullptr && !part->notes.empty();
    if (ImGui::MenuItem(TR("Clear this pattern's notes"), nullptr, false, hasNotesHere))
        app.doc.edit("Clear notes", [pattern, channel](core::Song& s) { rack::clearNotes(core::editPart(s, pattern, channel)); });
    hint(TR("Remove this channel's notes from this pattern"));
    ImGui::Separator();
    if (ImGui::MenuItem(TR("Remove channel"), nullptr, false, !rack::hasNotes(song, channel))) {
        app.doc.edit("Take out the channel", [channel](core::Song& s) { rack::removeChannel(s, channel); });
        // the selection moves to the nearest channel still listed
        if (app.view.channel == channel) {
            const std::vector<int> used = rack::channelsInUse(app.doc.song());
            for (int c : used) {
                app.view.channel = c;
                if (c > channel) break;
            }
        }
    }
    hint(TR("Take the channel out of the rack. Only a channel without notes can go"));
}

// The pattern's notes of one channel as a picture over the steps column. A click opens them in the piano roll.
void miniature(App& app, const Layout& L, int channel, const core::Part* part, ImU32 color, bool muted, float top, bool playing, core::Tick playTick) {
    const Theme& t = theme();
    const float x0 = L.grid ? stepX(L, 0) : L.stepsX;
    const float x1 = L.grid ? stepX(L, L.steps - 1) + L.stepW : L.stepsX + L.stepsW;
    const float h = L.rowH - px(4.0f);
    const float y0 = top + std::floor((L.rowH - h) * 0.5f);
    at(x0, y0);
    ImGui::InvisibleButton("##notes", ImVec2(std::max(1.0f, x1 - x0), h));
    if (ImGui::IsItemHovered() && ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left)) openPianoRoll(app, channel);
    hint(TR("The channel's notes. Double-click to edit them in the piano roll"));
    const bool hovered = ImGui::IsItemHovered();
    ImDrawList* dl = ImGui::GetWindowDrawList();
    const ImVec2 a(x0, y0), b(x1, y0 + h);
    drawSurface(dl, a, b, Surface::Inset, hovered ? lighten(t.c.lane, 0.04f) : t.c.lane, px(2.0f));
    // beats as faint lines, bars a little stronger
    if (L.grid) {
        for (int s = 4; s < L.steps; s += 4) {
            const float x = std::floor(stepX(L, s) - L.groupGap * 0.5f - L.stepGap * 0.5f);
            dl->AddRectFilled(ImVec2(x, a.y + 2.0f), ImVec2(x + 1.0f, b.y - 2.0f), withAlpha(t.c.outline, s % 16 == 0 ? 0.55f : 0.25f));
        }
    }
    if (part == nullptr || part->notes.empty()) return;
    int lo = 127, hi = 0;
    for (const core::Note& n : part->notes) {
        lo = std::min(lo, (int)n.key);
        hi = std::max(hi, (int)n.key);
    }
    const float pad = px(3.0f);
    const float innerH = h - pad * 2.0f;
    const int span = hi - lo + 1;
    const float noteH = std::max(std::min(px(2.0f), 3.0f), std::min(px(4.0f), std::floor(innerH / (float)span)));
    // channel colours are tuned for dark lanes; on a light theme's lane they are darkened to keep their contrast
    const ImU32 ink = isLight(t.c.lane) ? darken(color, 0.35f) : color;
    const ImU32 fill = muted ? mix(ink, t.c.lane, 0.55f) : ink;
    dl->PushClipRect(a + ImVec2(1, 1), b - ImVec2(1, 1), true);
    for (const core::Note& n : part->notes) {
        const float nx0 = std::floor(tickX(L, n.start));
        const float nx1 = std::max(nx0 + 2.0f, std::floor(tickX(L, n.end())));
        const float k = span > 1 ? (float)(n.key - lo) / (float)(span - 1) : 0.5f;
        const float ny = std::floor(b.y - pad - noteH - k * (innerH - noteH));
        dl->AddRectFilled(ImVec2(nx0, ny), ImVec2(nx1 - 1.0f, ny + noteH), fill);
    }
    if (playing) {
        const float x = std::floor(tickX(L, playTick));
        dl->AddRectFilled(ImVec2(x, a.y + 1.0f), ImVec2(x + 1.0f, b.y - 1.0f), t.c.accent);
    }
    dl->PopClipRect();
}

void stepsRow(App& app, const Layout& L, int channel, const core::Part* part, ImU32 color, float top, int playStep) {
    const Theme& t = theme();
    const int pattern = app.view.pattern;
    const std::vector<bool> on = rack::stepStates(part, L.total);
    const float h = L.rowH - px(4.0f);
    const float y = top + std::floor((L.rowH - h) * 0.5f);
    ImDrawList* dl = ImGui::GetWindowDrawList();
    for (int s = 0; s < L.steps; s++) {
        const float x = stepX(L, s);
        if (x + L.stepW < L.stepsX || x > L.stepsX + L.stepsW) continue;
        ImGui::PushID(s);
        at(x, y);
        bool lit = on[(std::size_t)(s + L.first)];
        // the size goes in as pixels at 100 %, so that it comes out as the whole pixels worked out here
        if (stepButton("##step", &lit, s + L.first, ImVec2(L.stepW / t.scale, h / t.scale), color))
            startPaint(app, channel, pattern, L.total, ImGuiMouseButton_Left, lit, s + L.first);
        else if (ImGui::IsItemHovered() && ImGui::IsMouseClicked(ImGuiMouseButton_Right))
            startPaint(app, channel, pattern, L.total, ImGuiMouseButton_Right, false, s + L.first);
        hint(TR("Click to put a note on this step. Drag to set several, right-drag to clear"));
        if (s == playStep) {
            const ImVec2 a = ImGui::GetItemRectMin(), b = ImGui::GetItemRectMax();
            dl->AddRectFilled(a, b, withAlpha(t.c.textBright, 0.18f), px(2.0f));
            dl->AddRect(a, b, t.c.accent, px(2.0f), 1.0f);
        }
        ImGui::PopID();
    }
    // a drag across the row: every step between where the mouse was and where it is
    if (g_paint.active && g_paint.channel == channel && g_paint.pattern == pattern) {
        const int now = stepAtX(L, ImGui::GetIO().MousePos.x) + L.first;
        if (now >= 0) {
            for (int s : rack::strokeSteps(g_paint.last, g_paint.first, now, L.first)) paintStep(app, s);
            g_paint.last = now;
            g_paint.first = L.first;
        }
    }
}

// --- drum channels: one line of steps per sound -------------------------------------------------------------------

bool isDrumChannel(const core::Song& song, int channel) {
    return song.channels[(std::size_t)channel].role == core::ChannelRole::Drums;
}

// Open when the user opened it, and otherwise when it is the selected channel or has no notes in this pattern yet
// (a new tune's kit is laid out at once, ready to be clicked).
bool drumOpen(const App& app, int channel) {
    const auto it = g_drumOpen.find(channel);
    if (it != g_drumOpen.end()) return it->second;
    if (app.view.channel == channel) return true;
    const core::Part* part = partOf(app.doc.song(), app.view.pattern, channel);
    return part == nullptr || part->notes.empty();
}

// The small arrow at the left of a drum channel's row.
void drumArrow(App& app, const Layout& L, int channel, float top) {
    const Theme& t = theme();
    const bool open = drumOpen(app, channel);
    at(L.x0, top);
    ImGui::InvisibleButton("##open", ImVec2(L.arrowW, L.rowH));
    if (ImGui::IsItemClicked()) g_drumOpen[channel] = !open;
    hint(open ? TR("Close the drum grid of this channel") : TR("Open the drum grid: one line of steps for each drum sound"));
    const ImVec2 c = ImGui::GetItemRectMin() + ImVec2(L.arrowW * 0.5f, L.rowH * 0.5f);
    drawIcon(ImGui::GetWindowDrawList(), open ? Icon::ChevronDown : Icon::ChevronRight, c, px(12.0f), ImGui::IsItemHovered() ? t.c.textBright : t.c.textDim);
}

// One step of a drum line: lit by its hit's velocity, shaded in groups of four.
bool drumStep(const char* strId, int velocity, int index, ImVec2 size, ImU32 color, bool* hovered) {
    ImGuiWindow* window = ImGui::GetCurrentWindow();
    const Theme& t = theme();
    const ImGuiID id = window->GetID(strId);
    const ImRect bb(window->DC.CursorPos, window->DC.CursorPos + size);
    ImGui::ItemSize(size);
    *hovered = false;
    if (!ImGui::ItemAdd(bb, id)) return false;
    scriptItemLabel(id, strId);
    bool held = false;
    const bool pressed = ImGui::ButtonBehavior(bb, id, hovered, &held, ImGuiButtonFlags_PressedOnClick);
    ImDrawList* dl = window->DrawList;
    const bool oddGroup = ((index / 4) & 1) != 0;
    if (velocity > 0) {
        // brighter for a harder hit: from a dim tint of the channel's colour at velocity 1 to its full colour at 127
        const float k = (float)velocity / 127.0f;
        const ImU32 face = mix(mix(t.c.raised, color, 0.55f), lighten(color, 0.15f), k);
        drawSurface(dl, bb.Min, bb.Max, Surface::Raised, *hovered ? lighten(face, 0.06f) : face, px(2.0f));
        dl->AddRectFilled(bb.Min + ImVec2(px(3.0f), px(2.0f)), ImVec2(bb.Max.x - px(3.0f), bb.Min.y + px(4.0f)), withAlpha(IM_COL32_WHITE, 0.10f + 0.25f * k), 1.0f);
        // how hard: a small bar along the bottom, as tall as the velocity is high
        const float barH = std::floor((bb.GetHeight() - px(8.0f)) * k);
        if (barH >= 1.0f)
            dl->AddRectFilled(ImVec2(bb.Max.x - px(4.0f), bb.Max.y - px(3.0f) - barH), ImVec2(bb.Max.x - px(2.0f), bb.Max.y - px(3.0f)), withAlpha(t.c.outline, 0.55f));
    } else {
        ImU32 face = oddGroup ? mix(t.c.raised, t.c.bad, 0.16f) : t.c.raised;
        if (*hovered) face = lighten(face, 0.08f);
        drawSurface(dl, bb.Min, bb.Max, Surface::Raised, face, px(2.0f));
    }
    return pressed;
}

// Would a paint with this value change the step? (A hit to set, or something to clear.) Only that step is looked at.
bool drumStepChanges(const core::Part* part, int key, int step, bool value) {
    const bool off = !rack::offGridHitsIn(part, key, step, 1).empty();
    const bool hit = rack::stepVelocitiesIn(part, key, step, 1)[0] > 0;
    return value ? (!hit || off) : (hit || off);
}

void paintDrumStep(App& app, int step) {
    if (!g_drum.active || step < 0 || step >= g_drum.steps) return;
    const core::Part* part = partOf(app.doc.song(), g_drum.pattern, g_drum.channel);
    if (!drumStepChanges(part, g_drum.key, step, g_drum.value)) return;
    if (app.doc.gestureId() != g_drum.gesture) return;  // not into another gesture
    g_drum.done.push_back(step);
    const DrumPaint p = g_drum;
    app.doc.gestureEdit([&p](core::Song& s) {
        core::Part& part = core::editPart(s, p.pattern, p.channel);
        for (int d : p.done) rack::setHit(part, p.key, d, p.value, rack::kStepVelocity);
    });
}

void endDrumGestures(App& app) {
    if (g_drum.active) {
        const rack::Stroke s = rack::strokeState(ImGui::IsMouseDown(g_drum.button), g_drum.gesture, app.doc.gestureId());
        if (s != rack::Stroke::GoesOn) g_drum.active = false;  // let go, or undone under the hand (Ctrl+Z)
        if (s == rack::Stroke::Released) app.doc.endGesture();
    }
    if (g_velocity.active && app.doc.gestureId() != g_velocity.gesture) g_velocity.active = false;  // undone under the hand
    if (g_velocity.active && !ImGui::IsMouseDown(ImGuiMouseButton_Left)) {
        g_velocity.active = false;
        {
            const core::Part* part = partOf(app.doc.song(), g_velocity.pattern, g_velocity.channel);
            const std::vector<int> v = rack::stepVelocities(part, g_velocity.key, g_velocity.step + 1);
            if (v[(std::size_t)g_velocity.step] == g_velocity.start) app.doc.cancelGesture();
            else app.doc.endGesture();
        }
    }
    if (g_audition.key >= 0 && !ImGui::IsMouseDown(ImGuiMouseButton_Left)) {
        app.player.noteOff(g_audition.channel, g_audition.key);
        g_audition = Audition();
    }
}

// A drum sound's name as a small button that plays it while it is held.
void soundButton(App& app, const Layout& L, int channel, int key, const std::string& name, ImU32 color, float y) {
    const Theme& t = theme();
    const float h = L.lineH - px(2.0f);
    at(L.nameX + px(10.0f), y + std::floor((L.lineH - h) * 0.5f));
    const ImVec2 size(L.nameW - px(10.0f), h);
    ImGui::InvisibleButton("##sound", size);
    const bool hovered = ImGui::IsItemHovered(), held = ImGui::IsItemActive();
    if (ImGui::IsItemActivated()) {
        app.player.noteOn(channel, key, rack::kStepVelocity);
        g_audition.channel = channel;
        g_audition.key = key;
    }
    hint(TR("A sound of the kit. Click to hear it, double-click to change it, right-click to give it a sound of the voice libraries"));
    voiceui::acceptVoiceDropOnItem(app, channel, nullptr, key);  // a voice dragged from the browser
    if (ImGui::IsItemClicked(ImGuiMouseButton_Left)) {
        app.view.channel = channel;
        app.view.drumKey = key;
    }
    if (hovered && ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left)) voiceui::openDrum(app, channel, key);
    if (ImGui::IsItemClicked(ImGuiMouseButton_Right)) {
        app.view.channel = channel;
        app.view.drumKey = key;
        ImGui::OpenPopup("##drummenu");
    }
    if (ImGui::BeginPopup("##drummenu")) {
        voiceui::drumMenuItems(app, channel, key, false);
        ImGui::EndPopup();
    }
    ImDrawList* dl = ImGui::GetWindowDrawList();
    const ImVec2 a = ImGui::GetItemRectMin(), b = ImGui::GetItemRectMax();
    drawSurface(dl, a, b, held ? Surface::Pressed : Surface::Raised, hovered ? t.c.raisedHover : mix(t.c.panel, t.c.raised, 0.6f), t.rounding);
    dl->AddRectFilled(ImVec2(a.x + 1.0f, a.y + 1.0f), ImVec2(a.x + 1.0f + px(3.0f), b.y - 1.0f), mix(color, t.c.raised, 0.25f), t.rounding);
    ImGui::PushFont(nullptr, t.f.smallSize);
    const ImVec2 ta(a.x + px(9.0f), a.y), tb(b.x - px(4.0f), b.y);
    const std::string shown = fitText(name, tb.x - ta.x);
    drawTextIn(dl, ta, tb, hovered ? t.c.textBright : t.c.text, shown.c_str(), ImVec2(0.0f, 0.5f));
    ImGui::PopFont();
}

// One line of the drum grid: the sound's button, its steps, the marks of hits off the grid.
void drumLineRow(App& app, const Layout& L, int channel, int key, ImU32 color, int playStep, bool withKey) {
    const Theme& t = theme();
    const int pattern = app.view.pattern;
    const float top = ImGui::GetCursorScreenPos().y;
    ImGui::PushID(key);
    std::string name = voiceui::drumSoundLabel(app.doc.song(), channel, key);
    if (name.empty()) {
        char text[48];
        std::snprintf(text, sizeof text, TR("Key %d"), key);
        name = text;
    } else if (withKey) {
        char text[160];
        std::snprintf(text, sizeof text, TR("%s, key %d"), name.c_str(), key);
        name = text;
    }
    soundButton(app, L, channel, key, name, color, top);

    const core::Part* part = partOf(app.doc.song(), pattern, channel);
    // only the steps shown: a long pattern can have a million
    const std::vector<int> velocities = rack::stepVelocitiesIn(part, key, L.first, L.steps);
    const std::vector<core::Tick> offGrid = rack::offGridHitsIn(part, key, L.first, L.steps);
    const float h = L.lineH - px(4.0f);
    const float y = top + std::floor((L.lineH - h) * 0.5f);
    ImDrawList* dl = ImGui::GetWindowDrawList();
    ImGui::PushClipRect(ImVec2(L.stepsX, top), ImVec2(L.stepsX + L.stepsW, top + L.lineH), true);
    const ImGuiIO& io = ImGui::GetIO();
    for (int ws = 0; ws < L.steps; ws++) {
        const float x = stepX(L, ws);
        if (x + L.stepW < L.stepsX || x > L.stepsX + L.stepsW) continue;
        const int st = ws + L.first;  // the step in the pattern
        ImGui::PushID(st);
        at(x, y);
        const int vel = ws < (int)velocities.size() ? velocities[(std::size_t)ws] : 0;
        bool hovered = false;
        const bool pressed = drumStep("##hit", vel, st, ImVec2(L.stepW, h), color, &hovered);
        if (pressed) {
            app.view.channel = channel;  // a hit selects the kit, which keeps its grid open (it folds when it is not selected and has notes)
            if (io.KeyShift && vel > 0) {
                // Shift and a drag up or down: the velocity of this hit
                g_velocity = VelocityDrag();
                g_velocity.active = true;
                g_velocity.channel = channel;
                g_velocity.pattern = pattern;
                g_velocity.key = key;
                g_velocity.step = st;
                g_velocity.start = vel;
                g_velocity.startY = io.MousePos.y;
                g_velocity.gesture = app.doc.beginGesture("Change velocity");
            } else {
                g_drum = DrumPaint();
                g_drum.active = true;
                g_drum.button = ImGuiMouseButton_Left;
                g_drum.channel = channel;
                g_drum.pattern = pattern;
                g_drum.key = key;
                g_drum.steps = L.total;
                g_drum.value = vel == 0;  // a click on an empty step sets hits, on a set one clears them
                g_drum.last = st;
                g_drum.gesture = app.doc.beginGesture(g_drum.value ? "Set drum hits" : "Clear drum hits");
                paintDrumStep(app, st);
            }
        } else if (hovered && ImGui::IsMouseClicked(ImGuiMouseButton_Right)) {
            g_drum = DrumPaint();
            g_drum.active = true;
            g_drum.button = ImGuiMouseButton_Right;
            g_drum.channel = channel;
            g_drum.pattern = pattern;
            g_drum.key = key;
            g_drum.steps = L.total;
            g_drum.value = false;
            g_drum.last = st;
            g_drum.gesture = app.doc.beginGesture("Clear drum hits");
            paintDrumStep(app, st);
        }
        if (hovered && vel > 0) {
            // the wheel over a hit changes its velocity, one undo step a notch
            ImGui::SetItemKeyOwner(ImGuiKey_MouseWheelY);
            if (io.MouseWheel != 0.0f && !io.KeyShift) {
                const int next = rack::nudgeVelocity(vel, io.MouseWheel > 0.0f ? 8 : -8);
                app.doc.edit("Change velocity", [pattern, channel, key, st, next](core::Song& s) {
                    rack::setHitVelocity(core::editPart(s, pattern, channel), key, st, next);
                });
            }
            char text[200];
            std::snprintf(text, sizeof text, TR("A hit at velocity %d. Click to clear it; the wheel or Shift and a drag up or down change how hard it is"), vel);
            hint(text);
        } else {
            hint(TR("Click to put a hit on this step. Drag to set several, right-drag to clear"));
        }
        if (ws == playStep) {
            const ImVec2 a = ImGui::GetItemRectMin(), b = ImGui::GetItemRectMax();
            dl->AddRectFilled(a, b, withAlpha(t.c.textBright, 0.18f), px(2.0f));
            dl->AddRect(a, b, t.c.accent, px(2.0f), 1.0f);
        }
        ImGui::PopID();
    }
    // hits off the grid: a thin mark where they are, between the steps
    for (core::Tick tick : offGrid) {
        const float x = std::floor(tickX(L, tick));
        dl->AddRectFilled(ImVec2(x, y - 1.0f), ImVec2(x + std::max(2.0f, px(2.0f)), y + h + 1.0f), isLight(t.c.panel) ? darken(color, 0.3f) : lighten(color, 0.2f));
    }
    ImGui::PopClipRect();
    // a drag along the line paints every step between where the mouse was and where it is
    if (g_drum.active && g_drum.channel == channel && g_drum.key == key && g_drum.pattern == pattern) {
        const int now = stepAtX(L, io.MousePos.x) + L.first;
        if (now >= 0) {
            for (int st : rack::strokeSteps(g_drum.last, g_drum.first, now, L.first)) paintDrumStep(app, st);
            g_drum.last = now;
            g_drum.first = L.first;
        }
    }
    if (g_velocity.active && g_velocity.channel == channel && g_velocity.key == key && g_velocity.pattern == pattern) {
        const int next = rack::nudgeVelocity(g_velocity.start, (int)std::floor((g_velocity.startY - io.MousePos.y) / std::max(1.0f, px(1.0f))));
        const VelocityDrag d = g_velocity;
        if (app.doc.gestureId() == d.gesture) app.doc.gestureEdit([d, next](core::Song& s) { rack::setHitVelocity(core::editPart(s, d.pattern, d.channel), d.key, d.step, next); });
        ImGui::SetMouseCursor(ImGuiMouseCursor_ResizeNS);
    }
    at(L.x0, top);
    ImGui::Dummy(ImVec2(L.width, L.lineH));
    ImGui::PopID();
}

// The lines of an open drum channel, a line that ties them to the channel, and "Add a sound".
void drumGrid(App& app, const Layout& L, int channel, ImU32 color, int playStep) {
    const Theme& t = theme();
    ImGui::PushID("drums");
    const float top = ImGui::GetCursorScreenPos().y;
    std::vector<int> extra;
    if (channel >= 0 && channel < (int)app.doc.song().channels.size())
        for (std::uint8_t key : app.doc.song().channels[(std::size_t)channel].drumLines) extra.push_back(key);
    const std::vector<int> lines = rack::drumLines(app.doc.song(), channel, partOf(app.doc.song(), app.view.pattern, channel), extra);
    // one drum at several pitches: its name alone would not tell the lines apart
    const bool oneDrum = voiceui::oneDrumOf(app.doc.song(), channel) >= 0;
    for (int key : lines) drumLineRow(app, L, channel, key, color, playStep, oneDrum && lines.size() > 1);
    // Add a sound
    const float y = ImGui::GetCursorScreenPos().y;
    if (!oneDrum) {
        at(L.nameX + px(10.0f), y);
        if (iconTextButton(TR("Add a sound"), Icon::Plus, ImVec2(0, L.lineH - px(2.0f)))) ImGui::OpenPopup("##addsound");
        hint(TR("Add a line for another sound of the kit"));
    }
    if (ImGui::BeginPopup("##addsound")) {
        const std::vector<int> more = rack::moreDrumSounds(app.doc.song(), channel, lines);
        if (more.empty()) label(TR("Every sound of the kit has a line."));
        for (int key : more) {
            std::string name = voiceui::drumSoundLabel(app.doc.song(), channel, key);
            char text[96];
            if (name.empty()) std::snprintf(text, sizeof text, TR("Key %d"), key);
            else std::snprintf(text, sizeof text, "%s", name.c_str());
            ImGui::PushID(key);
            if (ImGui::MenuItem(text))
                app.doc.edit("Add a drum line", [&](core::Song& s) {
                    if (channel < 0 || channel >= (int)s.channels.size()) return;
                    std::vector<std::uint8_t>& keys = s.channels[(std::size_t)channel].drumLines;
                    if (std::find(keys.begin(), keys.end(), (std::uint8_t)key) == keys.end()) keys.push_back((std::uint8_t)key);
                });
            hint(TR("Add a line for this sound"));
            ImGui::PopID();
        }
        ImGui::EndPopup();
    }
    const float bottom = ImGui::GetCursorScreenPos().y;
    // the lines hang from the channel's row
    const float lx = std::floor(L.x0 + L.arrowW * 0.5f) + 0.5f;
    ImGui::GetWindowDrawList()->AddLine(ImVec2(lx, top - px(2.0f)), ImVec2(lx, bottom - L.lineH * 0.5f), withAlpha(t.c.textDim, 0.45f), 1.0f);
    ImGui::Dummy(ImVec2(0, px(2.0f)));
    ImGui::PopID();
}

void channelRow(App& app, const Layout& L, int channel, bool playing, core::Tick playTick, ImGuiID menuId) {
    const Theme& t = theme();
    // A copy: a drag in this row replaces the song every frame, and the song it was read from may be gone after.
    // For the same reason the song is asked for again wherever it is read below.
    const core::Channel ch = app.doc.song().channels[(std::size_t)channel];
    const int pattern = app.view.pattern;
    const ImU32 color = rowColor(app.doc.song(), channel);
    const std::string name = rowLabel(app.doc.song(), channel);
    const float top = ImGui::GetCursorScreenPos().y;
    const auto mid = [&](float h) { return top + std::floor((L.rowH - h) * 0.5f); };
    ImGui::PushID(channel);

    float x = L.x0 + L.arrowW;
    // on, muted or alone
    at(x, mid(t.rowHeight));
    bool on = !ch.muted;
    if (lampToggle("##on", &on, ch.solo ? t.c.accent : t.c.good)) {
        if (ImGui::GetIO().KeyCtrl) app.doc.edit("Solo channel", [channel](core::Song& s) { rack::toggleSolo(s, channel); });
        else app.doc.edit(on ? "Unmute channel" : "Mute channel", [channel](core::Song& s) { rack::toggleMute(s, channel); });
    }
    hint(TR("On or muted. Ctrl+click to hear this channel alone"));
    x += L.lampW + px(2.0f);

    at(x, mid(L.knobD));
    KnobOptions kp;
    kp.diameterAt100 = 24.0f;
    kp.bipolar = true;
    kp.color = t.c.info;
    channelKnob(app, "##pan", channel, &core::Channel::pan, -64, -64.0f, 63.0f, 0.0f, kp, "Change pan");
    hint(TR("Pan: drag up or down. Double-click for the middle"));
    x += L.knobD + px(2.0f);

    at(x, mid(L.knobD));
    KnobOptions kv;
    kv.diameterAt100 = 24.0f;
    channelKnob(app, "##vol", channel, &core::Channel::volume, 0, 0.0f, 127.0f, 100.0f, kv, "Change volume");
    hint(TR("Volume: drag up or down. Double-click for the default"));
    x += L.knobD + px(6.0f);

    at(x, mid(t.rowHeight));
    if (g_rename.channel == channel) {
        bool commit = false;
        if (renameField("##rename", L.nameW, &commit)) {
            const std::string typed = g_rename.text;
            if (commit && typed != name && typed != ch.name)
                app.doc.edit("Rename channel", [channel, typed](core::Song& s) { s.channels[(std::size_t)channel].name = typed; });
            g_rename = Rename();
        }
    } else {
        const NameButtonResult r = nameButton("##name", name, color, app.view.channel == channel, ch.muted, ImVec2(L.nameW, t.rowHeight));
        voiceui::acceptVoiceDropOnItem(app, channel);  // a voice dragged from the browser
        if (r.clicked) app.view.channel = channel;
        if (r.doubleClicked) openVoice(app, channel);
        if (r.rightClicked) {
            g_menuChannel = channel;
            ImGui::OpenPopup(menuId);
        }
        if (r.arrowHovered) hint(TR("Open the channel's menu: rename, colour, voice, duplicate, remove"));
        else hint(TR("The channel and its voice. Click to select it, double-click to open its voice, right-click for more"));
    }

    // the pattern's notes for this channel
    if (L.stepsW > 0.0f) {
        const core::Part* part = partOf(app.doc.song(), pattern, channel);
        ImGui::PushClipRect(ImVec2(L.stepsX, top), ImVec2(L.stepsX + L.stepsW, top + L.rowH), true);
        // a drum channel shows its notes as a picture in its row; its steps are in the grid under it
        const bool drums = isDrumChannel(app.doc.song(), channel);
        const bool showsSteps = !drums && L.grid && rack::fitsStepGrid(part, L.total);
        const bool patternPlaying = g_playIn >= 0;
        if (showsSteps) stepsRow(app, L, channel, part, color, top, patternPlaying ? (int)(g_playIn / rack::kStepTicks) - L.first : -1);
        else miniature(app, L, channel, part, color, ch.muted, top, patternPlaying, g_playIn);
        ImGui::PopClipRect();
    }

    // lamp, motor, and what sounds now, each in the middle of its column
    x = L.flagsX;
    if (L.lampCell > 0.0f) {
    at(std::floor(x + (L.lampCell - L.lampW) * 0.5f), mid(t.rowHeight));
    bool lampOn = ch.lamp;
    if (lampToggle("##lamp", &lampOn, t.c.accent))
        app.doc.edit("Lamp follows channel", [channel](core::Song& s) { s.channels[(std::size_t)channel].lamp = !s.channels[(std::size_t)channel].lamp; });
    hint(TR("Phone lamp: click so that this channel's notes light the phone's lamp"));
    x += L.lampCell;
    at(std::floor(x + (L.motorCell - L.lampW) * 0.5f), mid(t.rowHeight));
    bool motorOn = ch.motor;
    if (lampToggle("##motor", &motorOn, t.c.motor))
        app.doc.edit("Motor follows channel", [channel](core::Song& s) { s.channels[(std::size_t)channel].motor = !s.channels[(std::size_t)channel].motor; });
    hint(TR("Vibration: click so that this channel's notes run the phone's vibration motor"));
    x += L.motorCell;
    }
    at(std::floor(x + (L.playsCell - (px(4.5f) * 2.0f + px(6.0f))) * 0.5f), mid(t.rowHeight));
    const bool sounding = playing && rack::soundingAt(app.doc.song(), app.view.songMode, pattern, channel, playTick);
    lamp("##activity", t.c.good, sounding ? 1.0f : 0.0f);
    hint(TR("Lights while this channel plays a note"));

    const bool drumRow = L.grid && isDrumChannel(app.doc.song(), channel);
    if (drumRow) drumArrow(app, L, channel, top);
    at(L.x0, top);
    ImGui::Dummy(ImVec2(L.width, L.rowH));
    if (drumRow && drumOpen(app, channel)) drumGrid(app, L, channel, color, g_playIn >= 0 ? (int)(g_playIn / rack::kStepTicks) - L.first : -1);
    ImGui::PopID();
}

void addChannelRow(App& app, bool primary) {
    const core::Song& song = app.doc.song();
    const std::vector<int> unused = rack::unusedChannels(song);
    const Theme& t = theme();
    ImGui::BeginDisabled(unused.empty());
    const bool clicked = primary ? primaryButton(TR("Add a channel"), ImVec2(0, t.rowHeight)) : iconTextButton(TR("Add a channel"), Icon::Plus, ImVec2(0, t.rowHeight));
    ImGui::EndDisabled();
    if (unused.empty()) dimLastItem();
    hint(TR("Add a channel to the tune"));
    if (clicked) ImGui::OpenPopup("##addchannel");
    if (ImGui::BeginPopup("##addchannel")) {
        for (int c : unused) {
            char item[64];
            if (c == 9) std::snprintf(item, sizeof item, TR("Drums (channel %d)"), c + 1);
            else std::snprintf(item, sizeof item, TR("Channel %d"), c + 1);
            ImGui::PushID(c);
            if (ImGui::MenuItem(item)) {
                const int pattern = app.view.pattern;
                app.doc.edit("Add channel", [pattern, c](core::Song& s) { rack::addChannel(s, pattern, c); });
                app.view.channel = c;
            }
            hint(c == 9 ? TR("Add the drum channel") : TR("Add this channel"));
            ImGui::PopID();
        }
        ImGui::EndPopup();
    }
}

// Up and down move the selected channel while the rack has the keyboard. The keys are claimed so that Dear
// ImGui's own keyboard navigation does not move a highlight around at the same time.
void keyboard(App& app, const std::vector<int>& used) {
    if (!ImGui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows) || ImGui::GetIO().WantTextInput || used.empty()) return;
    if (ImGui::IsPopupOpen("", ImGuiPopupFlags_AnyPopupId)) return;
    const ImGuiID owner = ImGui::GetCurrentWindow()->ID;
    ImGui::SetKeyOwner(ImGuiKey_UpArrow, owner);
    ImGui::SetKeyOwner(ImGuiKey_DownArrow, owner);
    int dir = 0;
    if (ImGui::IsKeyPressed(ImGuiKey_UpArrow, ImGuiInputFlags_Repeat, owner)) dir = -1;
    if (ImGui::IsKeyPressed(ImGuiKey_DownArrow, ImGuiInputFlags_Repeat, owner)) dir = 1;
    if (dir == 0) return;
    const auto it = std::find(used.begin(), used.end(), app.view.channel);
    if (it == used.end()) {
        app.view.channel = dir > 0 ? used.front() : used.back();
        return;
    }
    const int index = (int)(it - used.begin()) + dir;
    if (index >= 0 && index < (int)used.size()) app.view.channel = used[(std::size_t)index];
}

}  // namespace

void channelRackWindow(App& app, bool* open) {
    if (beginWindow(WindowTitle("Channels", "channels"), open)) {
        const Theme& t = theme();
        endPaintIfReleased(app);
        endDrumGestures(app);
        // the rack never scrolls sideways as a whole (only its steps do), even when a row is wider than the window
        if (ImGui::GetScrollX() != 0.0f) ImGui::SetScrollX(0.0f);
        const int patternCount = (int)app.doc.song().patterns.size();
        if (patternCount > 0) {
            if (app.view.pattern >= patternCount) app.view.pattern = patternCount - 1;
            if (app.view.pattern < 0) app.view.pattern = 0;

            {
                // the window of bars over a long pattern, and Follow while it plays
                const core::Song& song0 = app.doc.song();
                g_playIn = -1;
                // the time of what was started, which the Pattern and Song buttons do not change while it plays
                if (app.player.playing() && !app.player.playingSong()) {
                    if (!app.view.songMode) g_playIn = app.player.position();
                } else if (app.player.playing() && app.view.songMode) {
                    // Song mode: the pattern of the clip under the play position, shown while Follow is on
                    if (g_follow && g_followed >= 0 && g_followedFrame == ImGui::GetFrameCount() - 1 && app.view.pattern != g_followed) g_follow = false;  // chosen by hand
                    const rack::PlayedClip pc = rack::clipUnder(song0, app.view.channel, app.player.position());
                    // not while something is being done to the pattern shown: a drag, a gesture, an open menu
                    const bool busy = ImGui::IsAnyItemActive() || app.doc.inGesture() || ImGui::IsMouseDown(ImGuiMouseButton_Left) ||
                                      ImGui::IsMouseDown(ImGuiMouseButton_Right) || ImGui::IsPopupOpen("", ImGuiPopupFlags_AnyPopupId | ImGuiPopupFlags_AnyPopupLevel);
                    if (g_follow && pc.pattern >= 0 && pc.pattern != app.view.pattern && !busy) app.view.pattern = pc.pattern;
                    g_followed = g_follow ? app.view.pattern : -1;
                    g_followedFrame = ImGui::GetFrameCount();
                    if (pc.pattern >= 0 && pc.pattern == app.view.pattern) g_playIn = pc.within;
                }
                if (!app.player.playing() || !app.view.songMode) g_followed = -1;
                if (g_windowPattern != app.view.pattern) {
                    g_windowPattern = app.view.pattern;
                    g_firstBar = 0;
                }
                const core::Tick barTicks = std::max<core::Tick>(rack::kStepTicks, song0.time.ticksPerBarAt(0));
                const int barSteps = (int)std::max<core::Tick>(1, barTicks / rack::kStepTicks);
                g_window = rack::stepWindow(rack::patternSteps(song0, app.view.pattern), barSteps, g_windowSteps, g_firstBar);
                // not while a drag paints steps: the steps would move under the hand
                const bool stroking = g_paint.active || g_drum.active || g_velocity.active;
                if (g_window.paged && g_follow && g_playIn >= 0 && !stroking) {
                    g_firstBar = rack::followBar(g_window, (int)(g_playIn / rack::kStepTicks));
                    g_window = rack::stepWindow(g_window.total, barSteps, g_windowSteps, g_firstBar);
                }
                g_firstBar = g_window.firstBar;
            }
            headerRow(app, patternCount);
            ImGui::Dummy(ImVec2(0, px(4.0f)));

            const core::Song& song = app.doc.song();
            const std::vector<int> used = rack::channelsInUse(song);
            keyboard(app, used);
            Layout L = computeLayout(song, app.view.pattern);
            const bool playing = app.player.playing();
            const core::Tick playTick = app.player.position();
            const ImGuiID menuId = ImGui::GetID("##channelmenu");

            if (!used.empty()) columnCaptions(L);
            const float listTop = ImGui::GetCursorScreenPos().y;
            for (int channel : used) {
                channelRow(app, L, channel, playing, playTick, menuId);
                ImGui::Dummy(ImVec2(0, L.rowGap - ImGui::GetStyle().ItemSpacing.y * 2.0f));
            }
            const float listBottom = ImGui::GetCursorScreenPos().y;

            // steps that do not fit scroll sideways: Shift and the wheel over them, or the bar under them
            const float overflow = L.contentW - L.stepsW;
            if (L.grid && overflow > 0.0f && !used.empty()) {
                const ImGuiIO& io = ImGui::GetIO();
                const ImRect area(ImVec2(L.stepsX, listTop), ImVec2(L.stepsX + L.stepsW, listBottom));
                if (ImGui::IsWindowHovered() && area.Contains(io.MousePos)) {
                    const float wheel = io.KeyShift ? io.MouseWheel : io.MouseWheelH;
                    if (wheel != 0.0f) g_stepScroll -= wheel * (L.stepW + L.stepGap) * 4.0f;
                }
                at(L.stepsX, listBottom);
                const float barH = px(6.0f);
                ImGui::InvisibleButton("##stepscroll", ImVec2(L.stepsW, barH));
                const float thumbW = std::max(px(20.0f), L.stepsW * L.stepsW / L.contentW);
                if (ImGui::IsItemActive()) g_stepScroll += io.MouseDelta.x * overflow / std::max(1.0f, L.stepsW - thumbW);
                hint(TR("Drag to scroll the steps. Shift and the wheel work too"));
                g_stepScroll = std::max(0.0f, std::min(g_stepScroll, overflow));
                ImDrawList* dl = ImGui::GetWindowDrawList();
                const ImVec2 a = ImGui::GetItemRectMin(), b = ImGui::GetItemRectMax();
                drawSurface(dl, a, b, Surface::Inset, t.c.inset, px(3.0f));
                const float tx = std::floor(a.x + (L.stepsW - thumbW) * (g_stepScroll / overflow));
                drawSurface(dl, ImVec2(tx, a.y), ImVec2(tx + thumbW, b.y), Surface::Raised, ImGui::IsItemHovered() || ImGui::IsItemActive() ? t.c.raisedHover : t.c.raised, px(3.0f));
                at(L.x0, b.y);
            }

            if (ImGui::BeginPopup("##channelmenu")) {
                const core::Part* part = partOf(app.doc.song(), app.view.pattern, g_menuChannel);
                const bool showsSteps = L.grid && !L.paged && rack::fitsSteps(part, L.steps);
                channelMenu(app, g_menuChannel, showsSteps, L.steps);
                ImGui::EndPopup();
            }

            ImGui::Dummy(ImVec2(0, px(4.0f)));
            if (used.empty()) {
                label(TR("Add a channel to begin."));
                ImGui::Dummy(ImVec2(0, px(2.0f)));
            }
            addChannelRow(app, used.empty());
            // a pattern with channels but no notes says where the notes go
            if (!used.empty() && L.grid && patternIsSilent(app.doc.song(), app.view.pattern)) {
                ImGui::SameLine(0, px(12.0f));
                ImGui::AlignTextToFramePadding();
                label(TR("Click a step to put a note on it. Double-click a channel's name to choose its voice."));
            }
        }
    }
    ImGui::End();
}

}  // namespace edifon::app
