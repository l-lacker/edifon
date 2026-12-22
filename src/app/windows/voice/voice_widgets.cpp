#include "app/windows/voice/voice_ui.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>

#include "app/files.h"
#include "app/settings.h"
#include "app/shell.h"
#include "app/tr.h"
#include "app/windows.h"
#include "app/windows/samples/sample_model.h"
#include "app/windows/voice/voice_edit.h"
#include "app/windows/voice/voice_model.h"
#include "core/audio/smafwave.h"
#include "core/model/edit.h"
#include "core/model/sample.h"
#include "core/presets.h"
#include "core/voicewave.h"
#include "platform/dialogs.h"
#include "imgui_internal.h"
#include "ui/draw.h"
#include "ui/editor.h"
#include "ui/script_items.h"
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
    float right = 0;  // the right edge of the last panel, x while the row is empty
    float limit = 0;  // the right edge of the room the row has
};
PanelRow g_row;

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
        const VoiceParam pid = info.id;
        changeVoice(c, changeLabel(info).c_str(), [pid, target, op](core::Voice& v) { core::setVoiceParam(&v, pid, target, op); },
                    active && c.app->doc.inGesture());
    }
    if (ImGui::IsItemDeactivated() && g_drag.id == id) {
        g_drag.id = 0;
        if (c.app->doc.inGesture()) {
            if (core::voiceParam(c.voice, info.id, op) == g_drag.start) c.app->doc.cancelGesture();
            else c.app->doc.endGesture();
            refreshVoice(c);
        }
    }
}

std::string hintOf(const core::VoiceParamInfo& info) {
    std::string s = TR(info.name);
    s += " (";
    s += info.key;
    s += "): ";
    s += TR(info.meaning);
    if (!info.established) {
        s += " ";
        s += TR("Marked: what this value does is assumed, not established.");
    }
    return s;
}

// The small mark of a parameter whose meaning is assumed: a ring at the top right of its control.
void assumedMark(const core::VoiceParamInfo& info, ImVec2 topRight) {
    if (info.established) return;
    const Theme& t = theme();
    const float r = std::max(2.0f, px(2.5f));
    ImGui::GetWindowDrawList()->AddCircleFilled(ImVec2(topRight.x - r - 1.0f, topRight.y + r + 1.0f), r, t.c.warn, 0);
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
    const core::VoiceParamInfo* ar = c.find(ids.ar);
    e.rateMax = ar != nullptr ? ar->maximum : 15;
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
    int channel = -1, op = 0;
    bool wave = false;
    int handle = 0;
    EnvParams start;
};
EnvDrag g_env;

