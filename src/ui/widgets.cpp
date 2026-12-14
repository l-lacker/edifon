#include "ui/widgets.h"
#include "ui/script_items.h"

#include "imgui_internal.h"
#include "ui/draw.h"
#include "ui/theme.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>

namespace edifon::ui {
namespace {

char g_hint[256];
char g_hintNext[256];

const float kPi = 3.14159265f;

float clamp01(float v) {
    return v < 0.0f ? 0.0f : (v > 1.0f ? 1.0f : v);
}

// Dear ImGui shows a disabled item by lowering the style's alpha, which only its own drawing applies. These controls
// draw with the theme's colours straight into the draw list, so each applies it itself to what it drew: without
// this a disabled button looks exactly like one that works.
class Fade {
public:
    explicit Fade(ImDrawList* dl) : dl_(dl), start_(dl->VtxBuffer.Size) {}
    ~Fade() {
        const float alpha = ImGui::GetStyle().Alpha;
        if (alpha >= 1.0f) return;
        for (int i = start_; i < dl_->VtxBuffer.Size; i++) {
            ImU32& c = dl_->VtxBuffer.Data[i].col;
            const ImU32 a = (ImU32)((float)((c >> IM_COL32_A_SHIFT) & 0xFF) * alpha + 0.5f);
            c = (c & ~IM_COL32_A_MASK) | (a << IM_COL32_A_SHIFT);
        }
    }
    Fade(const Fade&) = delete;
    Fade& operator=(const Fade&) = delete;

private:
    ImDrawList* dl_;
    int start_;
};

// Lays out an item of the given size at the cursor and registers it. Returns false when it is clipped.
bool place(ImVec2 size, ImGuiID id, ImRect* bb, float baselineY = -1.0f) {
    ImGuiWindow* window = ImGui::GetCurrentWindow();
    const ImVec2 pos = window->DC.CursorPos;
    *bb = ImRect(pos, pos + size);
    ImGui::ItemSize(size, baselineY);
    return ImGui::ItemAdd(*bb, id);
}

bool buttonEx(const char* label, ImVec2 sizeArg, bool primary, bool latched, Icon icon) {
    ImGuiWindow* window = ImGui::GetCurrentWindow();
    if (window->SkipItems) return false;
    const Theme& t = theme();
    const ImGuiStyle& st = ImGui::GetStyle();
    const ImGuiID id = window->GetID(label);
    if (primary) ImGui::PushFont(t.f.bold, 0.0f);
    const ImVec2 ts = ImGui::CalcTextSize(label, nullptr, true);
    if (primary) ImGui::PopFont();
    const float iconSide = icon != Icon::None ? px(16.0f) : 0.0f;
    const float iconGap = (icon != Icon::None && ts.x > 0.0f) ? px(5.0f) : 0.0f;
    const ImVec2 size = ImGui::CalcItemSize(sizeArg, ts.x + iconSide + iconGap + st.FramePadding.x * 2.0f + px(8.0f), t.rowHeight);
    ImRect bb;
    if (!place(size, id, &bb, st.FramePadding.y)) return false;
    bool hovered = false, held = false;
    scriptItemLabel(id, label);  // a script can click it by its label (ui/script_items.h)
    const bool pressed = ImGui::ButtonBehavior(bb, id, &hovered, &held);

    ImDrawList* dl = window->DrawList;
    Fade fade(dl);
    const bool down = held || latched;
    ImU32 face = t.c.raised;
    ImU32 text = t.c.text;
    if (primary) {
        face = hovered ? lighten(t.c.accent, 0.10f) : t.c.accent;
        text = t.c.accentText;
    } else if (latched) {
        // latched in and lit: pressed, a warm face and amber writing. Only the main action is a full amber button,
        // so that it stays the one thing that stands out.
        face = mix(t.c.raised, t.c.accent, hovered ? 0.26f : 0.18f);
        text = t.c.accentInk;
    } else if (hovered) {
        face = t.c.raisedHover;
        text = t.c.textBright;
    }
    drawSurface(dl, bb.Min, bb.Max, down ? Surface::Pressed : Surface::Raised, face, t.rounding);
    ImGui::RenderNavCursor(bb, id);

    const ImVec2 nudge = held ? ImVec2(0, 1) : ImVec2(0, 0);
    const float content = iconSide + iconGap + ts.x;
    float x = std::floor(bb.Min.x + (size.x - content) * 0.5f);
    if (icon != Icon::None) {
        drawIcon(dl, icon, ImVec2(x + iconSide * 0.5f, bb.GetCenter().y) + nudge, iconSide, text);
        x += iconSide + iconGap;
    }
    if (ts.x > 0.0f) {
        const ImVec2 a(x, bb.Min.y), b(x + ts.x + 1.0f, bb.Max.y);
        if (primary) drawTextIn(dl, a + nudge, b + nudge, text, label, ImVec2(0.0f, 0.5f), t.f.bold);
        else {
            drawTextIn(dl, a + nudge + ImVec2(0, 1), b + nudge + ImVec2(0, 1), t.c.textShade, label, ImVec2(0.0f, 0.5f));
            drawTextIn(dl, a + nudge, b + nudge, text, label, ImVec2(0.0f, 0.5f));
        }
    }
    return pressed;
}

}  // namespace

// --- hints --------------------------------------------------------------------------------------------------------

void hintsNewFrame() {
    std::memcpy(g_hint, g_hintNext, sizeof g_hint);
    g_hintNext[0] = 0;
}

void surfaceHint(const char* text) {
    if (text == nullptr || *text == 0) return;
    if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenBlockedByActiveItem) || ImGui::IsItemActive())
        std::snprintf(g_hintNext, sizeof g_hintNext, "%s", text);
}

