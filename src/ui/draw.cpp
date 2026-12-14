#include "ui/draw.h"

#include "imgui_internal.h"
#include "ui/theme.h"

#include <cmath>

namespace edifon::ui {

void drawShaded(ImDrawList* dl, ImVec2 a, ImVec2 b, ImU32 top, ImU32 bottom, float rounding, ImDrawFlags flags) {
    if (b.x <= a.x || b.y <= a.y) return;
    const int v0 = dl->VtxBuffer.Size;
    dl->AddRectFilled(a, b, IM_COL32_WHITE, rounding, flags);
    const int v1 = dl->VtxBuffer.Size;
    ImGui::ShadeVertsLinearColorGradientKeepAlpha(dl, v0, v1, a, ImVec2(a.x, b.y), top, bottom);
}

static void strokeShaded(ImDrawList* dl, ImVec2 a, ImVec2 b, ImU32 top, ImU32 bottom, float rounding) {
    if (b.x - a.x < 2.0f || b.y - a.y < 2.0f) return;
    const int v0 = dl->VtxBuffer.Size;
    dl->AddRect(a, b, IM_COL32_WHITE, rounding, 1.0f);
    const int v1 = dl->VtxBuffer.Size;
    // the stroke's vertices carry anti-aliasing alpha: keep it and replace the colour
    ImDrawVert* v = dl->VtxBuffer.Data;
    const float h = b.y - a.y;
    const ImVec4 t = ImGui::ColorConvertU32ToFloat4(top), u = ImGui::ColorConvertU32ToFloat4(bottom);
    for (int i = v0; i < v1; i++) {
        float k = (v[i].pos.y - a.y) / h;
        k = k < 0.0f ? 0.0f : (k > 1.0f ? 1.0f : k);
        const float aa = (float)((v[i].col >> IM_COL32_A_SHIFT) & 0xFF) / 255.0f;
        ImVec4 c(t.x + (u.x - t.x) * k, t.y + (u.y - t.y) * k, t.z + (u.z - t.z) * k, (t.w + (u.w - t.w) * k) * aa);
        v[i].col = ImGui::ColorConvertFloat4ToU32(c);
    }
}

void drawSurface(ImDrawList* dl, ImVec2 a, ImVec2 b, Surface kind, ImU32 face, float rounding) {
    const Palette& c = theme().c;
    const ImVec2 one(1.0f, 1.0f);
    const float inner = rounding > 1.0f ? rounding - 1.0f : 0.0f;
    switch (kind) {
        case Surface::Raised:
        case Surface::RaisedHover: {
            dl->AddRectFilled(a, b, c.outline, rounding);
            drawShaded(dl, a + one, b - one, lighten(face, 0.055f), darken(face, 0.075f), inner);
            // the bevel: light catches the top edge, the bottom edge is in shade
            strokeShaded(dl, a + one, b - one, withAlpha(IM_COL32_WHITE, 0.16f), withAlpha(IM_COL32_BLACK, 0.16f), inner);
            break;
        }
        case Surface::Pressed: {
            dl->AddRectFilled(a, b, c.outline, rounding);
            drawShaded(dl, a + one, b - one, darken(face, 0.16f), darken(face, 0.04f), inner);
            strokeShaded(dl, a + one, b - one, withAlpha(IM_COL32_BLACK, 0.30f), withAlpha(IM_COL32_WHITE, 0.05f), inner);
            break;
        }
        case Surface::Inset: {
            // the rim: the surface around a well is lit from above, so its lower lip is light
            dl->AddRectFilled(a, b, withAlpha(IM_COL32_WHITE, 0.07f), rounding);
            dl->AddRectFilled(a, ImVec2(b.x, b.y - 1.0f), c.outline, rounding);
            drawShaded(dl, a + one, b - ImVec2(1.0f, 2.0f), darken(face, 0.10f), lighten(face, 0.02f), inner);
            // the shadow the upper lip throws into the well
            const float sh = px(3.0f);
            if (b.y - a.y > sh * 2.0f)
                dl->AddRectFilledMultiColor(ImVec2(a.x + 1.0f + inner, a.y + 1.0f), ImVec2(b.x - 1.0f - inner, a.y + 1.0f + sh),
                                            withAlpha(IM_COL32_BLACK, 0.22f), withAlpha(IM_COL32_BLACK, 0.22f),
                                            withAlpha(IM_COL32_BLACK, 0.0f), withAlpha(IM_COL32_BLACK, 0.0f));
            break;
        }
    }
}

void drawSurface(ImDrawList* dl, ImVec2 a, ImVec2 b, Surface kind) {
    const Theme& t = theme();
    ImU32 face = t.c.raised;
    if (kind == Surface::RaisedHover) face = t.c.raisedHover;
    if (kind == Surface::Inset) face = t.c.inset;
    drawSurface(dl, a, b, kind, face, t.rounding);
}

void drawEtchedH(ImDrawList* dl, float x0, float x1, float y) {
    const Palette& c = theme().c;
    dl->AddRectFilled(ImVec2(x0, y), ImVec2(x1, y + 1.0f), withAlpha(c.outline, 0.75f));
    dl->AddRectFilled(ImVec2(x0, y + 1.0f), ImVec2(x1, y + 2.0f), withAlpha(IM_COL32_WHITE, 0.07f));
}

void drawEtchedV(ImDrawList* dl, float x, float y0, float y1) {
    const Palette& c = theme().c;
    dl->AddRectFilled(ImVec2(x, y0), ImVec2(x + 1.0f, y1), withAlpha(c.outline, 0.75f));
    dl->AddRectFilled(ImVec2(x + 1.0f, y0), ImVec2(x + 2.0f, y1), withAlpha(IM_COL32_WHITE, 0.07f));
}

void drawLamp(ImDrawList* dl, ImVec2 center, float radius, ImU32 color, float level) {
    const Palette& c = theme().c;
    level = level < 0.0f ? 0.0f : (level > 1.0f ? 1.0f : level);
    // the socket
    dl->AddCircleFilled(center + ImVec2(0.0f, 0.5f), radius + 1.0f, withAlpha(IM_COL32_WHITE, 0.08f), 0);
    dl->AddCircleFilled(center, radius + 1.0f, c.outline, 0);
    const ImU32 off = mix(c.inset, color, 0.22f);
    const ImU32 lit = mix(off, color, level);
    if (level > 0.02f) dl->AddCircleFilled(center, radius + px(2.0f), withAlpha(color, 0.16f * level), 0);
    dl->AddCircleFilled(center, radius, lit, 0);
    // glass: a small light spot towards the top left
    dl->AddCircleFilled(center - ImVec2(radius * 0.30f, radius * 0.34f), radius * 0.38f,
                        withAlpha(IM_COL32_WHITE, 0.10f + 0.30f * level), 0);
}

void drawTextIn(ImDrawList* dl, ImVec2 a, ImVec2 b, ImU32 color, const char* text, ImVec2 align, ImFont* font) {
    if (text == nullptr || *text == 0) return;
    if (font != nullptr) ImGui::PushFont(font, 0.0f);
    const char* end = ImGui::FindRenderedTextEnd(text);
    const ImVec2 size = ImGui::CalcTextSize(text, end, false);
    ImVec2 pos(a.x + ((b.x - a.x) - size.x) * align.x, a.y + ((b.y - a.y) - size.y) * align.y);
    pos.x = std::floor(pos.x + 0.5f);
    pos.y = std::floor(pos.y + 0.5f);
    if (pos.x < a.x) pos.x = a.x;
    const ImVec4 clip(a.x, a.y, b.x, b.y);
    dl->AddText(ImGui::GetFont(), ImGui::GetFontSize(), pos, color, text, end, 0.0f, &clip);
    if (font != nullptr) ImGui::PopFont();
}

void drawAppMark(ImDrawList* dl, ImVec2 center, float size, bool lit) {
    const Palette& c = theme().c;
    size = std::floor(size);
    const float u = size / 16.0f;  // the icon is designed on 16 units
    const ImVec2 a(std::floor(center.x - size * 0.5f), std::floor(center.y - size * 0.5f)), b(a.x + size, a.y + size);
    auto P = [&](float x, float y) { return ImVec2(a.x + x * u, a.y + y * u); };
    // the key: fixed slate, whatever the theme, as on the icon
    const ImU32 outline = IM_COL32(0x15, 0x18, 0x1a, 0xff);
    const float r = 3.4f * u;
    dl->AddRectFilled(a, b, outline, r);
    drawShaded(dl, a + ImVec2(1, 1), b - ImVec2(1, 1), IM_COL32(0x5d, 0x69, 0x72, 0xff), IM_COL32(0x2b, 0x31, 0x36, 0xff), r > 1.0f ? r - 1.0f : 0.0f);
    dl->AddRectFilled(ImVec2(a.x + r, a.y + 1.0f), ImVec2(b.x - r, a.y + 2.0f), withAlpha(IM_COL32_WHITE, 0.22f));
    // the note: head, stem and flag
    const ImU32 ink = lit ? c.accent : mix(IM_COL32(0x5d, 0x69, 0x72, 0xff), IM_COL32(0xd0, 0xd4, 0xd8, 0xff), 0.45f);
    if (lit) dl->AddCircleFilled(P(7.5f, 9.0f), 4.6f * u, withAlpha(c.accent, 0.16f), 0);
    dl->AddEllipseFilled(P(5.9f, 11.2f), ImVec2(2.5f * u, 1.9f * u), ink, -0.38f, 0);
    dl->AddRectFilled(P(7.15f, 3.0f), P(8.45f, 11.3f), ink);
    dl->PathLineTo(P(7.2f, 3.0f));
    dl->PathLineTo(P(8.45f, 3.0f));
    dl->PathLineTo(P(12.6f, 6.0f));
    dl->PathLineTo(P(12.3f, 8.6f));
    dl->PathLineTo(P(8.45f, 6.2f));
    dl->PathFillConvex(ink);
}

void drawShadow(ImDrawList* dl, ImVec2 a, ImVec2 b, float rounding, float size, float alpha) {
    const int steps = (int)size;
    for (int i = steps; i >= 1; i--) {
        const float k = (float)i / (float)steps;
        const float e = (float)i;
        dl->AddRectFilled(ImVec2(a.x - e, a.y - e + size * 0.35f), ImVec2(b.x + e, b.y + e + size * 0.35f),
                          withAlpha(IM_COL32_BLACK, alpha * (1.0f - k) * (1.0f - k) * 0.5f), rounding + e);
    }
}

}  // namespace edifon::ui
