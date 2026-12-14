#include "ui/editor.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

#include "imgui_internal.h"
#include "ui/draw.h"
#include "ui/theme.h"

namespace edifon::ui {

namespace {

void rectFill(ImDrawList* dl, float x0, float y0, float x1, float y1, ImU32 c) {
    if (x1 > x0 && y1 > y0) dl->AddRectFilled(ImVec2(x0, y0), ImVec2(x1, y1), c);
}

}  // namespace

// --- tool rows ----------------------------------------------------------------------------------------------------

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

bool chooser(const char* id, ImU32 swatch, const char* text, float widthAt100, ImVec2* popupAt) {
    ImGuiWindow* window = ImGui::GetCurrentWindow();
    if (window->SkipItems) return false;
    const Theme& t = theme();
    const ImGuiID gid = window->GetID(id);
    const ImVec2 size(px(widthAt100), t.rowHeight + px(2.0f));
    const ImRect bb(window->DC.CursorPos, window->DC.CursorPos + size);
    if (popupAt != nullptr) *popupAt = ImVec2(bb.Min.x, bb.Max.y + px(2.0f));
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

void cursorBadge(Icon icon) {
    if (icon == Icon::None) return;
    const Theme& t = theme();
    const ImVec2 m = ImGui::GetIO().MousePos;
    ImDrawList* fg = ImGui::GetForegroundDrawList();
    const float s = px(16.0f);
    const ImVec2 a(std::floor(m.x + px(12.0f)), std::floor(m.y + px(16.0f)));
    drawSurface(fg, a, a + ImVec2(s, s), Surface::Raised, t.c.raised, px(3.0f));
    drawIcon(fg, icon, a + ImVec2(s * 0.5f, s * 0.5f), px(12.0f), t.c.text);
}

// --- scroll bars --------------------------------------------------------------------------------------------------

bool editorScrollbar(const char* id, ImVec2 a, ImVec2 b, bool vertical, double* value, double visible, double content, double resolution) {
    const Theme& t = theme();
    if (b.x <= a.x || b.y <= a.y) return false;
    // the theme's scroll bars are made for window edges; inside an editor they need a little more contrast
    ImGui::PushStyleColor(ImGuiCol_ScrollbarBg, darken(t.c.panel, 0.14f));
    ImGui::PushStyleColor(ImGuiCol_ScrollbarGrab, t.c.raisedHover);
    ImGui::PushStyleColor(ImGuiCol_ScrollbarGrabHovered, lighten(t.c.raisedHover, 0.12f));
    ImGui::PushStyleColor(ImGuiCol_ScrollbarGrabActive, t.c.accentDim);
    if (resolution <= 0.0) resolution = 1.0;
    if (content < visible) content = visible;
    ImS64 v = (ImS64)std::floor(*value * resolution + 0.5);
    const ImS64 before = v;
    const ImS64 vis = (ImS64)std::max(1.0, visible * resolution);
    const ImS64 all = (ImS64)std::max(1.0, content * resolution);
    ImGui::ScrollbarEx(ImRect(a, b), ImGui::GetID(id), vertical ? ImGuiAxis_Y : ImGuiAxis_X, &v, vis, all, ImDrawFlags_RoundNone);
    ImGui::PopStyleColor(4);
    if (v == before) return false;
    *value = (double)v / resolution;
    return true;
}

// --- the time grid ------------------------------------------------------------------------------------------------

GridInks gridInks() {
    const Palette& c = theme().c;
    GridInks k;
    k.barLine = withAlpha(c.outline, 0.95f);
    k.beatLine = withAlpha(c.outline, 0.50f);
    k.snapLine = withAlpha(c.outline, 0.24f);
    k.outside = withAlpha(c.outline, 0.16f);
    return k;
}

namespace {

// Every how many bars a line or a number is drawn so that they stay "minPx" apart: 1, 2, 4, 8 ...
int barEvery(const MeterGrid& meter, double t0, double pxPerTick, float minPx) {
    const GridTick bar = barLength(meter, t0 < 0 ? 0 : t0);
    int n = 1;
    while ((double)bar * n * pxPerTick < (double)minPx && n < (1 << 20)) n *= 2;
    return n;
}

}  // namespace

void paintTimeLines(ImDrawList* dl, const TimeAxis& axis, float x0, float x1, float y0, float y1, const MeterGrid& meter, GridTick snap, float barAlpha, bool beats) {
    const GridInks k = gridInks();
    const float minPx = (float)px(6.0f);
    const double t0 = axis.tickAt(x0), t1 = axis.tickAt(x1);
    auto line = [&](GridTick t, ImU32 col) {
        const float x = axis.xPixel((double)t);
        if (x >= x0 && x < x1) rectFill(dl, x, y0, x + 1.0f, y1, col);
    };
    if (beats) {
        // beats and snap steps segment by segment: each meter has its own beat
        MeterGrid plain;
        const MeterGrid& m = meter.empty() ? plain : meter;
        if (m.empty()) addMeter(plain, 0, 4, 4);
        for (std::size_t i = 0; i < m.size(); i++) {
            const MeterSegment& s = m[i];
            const double end = i + 1 < m.size() ? (double)m[i + 1].start : t1 + 1.0;
            const double a = std::max(t0 < 0 ? 0.0 : t0, (double)s.start), b = std::min(t1, end);
            if (a > b) continue;
            const GridLevels g = gridLevels(axis.pxPerTick, s.bar, s.beat, snap, minPx);
            if (g.snapStep > 0) {
                const GridTick finer = g.beatStep > 0 ? g.beatStep : s.bar;
                for (GridTick t = snapFloor(a, g.snapStep), n = 0; (double)t <= b && n < 20000; t += g.snapStep, n++)
                    if ((double)t >= a && (t - s.start) % finer != 0) line(t, k.snapLine);
            }
            if (g.beatStep > 0)
                for (GridTick t = s.start + floorDiv((GridTick)std::floor(a) - s.start, g.beatStep) * g.beatStep, n = 0; (double)t <= b && n < 20000; t += g.beatStep, n++)
                    if ((double)t >= a && (t - s.start) % s.bar != 0) line(t, k.beatLine);
        }
    }
    const ImU32 barCol = withAlpha(k.barLine, barAlpha * 0.95f);
    forEachBar(meter, t0, t1, barEvery(meter, t0, axis.pxPerTick, minPx), [&](GridTick t, int) { line(t, barCol); });
}

void paintRuler(ImDrawList* dl, ImVec2 a, ImVec2 b, const TimeAxis& axis, const MeterGrid& meter, GridTick end, bool showPlay, GridTick playPos) {
    const Theme& t = theme();
    if (b.x <= a.x || b.y <= a.y) return;
    dl->PushClipRect(a, b, true);
    drawShaded(dl, a, b, lighten(t.c.panel, 0.04f), darken(t.c.panel, 0.05f), 0.0f);
    rectFill(dl, a.x, b.y - 1.0f, b.x, b.y, t.c.outline);
    const float endX = axis.xPixel((double)end);
    if (endX < b.x) rectFill(dl, std::max(endX, a.x), a.y, b.x, b.y - 1.0f, withAlpha(t.c.outline, 0.18f));
    const double t0 = axis.tickAt(a.x), t1 = axis.tickAt(b.x);
    const float h = b.y - a.y;
    // beat ticks, where they are far enough apart
    forEachBar(meter, t0, t1, 1, [&](GridTick bar, int) {
        const MeterSegment& s = segmentAt(meter, (double)bar);
        if ((double)s.beat * axis.pxPerTick < (double)px(5.0f)) return;
        const GridTick next = barAfter(meter, (double)bar);
        for (GridTick k = bar + s.beat; k < next; k += s.beat) {
            const float x = axis.xPixel((double)k);
            rectFill(dl, x, b.y - 1.0f - std::floor(h * 0.25f), x + 1.0f, b.y - 1.0f, withAlpha(t.c.textDim, 0.55f));
        }
    });
    ImGui::PushFont(nullptr, t.f.smallSize);
    const float digitW = ImGui::CalcTextSize("0000").x + px(6.0f);
    forEachBar(meter, t0, t1, barEvery(meter, t0, axis.pxPerTick, digitW), [&](GridTick k, int number) {
        const float x = axis.xPixel((double)k);
        rectFill(dl, x, a.y + std::floor(h * 0.35f), x + 1.0f, b.y - 1.0f, withAlpha(t.c.textDim, 0.85f));
        char num[16];
        std::snprintf(num, sizeof num, "%d", number + 1);
        dl->AddText(ImVec2(x + px(3.0f), std::floor(a.y + (h - ImGui::GetFontSize()) * 0.5f) - 1.0f), k < end ? t.c.text : t.c.textDisabled, num);
    });
    ImGui::PopFont();
    // where the meter changes: a short line in the accent's dim colour along the bottom
    for (std::size_t i = 1; i < meter.size(); i++) {
        const float x = axis.xPixel((double)meter[i].start);
        if (x >= a.x && x < b.x) rectFill(dl, x, b.y - px(4.0f), x + px(10.0f), b.y - 1.0f, withAlpha(t.c.accentDim, 0.8f));
    }
    if (showPlay) {
        const float x = axis.xPixel((double)playPos);
        if (x >= a.x - px(6.0f) && x <= b.x + px(6.0f)) {
            const float s = (float)px(5.0f);
            const ImVec2 p0(x - s + 0.5f, b.y - s - 1.0f), p1(x + s + 0.5f, b.y - s - 1.0f), p2(x + 0.5f, b.y - 1.0f);
            dl->AddTriangleFilled(p0 + ImVec2(0, 1), p1 + ImVec2(0, 1), p2 + ImVec2(0, 1), t.c.textShade);
            dl->AddTriangleFilled(p0, p1, p2, t.c.accent);
        }
    }
    dl->PopClipRect();
}

}  // namespace edifon::ui