void hint(const char* text) {
    if (text == nullptr || *text == 0) return;
    if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenBlockedByActiveItem) || ImGui::IsItemActive())
        std::snprintf(g_hintNext, sizeof g_hintNext, "%s", text);
    // The same sentence at the mouse after a moment, for those who do not look at the bottom of the window.
    // Not while the item is being dragged: knobs and displays show their value there.
    if (!ImGui::IsItemActive() && ImGui::IsItemHovered(ImGuiHoveredFlags_ForTooltip | ImGuiHoveredFlags_AllowWhenDisabled)) {
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(px(8.0f), px(5.0f)));
        if (ImGui::BeginTooltip()) {
            ImGui::PushTextWrapPos(px(360.0f));
            ImGui::TextUnformatted(text);
            ImGui::PopTextWrapPos();
            ImGui::EndTooltip();
        }
        ImGui::PopStyleVar();
    }
}

const char* currentHint() {
    return g_hint;
}

float toolRowHeight() {
    return theme().rowHeight + px(2.0f);
}

// --- buttons ------------------------------------------------------------------------------------------------------

bool button(const char* label, ImVec2 size) {
    return buttonEx(label, size, false, false, Icon::None);
}

bool primaryButton(const char* label, ImVec2 size) {
    return buttonEx(label, size, true, false, Icon::None);
}

bool toggleButton(const char* label, bool* on, ImVec2 size) {
    const bool pressed = buttonEx(label, size, false, *on, Icon::None);
    if (pressed) *on = !*on;
    return pressed;
}

bool iconTextButton(const char* label, Icon icon, ImVec2 size) {
    return buttonEx(label, size, false, false, icon);
}

bool iconButton(const char* strId, Icon icon, bool on, ImU32 onColor, float sideAt100) {
    ImGuiWindow* window = ImGui::GetCurrentWindow();
    if (window->SkipItems) return false;
    const Theme& t = theme();
    const ImGuiID id = window->GetID(strId);
    const float side = sideAt100 > 0.0f ? px(sideAt100) : t.rowHeight + px(2.0f);
    ImRect bb;
    if (!place(ImVec2(side, side), id, &bb, ImGui::GetStyle().FramePadding.y)) return false;
    bool hovered = false, held = false;
    scriptItemLabel(id, strId);  // a script can click it by its label (ui/script_items.h)
    const bool pressed = ImGui::ButtonBehavior(bb, id, &hovered, &held);
    ImDrawList* dl = window->DrawList;
    Fade fade(dl);
    if (onColor == 0) onColor = t.c.accent;
    const ImU32 face = on ? mix(t.c.raised, onColor, hovered ? 0.26f : 0.18f) : (hovered ? t.c.raisedHover : t.c.raised);
    drawSurface(dl, bb.Min, bb.Max, (held || on) ? Surface::Pressed : Surface::Raised, face, t.rounding);
    ImGui::RenderNavCursor(bb, id);
    const ImU32 ink = on ? (onColor == t.c.accent ? t.c.accentInk : onColor) : (hovered ? t.c.textBright : t.c.text);
    const ImVec2 c = bb.GetCenter() + (held ? ImVec2(0, 1) : ImVec2(0, 0));
    const float iconSize = px(16.0f);
    drawIcon(dl, icon, c + ImVec2(0, 1), iconSize, t.c.textShade);
    drawIcon(dl, icon, c, iconSize, ink);
    return pressed;
}

// --- lamps and displays -------------------------------------------------------------------------------------------

void lamp(const char* strId, ImU32 color, float level) {
    ImGuiWindow* window = ImGui::GetCurrentWindow();
    if (window->SkipItems) return;
    const Theme& t = theme();
    const float r = px(4.5f);
    ImRect bb;
    if (!place(ImVec2(r * 2.0f + px(6.0f), t.rowHeight), window->GetID(strId), &bb, ImGui::GetStyle().FramePadding.y)) return;
    Fade fade(window->DrawList);
    drawLamp(window->DrawList, bb.GetCenter(), r, color, level);
}