void applyEnv(VoiceCtx& c, int op, bool wave, const EnvParams& e, bool gesture, const char* label) {
    const EnvIds ids = envIds(wave);
    const bool hasSr = c.has(ids.sr);
    changeVoice(c, label, [=](core::Voice& v) {
        core::setVoiceParam(&v, ids.ar, e.ar, op);
        core::setVoiceParam(&v, ids.dr, e.dr, op);
        core::setVoiceParam(&v, ids.rr, e.rr, op);
        core::setVoiceParam(&v, ids.sl, e.sl, op);
        core::setVoiceParam(&v, ids.tl, e.tl, op);
        if (hasSr) core::setVoiceParam(&v, ids.sr, e.sr, op);
    }, gesture);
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

void refreshVoice(VoiceCtx& c) {
    const core::Song& s = c.app->doc.song();
    int vi = -1;
    if (c.drumKit >= 0) {
        vi = drumSoundOf(s, c.drumKit, c.drumKey);
    } else if (c.target.preset && !c.target.preset->empty()) {
        vi = songVoiceOf(s, c.channel);
        if (vi >= 0 && c.target.preset->size() > 1) {
            const std::vector<VoiceZone> zones = zonesOf(s, vi);
            const int z = std::max(0, std::min(c.target.presetZone, (int)zones.size() - 1));
            if (!zones.empty()) vi = zones[(std::size_t)z].voice;
        }
    } else if (c.target.voice >= 0 && c.target.voice < (int)s.voices.size() && s.voices[(std::size_t)c.target.voice]) {
        vi = c.target.voice;  // a zone of a multi-zone voice that is not the one the channel names
    } else {
        vi = songVoiceOf(s, c.channel);
    }
    if (vi < 0) return;
    c.voiceIndex = vi;
    c.voice = *s.voices[(std::size_t)vi];
}

bool editorDragging() {
    return g_drag.id != 0 || g_env.active || eg5Dragging();
}

CopyNote& copyNote() {
    static CopyNote note;
    return note;
}

void changeVoice(VoiceCtx& c, const char* label, const std::function<void(core::Voice&)>& change, bool gesture) {
    if (c.readOnly) return;
    const VoiceTarget t = c.target;
    const bool fromPreset = t.preset && !t.drum && songVoiceOf(c.app->doc.song(), c.channel) < 0;
    auto edit = [t, change](core::Song& s) {
        core::Voice* v = targetVoice(s, t);
        if (v != nullptr) change(*v);
    };
    if (gesture) c.app->doc.gestureEdit(edit);
    else c.app->doc.edit(label, edit);
    refreshVoice(c);
    const int now = songVoiceOf(c.app->doc.song(), c.channel);
    if (fromPreset && now >= 0) {
        CopyNote& n = copyNote();
        n.channel = c.channel;
        n.voice = now;
        n.name = t.preset->empty() ? std::string() : (*t.preset)[0].name;
        n.preset = t.preset;
    }
}

void setParam(VoiceCtx& c, core::VoiceParam id, int op, int value) {
    const core::VoiceParamInfo* info = c.find(id);
    if (info == nullptr || c.readOnly) return;
    changeVoice(c, changeLabel(*info).c_str(), [id, value, op](core::Voice& v) { core::setVoiceParam(&v, id, value, op); }, false);
}

// --- panels ---------------------------------------------------------------------------------------------------------

void beginRow() {
    g_row.x = ImGui::GetCursorScreenPos().x;
    g_row.bottom = ImGui::GetCursorScreenPos().y;
    g_row.right = g_row.x;
    g_row.limit = g_row.x + ImGui::GetContentRegionAvail().x;
}

void flowPanel(float width, float gap) {
    if (g_row.right <= g_row.x) return;
    if (g_row.right + gap + width <= g_row.limit + 0.5f) {
        ImGui::SameLine(0, gap);
        return;
    }
    endRow(gap);
    beginRow();
}

void endRow(float gap) {
    ImGui::SetCursorScreenPos(ImVec2(g_row.x, g_row.bottom + gap));
    ImGui::Dummy(ImVec2(0, 0));
}

float panelInner() {
    return g_panel.right - g_panel.left;
}

void cellBreak() {
    g_firstCell = true;
}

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
    g_row.right = std::max(g_row.right, b.x);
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
    // a script finds it by its caption (Octave) or, among the operators' knobs of one name, by caption##operator
    // (Level##2; ui/script_items.h)
    if (scriptItemsEnabled()) scriptItemLabel(kid, (std::string(caption) + "##" + std::to_string(op)).c_str());
    dragEdit(c, *info, op, kid, v, changed);
    hint(hintOf(*info).c_str());
    assumedMark(*info, ImVec2(p.x + cellW, p.y));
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
    assumedMark(*info, ImVec2(ImGui::GetItemRectMax().x, ImGui::GetItemRectMin().y));
    ImGui::PopID();
    return true;
}

