#include "app/windows/voice/voice_ui.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>

#include "app/tr.h"
#include "app/windows/voice/voice_model.h"
#include "core/model/edit.h"
#include "imgui_internal.h"
#include "ui/draw.h"
#include "ui/theme.h"
#include "ui/widgets.h"

namespace edifon::app::voiceui {

using namespace edifon::ui;
using core::VoiceParam;

namespace {

// --- panels -------------------------------------------------------------------------------------------------------

struct Panel {
    bool open = false;
    ImVec2 start;
    float width = 0;
    float left = 0, right = 0;  // the inner edges, for laying out cells
};
Panel g_panel;

// Panels side by side: Dear ImGui keeps the height of the last one only, so a row remembers its lowest edge.
struct PanelRow {
    float x = 0, bottom = 0;
};
PanelRow g_row;

void beginRow() {
    g_row.x = ImGui::GetCursorScreenPos().x;
    g_row.bottom = ImGui::GetCursorScreenPos().y;
}

void endRow(float gap) {
    ImGui::SetCursorScreenPos(ImVec2(g_row.x, g_row.bottom + gap));
    ImGui::Dummy(ImVec2(0, 0));
}

float padding() {
    return px(8.0f);
}

// A cell of a flowing row inside a panel: on the same line as the last cell when it fits, else on the next.
bool g_firstCell = true;
void flowCell(float width) {
    if (!g_firstCell && g_panel.open) {
        ImGui::SameLine(0, px(4.0f));
        if (ImGui::GetCursorScreenPos().x + width > g_panel.right + 0.5f) ImGui::NewLine();
    }
    g_firstCell = false;
}

// --- knob drags -----------------------------------------------------------------------------------------------------

// A knob or display being dragged: the song holds whole numbers, so the fractional position is kept here while the
// mouse moves.
struct Drag {
    ImGuiID id = 0;
    float value = 0.0f;
    int start = 0;
};
Drag g_drag;

// Setting a value from a knob or display: a drag is one gesture, a click, a double click or a wheel step an edit.
void dragEdit(VoiceCtx& c, const core::VoiceParamInfo& info, int op, ImGuiID id, float v, bool changed) {
    const int current = core::voiceParam(c.voice, info.id, op);
    if (ImGui::IsItemActivated()) {
        g_drag.id = id;
        g_drag.start = current;
        c.app->doc.beginGesture(changeLabel(info).c_str());
    }
    const bool active = ImGui::IsItemActive() && g_drag.id == id;
    if (active) g_drag.value = v;
    int target = clampInt((int)std::floor(v + 0.5f), info.minimum, info.maximum);
    // a wheel step on a knob of a small range moves less than one unit: make it one unit
    if (changed && !active && target == current) {
        const float d = v - (float)current;
        target = clampInt(current + (d > 0.0f ? 1 : (d < 0.0f ? -1 : 0)), info.minimum, info.maximum);
    }
    if (changed && target != current) {
        const int vi = c.voiceIndex;
        const VoiceParam pid = info.id;
        auto set = [vi, pid, target, op](core::Song& s) { core::setVoiceParam(&core::editVoice(s, vi), pid, target, op); };
        if (active && c.app->doc.inGesture()) c.app->doc.gestureEdit(set);
        else c.app->doc.edit(changeLabel(info).c_str(), set);
        c.voice = *c.app->doc.song().voices[(std::size_t)vi];
    }
    if (ImGui::IsItemDeactivated() && g_drag.id == id) {
        g_drag.id = 0;
        if (c.app->doc.inGesture()) {
            if (core::voiceParam(*c.app->doc.song().voices[(std::size_t)c.voiceIndex], info.id, op) == g_drag.start) c.app->doc.cancelGesture();
            else c.app->doc.endGesture();
        }
    }
}

std::string hintOf(const core::VoiceParamInfo& info) {
    std::string s = TR(info.name);
    s += " (";
    s += info.key;
    s += "): ";
    s += TR(info.meaning);
    return s;
}

// --- the envelope -------------------------------------------------------------------------------------------------

struct EnvIds {
    VoiceParam ar, dr, sr, rr, sl, tl;
};

EnvIds envIds(bool wave) {
    if (wave) return {VoiceParam::WaveAr, VoiceParam::WaveDr, VoiceParam::WaveSr, VoiceParam::WaveRr, VoiceParam::WaveSl, VoiceParam::WaveTl};
    return {VoiceParam::Ar, VoiceParam::Dr, VoiceParam::Sr, VoiceParam::Rr, VoiceParam::Sl, VoiceParam::Tl};
}

EnvParams envOf(const VoiceCtx& c, int op, bool wave) {
    const EnvIds ids = envIds(wave);
    EnvParams e;
    e.ar = core::voiceParam(c.voice, ids.ar, op);
    e.dr = core::voiceParam(c.voice, ids.dr, op);
    e.rr = core::voiceParam(c.voice, ids.rr, op);
    e.sl = core::voiceParam(c.voice, ids.sl, op);
    e.tl = core::voiceParam(c.voice, ids.tl, op);
    e.hasSr = c.has(ids.sr);
    e.sr = e.hasSr ? core::voiceParam(c.voice, ids.sr, op) : 0;
    e.egt = c.has(VoiceParam::Egt) ? core::voiceParam(c.voice, VoiceParam::Egt, op) != 0 : true;
    return e;
}

struct EnvDrag {
    bool active = false;
    int voice = -1, op = 0;
    bool wave = false;
    int handle = 0;
    EnvParams start;
};
EnvDrag g_env;

void applyEnv(VoiceCtx& c, int op, bool wave, const EnvParams& e, bool gesture, const char* label) {
    const EnvIds ids = envIds(wave);
    const bool hasSr = c.has(ids.sr);
    const int vi = c.voiceIndex;
    auto set = [=](core::Song& s) {
        core::Voice& v = core::editVoice(s, vi);
        core::setVoiceParam(&v, ids.ar, e.ar, op);
        core::setVoiceParam(&v, ids.dr, e.dr, op);
        core::setVoiceParam(&v, ids.rr, e.rr, op);
        core::setVoiceParam(&v, ids.sl, e.sl, op);
        core::setVoiceParam(&v, ids.tl, e.tl, op);
        if (hasSr) core::setVoiceParam(&v, ids.sr, e.sr, op);
    };
    if (gesture) c.app->doc.gestureEdit(set);
    else c.app->doc.edit(label, set);
    c.voice = *c.app->doc.song().voices[(std::size_t)vi];
}

bool sameEnv(const EnvParams& a, const EnvParams& b) {
    return a.ar == b.ar && a.dr == b.dr && a.sr == b.sr && a.rr == b.rr && a.sl == b.sl && a.tl == b.tl;
}

// --- wave pictures ------------------------------------------------------------------------------------------------

const char* const kWaveNames[32] = {
    "Sine", "Half sine", "Rectified sine", "Quarter sine pulses", "Double-speed sine", "Rectified double-speed sine",
    "Square", "Derived square", "Sine with flattened peaks", "Half of the flattened sine", "Rectified flattened sine",
    "Quarter pulses of the flattened sine", "Double-speed flattened sine", "Rectified double-speed flattened sine",
    "Positive half square", "User wave 15", "Triangle", "Half triangle", "Rectified triangle", "Quarter triangle pulses",
    "Double-speed triangle", "Rectified double-speed triangle", "Two square pulses", "User wave 23", "Sawtooth",
    "Half sawtooth", "Rectified sawtooth", "Quarter sawtooth pulses", "Double-speed sawtooth",
    "Rectified double-speed sawtooth", "One square pulse", "User wave 31",
};

void drawWave(ImDrawList* dl, ImVec2 a, ImVec2 b, int ws, ImU32 color) {
    bool user = false;
    waveShape(ws, 0.3f, &user);
    if (user) {
        drawTextIn(dl, a, b, color, "U", ImVec2(0.5f, 0.5f));
        return;
    }
    const int n = 24;
    ImVec2 pts[n + 1];
    const float midY = (a.y + b.y) * 0.5f;
    const float amp = (b.y - a.y) * 0.5f - 1.0f;
    for (int i = 0; i <= n; i++) {
        const float p = (float)i / n;
        pts[i] = ImVec2(a.x + p * (b.x - a.x), midY - waveShape(ws, p) * amp);
    }
    dl->AddPolyline(pts, n + 1, color, 1.0f, 0);
}

}  // namespace

const core::VoiceParamInfo* VoiceCtx::find(core::VoiceParam id) const {
    for (const core::VoiceParamInfo& p : params)
        if (p.id == id) return &p;
    return nullptr;
}

std::string changeLabel(const core::VoiceParamInfo& info) {
    std::string name = info.name;
    if (!name.empty() && name[0] >= 'A' && name[0] <= 'Z' && !(name.size() > 1 && name[1] >= 'A' && name[1] <= 'Z')) name[0] = (char)(name[0] - 'A' + 'a');
    return "Change " + name;
}

void setParam(VoiceCtx& c, core::VoiceParam id, int op, int value) {
    const core::VoiceParamInfo* info = c.find(id);
    if (info == nullptr || c.readOnly || c.voiceIndex < 0) return;
    const int vi = c.voiceIndex;
    c.app->doc.edit(changeLabel(*info).c_str(), [vi, id, value, op](core::Song& s) { core::setVoiceParam(&core::editVoice(s, vi), id, value, op); });
    c.voice = *c.app->doc.song().voices[(std::size_t)vi];
}

// --- panels ---------------------------------------------------------------------------------------------------------

void beginPanel(const char* id, const char* caption, float width) {
    const Theme& t = theme();
    ImGui::PushID(id);
    g_panel.open = true;
    g_panel.start = ImGui::GetCursorScreenPos();
    g_panel.width = width;
    g_panel.left = g_panel.start.x + padding();
    g_panel.right = g_panel.start.x + width - padding();
    ImGui::GetWindowDrawList()->ChannelsSplit(2);
    ImGui::GetWindowDrawList()->ChannelsSetCurrent(1);
    ImGui::SetCursorScreenPos(g_panel.start + ImVec2(padding(), padding() - px(2.0f)));
    ImGui::BeginGroup();
    ImGui::PushFont(t.f.bold, 0.0f);
    ImGui::TextUnformatted(caption);
    ImGui::PopFont();
    g_firstCell = true;
}

void endPanel() {
    const Theme& t = theme();
    ImGui::Dummy(ImVec2(g_panel.right - g_panel.left, 0.0f));
    ImGui::EndGroup();
    const float bottom = ImGui::GetItemRectMax().y + padding();
    ImDrawList* dl = ImGui::GetWindowDrawList();
    dl->ChannelsSetCurrent(0);
    const ImVec2 a = g_panel.start, b(g_panel.start.x + g_panel.width, bottom);
    drawSurface(dl, a, b, Surface::Raised, mix(t.c.panel, t.c.raised, 0.45f), t.rounding);
    dl->ChannelsMerge();
    ImGui::SetCursorScreenPos(a);
    ImGui::Dummy(b - a);
    g_row.bottom = std::max(g_row.bottom, b.y);
    g_panel.open = false;
    ImGui::PopID();
}

void groupCaption(const char* text) {
    const Theme& t = theme();
    ImGui::Dummy(ImVec2(0, px(2.0f)));
    ImGui::PushFont(nullptr, t.f.smallSize);
    const ImVec2 p = ImGui::GetCursorScreenPos();
    const float w = ImGui::CalcTextSize(text).x;
    ImGui::GetWindowDrawList()->AddText(p, t.c.textDim, text);
    const float y = std::floor(p.y + ImGui::GetTextLineHeight() * 0.5f);
    if (g_panel.open && p.x + w + px(6.0f) < g_panel.right) drawEtchedH(ImGui::GetWindowDrawList(), p.x + w + px(6.0f), g_panel.right, y);
    ImGui::Dummy(ImVec2(w, ImGui::GetTextLineHeight()));
    ImGui::PopFont();
    g_firstCell = true;
}

// --- knobs, switches, displays --------------------------------------------------------------------------------------

bool paramKnob(VoiceCtx& c, core::VoiceParam id, int op, const char* caption) {
    const core::VoiceParamInfo* info = c.find(id);
    if (info == nullptr) return false;
    const Theme& t = theme();
    const float cellW = px(44.0f);
    flowCell(cellW);
    ImGui::PushID((int)id);
    ImGui::BeginGroup();
    const ImVec2 p = ImGui::GetCursorScreenPos();
    const float d = px(26.0f);
    ImGui::SetCursorScreenPos(ImVec2(std::floor(p.x + (cellW - d) * 0.5f), p.y));
    const ImGuiID kid = ImGui::GetID("##k");
    const bool dragging = g_drag.id == kid && ImGui::GetActiveID() == kid;
    float v = dragging ? g_drag.value : (float)core::voiceParam(c.voice, id, op);
    KnobOptions o;
    o.diameterAt100 = 26.0f;
    o.bipolar = id == VoiceParam::Panpot || id == VoiceParam::WavePanpot;
    const bool changed = knob("##k", &v, (float)info->minimum, (float)info->maximum, (float)info->defaultValue, o);
    dragEdit(c, *info, op, kid, v, changed);
    hint(hintOf(*info).c_str());
    ImGui::PushFont(nullptr, t.f.smallSize);
    const float tw = ImGui::CalcTextSize(caption).x;
    ImGui::SetCursorScreenPos(ImVec2(std::floor(p.x + (cellW - std::min(tw, cellW)) * 0.5f), p.y + d + px(1.0f)));
    ImGui::PushStyleColor(ImGuiCol_Text, t.c.textDim);
    ImGui::TextUnformatted(caption);
    ImGui::PopStyleColor();
    ImGui::PopFont();
    ImGui::SetCursorScreenPos(p);
    ImGui::Dummy(ImVec2(cellW, d + px(1.0f) + t.f.smallSize * t.scale + px(2.0f)));
    ImGui::EndGroup();
    ImGui::PopID();
    return true;
}

bool paramSwitch(VoiceCtx& c, core::VoiceParam id, int op, const char* text) {
    const core::VoiceParamInfo* info = c.find(id);
    if (info == nullptr) return false;
    const Theme& t = theme();
    const float w = ImGui::CalcTextSize(text).x + ImGui::GetStyle().FramePadding.x * 2.0f + px(8.0f);
    flowCell(w);
    ImGui::PushID((int)id + 1000);
    bool on = core::voiceParam(c.voice, id, op) != 0;
    if (toggleButton(text, &on, ImVec2(w, t.rowHeight))) setParam(c, id, op, on ? 1 : 0);
    hint(hintOf(*info).c_str());
    ImGui::PopID();
    return true;
}

bool paramDisplay(VoiceCtx& c, core::VoiceParam id, int op, const char* caption, float widthAt100) {
    const core::VoiceParamInfo* info = c.find(id);
    if (info == nullptr) return false;
    flowCell(px(widthAt100));
    ImGui::PushID((int)id + 2000);
    const ImGuiID kid = ImGui::GetID("##d");
    const bool dragging = g_drag.id == kid && ImGui::GetActiveID() == kid;
    float v = dragging ? g_drag.value : (float)core::voiceParam(c.voice, id, op);
    const float perPixel = std::max(1.0f, (float)(info->maximum - info->minimum) / 2000.0f);
    const bool changed = lcdDrag("##d", &v, (float)info->minimum, (float)info->maximum, perPixel, "%.0f", widthAt100, caption);
    dragEdit(c, *info, op, kid, v, changed);
    hint(hintOf(*info).c_str());
    ImGui::PopID();
    return true;
}

// --- the envelope -------------------------------------------------------------------------------------------------

void envelopeEditor(VoiceCtx& c, int op, bool wave, float width, float height) {
    const Theme& t = theme();
    const EnvParams e = envOf(c, op, wave);
    const EnvShape s = envelopeShape(e);
    ImGui::PushID(wave ? 99 : op);
    const ImVec2 a = ImGui::GetCursorScreenPos();
    const ImVec2 b = a + ImVec2(width, height);
    ImGui::InvisibleButton("##env", ImVec2(width, height));
    const bool hovered = ImGui::IsItemHovered();
    ImDrawList* dl = ImGui::GetWindowDrawList();
    drawSurface(dl, a, b, Surface::Inset, t.c.lane, px(2.0f));
    const float pad = px(6.0f);
    const ImVec2 ia = a + ImVec2(pad, pad), ib = b - ImVec2(pad, pad);
    auto toScreen = [&](EnvPoint p) { return ImVec2(std::floor(ia.x + p.x * (ib.x - ia.x)) + 0.5f, std::floor(ib.y - p.y * (ib.y - ia.y)) + 0.5f); };
    auto toUnit = [&](ImVec2 m) { return EnvPoint{(m.x - ia.x) / std::max(1.0f, ib.x - ia.x), (ib.y - m.y) / std::max(1.0f, ib.y - ia.y)}; };
    // the moment the key is let go
    const float kx = toScreen({kKeyOff, 0}).x;
    for (float y = ia.y; y < ib.y; y += px(4.0f)) dl->AddLine(ImVec2(kx, y), ImVec2(kx, std::min(ib.y, y + px(2.0f))), withAlpha(t.c.textDim, 0.6f), 1.0f);
    ImGui::PushFont(nullptr, t.f.smallSize);
    dl->AddText(ImVec2(kx + px(3.0f), ia.y - px(2.0f)), withAlpha(t.c.textDim, 0.9f), TR("key up"));
    ImGui::PopFont();

    // which handle is under the mouse, or being dragged
    const ImVec2 mouse = ImGui::GetIO().MousePos;
    int hot = 0;
    const bool mine = g_env.active && g_env.voice == c.voiceIndex && g_env.op == op && g_env.wave == wave;
    if (mine) hot = g_env.handle;
    else if (hovered && !c.readOnly) {
        float best = px(8.0f);
        for (int h = EnvPeak; h <= EnvReleaseEnd; h++) {
            if (!handleDraggable(e, h)) continue;
            const ImVec2 p = toScreen(s.p[h]);
            const float dist = std::sqrt((p.x - mouse.x) * (p.x - mouse.x) + (p.y - mouse.y) * (p.y - mouse.y));
            if (dist < best) {
                best = dist;
                hot = h;
            }
        }
    }
    if (hot != 0) ImGui::SetMouseCursor(ImGuiMouseCursor_ResizeAll);
    if (!c.readOnly && hot != 0 && !mine && ImGui::IsItemActivated()) {
        g_env.active = true;
        g_env.voice = c.voiceIndex;
        g_env.op = op;
        g_env.wave = wave;
        g_env.handle = hot;
        g_env.start = e;
        c.app->doc.beginGesture(handleLabel(hot));
    }
    if (g_env.active && g_env.voice == c.voiceIndex && g_env.op == op && g_env.wave == wave) {
        if (ImGui::IsItemActive()) {
            const EnvPoint u = toUnit(mouse);
            const EnvParams next = dragEnvelope(g_env.start, g_env.handle, u.x, u.y);
            if (!sameEnv(next, envOf(c, op, wave))) applyEnv(c, op, wave, next, true, "");
        } else {
            g_env.active = false;
            if (c.app->doc.inGesture()) {
                if (sameEnv(envOf(c, op, wave), g_env.start)) c.app->doc.cancelGesture();
                else c.app->doc.endGesture();
            }
        }
    }

    // the curve, drawn from the parameters as they are now
    const EnvParams now = envOf(c, op, wave);
    const EnvShape shape = envelopeShape(now);
    ImVec2 pts[5];
    for (int i = 0; i < 5; i++) pts[i] = toScreen(shape.p[i]);
    const ImU32 curve = shape.silent ? t.c.textDisabled : t.c.accent;
    // a light fill under the curve
    for (int i = 0; i < 4; i++) {
        const ImVec2 p0 = pts[i], p1 = pts[i + 1];
        if (p1.x <= p0.x) continue;
        dl->AddQuadFilled(p0, p1, ImVec2(p1.x, ib.y), ImVec2(p0.x, ib.y), withAlpha(curve, 0.12f));
    }
    dl->AddPolyline(pts, 5, curve, std::max(1.0f, px(1.5f)), 0);
    for (int h = EnvPeak; h <= EnvReleaseEnd; h++) {
        if (!handleDraggable(now, h)) continue;
        const ImVec2 p = pts[h];
        const float r = h == hot ? px(4.5f) : px(3.5f);
        dl->AddCircleFilled(p, r + 1.0f, t.c.outline, 0);
        dl->AddCircleFilled(p, r, h == hot ? t.c.textBright : lighten(curve, 0.2f), 0);
    }
    if (shape.silent) drawTextIn(dl, ia, ib, t.c.textDim, TR("Attack rate 0: this part never sounds"), ImVec2(0.5f, 0.5f));
    if (hot != 0) hint(TR(handleLabel(hot)));
    else hint(TR("The envelope: how the level rises, holds and falls. Drag a point to change it"));
    ImGui::PopID();
}

// --- algorithms -----------------------------------------------------------------------------------------------------

void drawAlgorithm(ImDrawList* dl, ImVec2 a, ImVec2 b, int alg, bool small) {
    const Theme& t = theme();
    const AlgLayout l = algorithmLayout(alg);
    const float outW = small ? px(6.0f) : px(18.0f);
    const float cw = (b.x - a.x - outW) / l.cols;
    const float ch = (b.y - a.y) / l.rows;
    const float side = std::floor(std::min(cw, ch) * (small ? 0.62f : 0.58f));
    auto center = [&](int op) {
        const AlgBox& bx = l.box[op - 1];
        return ImVec2(std::floor(a.x + (bx.col + 0.5f) * cw), std::floor(a.y + (bx.row + 0.5f) * ch));
    };
    const ImU32 line = small ? t.c.textDim : t.c.text;
    const float lw = 1.0f;
    const float busX = std::floor(b.x - outW * 0.5f) + 0.5f;
    float busTop = 1e9f, busBottom = -1e9f;
    for (int i = 0; i < l.links; i++) {
        const ImVec2 f = center(l.link[i].from) + ImVec2(side * 0.5f, 0.0f);
        if (l.link[i].to == 0) {
            dl->AddLine(ImVec2(f.x, f.y + 0.5f), ImVec2(busX, f.y + 0.5f), line, lw);
            busTop = std::min(busTop, f.y);
            busBottom = std::max(busBottom, f.y);
        } else {
            const ImVec2 to = center(l.link[i].to) - ImVec2(side * 0.5f, 0.0f);
            const float mx = std::floor((f.x + to.x) * 0.5f) + 0.5f;
            const ImVec2 path[4] = {ImVec2(f.x, f.y + 0.5f), ImVec2(mx, f.y + 0.5f), ImVec2(mx, to.y + 0.5f), ImVec2(to.x, to.y + 0.5f)};
            dl->AddPolyline(path, 4, line, lw, 0);
        }
    }
    if (busBottom >= busTop) {
        dl->AddLine(ImVec2(busX, busTop), ImVec2(busX, busBottom + 1.0f), line, lw);
        if (!small) {
            const float my = std::floor((busTop + busBottom) * 0.5f) + 0.5f;
            dl->AddLine(ImVec2(busX, my), ImVec2(b.x, my), line, lw);
            dl->AddTriangleFilled(ImVec2(b.x, my), ImVec2(b.x - px(4.0f), my - px(3.0f)), ImVec2(b.x - px(4.0f), my + px(3.0f)), line);
        }
    }
    for (int k = 0; k < l.ops; k++) {
        const AlgBox& bx = l.box[k];
        const ImVec2 c = center(bx.op);
        const ImVec2 p0(c.x - side * 0.5f, c.y - side * 0.5f), p1(c.x + side * 0.5f, c.y + side * 0.5f);
        if (bx.feedback) {
            // a loop from the box's output back into itself
            const float lift = std::max(2.0f, side * 0.28f);
            const ImVec2 loop[4] = {ImVec2(p1.x - side * 0.2f, p0.y), ImVec2(p1.x - side * 0.2f, p0.y - lift), ImVec2(p0.x + side * 0.2f, p0.y - lift),
                                    ImVec2(p0.x + side * 0.2f, p0.y)};
            dl->AddPolyline(loop, 4, line, lw, 0);
        }
        const ImU32 face = bx.carrier ? mix(t.c.raised, t.c.accent, small ? 0.55f : 0.45f) : t.c.raised;
        drawSurface(dl, p0, p1, Surface::Raised, face, small ? 1.0f : px(2.0f));
        if (!small) {
            char n[4];
            std::snprintf(n, sizeof n, "%d", bx.op);
            drawTextIn(dl, p0, p1, bx.carrier ? t.c.textBright : t.c.text, n, ImVec2(0.5f, 0.5f));
        }
    }
}

void algorithmPanel(VoiceCtx& c, float width) {
    const Theme& t = theme();
    beginPanel("##alg", TR("Algorithm"), width);
    const float inner = g_panel.right - g_panel.left;
    const int alg = core::voiceParam(c.voice, VoiceParam::Alg);
    const ImVec2 p = ImGui::GetCursorScreenPos();
    const float h = px(84.0f);
    ImGui::Dummy(ImVec2(inner, h));
    hint(TR("How the parts of the voice are joined: the lit boxes are heard, the others shape their sound"));
    drawAlgorithm(ImGui::GetWindowDrawList(), p + ImVec2(px(4.0f), px(4.0f)), p + ImVec2(inner - px(4.0f), h - px(4.0f)), alg, false);
    char text[160];
    std::snprintf(text, sizeof text, TC("Algorithm %d: %d {1#operator|operators}. The lit ones are heard.", {0, core::algorithmOperators(alg)}).c_str(), alg, core::algorithmOperators(alg));
    ImGui::PushTextWrapPos(g_panel.right - ImGui::GetWindowPos().x + ImGui::GetScrollX());
    label(text);
    ImGui::PopTextWrapPos();
    const std::vector<int> algs = algorithmsOf(c.voice.chip);
    if (algs.size() > 1 && c.has(VoiceParam::Alg)) {
        const float gap = px(4.0f);
        const float bw = std::floor(std::min(px(44.0f), (inner - gap * 3.0f) / 4.0f));
        const float bh = std::floor(bw * 0.72f);
        for (std::size_t i = 0; i < algs.size(); i++) {
            const int a = algs[i];
            if (i % 4 != 0) ImGui::SameLine(0, gap);
            ImGui::PushID(a);
            const ImVec2 q = ImGui::GetCursorScreenPos();
            ImGui::InvisibleButton("##a", ImVec2(bw, bh));
            const bool hov = ImGui::IsItemHovered();
            const bool sel = a == alg;
            if (ImGui::IsItemClicked() && !sel && !c.readOnly) {
                const int vi = c.voiceIndex;
                c.app->doc.edit("Change algorithm", [vi, a](core::Song& s) {
                    core::Voice& v = core::editVoice(s, vi);
                    core::setVoiceParam(&v, VoiceParam::Alg, a);
                    // a four-operator algorithm needs four operators stored; the new two keep what they had
                    if (core::algorithmOperators(a) == 4) core::setVoiceParam(&v, VoiceParam::StoredOperators, 4);
                });
                c.voice = *c.app->doc.song().voices[(std::size_t)vi];
            }
            char h2[96];
            std::snprintf(h2, sizeof h2, TC("Algorithm %d, %d {1#operator|operators}", {0, core::algorithmOperators(a)}).c_str(), a, core::algorithmOperators(a));
            hint(h2);
            ImDrawList* dl = ImGui::GetWindowDrawList();
            drawSurface(dl, q, q + ImVec2(bw, bh), sel ? Surface::Pressed : Surface::Inset,
                        sel ? mix(t.c.raised, t.c.accent, 0.45f) : (hov ? lighten(t.c.inset, 0.05f) : t.c.inset), px(2.0f));
            drawAlgorithm(dl, q + ImVec2(px(3.0f), px(4.0f)), q + ImVec2(bw - px(3.0f), bh - px(2.0f)), a, true);
            ImGui::PopID();
        }
    }
    endPanel();
}

// --- waveforms ------------------------------------------------------------------------------------------------------

void waveformChoice(VoiceCtx& c, int op, float width) {
    const core::VoiceParamInfo* info = c.find(VoiceParam::Ws);
    if (info == nullptr) return;
    const Theme& t = theme();
    const int current = core::voiceParam(c.voice, VoiceParam::Ws, op);
    const int count = info->maximum + 1;
    const float gap = px(2.0f);
    const int perRow = 8;
    const float bw = std::floor(std::min(px(28.0f), (width - gap * (perRow - 1)) / perRow));
    const float bh = std::floor(bw * 0.7f);
    for (int ws = 0; ws < count; ws++) {
        if (ws % perRow != 0) ImGui::SameLine(0, gap);
        ImGui::PushID(ws + 3000);
        const ImVec2 q = ImGui::GetCursorScreenPos();
        ImGui::InvisibleButton("##w", ImVec2(bw, bh));
        const bool sel = ws == current;
        if (ImGui::IsItemClicked() && !sel) setParam(c, VoiceParam::Ws, op, ws);
        char h[96];
        std::snprintf(h, sizeof h, TR("Waveform %d: %s"), ws, TR(kWaveNames[ws & 31]));
        hint(h);
        ImDrawList* dl = ImGui::GetWindowDrawList();
        const bool hov = ImGui::IsItemHovered();
        drawSurface(dl, q, q + ImVec2(bw, bh), sel ? Surface::Pressed : Surface::Inset,
                    sel ? mix(t.c.raised, t.c.accent, 0.5f) : (hov ? lighten(t.c.inset, 0.05f) : t.c.inset), px(2.0f));
        drawWave(dl, q + ImVec2(px(3.0f), px(2.0f)), q + ImVec2(bw - px(3.0f), bh - px(2.0f)), ws, sel ? t.c.textBright : t.c.textDim);
        ImGui::PopID();
    }
}

// --- the keyboard ---------------------------------------------------------------------------------------------------

namespace {

struct KeyState {
    int mouseKey = -1;
    bool down[128] = {};
};
KeyState g_keys;

const int kFirstKey = 48;  // C3
const int kOctaves = 3;

}  // namespace

void keyboard(App& app, int channel, int velocity, float width) {
    const Theme& t = theme();
    const int whites = kOctaves * 7;
    const float ww = std::floor(std::max(px(10.0f), width / whites));
    const float h = px(64.0f);
    const ImVec2 a = ImGui::GetCursorScreenPos();
    const ImVec2 size(ww * whites, h);
    ImGui::InvisibleButton("##keys", size);
    const bool active = ImGui::IsItemActive();
    ImDrawList* dl = ImGui::GetWindowDrawList();
    const float bw = std::floor(ww * 0.62f), bh = std::floor(h * 0.6f);
    static const int whiteOffsets[7] = {0, 2, 4, 5, 7, 9, 11};
    auto blackX = [&](int key) {
        const int octave = (key - kFirstKey) / 12, n = (key - kFirstKey) % 12;
        int whiteBefore = 0;
        for (int i = 0; i < 7; i++)
            if (whiteOffsets[i] < n) whiteBefore = i + 1;
        return a.x + (octave * 7 + whiteBefore) * ww - bw * 0.5f;
    };
    // the key under the mouse: black keys lie on top
    int under = -1;
    const ImVec2 m = ImGui::GetIO().MousePos;
    if (ImGui::IsItemHovered() || active) {
        if (m.y >= a.y && m.y < a.y + bh)
            for (int k = kFirstKey; k < kFirstKey + kOctaves * 12; k++)
                if (isBlackKey(k) && m.x >= blackX(k) && m.x < blackX(k) + bw) under = k;
        if (under < 0 && m.x >= a.x && m.x < a.x + size.x) {
            const int wi = (int)((m.x - a.x) / ww);
            under = kFirstKey + (wi / 7) * 12 + whiteOffsets[wi % 7];
        }
    }
    // the mouse plays one key at a time and glides across them while held
    const int want = active ? under : -1;
    if (want != g_keys.mouseKey) {
        if (g_keys.mouseKey >= 0) app.player.noteOff(channel, g_keys.mouseKey);
        if (want >= 0) app.player.noteOn(channel, want, velocity);
        g_keys.mouseKey = want;
    }
    // the computer's keys while the window has the keyboard
    const ImGuiIO& io = ImGui::GetIO();
    if (ImGui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows) && !io.WantTextInput && !io.KeyCtrl && !io.KeyAlt) {
        const char* chars = "ZSXDCVGBHNJMQ2W3ER5T6Y7U";
        for (const char* p = chars; *p; p++) {
            const ImGuiKey key = (*p >= '0' && *p <= '9') ? (ImGuiKey)(ImGuiKey_0 + (*p - '0')) : (ImGuiKey)(ImGuiKey_A + (*p - 'A'));
            const int note = 60 + trackerOffset(*p);
            if (ImGui::IsKeyPressed(key, false)) {
                app.player.noteOn(channel, note, velocity);
                g_keys.down[note] = true;
            } else if (ImGui::IsKeyReleased(key) && g_keys.down[note]) {
                app.player.noteOff(channel, note);
                g_keys.down[note] = false;
            }
        }
    }
    auto lit = [&](int k) { return k == g_keys.mouseKey || (k >= 0 && k < 128 && g_keys.down[k]); };
    // the keys' colours come from the theme, as in the piano roll
    const ImU32 ivory = lighten(t.c.raised, 0.78f);
    const ImU32 ebony = darken(t.c.raised, 0.80f);
    for (int i = 0; i < whites; i++) {
        const int k = kFirstKey + (i / 7) * 12 + whiteOffsets[i % 7];
        const ImVec2 p0(a.x + i * ww, a.y), p1(a.x + (i + 1) * ww, a.y + h);
        const ImU32 face = lit(k) ? mix(ivory, t.c.accent, 0.65f) : (k == under ? mix(ivory, t.c.accent, 0.25f) : ivory);
        drawShaded(dl, p0, p1, face, darken(face, 0.10f), 0.0f);
        dl->AddRect(p0, p1 + ImVec2(1, 0), t.c.outline, 0.0f, 1.0f);
        if (k % 12 == 0) {
            char name[8];
            std::snprintf(name, sizeof name, "C%d", k / 12 - 1);
            ImGui::PushFont(nullptr, t.f.smallSize);
            drawTextIn(dl, ImVec2(p0.x, p1.y - px(14.0f)), p1, darken(face, 0.62f), name, ImVec2(0.5f, 0.5f));
            ImGui::PopFont();
        }
    }
    for (int k = kFirstKey; k < kFirstKey + kOctaves * 12; k++) {
        if (!isBlackKey(k)) continue;
        const ImVec2 p0(std::floor(blackX(k)), a.y), p1(std::floor(blackX(k)) + bw, a.y + bh);
        const ImU32 face = lit(k) ? mix(ebony, t.c.accent, 0.7f) : (k == under ? mix(ebony, t.c.accent, 0.38f) : ebony);
        drawShaded(dl, p0, p1, lighten(face, 0.10f), face, px(1.5f), ImDrawFlags_RoundBottom);
    }
    hint(TR("Click the keys to try the voice. With the window active, Z to M and Q to U play two octaves from middle C"));
}