bool lampToggle(const char* strId, bool* on, ImU32 color) {
    ImGuiWindow* window = ImGui::GetCurrentWindow();
    if (window->SkipItems) return false;
    const Theme& t = theme();
    const ImGuiID id = window->GetID(strId);
    const float r = px(4.5f);
    ImRect bb;
    if (!place(ImVec2(r * 2.0f + px(8.0f), t.rowHeight), id, &bb, ImGui::GetStyle().FramePadding.y)) return false;
    bool hovered = false, held = false;
    scriptItemLabel(id, strId);  // a script can click it by its label (ui/script_items.h)
    const bool pressed = ImGui::ButtonBehavior(bb, id, &hovered, &held);
    if (pressed) *on = !*on;
    Fade fade(window->DrawList);
    ImGui::RenderNavCursor(bb, id);
    drawLamp(window->DrawList, bb.GetCenter(), r, color, *on ? 1.0f : (hovered ? 0.25f : 0.0f));
    return pressed;
}

static float lcdCaptionWidth(const char* caption) {
    if (caption == nullptr || *caption == 0) return 0.0f;
    ImGui::PushFont(nullptr, theme().f.smallSize * 0.86f);
    const float w = ImGui::CalcTextSize(caption).x + px(7.0f);
    ImGui::PopFont();
    return w;
}

static void lcdFrame(ImDrawList* dl, const ImRect& bb, const char* text, bool hot, const char* caption = nullptr, ImU32 textColor = 0) {
    const Theme& t = theme();
    drawSurface(dl, bb.Min, bb.Max, Surface::Inset, hot ? lighten(t.c.lcdBack, 0.04f) : t.c.lcdBack, t.rounding);
    if (caption != nullptr && *caption != 0) {
        // what the number is, printed small on the glass as on a hardware display
        ImGui::PushFont(nullptr, t.f.smallSize * 0.86f);
        drawTextIn(dl, bb.Min + ImVec2(px(6.0f), 0), bb.Max - ImVec2(px(4.0f), 1.0f), mix(t.c.lcdBack, t.c.lcdText, 0.55f), caption, ImVec2(0.0f, 0.5f));
        ImGui::PopFont();
    }
    ImGui::PushFont(t.f.lcd, t.f.lcdSize);
    drawTextIn(dl, bb.Min + ImVec2(px(6.0f), 0), bb.Max - ImVec2(px(6.0f), 1.0f), textColor != 0 ? textColor : t.c.lcdText, text, ImVec2(1.0f, 0.5f));
    ImGui::PopFont();
}

static float lcdHeight() {
    return theme().rowHeight + px(2.0f);  // as high as a tool button, so that a toolbar's row has one height
}

static ImVec2 lcdSize(const char* text, float widthAt100, const char* caption = nullptr) {
    const Theme& t = theme();
    float w = px(widthAt100) + lcdCaptionWidth(caption);
    if (widthAt100 <= 0.0f) {
        ImGui::PushFont(t.f.lcd, t.f.lcdSize);
        w = ImGui::CalcTextSize(text).x + px(14.0f) + lcdCaptionWidth(caption);
        ImGui::PopFont();
    }
    return ImVec2(w, lcdHeight());
}

void lcd(const char* strId, const char* text, float widthAt100, const char* caption, ImU32 textColor) {
    ImGuiWindow* window = ImGui::GetCurrentWindow();
    if (window->SkipItems) return;
    ImRect bb;
    if (!place(lcdSize(text, widthAt100, caption), window->GetID(strId), &bb, ImGui::GetStyle().FramePadding.y + px(2.0f))) return;
    Fade fade(window->DrawList);
    lcdFrame(window->DrawList, bb, text, false, caption, textColor);
}

