// Drawing the piano roll: ruler, keyboard, grid with notes, the lane under them. Every size goes through px() and
// every colour through the theme, and lines sit on whole pixels.
#include "app/windows/piano_roll/roll_view.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

#include "app/tr.h"
#include "ui/draw.h"
#include "ui/icons.h"
#include "ui/theme.h"

namespace edifon::app::roll {

using namespace edifon::ui;

namespace {

void rectFill(ImDrawList* dl, float x0, float y0, float x1, float y1, ImU32 c) {
    if (x1 > x0 && y1 > y0) dl->AddRectFilled(ImVec2(x0, y0), ImVec2(x1, y1), c);
}

// Colours of the editor, from the theme. Light themes get the same structure with less contrast lost.
struct Inks {
    ImU32 whiteRow, blackRow, rowLine, octaveLine, barLine, beatLine, snapLine, outside;
};

Inks inks() {
    const Palette& c = theme().c;
    Inks k;
    k.whiteRow = c.lane;
    k.blackRow = mix(c.lane, c.outline, 0.14f);
    k.rowLine = withAlpha(c.outline, 0.22f);
    k.octaveLine = withAlpha(c.outline, 0.55f);
    k.barLine = withAlpha(c.outline, 0.95f);
    k.beatLine = withAlpha(c.outline, 0.50f);
    k.snapLine = withAlpha(c.outline, 0.24f);
    k.outside = withAlpha(c.outline, 0.16f);
    return k;
}

// Vertical lines of the time grid inside [x0, x1] from y0 to y1, at the levels the zoom allows.
void timeLines(ImDrawList* dl, const PaintFrame& f, float x0, float x1, float y0, float y1, float barAlpha) {
    const Inks k = inks();
    const GridLevels g = gridLevels(f.time.pxPerTick, f.bar, f.beat, f.snap, (float)px(6.0f));
    const double t0 = f.time.tickAt(x0), t1 = f.time.tickAt(x1);
    const float w = 1.0f;
    auto run = [&](GridTick step, ImU32 col, GridTick skip) {
        if (step <= 0) return;
        GridTick t = snapFloor(t0 < 0 ? 0 : t0, step);
        int guard = 0;
        for (; (double)t <= t1 && guard < 20000; t += step, guard++) {
            if (skip > 0 && t % skip == 0) continue;
            const float x = f.time.xPixel((double)t);
            if (x < x0 || x >= x1) continue;
            rectFill(dl, x, y0, x + w, y1, col);
        }
    };
    run(g.snapStep, k.snapLine, g.beatStep > 0 ? g.beatStep : f.bar);
    run(g.beatStep, k.beatLine, f.bar);
    run(g.barStep, withAlpha(k.barLine, barAlpha * ((k.barLine >> IM_COL32_A_SHIFT) & 0xFF) / 255.0f), 0);
}

// A note block: shaded face in the channel's colour, darker for soft notes, an edge, a light line under its top.
void noteBlock(ImDrawList* dl, ImVec2 a, ImVec2 b, ImU32 base, int velocity, bool selected, bool hovered, const char* name) {
    const Theme& t = theme();
    const float v = (float)velocity / 127.0f;
    ImU32 face = mix(darken(base, 0.55f), lighten(base, 0.10f), 0.25f + 0.75f * v);
    if (selected) face = mix(face, t.c.info, 0.62f);
    if (hovered) face = lighten(face, 0.12f);
    const ImU32 edge = selected ? t.c.textBright : darken(base, 0.62f);
    const float w = b.x - a.x, h = b.y - a.y;
    float r = std::min((float)px(2.0f), std::min(w, h) * 0.5f - 0.5f);
    if (r < 0.0f) r = 0.0f;
    dl->AddRectFilled(a, b, edge, r);
    if (w > 2.0f && h > 2.0f) {
        drawShaded(dl, a + ImVec2(1, 1), b - ImVec2(1, 1), lighten(face, 0.10f), darken(face, 0.08f), r > 1.0f ? r - 1.0f : 0.0f);
        if (h > 4.0f && w > 4.0f) rectFill(dl, a.x + 2.0f, a.y + 1.0f, b.x - 2.0f, a.y + 2.0f, withAlpha(IM_COL32_WHITE, 0.28f));
    }
    if (name != nullptr && h >= t.f.smallSize * t.scale * 0.72f) {
        ImGui::PushFont(nullptr, t.f.smallSize);
        const ImVec2 ts = ImGui::CalcTextSize(name);
        if (ts.x + px(6.0f) <= w) {
            const ImVec4 clip(a.x + 1.0f, a.y, b.x - 1.0f, b.y);
            const ImVec2 pos(std::floor(a.x + px(3.0f)), std::floor(a.y + (h - ts.y) * 0.5f + 0.5f));
            dl->AddText(ImGui::GetFont(), ImGui::GetFontSize(), pos, darken(face, 0.72f), name, nullptr, 0.0f, &clip);
        }
        ImGui::PopFont();
    }
}

ImU32 fromArgb(std::uint32_t c) {
    unsigned a = (c >> 24) & 0xFF;
    if (a == 0) a = 0xFF;
    return IM_COL32((c >> 16) & 0xFF, (c >> 8) & 0xFF, c & 0xFF, a);
}

}  // namespace

ImU32 channelInk(const core::Song& song, int channel) {
    if (channel >= 0 && channel < (int)song.channels.size() && song.channels[(std::size_t)channel].color != 0)
        return fromArgb(song.channels[(std::size_t)channel].color);
    return channelColor(channel);
}

// --- the corner and the ruler -------------------------------------------------------------------------------------

void paintCorner(ImDrawList* dl, const PaintFrame& f) {
    const Theme& t = theme();
    const ImRect& r = f.L.corner;
    drawShaded(dl, r.Min, r.Max, lighten(t.c.panel, 0.04f), darken(t.c.panel, 0.05f), 0.0f);
    rectFill(dl, r.Min.x, r.Max.y - 1.0f, r.Max.x, r.Max.y, t.c.outline);
    rectFill(dl, r.Max.x - 1.0f, r.Min.y, r.Max.x, r.Max.y, t.c.outline);
    if (f.hoverKey >= 0 && f.hoverKey < kKeyCount) {
        // the key under the mouse, so that nobody has to count keys
        char name[8];
        keyName(f.hoverKey, name, sizeof name);
        drawTextIn(dl, r.Min, ImVec2(r.Max.x - px(2.0f), r.Max.y - 1.0f), t.c.text, name, ImVec2(0.5f, 0.5f), t.f.bold);
    }
}

void paintRuler(ImDrawList* dl, const PaintFrame& f) {
    const Theme& t = theme();
    const ImRect& r = f.L.ruler;
    dl->PushClipRect(r.Min, r.Max, true);
    drawShaded(dl, r.Min, r.Max, lighten(t.c.panel, 0.04f), darken(t.c.panel, 0.05f), 0.0f);
    rectFill(dl, r.Min.x, r.Max.y - 1.0f, r.Max.x, r.Max.y, t.c.outline);
    // beyond the end of the pattern
    const float endX = f.time.xPixel((double)f.patternLength);
    if (endX < r.Max.x) rectFill(dl, std::max(endX, r.Min.x), r.Min.y, r.Max.x, r.Max.y - 1.0f, withAlpha(t.c.outline, 0.18f));

    const GridLevels g = gridLevels(f.time.pxPerTick, f.bar, f.beat, 0, (float)px(5.0f));
    const double t0 = f.time.tickAt(r.Min.x), t1 = f.time.tickAt(r.Max.x);
    const float h = r.GetHeight();
    if (g.beatStep > 0) {
        GridTick b = snapFloor(t0 < 0 ? 0 : t0, g.beatStep);
        for (int guard = 0; (double)b <= t1 && guard < 20000; b += g.beatStep, guard++) {
            if (b % f.bar == 0) continue;
            const float x = f.time.xPixel((double)b);
            rectFill(dl, x, r.Max.y - 1.0f - std::floor(h * 0.25f), x + 1.0f, r.Max.y - 1.0f, withAlpha(t.c.textDim, 0.55f));
        }
    }
    ImGui::PushFont(nullptr, t.f.smallSize);
    const float digitW = ImGui::CalcTextSize("0000").x + px(6.0f);
    const int every = labelEvery((double)f.bar * f.time.pxPerTick, digitW);
    const GridTick step = f.bar * every;
    GridTick b = snapFloor(t0 < 0 ? 0 : t0, step);
    for (int guard = 0; (double)b <= t1 && guard < 20000; b += step, guard++) {
        const float x = f.time.xPixel((double)b);
        rectFill(dl, x, r.Min.y + std::floor(h * 0.35f), x + 1.0f, r.Max.y - 1.0f, withAlpha(t.c.textDim, 0.85f));
        char num[16];
        std::snprintf(num, sizeof num, "%d", (int)(b / f.bar) + 1);
        dl->AddText(ImVec2(x + px(3.0f), std::floor(r.Min.y + (h - ImGui::GetFontSize()) * 0.5f) - 1.0f),
                    b < f.patternLength ? t.c.text : t.c.textDisabled, num);
    }
    ImGui::PopFont();
    // the play position: a small amber marker
    const float px0 = f.time.xPixel((double)f.playPos);
    if (px0 >= r.Min.x - px(6.0f) && px0 <= r.Max.x + px(6.0f)) {
        const float s = (float)px(5.0f);
        const ImVec2 a(px0 - s + 0.5f, r.Max.y - s - 1.0f), b2(px0 + s + 0.5f, r.Max.y - s - 1.0f), c(px0 + 0.5f, r.Max.y - 1.0f);
        dl->AddTriangleFilled(a + ImVec2(0, 1), b2 + ImVec2(0, 1), c + ImVec2(0, 1), t.c.textShade);
        dl->AddTriangleFilled(a, b2, c, t.c.accent);
    }
    dl->PopClipRect();
}

// --- the keyboard -------------------------------------------------------------------------------------------------

void paintKeyboard(ImDrawList* dl, const PaintFrame& f) {
    const Theme& t = theme();
    const ImRect& r = f.L.keys;
    dl->PushClipRect(r.Min, r.Max, true);
    // keys are physical things: ivory and ebony in every theme, shaded from the hinge to the front
    const ImU32 ivory = lighten(t.c.raised, 0.78f);
    const ImU32 ebony = darken(t.c.raised, 0.80f);
    const ImU32 gap = darken(ivory, 0.38f);
    const ImU32 hot = t.c.accent;
    rectFill(dl, r.Min.x, r.Min.y, r.Max.x, r.Max.y, gap);
    const float x0 = r.Min.x, x1 = r.Max.x - 1.0f;
    const int lowKey = std::max(0, f.keys.keyAt(r.Max.y) - 1);
    const int highKey = std::min(kKeyCount - 1, f.keys.keyAt(r.Min.y) + 1);
    // white keys: their edges sit halfway through the black keys, as on a real keyboard
    static const float edges[8] = {0.0f, 1.5f, 3.5f, 5.0f, 6.5f, 8.5f, 10.5f, 12.0f};
    static const int whiteOf[7] = {0, 2, 4, 5, 7, 9, 11};
    for (int octave = lowKey / 12; octave <= highKey / 12; octave++) {
        for (int w = 0; w < 7; w++) {
            const int key = octave * 12 + whiteOf[w];
            if (key > kKeyCount - 1) break;
            const float ya = pixel(f.keys.y((double)(octave * 12) + edges[w + 1]) + 0.5f);
            float yb = pixel(f.keys.y((double)(octave * 12) + edges[w]) + 0.5f);
            // the top key has no black key above it: its edge is the top of its own row
            const float top = key == kKeyCount - 1 ? f.keys.rowTop(key) : ya;
            if (yb <= r.Min.y || top >= r.Max.y) continue;
            ImU32 face = ivory;
            if (key == f.pressedKey) face = mix(ivory, hot, 0.65f);
            else if (key == f.hoverKey) face = mix(ivory, hot, 0.28f);
            const ImVec2 a(x0, top + 1.0f), b(x1, yb);
            dl->AddRectFilledMultiColor(a, b, darken(face, 0.10f), face, face, darken(face, 0.10f));
            rectFill(dl, x0, top + 1.0f, x1, top + 2.0f, withAlpha(IM_COL32_WHITE, 0.45f));
            if (whiteOf[w] == 0 && b.y - a.y >= 4.0f) {
                char name[8];
                keyName(key, name, sizeof name);
                ImGui::PushFont(nullptr, t.f.smallSize);
                const float rowTop = f.keys.rowTop(key), rowBottom = f.keys.rowBottom(key);
                const float fh = ImGui::GetFontSize();
                const float ty = std::floor((rowTop + rowBottom - fh) * 0.5f + 0.5f);
                const float tw = ImGui::CalcTextSize(name).x;
                dl->AddText(ImVec2(std::floor(x1 - px(4.0f) - tw), ty), darken(face, 0.62f), name);
                ImGui::PopFont();
            }
        }
    }
    // black keys over them
    const float blackW = std::floor((x1 - x0) * 0.60f);
    for (int key = lowKey; key <= highKey; key++) {
        if (!isBlackKey(key)) continue;
        const float ya = f.keys.rowTop(key), yb = f.keys.rowBottom(key);
        if (yb <= r.Min.y || ya >= r.Max.y) continue;
        ImU32 face = ebony;
        if (key == f.pressedKey) face = mix(ebony, hot, 0.70f);
        else if (key == f.hoverKey) face = mix(ebony, hot, 0.38f);
        const ImVec2 a(x0, ya), b(x0 + blackW, yb);
        rectFill(dl, a.x, a.y, b.x + 1.0f, b.y, darken(ebony, 0.5f));
        dl->AddRectFilledMultiColor(a, ImVec2(b.x, b.y - 1.0f), face, lighten(face, 0.16f), lighten(face, 0.16f), face);
        if (b.y - a.y > 4.0f) rectFill(dl, b.x - px(5.0f), a.y + 1.0f, b.x - 1.0f, b.y - 2.0f, withAlpha(IM_COL32_WHITE, 0.10f));
    }
    rectFill(dl, r.Max.x - 1.0f, r.Min.y, r.Max.x, r.Max.y, t.c.outline);
    dl->PopClipRect();
}

// --- the grid and the notes ---------------------------------------------------------------------------------------

void paintGrid(ImDrawList* dl, const PaintFrame& f) {
    const Theme& t = theme();
    const Inks k = inks();
    const ImRect& r = f.L.grid;
    dl->PushClipRect(r.Min, r.Max, true);
    rectFill(dl, r.Min.x, r.Min.y, r.Max.x, r.Max.y, k.whiteRow);
    const int lowKey = std::max(0, f.keys.keyAt(r.Max.y));
    const int highKey = std::min(kKeyCount - 1, f.keys.keyAt(r.Min.y));
    // rows of black keys a shade darker, the row under the mouse a little lighter
    for (int key = lowKey; key <= highKey; key++) {
        const float ya = f.keys.rowTop(key), yb = f.keys.rowBottom(key);
        if (isBlackKey(key)) rectFill(dl, r.Min.x, ya, r.Max.x, yb, k.blackRow);
        if (key == f.hoverKey) rectFill(dl, r.Min.x, ya, r.Max.x, yb, withAlpha(t.c.textBright, 0.045f));
    }
    // outside the keys that exist
    const float topEdge = f.keys.rowTop(kKeyCount - 1);
    if (topEdge > r.Min.y) rectFill(dl, r.Min.x, r.Min.y, r.Max.x, topEdge, t.c.inset);
    const float bottomEdge = f.keys.rowBottom(0);
    if (bottomEdge < r.Max.y) rectFill(dl, r.Min.x, bottomEdge, r.Max.x, r.Max.y, t.c.inset);
    // after the end of the pattern
    const float endX = f.time.xPixel((double)f.patternLength);
    if (endX < r.Max.x) rectFill(dl, std::max(endX, r.Min.x), r.Min.y, r.Max.x, r.Max.y, k.outside);
    // a line under every row, a stronger one under every C
    if (f.keys.rowHeight >= 5.0f)
        for (int key = lowKey; key <= highKey; key++) {
            const float yb = f.keys.rowBottom(key);
            rectFill(dl, r.Min.x, yb - 1.0f, r.Max.x, yb, key % 12 == 0 ? k.octaveLine : k.rowLine);
        }
    else
        for (int key = lowKey; key <= highKey; key++)
            if (key % 12 == 0) rectFill(dl, r.Min.x, f.keys.rowBottom(key) - 1.0f, r.Max.x, f.keys.rowBottom(key), k.octaveLine);
    timeLines(dl, f, r.Min.x, r.Max.x, r.Min.y, r.Max.y, 1.0f);

    const double t0 = f.time.tickAt(r.Min.x), t1 = f.time.tickAt(r.Max.x);
    auto visibleKey = [&](int key) { return key >= lowKey && key <= highKey; };
    // the other channels, faint and without names
    if (f.ghosts && f.pattern != nullptr) {
        for (int c = 0; c < (int)f.pattern->parts.size(); c++) {
            const core::Part* p = f.pattern->part(c);
            if (c == f.channel || p == nullptr || p->notes.empty()) continue;
            const ImU32 ink = channelInk(*f.song, c);
            const IndexRange range = candidates(p->notes, t0, t1, longestNote(p->notes));
            for (int i = range.first; i < range.last; i++) {
                const Note& n = p->notes[(std::size_t)i];
                if (!visibleKey(n.key) || (double)n.end() <= t0) continue;
                const float xa = f.time.xPixel((double)n.start), xb = std::max(xa + 2.0f, f.time.xPixel((double)n.end()));
                const float ya = f.keys.rowTop(n.key), yb = f.keys.rowBottom(n.key);
                dl->AddRectFilled(ImVec2(xa, ya), ImVec2(xb, yb), withAlpha(ink, 0.22f), (float)px(2.0f));
                dl->AddRect(ImVec2(xa, ya), ImVec2(xb, yb), withAlpha(ink, 0.40f), (float)px(2.0f), 1.0f);
            }
        }
    }
    // this channel's notes; selected ones drawn last so that they stay on top
    const std::vector<Note>& notes = *f.notes;
    const IndexRange range = candidates(notes, t0, t1, f.longest);
    for (int pass = 0; pass < 2; pass++)
        for (int i = range.first; i < range.last; i++) {
            const Note& n = notes[(std::size_t)i];
            const bool sel = (std::size_t)i < f.selection->size() && ((*f.selection)[(std::size_t)i] & kSelected) != 0;
            if ((pass == 1) != sel) continue;
            if (!visibleKey(n.key) || (double)n.end() <= t0) continue;
            const float xa = f.time.xPixel((double)n.start), xb = std::max(xa + 3.0f, f.time.xPixel((double)n.end()));
            const float ya = f.keys.rowTop(n.key), yb = f.keys.rowBottom(n.key);
            char name[8];
            keyName(n.key, name, sizeof name);
            noteBlock(dl, ImVec2(xa, ya), ImVec2(xb, yb), f.color, n.velocity, sel, i == f.hoverNote, name);
        }
    // the play position
    if (f.showPlay) {
        const float x = f.time.xPixel((double)f.playPos);
        if (x >= r.Min.x && x < r.Max.x) {
            rectFill(dl, x + 1.0f, r.Min.y, x + 2.0f, r.Max.y, withAlpha(IM_COL32_BLACK, 0.25f));
            rectFill(dl, x, r.Min.y, x + 1.0f, r.Max.y, t.c.accent);
        }
    }
    // the selection rectangle
    if (f.rect) {
        const ImVec2 a(pixel(std::min(f.rectA.x, f.rectB.x)), pixel(std::min(f.rectA.y, f.rectB.y)));
        const ImVec2 b(pixel(std::max(f.rectA.x, f.rectB.x)) + 1.0f, pixel(std::max(f.rectA.y, f.rectB.y)) + 1.0f);
        dl->AddRectFilled(a, b, withAlpha(t.c.info, 0.16f));
        dl->AddRect(a, b, t.c.info, 0.0f, 1.0f);
    }
    // the shadow the ruler throws onto the grid
    dl->AddRectFilledMultiColor(r.Min, ImVec2(r.Max.x, r.Min.y + px(3.0f)), withAlpha(IM_COL32_BLACK, 0.18f), withAlpha(IM_COL32_BLACK, 0.18f), 0, 0);
    dl->PopClipRect();
}

// --- the divider and the lane -------------------------------------------------------------------------------------

void paintDivider(ImDrawList* dl, const PaintFrame& f, bool hot) {
    const Theme& t = theme();
    const ImRect& r = f.L.divider;
    const ImU32 face = hot ? t.c.raisedHover : t.c.panel;
    drawShaded(dl, r.Min, r.Max, lighten(face, 0.05f), darken(face, 0.05f), 0.0f);
    rectFill(dl, r.Min.x, r.Min.y, r.Max.x, r.Min.y + 1.0f, t.c.outline);
    rectFill(dl, r.Min.x, r.Max.y - 1.0f, r.Max.x, r.Max.y, t.c.outline);
    // a grip in the middle of the grid's width
    const float cx = std::floor((f.L.grid.Min.x + f.L.grid.Max.x) * 0.5f), cy = std::floor(r.GetCenter().y);
    for (int i = -2; i <= 2; i++) {
        const float x = cx + (float)i * px(4.0f);
        rectFill(dl, x, cy - 1.0f, x + 1.0f, cy, withAlpha(t.c.outline, 0.9f));
        rectFill(dl, x, cy, x + 1.0f, cy + 1.0f, t.c.edgeLight);
    }
}

void laneRange(LaneKind kind, int* lo, int* hi) {
    if (kind == LaneKind::Velocity) {
        *lo = 0;
        *hi = 127;
        return;
    }
    core::controlRange(laneControl(kind), lo, hi);
}

static float lanePad() {
    return (float)px(5.0f);
}

float laneY(const PaintFrame& f, int value) {
    int lo = 0, hi = 127;
    laneRange(f.lane, &lo, &hi);
    const float top = f.L.lane.Min.y + lanePad(), bottom = f.L.lane.Max.y - lanePad();
    const float k = hi > lo ? (float)(value - lo) / (float)(hi - lo) : 0.0f;
    return pixel(bottom - k * (bottom - top) + 0.5f);
}

int laneValueAt(const PaintFrame& f, float y) {
    int lo = 0, hi = 127;
    laneRange(f.lane, &lo, &hi);
    const float top = f.L.lane.Min.y + lanePad(), bottom = f.L.lane.Max.y - lanePad();
    float k = bottom > top ? (bottom - y) / (bottom - top) : 0.0f;
    k = k < 0.0f ? 0.0f : (k > 1.0f ? 1.0f : k);
    return lo + (int)std::floor(k * (float)(hi - lo) + 0.5f);
}

void paintLane(ImDrawList* dl, const PaintFrame& f) {
    const Theme& t = theme();
    const Inks k = inks();
    // the side panel: what the lane is and its scale
    {
        const ImRect& s = f.L.laneSide;
        drawShaded(dl, s.Min, s.Max, lighten(t.c.panel, 0.03f), darken(t.c.panel, 0.05f), 0.0f);
        rectFill(dl, s.Max.x - 1.0f, s.Min.y, s.Max.x, s.Max.y, t.c.outline);
        dl->PushClipRect(s.Min, s.Max, true);
        ImGui::PushFont(nullptr, t.f.smallSize);
        const float fh = ImGui::GetFontSize();
        const ImRect& lr = f.L.lane;
        // the name in the middle on the left, the top and bottom of the scale on the right
        drawTextIn(dl, ImVec2(s.Min.x + px(5.0f), lr.Min.y), ImVec2(s.Max.x - px(4.0f), lr.Max.y), t.c.text, TR(laneName(f.lane)), ImVec2(0.0f, 0.5f));
        int lo = 0, hi = 127;
        laneRange(f.lane, &lo, &hi);
        char top[16], bottom[16];
        std::snprintf(top, sizeof top, "%d", hi);
        std::snprintf(bottom, sizeof bottom, "%d", lo);
        if (s.GetHeight() > fh * 3.0f) {
            drawTextIn(dl, ImVec2(s.Min.x, f.L.lane.Min.y + lanePad() - fh * 0.5f), ImVec2(s.Max.x - px(5.0f), f.L.lane.Min.y + lanePad() + fh * 0.5f), t.c.textDim, top, ImVec2(1.0f, 0.5f));
            drawTextIn(dl, ImVec2(s.Min.x, f.L.lane.Max.y - lanePad() - fh), ImVec2(s.Max.x - px(5.0f), f.L.lane.Max.y - lanePad()), t.c.textDim, bottom, ImVec2(1.0f, 1.0f));
        }
        ImGui::PopFont();
        dl->PopClipRect();
    }
    const ImRect& r = f.L.lane;
    dl->PushClipRect(r.Min, r.Max, true);
    const ImU32 back = mix(k.whiteRow, t.c.inset, 0.35f);
    rectFill(dl, r.Min.x, r.Min.y, r.Max.x, r.Max.y, back);
    const float endX = f.time.xPixel((double)f.patternLength);
    if (endX < r.Max.x) rectFill(dl, std::max(endX, r.Min.x), r.Min.y, r.Max.x, r.Max.y, k.outside);
    timeLines(dl, f, r.Min.x, r.Max.x, r.Min.y, r.Max.y, 0.8f);
    int lo = 0, hi = 127;
    laneRange(f.lane, &lo, &hi);
    // guide lines at the quarters, the middle stronger
    for (int q = 1; q < 4; q++) {
        const float y = laneY(f, lo + (hi - lo) * q / 4);
        rectFill(dl, r.Min.x, y, r.Max.x, y + 1.0f, q == 2 ? k.beatLine : k.snapLine);
    }
    const double t0 = f.time.tickAt(r.Min.x), t1 = f.time.tickAt(r.Max.x);
    const float bottom = laneY(f, lo);
    if (f.lane == LaneKind::Velocity) {
        const std::vector<Note>& notes = *f.notes;
        const IndexRange range = candidates(notes, t0 - f.time.ticksFor(px(6.0f)), t1 + f.time.ticksFor(px(6.0f)), 0);
        const float stem = std::max(2.0f, (float)px(2.0f));
        const float head = (float)px(3.0f);
        for (int pass = 0; pass < 2; pass++)
            for (int i = range.first; i < range.last; i++) {
                const Note& n = notes[(std::size_t)i];
                const bool sel = (std::size_t)i < f.selection->size() && ((*f.selection)[(std::size_t)i] & kSelected) != 0;
                if ((pass == 1) != sel) continue;
                const float x = f.time.xPixel((double)n.start);
                const float y = laneY(f, n.velocity);
                const float v = (float)n.velocity / 127.0f;
                ImU32 ink = mix(darken(f.color, 0.45f), lighten(f.color, 0.10f), 0.30f + 0.70f * v);
                if (sel) ink = mix(ink, t.c.info, 0.62f);
                if (i == f.hoverNote) ink = lighten(ink, 0.15f);
                rectFill(dl, x, y, x + stem, bottom + 1.0f, withAlpha(ink, 0.85f));
                const ImVec2 c(x + stem * 0.5f, y + 0.5f);
                dl->AddCircleFilled(c, head + 1.0f, sel ? t.c.textBright : darken(f.color, 0.62f), 12);
                dl->AddCircleFilled(c, head, ink, 12);
            }
    } else {
        const core::ControlId id = laneControl(f.lane);
        const core::ControlLane* lane = f.part != nullptr ? f.part->lane(id) : nullptr;
        // a curve holds each value until the next point: a stepped line, with the area under it lightly filled
        const bool bipolar = f.lane == LaneKind::Pan || f.lane == LaneKind::PitchBend;
        const float base = bipolar ? laneY(f, f.lane == LaneKind::Pan ? 64 : 0) : bottom;
        const ImU32 ink = f.color;
        int value = f.laneDefault;
        float x = r.Min.x;
        std::size_t i = 0;
        if (lane != nullptr) {
            while (i < lane->points.size() && (double)lane->points[i].tick <= t0) value = lane->points[i++].value;
        }
        auto segment = [&](float xa, float xb, int v) {
            if (xb <= xa) return;
            const float y = laneY(f, v);
            rectFill(dl, xa, std::min(y, base), xb, std::max(y, base) + 1.0f, withAlpha(ink, 0.22f));
            rectFill(dl, xa, y - std::floor(px(1.0f) * 0.5f), xb, y - std::floor(px(1.0f) * 0.5f) + std::max(1.0f, (float)px(1.0f)) + 1.0f, ink);
        };
        float prevY = laneY(f, value);
        if (lane != nullptr) {
            for (; i < lane->points.size() && (double)lane->points[i].tick <= t1; i++) {
                const float px1 = f.time.xPixel((double)lane->points[i].tick);
                segment(x, px1, value);
                const float ny = laneY(f, lane->points[i].value);
                rectFill(dl, px1, std::min(prevY, ny), px1 + std::max(1.0f, (float)px(1.0f)) + 1.0f, std::max(prevY, ny) + 1.0f, ink);
                value = lane->points[i].value;
                prevY = ny;
                x = px1;
            }
        }
        segment(x, r.Max.x, value);
        // the points themselves
        if (lane != nullptr) {
            const float s = (float)px(3.0f);
            for (const core::ControlPoint& p : lane->points) {
                if ((double)p.tick < t0 - 1 || (double)p.tick > t1 + 1) continue;
                const float px1 = f.time.xPixel((double)p.tick) + 0.5f, py = laneY(f, p.value) + 0.5f;
                dl->AddRectFilled(ImVec2(px1 - s - 1.0f, py - s - 1.0f), ImVec2(px1 + s + 1.0f, py + s + 1.0f), darken(ink, 0.62f));
                dl->AddRectFilled(ImVec2(px1 - s, py - s), ImVec2(px1 + s, py + s), lighten(ink, 0.15f));
            }
        }
    }
    if (f.showPlay) {
        const float x = f.time.xPixel((double)f.playPos);
        if (x >= r.Min.x && x < r.Max.x) rectFill(dl, x, r.Min.y, x + 1.0f, r.Max.y, t.c.accent);
    }
    dl->AddRectFilledMultiColor(r.Min, ImVec2(r.Max.x, r.Min.y + px(3.0f)), withAlpha(IM_COL32_BLACK, 0.18f), withAlpha(IM_COL32_BLACK, 0.18f), 0, 0);
    dl->PopClipRect();
}

}  // namespace edifon::app::roll