// --- the editors ----------------------------------------------------------------------------------------------------

namespace {

bool feedbackOn(const VoiceCtx& c, int op) {
    const core::VoiceParamInfo* fb = c.find(VoiceParam::Fb);
    if (fb == nullptr || fb->group != core::ParamGroup::Operator) return false;
    const int alg = core::voiceParam(c.voice, VoiceParam::Alg);
    return op == 0 || (op == 2 && (alg == 2 || alg == 5));
}

void operatorPanel(VoiceCtx& c, int op, float width) {
    char caption[64];
    const AlgLayout l = algorithmLayout(core::voiceParam(c.voice, VoiceParam::Alg));
    const bool carrier = op < l.ops && l.box[op].carrier;
    std::snprintf(caption, sizeof caption, carrier ? TR("Operator %d, heard") : TR("Operator %d, shapes the sound"), op + 1);
    ImGui::PushID(op);
    beginPanel("##op", caption, width);
    const float inner = g_panel.right - g_panel.left;
    envelopeEditor(c, op, false, inner, px(72.0f));
    groupCaption(TR("Envelope"));
    paramKnob(c, VoiceParam::Ar, op, TR("Attack"));
    paramKnob(c, VoiceParam::Dr, op, TR("Decay"));
    paramKnob(c, VoiceParam::Sl, op, TR("Sustain"));
    paramKnob(c, VoiceParam::Sr, op, TR("Fade"));
    paramKnob(c, VoiceParam::Rr, op, TR("Release"));
    paramKnob(c, VoiceParam::Tl, op, TR("Level"));
    groupCaption(TR("Pitch"));
    paramKnob(c, VoiceParam::Multi, op, TR("Multiply"));
    paramKnob(c, VoiceParam::Dt, op, TR("Detune"));
    if (feedbackOn(c, op)) paramKnob(c, VoiceParam::Fb, op, TR("Feedback"));
    if (c.has(VoiceParam::Evb) || c.has(VoiceParam::Eam)) {
        groupCaption(TR("Modulation"));
        paramSwitch(c, VoiceParam::Evb, op, TR("Vibrato"));
        paramKnob(c, VoiceParam::Dvb, op, TR("Depth"));
        paramSwitch(c, VoiceParam::Eam, op, TR("Tremolo"));
        paramKnob(c, VoiceParam::Dam, op, TR("Depth"));
    }
    if (c.has(VoiceParam::Ksl) || c.has(VoiceParam::Ksr)) {
        groupCaption(TR("Key scaling"));
        paramKnob(c, VoiceParam::Ksl, op, TR("Level"));
        paramSwitch(c, VoiceParam::Ksr, op, TR("Faster high notes"));
    }
    if (c.has(VoiceParam::Ws)) {
        groupCaption(TR("Waveform"));
        g_firstCell = true;
        waveformChoice(c, op, inner);
    }
    if (c.has(VoiceParam::Xof) || c.has(VoiceParam::Sus) || c.has(VoiceParam::Egt)) {
        groupCaption(TR("When the key is released"));
        paramSwitch(c, VoiceParam::Egt, op, TR("Hold while pressed"));
        paramSwitch(c, VoiceParam::Sus, op, TR("Sustain pedal"));
        paramSwitch(c, VoiceParam::Xof, op, TR("Keep sounding"));
    }
    endPanel();
    ImGui::PopID();
}

void commonPanel(VoiceCtx& c, float width) {
    beginPanel("##common", TR("The whole voice"), width);
    paramKnob(c, VoiceParam::Lfo, 0, TR("LFO speed"));
    paramKnob(c, VoiceParam::Bo, 0, TR("Octave"));
    const core::VoiceParamInfo* fb = c.find(VoiceParam::Fb);
    if (fb != nullptr && fb->group == core::ParamGroup::Common) paramKnob(c, VoiceParam::Fb, 0, TR("Feedback"));
    paramKnob(c, VoiceParam::Panpot, 0, TR("Pan"));
    paramSwitch(c, VoiceParam::Pe, 0, TR("Use this pan"));
    if (c.voice.isDrum()) paramKnob(c, VoiceParam::DrumKey, 0, TR("Drum key"));
    endPanel();
}

}  // namespace