bool lcdDrag(const char* strId, float* value, float vmin, float vmax, float perPixel, const char* format, float widthAt100, const char* caption) {
    ImGuiWindow* window = ImGui::GetCurrentWindow();
    if (window->SkipItems) return false;
    const ImGuiID id = window->GetID(strId);
    char text[48];
    std::snprintf(text, sizeof text, format, *value);
    ImRect bb;
    if (!place(lcdSize(text, widthAt100, caption), id, &bb, ImGui::GetStyle().FramePadding.y + px(2.0f))) return false;
    bool hovered = false, held = false;
    scriptItemLabel(id, strId);  // a script can click it by its label (ui/script_items.h)
    ImGui::ButtonBehavior(bb, id, &hovered, &held);
    bool changed = false;
    if (held) {
        const float dy = ImGui::GetIO().MouseDelta.y;
        if (dy != 0.0f) {
            float v = *value - dy * perPixel * (ImGui::GetIO().KeyShift ? 0.1f : 1.0f);
            v = v < vmin ? vmin : (v > vmax ? vmax : v);
            if (v != *value) { *value = v; changed = true; }
        }
        ImGui::SetMouseCursor(ImGuiMouseCursor_ResizeNS);
    } else if (hovered) {
        ImGui::SetMouseCursor(ImGuiMouseCursor_ResizeNS);
        const float wheel = ImGui::GetIO().MouseWheel;
        ImGui::SetItemKeyOwner(ImGuiKey_MouseWheelY);
        if (wheel != 0.0f) {
            float v = *value + wheel * perPixel * 4.0f;
            v = v < vmin ? vmin : (v > vmax ? vmax : v);
            if (v != *value) { *value = v; changed = true; }
        }
    }
    std::snprintf(text, sizeof text, format, *value);
    Fade fade(window->DrawList);
    lcdFrame(window->DrawList, bb, text, hovered || held, caption);
    ImGui::RenderNavCursor(bb, id);
    return changed;
}

// --- continuous controls ------------------------------------------------------------------------------------------

bool knob(const char* strId, float* value, float vmin, float vmax, float vdefault, const KnobOptions& opt) {
    ImGuiWindow* window = ImGui::GetCurrentWindow();
    if (window->SkipItems) return false;
    const Theme& t = theme();
    const ImGuiID id = window->GetID(strId);
    const float d = px(opt.diameterAt100);
    ImRect bb;
    if (!place(ImVec2(d, d), id, &bb)) return false;
    bool hovered = false, held = false;
    scriptItemLabel(id, strId);  // a script can click it by its label (ui/script_items.h)
    ImGui::ButtonBehavior(bb, id, &hovered, &held);
    const float range = vmax - vmin;
    bool changed = false;
    if (hovered && ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left)) {
        if (*value != vdefault) { *value = vdefault; changed = true; }
        ImGui::ClearActiveID();
    } else if (held) {
        const ImGuiIO& io = ImGui::GetIO();
        if (io.MouseDelta.y != 0.0f) {
            const float travel = px(150.0f) * (io.KeyShift ? 8.0f : 1.0f);  // pixels for the whole range
            float v = *value - io.MouseDelta.y * range / travel;
            v = v < vmin ? vmin : (v > vmax ? vmax : v);
            if (v != *value) { *value = v; changed = true; }
        }
    } else if (hovered) {
        ImGui::SetItemKeyOwner(ImGuiKey_MouseWheelY);
        const float wheel = ImGui::GetIO().MouseWheel;
        if (wheel != 0.0f) {
            float v = *value + wheel * range * (ImGui::GetIO().KeyShift ? 0.002f : 0.02f);
            v = v < vmin ? vmin : (v > vmax ? vmax : v);
            if (v != *value) { *value = v; changed = true; }
        }
    }

    ImDrawList* dl = window->DrawList;
    Fade fade(dl);
    const ImVec2 c = bb.GetCenter();
    const float r = d * 0.5f;
    const float a0 = kPi * 0.75f, a1 = kPi * 2.25f;  // from lower left, over the top, to lower right
    const float k = range != 0.0f ? clamp01((*value - vmin) / range) : 0.0f;
    const float av = a0 + (a1 - a0) * k;
    const ImU32 color = opt.color != 0 ? opt.color : t.c.accent;
    const float ring = px(2.0f) < 2.0f ? 2.0f : px(2.0f);
    const float ringR = r - ring * 0.5f - 0.5f;
    // the scale ring and the part of it that is lit
    dl->PathArcTo(c, ringR, a0, a1, 0);
    dl->PathStroke(t.c.outline, ring + 1.0f);
    dl->PathArcTo(c, ringR, a0, a1, 0);
    dl->PathStroke(mix(t.c.inset, t.c.panel, 0.4f), ring - 0.5f);
    const float from = opt.bipolar ? kPi * 1.5f : a0;
    if (std::fabs(av - from) > 0.01f) {
        dl->PathArcTo(c, ringR, from < av ? from : av, from < av ? av : from, 0);
        dl->PathStroke(color, ring - 0.5f);
    }
    // the cap
    const float capR = r - ring - px(2.5f);
    dl->AddCircleFilled(c + ImVec2(0, px(1.0f)), capR + 1.0f, withAlpha(IM_COL32_BLACK, 0.35f), 0);
    dl->AddCircleFilled(c, capR + 1.0f, t.c.outline, 0);
    const ImU32 face = (hovered || held) ? t.c.raisedHover : t.c.raised;
    {
        const int v0 = dl->VtxBuffer.Size;
        dl->AddCircleFilled(c, capR, IM_COL32_WHITE, 0);
        ImGui::ShadeVertsLinearColorGradientKeepAlpha(dl, v0, dl->VtxBuffer.Size, ImVec2(c.x, c.y - capR), ImVec2(c.x, c.y + capR),
                                                      lighten(face, 0.16f), darken(face, 0.14f));
    }
    dl->PathArcTo(c, capR - 0.5f, kPi * 1.15f, kPi * 1.85f, 0);
    dl->PathStroke(withAlpha(IM_COL32_WHITE, 0.22f), 1.0f);
    // the pointer
    const ImVec2 dir(std::cos(av), std::sin(av));
    dl->AddLine(c + dir * (capR * 0.30f), c + dir * (capR - px(1.5f)), t.c.textBright, px(1.6f) < 1.5f ? 1.5f : px(1.6f));
    ImGui::RenderNavCursor(bb, id);

    if (held || hovered) {
        char text[48];
        std::snprintf(text, sizeof text, opt.format, *value);
        if (held) ImGui::SetTooltip("%s", text);
        else ImGui::SetItemTooltip("%s", text);
    }
    return changed;
}