bool paramDisplay(VoiceCtx& c, core::VoiceParam id, int op, const char* caption, float widthAt100) {
    const core::VoiceParamInfo* info = c.find(id);
    if (info == nullptr) return false;
    // the display is its value's width and its caption's (as ui::lcdDrag measures it)
    float captionW = 0.0f;
    if (caption != nullptr && caption[0] != 0) {
        ImGui::PushFont(nullptr, theme().f.smallSize * 0.86f);
        captionW = ImGui::CalcTextSize(caption).x + px(7.0f);
        ImGui::PopFont();
    }
    flowCell(px(widthAt100) + captionW);
    ImGui::PushID((int)id + 2000);
    const ImGuiID kid = ImGui::GetID("##d");
    const bool dragging = g_drag.id == kid && ImGui::GetActiveID() == kid;
    float v = dragging ? g_drag.value : (float)core::voiceParam(c.voice, id, op);
    const float perPixel = std::max(1.0f, (float)(info->maximum - info->minimum) / 2000.0f);
    const bool changed = lcdDrag("##d", &v, (float)info->minimum, (float)info->maximum, perPixel, "%.0f", widthAt100, caption);
    dragEdit(c, *info, op, kid, v, changed);
    hint(hintOf(*info).c_str());
    assumedMark(*info, ImVec2(ImGui::GetItemRectMax().x, ImGui::GetItemRectMin().y));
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
    const bool mine = g_env.active && g_env.channel == c.channel && g_env.op == op && g_env.wave == wave;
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
        g_env.channel = c.channel;
        g_env.op = op;
        g_env.wave = wave;
        g_env.handle = hot;
        g_env.start = e;
        c.app->doc.beginGesture(handleLabel(hot));
    }
    if (g_env.active && g_env.channel == c.channel && g_env.op == op && g_env.wave == wave) {
        if (ImGui::IsItemActive()) {
            const EnvPoint u = toUnit(mouse);
            const EnvParams next = dragEnvelope(g_env.start, g_env.handle, u.x, u.y);
            if (!sameEnv(next, envOf(c, op, wave))) applyEnv(c, op, wave, next, true, "");
        } else {
            g_env.active = false;
            if (c.app->doc.inGesture()) {
                if (sameEnv(envOf(c, op, wave), g_env.start)) c.app->doc.cancelGesture();
                else c.app->doc.endGesture();
                refreshVoice(c);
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
                changeVoice(c, "Change algorithm", [a](core::Voice& v) {
                    core::setVoiceParam(&v, VoiceParam::Alg, a);
                    // a four-operator algorithm needs four operators stored; the new two keep what they had
                    if (core::algorithmOperators(a) == 4) core::setVoiceParam(&v, VoiceParam::StoredOperators, 4);
                }, false);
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
    const int whites = kOctaves * 7;
    const float ww = std::floor(std::max(px(10.0f), width / whites));
    const float h = px(64.0f);
    const ImVec2 a = ImGui::GetCursorScreenPos();
    const ImVec2 size(ww * whites, h);
    ImGui::InvisibleButton("##keys", size);
    const bool active = ImGui::IsItemActive();
    ImDrawList* dl = ImGui::GetWindowDrawList();
    // the key under the mouse: black keys lie on top
    // while the button is held the mouse glides along the keys even above or below them
    ImVec2 m = ImGui::GetIO().MousePos;
    if (active) m.y = std::max(a.y, std::min(a.y + h - 1.0f, m.y));
    const int under = (ImGui::IsItemHovered() || active) ? keyAcrossAt(a, ww, h, kFirstKey, whites, m) : -1;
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
    bool lit[128];
    for (int k = 0; k < 128; k++) lit[k] = g_keys.down[k];
    if (g_keys.mouseKey >= 0 && g_keys.mouseKey < 128) lit[g_keys.mouseKey] = true;
    // drawn as the piano roll draws its keys (ui/editor.h)
    paintKeysAcross(dl, a, ww, h, kFirstKey, whites, lit, under);
    surfaceHint(TR("Click the keys to try the voice. With the window active, Z to M and Q to U play two octaves from middle C"));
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
    if (c.has(VoiceParam::FixOn)) {
        groupCaption(TR("Fixed frequency"));
        paramSwitch(c, VoiceParam::FixOn, op, TR("Fixed"));
        const bool fixed = core::voiceParam(c.voice, VoiceParam::FixOn, op) != 0;
        ImGui::BeginDisabled(!fixed);
        paramKnob(c, VoiceParam::FixBlock, op, TR("Octave"));
        paramDisplay(c, VoiceParam::FixFnum, op, TR("NUMBER"), 36);
        ImGui::EndDisabled();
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
    if (c.has(VoiceParam::FmFilterOn)) {
        groupCaption(TR("Filter"));
        filterPitchSwitches(c);
    }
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

namespace {

// The tune's sample that a wave voice plays (wave ID of a RAM wave), or null.
const core::Sample* songWave(const core::Song& song, int waveId) {
    for (const std::shared_ptr<const core::Sample>& s : song.samples)
        if (s && s->use == core::Sample::Use::VoiceWave && s->waveNumber == waveId) return s.get();
    return nullptr;
}

// The wave the voice plays: the tune's, or for a preset shown before it is copied the one it carries, decoded here
// once (a preset stays the same object while it is shown).
const core::Sample* voiceSample(const VoiceCtx& c, int waveId) {
    if (!c.voice.carriedWave) return songWave(c.app->doc.song(), waveId);
    static std::shared_ptr<const core::Sample> of;
    static int mode = -1, fs = -1;
    static core::Sample decoded;
    if (of != c.voice.carriedWave || mode != c.voice.wave.mode || fs != c.voice.wave.fs) {
        of = c.voice.carriedWave;
        mode = c.voice.wave.mode;
        fs = c.voice.wave.fs;
        decoded = *of;
        core::describeVoiceWave(&decoded, &c.voice.wave);
        decoded.sound = core::audio::decodeWave(core::ByteSpan(decoded.fileWave), decoded.fileDescription, nullptr);
    }
    return &decoded;
}

int romWaves(core::Chip chip) {
    return core::romWaveCount(chip);
}

// The wave's name with its number, or the number alone when the wave has no name.
std::string romWaveText(core::Chip chip, int id) {
    char text[96];
    const char* name = core::romWaveName(chip, id);
    if (name[0] != 0) std::snprintf(text, sizeof text, TR("%s (built-in wave %d)"), name, id);
    else std::snprintf(text, sizeof text, TR("Built-in wave %d"), id);
    return text;
}

// What the wave chooser shows for the voice's wave.
std::string waveText(const VoiceCtx& c) {
    const int id = core::voiceParam(c.voice, VoiceParam::WaveId);
    char text[160];
    if (core::voiceParam(c.voice, VoiceParam::WaveRom) != 0) return romWaveText(c.voice.chip, id);
    const core::Sample* s = voiceSample(c, id);
    if (s != nullptr && !s->name.empty()) std::snprintf(text, sizeof text, TR("%s (wave %d of the tune)"), s->name.c_str(), id);
    else if (s != nullptr) std::snprintf(text, sizeof text, TR("Wave %d of the tune"), id);
    else std::snprintf(text, sizeof text, TR("Wave %d of the tune (missing)"), id);
    return text;
}

void chooseWave(VoiceCtx& c, bool rom, int id) {
    const core::Song song = c.app->doc.song();  // the parts are shared, not copied
    changeVoice(c, "Choose the wave", [&song, rom, id](core::Voice& v) {
        // a wave of the tune brings its rate, format and loop: the ones of the wave before would cut or detune it
        if (!rom && core::pointVoiceAtWave(song, &v, id)) return;
        core::setVoiceParam(&v, VoiceParam::WaveRom, rom ? 1 : 0);
        core::setVoiceParam(&v, VoiceParam::WaveId, id);
    }, false);
}

// A recording from a file as the voice's wave, one undo step.
void waveFromFile(VoiceCtx& c) {
    platform::OpenFileOptions o;
    o.title = TR("Take a wave from a sound file");
    platform::FileFilter sounds;
    sounds.name = TR("Sounds (*.wav, *.aif, *.flac, *.mp3)");
    sounds.pattern = "*.wav;*.wave;*.aif;*.aiff;*.aifc;*.flac;*.mp3";
    o.filters = {sounds};
    o.startDir = settings().lastFolder;
    std::vector<std::string> paths;
    if (!platform::openFileDialog(frameNativeWindow(), o, &paths) || paths.empty()) return;
    core::Sample sound;
    std::string why, details;
    if (!samples::loadSoundFile(paths[0], &sound, &why, &details)) {
        Problem p;
        p.title = TR("A file could not be added.");
        p.text = TR("Edifon reads WAV, AIFF, FLAC and MP3 recordings. A file may be damaged, cut short, or of another kind.");
        p.details = details;
        showProblem(p);
        return;
    }
    sound.use = core::Sample::Use::VoiceWave;
    const VoiceTarget t = c.target;
    c.app->doc.edit("Take a wave from a file", [&](core::Song& s) {
        const int id = core::freeVoiceWaveId(s);
        if (id < 0) return;
        sound.waveNumber = id;
        core::addSample(s, sound);
        const core::Song with = s;
        if (core::Voice* v = targetVoice(s, t)) core::pointVoiceAtWave(with, v, id);
    });
    refreshVoice(c);
}

// Opens the wave the voice plays in the Samples window, where it is cut, looped and filtered. The wave of a preset is
// copied into the tune with its voice first.
void editWave(VoiceCtx& c) {
    if (c.voiceIndex < 0) changeVoice(c, "Make the voice the tune's own", [](core::Voice&) {}, false);
    const std::vector<std::shared_ptr<const core::Sample>>& all = c.app->doc.song().samples;
    for (int i = 0; i < (int)all.size(); i++)
        if (all[(std::size_t)i] && all[(std::size_t)i]->use == core::Sample::Use::VoiceWave && all[(std::size_t)i]->waveNumber == c.voice.wave.waveId) {
            showSample(*c.app, i);
            return;
        }
}

// The wave chooser: the chip's built-in waves by number, the tune's waves by name.
void waveChooser(VoiceCtx& c, float width) {
    const Theme& t = theme();
    if (!c.has(VoiceParam::WaveId)) return;
    rowLabel(TR("Wave"));
    ImGui::SameLine(0, px(5.0f));
    const std::string text = waveText(c);
    ImVec2 at;
    const float w = std::max(px(60.0f), width - ImGui::CalcTextSize(TR("Wave")).x - px(5.0f));
    if (chooser("##wavechooser", 0, text.c_str(), w / std::max(0.01f, t.scale), &at) && !c.readOnly) ImGui::OpenPopup("##wavemenu");
    hint(TR("The wave the voice plays: one built into the chip, or a wave of the tune"));
    ImGui::SetNextWindowPos(at, ImGuiCond_Appearing);
    if (ImGui::BeginPopup("##wavemenu")) {
        const bool rom = core::voiceParam(c.voice, VoiceParam::WaveRom) != 0;
        const int id = core::voiceParam(c.voice, VoiceParam::WaveId);
        ImGui::PushStyleColor(ImGuiCol_Text, t.c.textDim);
        ImGui::TextUnformatted(TR("Built into the chip"));
        ImGui::PopStyleColor();
        for (int i = 0; i < romWaves(c.voice.chip); i++) {
            const std::string item = romWaveText(c.voice.chip, i);
            ImGui::PushID(i);
            if (ImGui::Selectable(item.c_str(), rom && id == i, 0, ImVec2(px(220.0f), 0))) chooseWave(c, true, i);
            ImGui::PopID();
        }
        ImGui::Separator();
        ImGui::PushStyleColor(ImGuiCol_Text, t.c.textDim);
        ImGui::TextUnformatted(TR("The tune's waves"));
        ImGui::PopStyleColor();
        bool any = false;
        for (const std::shared_ptr<const core::Sample>& s : c.app->doc.song().samples) {
            if (!s || s->use != core::Sample::Use::VoiceWave) continue;
            any = true;
            char item[160];
            std::snprintf(item, sizeof item, TR("%s (wave %d of the tune)"), s->name.empty() ? TR("Unnamed") : s->name.c_str(), s->waveNumber);
            ImGui::PushID(1000 + s->waveNumber);
            if (ImGui::Selectable(item, !rom && id == s->waveNumber, 0, ImVec2(px(220.0f), 0))) chooseWave(c, false, s->waveNumber);
            ImGui::PopID();
        }
        if (!any) {
            ImGui::PushStyleColor(ImGuiCol_Text, t.c.textDim);
            ImGui::TextUnformatted(TR("The tune has no waves of its own yet."));
            ImGui::PopStyleColor();
        }
        ImGui::Separator();
        if (ImGui::MenuItem(TR("From a sound file..."))) waveFromFile(c);
        hint(TR("Add a recording to the tune and play it with this voice"));
        ImGui::EndPopup();
    }
}

// The wave as a picture: the tune's sample with its loop and end, or a sentence for a wave built into the chip.
void wavePicture(VoiceCtx& c, float width, float height) {
    const Theme& t = theme();
    const ImVec2 p = ImGui::GetCursorScreenPos();
    ImGui::Dummy(ImVec2(width, height));
    ImDrawList* dl = ImGui::GetWindowDrawList();
    drawSurface(dl, p, p + ImVec2(width, height), Surface::Inset, t.c.lane, px(2.0f));
    const bool rom = core::voiceParam(c.voice, VoiceParam::WaveRom) != 0;
    const int id = core::voiceParam(c.voice, VoiceParam::WaveId);
    const core::Sample* s = rom ? nullptr : voiceSample(c, id);
    const char* sentence = nullptr;
    if (rom) sentence = TR("A wave built into the chip. Edifon cannot show its shape.");
    else if (s == nullptr || s->sound.empty()) sentence = TR("The tune has no such wave. Choose another one above.");
    if (sentence != nullptr) {
        hint(TR("The wave the voice plays"));
        const float wrap = width - px(16.0f);
        const ImVec2 ts = ImGui::CalcTextSize(sentence, nullptr, false, wrap);
        dl->AddText(ImGui::GetFont(), ImGui::GetFontSize(), ImVec2(p.x + px(8.0f), std::floor(p.y + (height - ts.y) * 0.5f)), t.c.textDim, sentence, nullptr, wrap);
        return;
    }
    hint(TR("The wave the voice plays: it starts at the left, repeats from the loop point and ends at the end point"));
    const core::audio::Sound& snd = s->sound;
    const std::size_t frames = snd.frames();
    const float pad = px(4.0f);
    const float x0 = p.x + pad, x1 = p.x + width - pad, midY = std::floor(p.y + height * 0.5f) + 0.5f, amp = height * 0.5f - pad;
    const int columns = std::max(1, (int)(x1 - x0));
    for (int col = 0; col < columns; col++) {
        const std::size_t f0 = frames * (std::size_t)col / (std::size_t)columns;
        std::size_t f1 = frames * (std::size_t)(col + 1) / (std::size_t)columns;
        if (f1 <= f0) f1 = f0 + 1;
        int lo = 32767, hi = -32768;
        // at most 64 frames a column are looked at: a long sample stays quick to draw
        const std::size_t step = std::max<std::size_t>(1, (f1 - f0) / 64);
        for (std::size_t f = f0; f < f1 && f < frames; f += step) {
            const int v = snd.at(f, 0);
            lo = std::min(lo, v);
            hi = std::max(hi, v);
        }
        if (lo > hi) continue;
        const float x = x0 + (float)col + 0.5f;
        dl->AddLine(ImVec2(x, midY - (float)hi / 32768.0f * amp), ImVec2(x, midY - (float)lo / 32768.0f * amp + 1.0f), t.c.accent, 1.0f);
    }
    // the loop and the end: the sample's own units
    const int lp = core::voiceParam(c.voice, VoiceParam::WaveLoop), ep = core::voiceParam(c.voice, VoiceParam::WaveEnd);
    auto xOf = [&](int frame) { return std::floor(x0 + (x1 - x0) * (float)std::min<std::size_t>((std::size_t)std::max(0, frame), frames) / (float)std::max<std::size_t>(1, frames)) + 0.5f; };
    if (frames > 0) {
        const float le = xOf(lp), ee = xOf(ep);
        if (ee < x1) dl->AddRectFilled(ImVec2(ee, p.y + 1.0f), ImVec2(x1 + pad - 1.0f, p.y + height - 1.0f), withAlpha(t.c.inset, 0.7f));
        for (float y = p.y + pad; y < p.y + height - pad; y += px(4.0f)) dl->AddLine(ImVec2(le, y), ImVec2(le, y + px(2.0f)), t.c.info, 1.0f);
        dl->AddLine(ImVec2(ee, p.y + pad), ImVec2(ee, p.y + height - pad), t.c.textDim, 1.0f);
        ImGui::PushFont(nullptr, t.f.smallSize);
        if (lp < ep) {  // equal points: played once
            const float w = ImGui::CalcTextSize(TR("loop")).x;
            dl->AddText(ImVec2(le + px(3.0f) + w <= x1 ? le + px(3.0f) : le - px(3.0f) - w, p.y + px(2.0f)), t.c.info, TR("loop"));
        }
        dl->AddText(ImVec2(std::max(x0, ee - ImGui::CalcTextSize(TR("end")).x - px(3.0f)), p.y + height - ImGui::GetFontSize() - px(2.0f)), t.c.textDim, TR("end"));
        ImGui::PopFont();
    }
}

}  // namespace

float panelWidth() {
    const float avail = ImGui::GetContentRegionAvail().x;
    return std::max(px(250.0f), std::min(px(330.0f), (avail - px(8.0f)) * 0.5f));
}

void waveEditor(VoiceCtx& c) {
    const float avail = ImGui::GetContentRegionAvail().x;
    const float gap = px(8.0f);
    const float w = panelWidth();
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
    if (c.has(VoiceParam::WaveKsl) || c.has(VoiceParam::WaveKsr)) {
        groupCaption(TR("Key scaling"));
        paramKnob(c, VoiceParam::WaveKsl, 0, TR("Level"));
        paramSwitch(c, VoiceParam::WaveKsr, 0, TR("Faster high notes"));
    }
    groupCaption(TR("Pan and release"));
    paramKnob(c, VoiceParam::WavePanpot, 0, TR("Pan"));
    paramSwitch(c, VoiceParam::WavePe, 0, TR("Use this pan"));
    paramSwitch(c, VoiceParam::WaveSus, 0, TR("Sustain pedal"));
    paramSwitch(c, VoiceParam::WaveXof, 0, TR("Keep sounding"));
    endPanel();
    flowPanel(w, gap);
    beginPanel("##wave", TR("The wave"), w);
    waveChooser(c, panelInner());
    g_firstCell = true;
    groupCaption(TR("Pitch and loop"));
    paramDisplay(c, VoiceParam::WaveFs, 0, TR("HZ AT C4"), 52);
    paramDisplay(c, VoiceParam::WaveLoop, 0, TR("LOOP"), 46);
    paramDisplay(c, VoiceParam::WaveEnd, 0, TR("END"), 46);
    ImGui::Dummy(ImVec2(0, px(14.0f)));
    wavePicture(c, panelInner(), px(64.0f));
    if (core::playsRamWave(c.voice) && voiceSample(c, core::voiceParam(c.voice, VoiceParam::WaveId)) != nullptr) {
        ImGui::BeginDisabled(c.readOnly);
        if (iconTextButton(TR("Edit the wave..."), Icon::Wave, ImVec2(0, theme().rowHeight))) editWave(c);
        ImGui::EndDisabled();
        hint(TR("Open the wave in the Samples window: cut it, loop it, change its loudness, or put another sound in its place"));
    }
    if (c.has(VoiceParam::WaveFilterOn)) {
        groupCaption(TR("Filter and pitch"));
        filterPitchSwitches(c);
    }
    endPanel();
    (void)avail;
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