void fmEditor(VoiceCtx& c) {
    const float avail = ImGui::GetContentRegionAvail().x;
    const float gap = px(8.0f);
    const float algW = std::min(avail, px(250.0f));
    beginRow();
    algorithmPanel(c, algW);
    if (avail - algW - gap >= px(200.0f)) ImGui::SameLine(0, gap);
    else {
        endRow(gap);
        beginRow();
    }
    commonPanel(c, std::min(std::max(px(200.0f), avail - algW - gap), px(320.0f)));
    endRow(gap);

    int ops = core::operatorCount(c.voice);
    if (ops <= 0) ops = 2;
    const float minW = px(250.0f);
    int cols = std::max(1, std::min(ops, (int)((avail + gap) / (minW + gap))));
    if (cols == 3) cols = 2;  // four operators sit as two rows of two rather than three and one
    const float w = std::floor(std::max(minW, (avail - gap * (cols - 1)) / cols));
    for (int op = 0; op < ops; op++) {
        if (op % cols != 0) ImGui::SameLine(0, gap);
        else {
            if (op > 0) endRow(gap);
            beginRow();
        }
        operatorPanel(c, op, w);
    }
    endRow(gap);
}

void waveEditor(VoiceCtx& c) {
    const Theme& t = theme();
    const float avail = ImGui::GetContentRegionAvail().x;
    const float gap = px(8.0f);
    const float w = std::max(px(250.0f), std::min(px(330.0f), (avail - gap) * 0.5f));
    beginRow();
    beginPanel("##wenv", TR("Envelope"), w);
    envelopeEditor(c, 0, true, g_panel.right - g_panel.left, px(72.0f));
    groupCaption(TR("Envelope"));
    paramKnob(c, VoiceParam::WaveAr, 0, TR("Attack"));
    paramKnob(c, VoiceParam::WaveDr, 0, TR("Decay"));
    paramKnob(c, VoiceParam::WaveSl, 0, TR("Sustain"));
    paramKnob(c, VoiceParam::WaveSr, 0, TR("Fade"));
    paramKnob(c, VoiceParam::WaveRr, 0, TR("Release"));
    paramKnob(c, VoiceParam::WaveTl, 0, TR("Level"));
    groupCaption(TR("Modulation"));
    paramKnob(c, VoiceParam::WaveLfo, 0, TR("LFO speed"));
    paramSwitch(c, VoiceParam::WaveEvb, 0, TR("Vibrato"));
    paramKnob(c, VoiceParam::WaveDvb, 0, TR("Depth"));
    paramSwitch(c, VoiceParam::WaveEam, 0, TR("Tremolo"));
    paramKnob(c, VoiceParam::WaveDam, 0, TR("Depth"));
    groupCaption(TR("Pan and release"));
    paramKnob(c, VoiceParam::WavePanpot, 0, TR("Pan"));
    paramSwitch(c, VoiceParam::WavePe, 0, TR("Use this pan"));
    paramSwitch(c, VoiceParam::WaveSus, 0, TR("Sustain pedal"));
    paramSwitch(c, VoiceParam::WaveXof, 0, TR("Keep sounding"));
    endPanel();
    if (avail >= w * 2.0f + gap) ImGui::SameLine(0, gap);
    else {
        endRow(gap);
        beginRow();
    }
    beginPanel("##wave", TR("The wave"), w);
    paramKnob(c, VoiceParam::WaveId, 0, TR("Wave"));
    paramSwitch(c, VoiceParam::WaveRom, 0, TR("Built into the chip"));
    groupCaption(TR("Pitch and loop"));
    paramDisplay(c, VoiceParam::WaveFs, 0, TR("HZ AT C4"), 70);
    paramDisplay(c, VoiceParam::WaveLoop, 0, TR("LOOP"), 64);
    paramDisplay(c, VoiceParam::WaveEnd, 0, TR("END"), 64);
    ImGui::Dummy(ImVec2(0, px(14.0f)));
    const ImVec2 p = ImGui::GetCursorScreenPos();
    const float inner = g_panel.right - g_panel.left;
    ImGui::Dummy(ImVec2(inner, px(56.0f)));
    drawSurface(ImGui::GetWindowDrawList(), p, p + ImVec2(inner, px(56.0f)), Surface::Inset, t.c.lane, px(2.0f));
    {
        // a sentence wrapped inside the placeholder, centred in its height
        const char* text = TR("The sample editor comes later. The wave plays as the file has it.");
        const float wrap = inner - px(16.0f);
        const ImVec2 ts = ImGui::CalcTextSize(text, nullptr, false, wrap);
        ImGui::GetWindowDrawList()->AddText(ImGui::GetFont(), ImGui::GetFontSize(), ImVec2(p.x + px(8.0f), std::floor(p.y + (px(56.0f) - ts.y) * 0.5f)),
                                            t.c.textDim, text, nullptr, wrap);
    }
    endPanel();
    endRow(gap);
}

void knownList(VoiceCtx& c, core::ParamGroup group, const char* sentence) {
    const Theme& t = theme();
    ImGui::PushStyleColor(ImGuiCol_Text, t.c.textDim);
    ImGui::PushTextWrapPos(0.0f);
    ImGui::TextUnformatted(sentence);
    ImGui::PopTextWrapPos();
    ImGui::PopStyleColor();
    float nameW = 0.0f;
    for (const core::VoiceParamInfo& p : c.params)
        if (p.group == group && !p.hidden) nameW = std::max(nameW, ImGui::CalcTextSize(TR(p.name)).x);
    for (const core::VoiceParamInfo& p : c.params) {
        if (p.group != group || p.hidden) continue;
        label(TR(p.name));
        ImGui::SameLine(nameW + px(24.0f));
        char value[64];
        std::snprintf(value, sizeof value, p.established ? "%d" : TR("%d (meaning assumed)"), core::voiceParam(c.voice, p.id));
        ImGui::TextUnformatted(value);
        hint(hintOf(p).c_str());
    }
}

}  // namespace edifon::app::voiceui