bool fader(const char* strId, float* value, float vmin, float vmax, float vdefault, ImVec2 sizeAt100, bool vertical) {
    ImGuiWindow* window = ImGui::GetCurrentWindow();
    if (window->SkipItems) return false;
    const Theme& t = theme();
    const ImGuiID id = window->GetID(strId);
    const ImVec2 size(px(sizeAt100.x), px(sizeAt100.y));
    ImRect bb;
    if (!place(size, id, &bb)) return false;
    bool hovered = false, held = false;
    scriptItemLabel(id, strId);  // a script can click it by its label (ui/script_items.h)
    ImGui::ButtonBehavior(bb, id, &hovered, &held);
    const float range = vmax - vmin;
    const float capLen = px(vertical ? 18.0f : 10.0f);
    const float capAcross = vertical ? size.x : size.y;
    const float travel = (vertical ? size.y : size.x) - capLen;
    bool changed = false;
    if (hovered && ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left)) {
        if (*value != vdefault) { *value = vdefault; changed = true; }
        ImGui::ClearActiveID();
    } else if (held && travel > 0.0f) {
        const ImVec2 m = ImGui::GetIO().MousePos;
        float k = vertical ? 1.0f - (m.y - bb.Min.y - capLen * 0.5f) / travel : (m.x - bb.Min.x - capLen * 0.5f) / travel;
        const float v = vmin + clamp01(k) * range;
        if (v != *value) { *value = v; changed = true; }
    }
    ImDrawList* dl = window->DrawList;
    Fade fade(dl);
    const float k = range != 0.0f ? clamp01((*value - vmin) / range) : 0.0f;
    const float groove = px(4.0f);
    if (vertical) {
        const float cx = std::floor(bb.GetCenter().x);
        drawSurface(dl, ImVec2(cx - groove * 0.5f, bb.Min.y + capLen * 0.5f - px(2.0f)), ImVec2(cx + groove * 0.5f, bb.Max.y - capLen * 0.5f + px(2.0f)), Surface::Inset, t.c.inset, px(2.0f));
        const float y = std::floor(bb.Min.y + (1.0f - k) * travel);
        const ImVec2 a(bb.Min.x + px(1.0f), y), b(bb.Min.x + capAcross - px(1.0f), y + capLen);
        drawShadow(dl, a, b, px(2.0f), px(3.0f), 0.5f);
        drawSurface(dl, a, b, Surface::Raised, (hovered || held) ? t.c.raisedHover : lighten(t.c.raised, 0.06f), px(2.0f));
        dl->AddRectFilled(ImVec2(a.x + px(2.0f), std::floor((a.y + b.y) * 0.5f)), ImVec2(b.x - px(2.0f), std::floor((a.y + b.y) * 0.5f) + 1.0f), t.c.accent);
    } else {
        const float cy = std::floor(bb.GetCenter().y);
        drawSurface(dl, ImVec2(bb.Min.x + capLen * 0.5f - px(2.0f), cy - groove * 0.5f), ImVec2(bb.Max.x - capLen * 0.5f + px(2.0f), cy + groove * 0.5f), Surface::Inset, t.c.inset, px(2.0f));
        const float x = std::floor(bb.Min.x + k * travel);
        const ImVec2 a(x, bb.Min.y + px(1.0f)), b(x + capLen, bb.Min.y + capAcross - px(1.0f));
        drawShadow(dl, a, b, px(2.0f), px(3.0f), 0.5f);
        drawSurface(dl, a, b, Surface::Raised, (hovered || held) ? t.c.raisedHover : lighten(t.c.raised, 0.06f), px(2.0f));
        dl->AddRectFilled(ImVec2(std::floor((a.x + b.x) * 0.5f), a.y + px(2.0f)), ImVec2(std::floor((a.x + b.x) * 0.5f) + 1.0f, b.y - px(2.0f)), t.c.accent);
    }
    ImGui::RenderNavCursor(bb, id);
    return changed;
}

