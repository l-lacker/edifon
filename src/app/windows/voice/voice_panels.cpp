// The Voice window's panels for what MA-7 and the MA-5 AL block add: the filter with its cutoff envelope, the pitch
// envelope of type 07 wave voices, the AL part, and the key zones of a multi-zone voice.
#include <algorithm>
#include <cmath>
#include <cstdio>

#include "app/tr.h"
#include "app/windows/voice/voice_model.h"
#include "app/windows/voice/voice_ui.h"
#include "imgui_internal.h"
#include "ui/draw.h"
#include "ui/theme.h"
#include "ui/widgets.h"

namespace edifon::app::voiceui {

using namespace edifon::ui;
using core::VoiceParam;

namespace {

struct Eg5Ids {
    VoiceParam level[5];
    VoiceParam rate[4];
};

Eg5Ids eg5Ids(Eg5Kind kind) {
    if (kind == Eg5Kind::Filter)
        return {{VoiceParam::FilterFc0, VoiceParam::FilterFc1, VoiceParam::FilterFc2, VoiceParam::FilterFc3, VoiceParam::FilterFc4},
                {VoiceParam::FilterAr, VoiceParam::FilterDr, VoiceParam::FilterSr, VoiceParam::FilterRr}};
    return {{VoiceParam::PitchLevel0, VoiceParam::PitchLevel1, VoiceParam::PitchLevel2, VoiceParam::PitchLevel3, VoiceParam::PitchLevel4},
            {VoiceParam::PitchAr, VoiceParam::PitchDr, VoiceParam::PitchSr, VoiceParam::PitchRr}};
}

Eg5 eg5Of(const VoiceCtx& c, Eg5Kind kind) {
    const Eg5Ids ids = eg5Ids(kind);
    Eg5 e;
    const core::VoiceParamInfo* l = c.find(ids.level[0]);
    const core::VoiceParamInfo* r = c.find(ids.rate[0]);
    e.levelMin = l != nullptr ? l->minimum : 0;
    e.levelMax = l != nullptr ? l->maximum : 127;
    e.rateMax = r != nullptr ? r->maximum : 31;
    for (int i = 0; i < 5; i++) e.level[i] = core::voiceParam(c.voice, ids.level[i]);
    for (int i = 0; i < 4; i++) e.rate[i] = core::voiceParam(c.voice, ids.rate[i]);
    return e;
}

const char* eg5Label(Eg5Kind kind, int handle) {
    static const char* const filter[5] = {"Change the cutoff at key-on", "Change the filter attack", "Change the filter decay", "Change the filter sustain",
                                          "Change the filter release"};
    static const char* const pitch[5] = {"Change the starting pitch", "Change the pitch attack", "Change the pitch decay", "Change the pitch sustain",
                                         "Change the pitch release"};
    const int h = std::max(0, std::min(4, handle));
    return kind == Eg5Kind::Filter ? filter[h] : pitch[h];
}

struct Eg5Drag {
    bool active = false;
    int channel = -1;
    Eg5Kind kind = Eg5Kind::Filter;
    int handle = 0;
    Eg5 start;
};
Eg5Drag g_eg;

}  // namespace

bool eg5Dragging() {
    return g_eg.active;
}

namespace {

void applyEg5(VoiceCtx& c, Eg5Kind kind, const Eg5& e, bool gesture, const char* label) {
    const Eg5Ids ids = eg5Ids(kind);
    changeVoice(c, label, [ids, e](core::Voice& v) {
        for (int i = 0; i < 5; i++) core::setVoiceParam(&v, ids.level[i], e.level[i]);
        for (int i = 0; i < 4; i++) core::setVoiceParam(&v, ids.rate[i], e.rate[i]);
    }, gesture);
}

void keyText(int key, char* out, std::size_t size) {
    static const char* const names[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
    const int k = ((key % 12) + 12) % 12;
    std::snprintf(out, size, "%s%d", names[k], key / 12);  // middle C (60) is C5, as in the piano roll
}

}  // namespace

void eg5Editor(VoiceCtx& c, Eg5Kind kind, float width, float height) {
    const Theme& t = theme();
    const Eg5 e = eg5Of(c, kind);
    ImGui::PushID(kind == Eg5Kind::Filter ? "##feg" : "##peg");
    const ImVec2 a = ImGui::GetCursorScreenPos();
    const ImVec2 b = a + ImVec2(width, height);
    ImGui::InvisibleButton("##eg", ImVec2(width, height));
    const bool hovered = ImGui::IsItemHovered();
    ImDrawList* dl = ImGui::GetWindowDrawList();
    drawSurface(dl, a, b, Surface::Inset, t.c.lane, px(2.0f));
    const float pad = px(6.0f);
    const ImVec2 ia = a + ImVec2(pad, pad), ib = b - ImVec2(pad, pad);
    auto toScreen = [&](EnvPoint p) { return ImVec2(std::floor(ia.x + p.x * (ib.x - ia.x)) + 0.5f, std::floor(ib.y - p.y * (ib.y - ia.y)) + 0.5f); };
    auto toUnit = [&](ImVec2 m) { return EnvPoint{(m.x - ia.x) / std::max(1.0f, ib.x - ia.x), (ib.y - m.y) / std::max(1.0f, ib.y - ia.y)}; };
    const float kx = toScreen({kKeyOff, 0}).x;
    for (float y = ia.y; y < ib.y; y += px(4.0f)) dl->AddLine(ImVec2(kx, y), ImVec2(kx, std::min(ib.y, y + px(2.0f))), withAlpha(t.c.textDim, 0.6f), 1.0f);
    ImGui::PushFont(nullptr, t.f.smallSize);
    dl->AddText(ImVec2(kx + px(3.0f), ia.y - px(2.0f)), withAlpha(t.c.textDim, 0.9f), TR("key up"));
    ImGui::PopFont();

    const Eg5Shape s = eg5Shape(e);
    const ImVec2 mouse = ImGui::GetIO().MousePos;
    int hot = -1;
    const bool mine = g_eg.active && g_eg.channel == c.channel && g_eg.kind == kind;
    if (mine) hot = g_eg.handle;
    else if (hovered && !c.readOnly) {
        float best = px(8.0f);
        for (int h = 0; h < 5; h++) {
            const ImVec2 p = toScreen(s.p[h]);
            const float dist = std::sqrt((p.x - mouse.x) * (p.x - mouse.x) + (p.y - mouse.y) * (p.y - mouse.y));
            if (dist < best) {
                best = dist;
                hot = h;
            }
        }
    }
    if (hot >= 0) ImGui::SetMouseCursor(ImGuiMouseCursor_ResizeAll);
    if (!c.readOnly && hot >= 0 && !mine && ImGui::IsItemActivated()) {
        g_eg.active = true;
        g_eg.channel = c.channel;
        g_eg.kind = kind;
        g_eg.handle = hot;
        g_eg.start = e;
        c.app->doc.beginGesture(eg5Label(kind, hot));
    }
    if (g_eg.active && g_eg.channel == c.channel && g_eg.kind == kind) {
        if (ImGui::IsItemActive()) {
            const EnvPoint u = toUnit(mouse);
            const Eg5 next = dragEg5(g_eg.start, g_eg.handle, u.x, u.y);
            if (!sameEg5(next, eg5Of(c, kind))) applyEg5(c, kind, next, true, "");
        } else {
            g_eg.active = false;
            if (c.app->doc.inGesture()) {
                if (sameEg5(eg5Of(c, kind), g_eg.start)) c.app->doc.cancelGesture();
                else c.app->doc.endGesture();
                refreshVoice(c);
            }
        }
    }

    // the curve, from the parameters as they are now
    const Eg5Shape now = eg5Shape(eg5Of(c, kind));
    ImVec2 pts[7];
    for (int i = 0; i < now.curveCount; i++) pts[i] = toScreen(now.curve[i]);
    const ImU32 curve = t.c.accent;
    for (int i = 0; i + 1 < now.curveCount; i++) {
        const ImVec2 p0 = pts[i], p1 = pts[i + 1];
        if (p1.x <= p0.x) continue;
        dl->AddQuadFilled(p0, p1, ImVec2(p1.x, ib.y), ImVec2(p0.x, ib.y), withAlpha(curve, 0.12f));
    }
    dl->AddPolyline(pts, now.curveCount, curve, std::max(1.0f, px(1.5f)), 0);
    for (int h = 0; h < 5; h++) {
        const ImVec2 p = toScreen(now.p[h]);
        const float r = h == hot ? px(4.5f) : px(3.5f);
        if (now.reached[h]) {
            dl->AddCircleFilled(p, r + 1.0f, t.c.outline, 0);
            dl->AddCircleFilled(p, r, h == hot ? t.c.textBright : lighten(curve, 0.2f), 0);
        } else {
            // a level the envelope never reaches because a rate before it is 0
            dl->AddCircle(p, r, h == hot ? t.c.textBright : t.c.textDim, 0, 1.0f);
        }
    }
    if (hot >= 0) hint(TR(eg5Label(kind, hot)));
    else if (kind == Eg5Kind::Filter) hint(TR("The filter's envelope: how the cutoff moves while a note sounds. Drag a point to change it"));
    else hint(TR("The pitch envelope: how the pitch moves while a note sounds. Drag a point to change it"));
    ImGui::PopID();
}

void filterPanel(VoiceCtx& c, float width) {
    beginPanel("##filter", TR("Filter"), width);
    eg5Editor(c, Eg5Kind::Filter, panelInner(), px(80.0f));
    groupCaption(TR("How the cutoff moves"));
    paramKnob(c, VoiceParam::FilterAr, 0, TR("Attack"));
    paramKnob(c, VoiceParam::FilterDr, 0, TR("Decay"));
    paramKnob(c, VoiceParam::FilterSr, 0, TR("Sustain"));
    paramKnob(c, VoiceParam::FilterRr, 0, TR("Release"));
    groupCaption(TR("Cutoff at each point"));
    paramDisplay(c, VoiceParam::FilterFc0, 0, TR("START"), 40);
    paramDisplay(c, VoiceParam::FilterFc1, 0, TR("ATTACK"), 40);
    paramDisplay(c, VoiceParam::FilterFc2, 0, TR("DECAY"), 40);
    paramDisplay(c, VoiceParam::FilterFc3, 0, TR("KEY UP"), 40);
    paramDisplay(c, VoiceParam::FilterFc4, 0, TR("END"), 40);
    groupCaption(TR("Tone"));
    paramSwitch(c, VoiceParam::FilterKeyFollow, 0, TR("Follow the key"));
    paramKnob(c, VoiceParam::FilterResonance, 0, TR("Resonance"));
    groupCaption(TR("Filter LFO"));
    paramKnob(c, VoiceParam::FilterLfoDepth, 0, TR("Depth"));
    paramKnob(c, VoiceParam::FilterLfoFreq, 0, TR("Speed"));
    paramSwitch(c, VoiceParam::FilterLfoMode, 0, TR("Random"));
    paramSwitch(c, VoiceParam::FilterLfoReset, 0, TR("Restart"));
    endPanel();
}

void pitchPanel(VoiceCtx& c, float width) {
    beginPanel("##pitch", TR("Pitch envelope"), width);
    eg5Editor(c, Eg5Kind::Pitch, panelInner(), px(80.0f));
    groupCaption(TR("How the pitch moves"));
    paramKnob(c, VoiceParam::PitchAr, 0, TR("Attack"));
    paramKnob(c, VoiceParam::PitchDr, 0, TR("Decay"));
    paramKnob(c, VoiceParam::PitchSr, 0, TR("Sustain"));
    paramKnob(c, VoiceParam::PitchRr, 0, TR("Release"));
    groupCaption(TR("Pitch at each point"));
    paramDisplay(c, VoiceParam::PitchLevel0, 0, TR("START"), 40);
    paramDisplay(c, VoiceParam::PitchLevel1, 0, TR("ATTACK"), 40);
    paramDisplay(c, VoiceParam::PitchLevel2, 0, TR("DECAY"), 40);
    paramDisplay(c, VoiceParam::PitchLevel3, 0, TR("KEY UP"), 40);
    paramDisplay(c, VoiceParam::PitchLevel4, 0, TR("END"), 40);
    endPanel();
}

void extraPanels(VoiceCtx& c) {
    const bool filter = c.voice.hasFilter && c.has(VoiceParam::FilterResonance);
    const bool pitch = c.voice.hasPitchEg && c.has(VoiceParam::PitchAr);
    const float gap = px(8.0f);
    const float w = panelWidth();
    if (filter) {
        flowPanel(w, gap);
        filterPanel(c, w);
    }
    if (pitch) {
        flowPanel(w, gap);
        pitchPanel(c, w);
    }
    endRow(gap);
}

void alEditor(VoiceCtx& c) {
    const Theme& t = theme();
    const float gap = px(8.0f);
    const float w = panelWidth();
    flowPanel(w, gap);
    beginPanel("##al", TR("The AL part"), w);
    paramKnob(c, VoiceParam::AlSource, 0, TR("Source"));
    paramSwitch(c, VoiceParam::AlNoise, 0, TR("Noise"));
    cellBreak();
    ImGui::Dummy(ImVec2(0, px(4.0f)));
    ImGui::PushStyleColor(ImGuiCol_Text, t.c.textDim);
    ImGui::PushTextWrapPos(ImGui::GetCursorPosX() + panelInner());
    ImGui::TextUnformatted(TR("AL is an extra stage of MA-5 over the voice: a filter with its own envelope, and for FM a fixed frequency for each operator (in the operators above). Values with a mark are assumed."));
    ImGui::PopTextWrapPos();
    ImGui::PopStyleColor();
    endPanel();
    flowPanel(w, gap);
    filterPanel(c, w);
    endRow(gap);
}

void zoneMap(VoiceCtx& c, const std::vector<VoiceZone>& zones, int* zone, float width) {
    const Theme& t = theme();
    if (zones.empty()) return;
    beginPanel("##zones", TR("Key zones"), width);
    const float inner = panelInner();
    const ImVec2 p = ImGui::GetCursorScreenPos();
    const float barH = px(26.0f), rulerH = px(14.0f);
    ImDrawList* dl = ImGui::GetWindowDrawList();
    drawSurface(dl, p, p + ImVec2(inner, barH + rulerH), Surface::Inset, t.c.lane, px(2.0f));
    const float x0 = p.x + px(3.0f), x1 = p.x + inner - px(3.0f);
    auto xOf = [&](int key) { return std::floor(x0 + (x1 - x0) * (float)key / 128.0f); };
    // the octaves: a tick at every C, named every other octave
    ImGui::PushFont(nullptr, t.f.smallSize);
    for (int key = 0; key < 128; key += 12) {
        const float x = xOf(key) + 0.5f;
        dl->AddLine(ImVec2(x, p.y + barH), ImVec2(x, p.y + barH + px(4.0f)), t.c.textDim, 1.0f);
        if ((key / 12) % 2 == 0) {
            char name[16];
            keyText(key, name, sizeof name);
            dl->AddText(ImVec2(x + px(2.0f), p.y + barH + px(1.0f)), t.c.textDim, name);
        }
    }
    ImGui::PopFont();
    for (std::size_t i = 0; i < zones.size(); i++) {
        const VoiceZone& z = zones[i];
        const ImVec2 a(xOf(z.low) + 1.0f, p.y + px(3.0f)), b(xOf(z.high + 1) - 1.0f, p.y + barH - px(2.0f));
        ImGui::SetCursorScreenPos(a);
        ImGui::PushID((int)i);
        ImGui::InvisibleButton("##zone", ImVec2(std::max(2.0f, b.x - a.x), b.y - a.y));
        const bool sel = (int)i == *zone;
        if (ImGui::IsItemClicked()) *zone = (int)i;
        char low[16], high[16], text[96];
        keyText(z.low, low, sizeof low);
        keyText(z.high, high, sizeof high);
        std::snprintf(text, sizeof text, TR("Zone %d: keys %s to %s. Click to edit the voice of this zone"), (int)i + 1, low, high);
        hint(text);
        const ImU32 face = sel ? mix(t.c.raised, t.c.accent, 0.55f) : (ImGui::IsItemHovered() ? lighten(t.c.raised, 0.08f) : t.c.raised);
        drawSurface(dl, a, b, sel ? Surface::Pressed : Surface::Raised, face, px(2.0f));
        std::snprintf(text, sizeof text, "%d", (int)i + 1);
        if (b.x - a.x > px(10.0f)) drawTextIn(dl, a, b, sel ? t.c.textBright : t.c.text, text, ImVec2(0.5f, 0.5f));
        ImGui::PopID();
    }
    ImGui::SetCursorScreenPos(p);
    ImGui::Dummy(ImVec2(inner, barH + rulerH));
    // the keys of the zone shown
    for (std::size_t i = 0; i < zones.size(); i++) {
        const VoiceZone& z = zones[i];
        if ((int)i != *zone) continue;
        char low[16], high[16], line[96];
        keyText(z.low, low, sizeof low);
        keyText(z.high, high, sizeof high);
        std::snprintf(line, sizeof line, TR("The editor shows the zone from %s to %s."), low, high);
        label(line);
    }
    endPanel();
}

void filterPitchSwitches(VoiceCtx& c) {
    const Theme& t = theme();
    if (!c.has(VoiceParam::WaveFilterOn) && !c.has(VoiceParam::FmFilterOn)) return;
    const VoiceParam fid = c.has(VoiceParam::WaveFilterOn) ? VoiceParam::WaveFilterOn : VoiceParam::FmFilterOn;
    bool filter = core::voiceParam(c.voice, fid) != 0;
    if (toggleButton(TR("Use the filter"), &filter, ImVec2(0, t.rowHeight)))
        changeVoice(c, filter ? "Switch the filter on" : "Switch the filter off", [fid, filter](core::Voice& v) {
            core::setVoiceParam(&v, fid, filter ? 1 : 0);
            // the pitch envelope travels with the filter block (type 07)
            if (!filter) core::setVoiceParam(&v, VoiceParam::WavePitchEgOn, 0);
        }, false);
    hint(TR("Pass the voice through its resonant filter, which has its own envelope and LFO"));
    if (!c.has(VoiceParam::WavePitchEgOn)) return;
    ImGui::SameLine(0, px(4.0f));
    bool pitch = core::voiceParam(c.voice, VoiceParam::WavePitchEgOn) != 0;
    if (toggleButton(TR("Pitch envelope"), &pitch, ImVec2(0, t.rowHeight)))
        changeVoice(c, pitch ? "Switch the pitch envelope on" : "Switch the pitch envelope off", [pitch](core::Voice& v) {
            core::setVoiceParam(&v, VoiceParam::WavePitchEgOn, pitch ? 1 : 0);
            if (pitch) core::setVoiceParam(&v, VoiceParam::WaveFilterOn, 1);
        }, false);
    hint(TR("Bend the pitch of each note along its own envelope. The filter comes on with it, open, as the chip needs"));
}

}  // namespace edifon::app::voiceui