void meter(const char* strId, float left, float right, bool clipLeft, bool clipRight, ImVec2 sizeAt100) {
    ImGuiWindow* window = ImGui::GetCurrentWindow();
    if (window->SkipItems) return;
    const Theme& t = theme();
    const ImVec2 size(px(sizeAt100.x), px(sizeAt100.y));
    ImRect bb;
    if (!place(size, window->GetID(strId), &bb)) return;
    ImDrawList* dl = window->DrawList;
    Fade fade(dl);
    drawSurface(dl, bb.Min, bb.Max, Surface::Inset, t.c.lcdBack, px(2.0f));
    const bool horizontal = size.x > size.y;
    const float pad = px(2.0f);
    const float seg = px(2.0f), gap = 1.0f;
    const float levels[2] = {clamp01(left), clamp01(right)};
    const bool clips[2] = {clipLeft, clipRight};
    for (int ch = 0; ch < 2; ch++) {
        if (horizontal) {
            const float h = std::floor((size.y - pad * 2.0f - 1.0f) * 0.5f);
            const float y0 = bb.Min.y + pad + ch * (h + 1.0f);
            const float x0 = bb.Min.x + pad, x1 = bb.Max.x - pad - px(5.0f);
            const int n = (int)((x1 - x0) / (seg + gap));
            for (int i = 0; i < n; i++) {
                const float k = (float)(i + 1) / (float)n;
                const ImU32 on = k > 0.92f ? t.c.bad : (k > 0.75f ? t.c.warn : t.c.good);
                const bool lit = k <= levels[ch] + 0.0001f;
                const float x = x0 + i * (seg + gap);
                dl->AddRectFilled(ImVec2(x, y0), ImVec2(x + seg, y0 + h), lit ? on : mix(t.c.lcdBack, on, 0.20f));
            }
            dl->AddRectFilled(ImVec2(x1 + px(1.0f), y0), ImVec2(bb.Max.x - pad, y0 + h), clips[ch] ? t.c.bad : mix(t.c.lcdBack, t.c.bad, 0.25f));
        } else {
            const float w = std::floor((size.x - pad * 2.0f - 1.0f) * 0.5f);
            const float x0 = bb.Min.x + pad + ch * (w + 1.0f);
            const float y1 = bb.Max.y - pad, y0 = bb.Min.y + pad + px(5.0f);
            const int n = (int)((y1 - y0) / (seg + gap));
            for (int i = 0; i < n; i++) {
                const float k = (float)(i + 1) / (float)n;
                const ImU32 on = k > 0.92f ? t.c.bad : (k > 0.75f ? t.c.warn : t.c.good);
                const bool lit = k <= levels[ch] + 0.0001f;
                const float y = y1 - (i + 1) * (seg + gap) + gap;
                dl->AddRectFilled(ImVec2(x0, y), ImVec2(x0 + w, y + seg), lit ? on : mix(t.c.lcdBack, on, 0.20f));
            }
            dl->AddRectFilled(ImVec2(x0, bb.Min.y + pad), ImVec2(x0 + w, y0 - px(1.0f)), clips[ch] ? t.c.bad : mix(t.c.lcdBack, t.c.bad, 0.25f));
        }
    }
}

// --- windows ------------------------------------------------------------------------------------------------------

bool beginWindow(const char* name, bool* open, ImGuiWindowFlags flags) {
    // a docked window is closed by its tab; the node's own close and menu buttons would only repeat that
    static ImGuiWindowClass windowClass;
    windowClass.DockNodeFlagsOverrideSet = ImGuiDockNodeFlags_NoCloseButton | ImGuiDockNodeFlags_NoWindowMenuButton;
    ImGui::SetNextWindowClass(&windowClass);
    const bool visible = ImGui::Begin(name, open, flags);
    ImGuiWindow* window = ImGui::GetCurrentWindow();
    if (!window->DockIsActive && !(flags & ImGuiWindowFlags_NoTitleBar) && !window->Collapsed) {
        // light from above on the title bar, and the line that parts it from the body
        const ImRect bar = window->TitleBarRect();
        ImDrawList* dl = window->DrawList;
        dl->PushClipRect(window->Pos, window->Pos + window->Size, false);
        const float r = window->WindowRounding;
        dl->AddRectFilledMultiColor(ImVec2(bar.Min.x + r, bar.Min.y + 1.0f), ImVec2(bar.Max.x - r, bar.Max.y),
                                    withAlpha(IM_COL32_WHITE, 0.07f), withAlpha(IM_COL32_WHITE, 0.07f),
                                    withAlpha(IM_COL32_BLACK, 0.10f), withAlpha(IM_COL32_BLACK, 0.10f));
        dl->AddRectFilled(ImVec2(bar.Min.x + r, bar.Min.y + 1.0f), ImVec2(bar.Max.x - r, bar.Min.y + 2.0f), withAlpha(IM_COL32_WHITE, 0.10f));
        drawEtchedH(dl, bar.Min.x + 1.0f, bar.Max.x - 1.0f, bar.Max.y - 1.0f);
        dl->PopClipRect();
    }
    return visible;
}

bool actionRow(const char* strId, Icon icon, const char* title, const char* description, float widthAt100) {
    ImGuiWindow* window = ImGui::GetCurrentWindow();
    if (window->SkipItems) return false;
    const Theme& t = theme();
    const ImGuiID id = window->GetID(strId);
    const float width = widthAt100 > 0.0f ? px(widthAt100) : ImGui::GetContentRegionAvail().x;
    // the description wraps when the row is narrow (a large interface size beside the browser) and the row grows
    const float textLeft = px(9.0f) + px(34.0f) + px(11.0f);
    const float wrapW = std::max(px(60.0f), width - textLeft - px(8.0f));
    ImGui::PushFont(t.f.bold, 0.0f);
    const float titleH = ImGui::GetFontSize();
    ImGui::PopFont();
    const float descH = ImGui::CalcTextSize(description, nullptr, false, wrapW).y;
    const float height = std::max(px(52.0f), std::floor(px(8.0f) + titleH + px(3.0f) + descH + px(8.0f)));
    ImRect bb;
    if (!place(ImVec2(width, height), id, &bb)) return false;
    bool hovered = false, held = false;
    scriptItemLabel(id, title);  // a script can click it by its label (ui/script_items.h)
    const bool pressed = ImGui::ButtonBehavior(bb, id, &hovered, &held);
    ImDrawList* dl = window->DrawList;
    Fade fade(dl);
    const ImU32 face = hovered ? t.c.raisedHover : mix(t.c.panel, t.c.raised, 0.6f);
    drawSurface(dl, bb.Min, bb.Max, held ? Surface::Pressed : Surface::Raised, face, px(4.0f));
    ImGui::RenderNavCursor(bb, id);
    const ImVec2 nudge = held ? ImVec2(0, 1) : ImVec2(0, 0);
    // the picture sits in a small well of its own
    const float well = px(34.0f);
    const ImVec2 wa(bb.Min.x + px(9.0f), std::floor(bb.GetCenter().y - well * 0.5f));
    drawSurface(dl, wa + nudge, wa + ImVec2(well, well) + nudge, Surface::Inset, t.c.inset, px(4.0f));
    drawIcon(dl, icon, wa + ImVec2(well, well) * 0.5f + nudge, px(18.0f), hovered ? t.c.accent : t.c.textDim);
    const float tx = wa.x + well + px(11.0f);
    ImGui::PushFont(t.f.bold, 0.0f);
    const float lineH = ImGui::GetFontSize();
    dl->AddText(ImVec2(tx, bb.Min.y + px(8.0f)) + nudge, hovered ? t.c.textBright : t.c.text, title);
    ImGui::PopFont();
    dl->AddText(ImGui::GetFont(), ImGui::GetFontSize(), ImVec2(tx, bb.Min.y + px(8.0f) + lineH + px(3.0f)) + nudge, t.c.textDim, description, nullptr, wrapW);
    return pressed;
}

// --- structure ----------------------------------------------------------------------------------------------------

void section(const char* caption) {
    ImGuiWindow* window = ImGui::GetCurrentWindow();
    if (window->SkipItems) return;
    const Theme& t = theme();
    ImGui::Dummy(ImVec2(0, px(2.0f)));
    ImGui::PushFont(t.f.bold, 0.0f);
    const ImVec2 ts = ImGui::CalcTextSize(caption, nullptr, true);
    const ImVec2 pos = window->DC.CursorPos;
    const float right = window->WorkRect.Max.x;
    const ImRect bb(pos, ImVec2(right, pos.y + ts.y));
    ImGui::ItemSize(bb.GetSize());
    if (ImGui::ItemAdd(bb, 0)) {
        Fade fade(window->DrawList);
        window->DrawList->AddText(pos, t.c.textDim, caption, ImGui::FindRenderedTextEnd(caption));
        const float y = std::floor(pos.y + ts.y * 0.5f);
        if (pos.x + ts.x + px(8.0f) < right) drawEtchedH(window->DrawList, pos.x + ts.x + px(8.0f), right, y);
    }
    ImGui::PopFont();
    ImGui::Dummy(ImVec2(0, px(1.0f)));
}

void label(const char* text) {
    ImGui::PushStyleColor(ImGuiCol_Text, theme().c.textDim);
    ImGui::TextUnformatted(text);
    ImGui::PopStyleColor();
}

void toolbarDivider() {
    ImGuiWindow* window = ImGui::GetCurrentWindow();
    if (window->SkipItems) return;
    const Theme& t = theme();
    const ImVec2 pos = window->DC.CursorPos;
    const ImVec2 size(px(9.0f), t.rowHeight + px(2.0f));
    ImGui::ItemSize(size);
    Fade fade(window->DrawList);
    drawEtchedV(window->DrawList, std::floor(pos.x + size.x * 0.5f) - 1.0f, pos.y + px(1.0f), pos.y + size.y - px(1.0f));
}

bool stepButton(const char* strId, bool* on, int index, ImVec2 sizeAt100, ImU32 color) {
    ImGuiWindow* window = ImGui::GetCurrentWindow();
    if (window->SkipItems) return false;
    const Theme& t = theme();
    const ImGuiID id = window->GetID(strId);
    ImRect bb;
    if (!place(ImVec2(px(sizeAt100.x), px(sizeAt100.y)), id, &bb)) return false;
    bool hovered = false, held = false;
    scriptItemLabel(id, strId);  // a script can click it by its label (ui/script_items.h)
    const bool pressed = ImGui::ButtonBehavior(bb, id, &hovered, &held, ImGuiButtonFlags_PressedOnClick);
    if (pressed) *on = !*on;
    const bool oddGroup = ((index / 4) & 1) != 0;
    ImU32 face = oddGroup ? mix(t.c.raised, t.c.bad, 0.16f) : t.c.raised;
    if (hovered) face = lighten(face, 0.08f);
    ImDrawList* dl = window->DrawList;
    Fade fade(dl);
    if (*on) {
        drawSurface(dl, bb.Min, bb.Max, Surface::Raised, mix(color, IM_COL32_WHITE, 0.12f), px(2.0f));
        dl->AddRectFilled(bb.Min + ImVec2(px(3.0f), px(3.0f)), ImVec2(bb.Max.x - px(3.0f), bb.Min.y + px(5.0f)), withAlpha(IM_COL32_WHITE, 0.35f), 1.0f);
    } else {
        drawSurface(dl, bb.Min, bb.Max, Surface::Raised, face, px(2.0f));
        dl->AddRectFilled(bb.Min + ImVec2(px(3.0f), px(3.0f)), ImVec2(bb.Max.x - px(3.0f), bb.Min.y + px(5.0f)), withAlpha(IM_COL32_BLACK, 0.25f), 1.0f);
    }
    return pressed;
}

// --- empty views --------------------------------------------------------------------------------------------------

namespace {

// Lines of an empty view are kept to a readable width in a wide window.
float emptyWrapX() {
    return ImGui::GetCursorPosX() + std::min(ImGui::GetContentRegionAvail().x, px(560.0f));
}

}  // namespace

void emptySay(const char* sentence) {
    ImGui::PushFont(theme().f.bold, 0.0f);
    ImGui::PushTextWrapPos(emptyWrapX());
    ImGui::TextUnformatted(sentence);
    ImGui::PopTextWrapPos();
    ImGui::PopFont();
    ImGui::Dummy(ImVec2(0, px(4.0f)));
}

void emptyAbout(const char* text) {
    ImGui::Dummy(ImVec2(0, px(6.0f)));
    ImGui::PushStyleColor(ImGuiCol_Text, theme().c.textDim);
    ImGui::PushTextWrapPos(emptyWrapX());
    ImGui::TextUnformatted(text);
    ImGui::PopTextWrapPos();
    ImGui::PopStyleColor();
}

// --- dialogs ------------------------------------------------------------------------------------------------------

namespace {

bool dialogHasKeys() {
    const ImGuiContext& g = *ImGui::GetCurrentContext();
    if (g.ActiveId != 0 || g.ActiveIdPreviousFrame != 0) return false;
    // a popup opened from the dialog (a chooser's list, a menu) is not part of it here: Escape closes that first
    return ImGui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows | ImGuiFocusedFlags_NoPopupHierarchy);
}

}  // namespace

bool dialogEnter() {
    if (!dialogHasKeys()) return false;
    const ImGuiContext& g = *ImGui::GetCurrentContext();
    if (g.NavCursorVisible && g.NavId != 0) return false;  // Dear ImGui presses the control under the keyboard cursor
    return ImGui::IsKeyPressed(ImGuiKey_Enter, false) || ImGui::IsKeyPressed(ImGuiKey_KeypadEnter, false);
}

ImVec2 dialogRoom() {
    const ImGuiViewport* vp = ImGui::GetMainViewport();
    return ImVec2(vp->Size.x - px(12.0f), vp->Size.y - px(12.0f));
}

bool dialogEscape() {
    return dialogHasKeys() && ImGui::IsKeyPressed(ImGuiKey_Escape, false);
}

}  // namespace edifon::ui
