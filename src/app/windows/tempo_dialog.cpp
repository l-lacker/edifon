// The "Tempo and bars of this tune" dialog (Tools menu). A ringtone knows only milliseconds; at opening Edifon finds the
// beat from the notes, and the guess can be wrong (half or double, a wrong first bar, three against four). Here the
// user sees the guess and how sure it was, picks one of the other tempos it weighed, types or taps one, chooses the
// meter and moves bar 1 by beats, while a strip of the tune's notes against the bar lines shows right and wrong.
// Apply is one undo step and moves no note in time. The arithmetic is app/windows/tempo/tempo_model.h.
#include "app/windows.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include "app/tr.h"
#include "app/windows/tempo/tempo_model.h"
#include "imgui.h"
#include "imgui_internal.h"
#include "ui/draw.h"
#include "ui/icons.h"
#include "ui/theme.h"
#include "ui/widgets.h"

namespace edifon::app {

using namespace edifon::ui;

namespace {

struct State {
    bool opened = false;
    tempo::Reading reading;
    tempo::Choice choice;
    tempo::Tapper tapper;
    char typed[16] = {0};
    bool typedBad = false;
};

State g;

void setTyped(double bpm) {
    std::snprintf(g.typed, sizeof g.typed, "%.4g", bpm);
    g.typedBad = false;
}

void begin(App& app) {
    g = State();
    g.opened = true;
    g.reading = tempo::readSong(app.doc.song());
    g.choice = g.reading.suggested;
    setTyped(std::floor(g.choice.bpm * 10.0 + 0.5) / 10.0);
}

std::string clock(std::int64_t micros) {
    char text[32];
    const std::int64_t ms = (micros + 500) / 1000;
    std::snprintf(text, sizeof text, "%d:%02d.%03d", (int)(ms / 60000), (int)(ms / 1000 % 60), (int)(ms % 1000));
    return text;
}

// The sentence about the guess.
std::string guessSentence() {
    const core::TempoGuess& gs = g.reading.guess;
    const tempo::Choice& s = g.reading.suggested;
    char text[400];
    const int bpm = (int)std::floor(s.bpm + 0.5);
    switch (tempo::certainty(gs)) {
        case tempo::Certainty::Sure:
            std::snprintf(text, sizeof text, TR("Edifon is sure: %d beats per minute in %d/%d."), bpm, s.numerator, s.denominator);
            break;
        case tempo::Certainty::Likely:
            std::snprintf(text, sizeof text, TR("Edifon thinks it is %d beats per minute in %d/%d, and is fairly sure."), bpm, s.numerator, s.denominator);
            break;
        case tempo::Certainty::Unsure:
            std::snprintf(text, sizeof text, TR("Edifon guesses %d beats per minute in %d/%d, but is unsure."), bpm, s.numerator, s.denominator);
            break;
        case tempo::Certainty::NotTold:
            if (gs.found)
                std::snprintf(text, sizeof text, TR("Edifon could not tell the tempo; its best guess, %d beats per minute, was too unsure to use."), bpm);
            else
                std::snprintf(text, sizeof text, "%s", TR("Edifon could not tell the tempo: the tune has too few notes."));
            break;
    }
    return text;
}

float rowCaption(const char* text, float x) {
    ImGui::AlignTextToFramePadding();
    label(text);
    ImGui::SameLine(x);
    return x;
}

// The strip: the notes in real time against the bar and beat lines of the choice.
void strip(App& app, float height) {
    const Theme& t = theme();
    const tempo::Choice& c = g.choice;
    const tempo::Reading& r = g.reading;
    const float w = ImGui::GetContentRegionAvail().x;
    const ImVec2 a = ImGui::GetCursorScreenPos(), b = a + ImVec2(w, height);
    ImGui::Dummy(ImVec2(w, height));
    surfaceHint(TR("The tune's notes against the bars of your choice: with the right tempo and bar 1 they line up with the lines"));
    ImDrawList* dl = ImGui::GetWindowDrawList();
    drawSurface(dl, a, b, Surface::Inset, t.c.lane, t.rounding);
    const float pad = px(3.0f), top = px(16.0f);
    const ImVec2 in0 = a + ImVec2(pad, top), in1 = b - ImVec2(pad, pad);
    // eight bars from bar 1, with a bar before it for a pickup; never past the end of the tune
    const double bar = tempo::barMicros(c);
    std::int64_t from = std::max<std::int64_t>(0, c.firstBarMicros - (std::int64_t)bar);
    std::int64_t to = c.firstBarMicros + (std::int64_t)(bar * 8.0);
    if (r.endMicros > 0) to = std::min<std::int64_t>(to, std::max<std::int64_t>(r.endMicros, from + 1000000));
    if (to <= from) to = from + 1000000;
    const double span = (double)(to - from);
    auto xOf = [&](std::int64_t us) { return in0.x + (float)((double)(us - from) / span) * (in1.x - in0.x); };
    dl->PushClipRect(a, b, true);
    // the channels that play in view
    int lo = 127, hi = 0;
    for (const core::TimedNote& n : r.notes) {
        if (n.startMicros > to || n.startMicros + n.lengthMicros < from) continue;
        lo = std::min(lo, (int)n.channel);
        hi = std::max(hi, (int)n.channel);
    }
    // lines: beats faint, bars strong with their numbers
    for (const tempo::GridLine& line : tempo::gridLines(c, from, to, 400)) {
        const float x = std::floor(xOf(line.micros)) + 0.5f;
        dl->AddLine(ImVec2(x, line.bar ? a.y + px(2.0f) : in0.y), ImVec2(x, in1.y), line.bar ? withAlpha(t.c.text, 0.55f) : withAlpha(t.c.text, 0.16f), 1.0f);
        if (line.bar) {
            char num[16];
            std::snprintf(num, sizeof num, "%d", line.barNumber);
            dl->AddText(ImVec2(x + px(3.0f), a.y + px(1.0f)), line.barNumber == 1 ? t.c.accent : t.c.textDim, num);
        }
    }
    // the notes, a row for each channel that plays in view, drums in their own colour
    const int rows = hi >= lo ? hi - lo + 1 : 1;
    const float rowH = std::max(2.0f, std::min(px(10.0f), (in1.y - in0.y) / (float)rows));
    for (const core::TimedNote& n : r.notes) {
        if (n.startMicros > to || n.startMicros + n.lengthMicros < from) continue;
        const float x0 = xOf(n.startMicros), x1 = std::max(x0 + 2.0f, xOf(n.startMicros + n.lengthMicros));
        const float y0 = in0.y + (float)(n.channel - lo) * rowH;
        const ImU32 ink = n.drum ? t.c.motor : t.c.accent;
        dl->AddRectFilled(ImVec2(x0, y0 + 1.0f), ImVec2(x1, y0 + rowH - 1.0f), withAlpha(ink, 0.85f));
        dl->AddRectFilled(ImVec2(x0, y0 + 1.0f), ImVec2(x0 + 1.0f, y0 + rowH - 1.0f), ink);
    }
    // the play position
    if (app.player.playing()) {
        const std::int64_t at = app.doc.song().time.ticksToMicros(app.player.position());
        if (at >= from && at <= to) {
            const float x = std::floor(xOf(at)) + 0.5f;
            dl->AddLine(ImVec2(x, a.y), ImVec2(x, b.y), t.c.good, 1.0f);
        }
    }
    dl->PopClipRect();
}

}  // namespace

void tempoDialog(App& app, bool* open) {
    if (open == nullptr) return;
    const Theme& t = theme();
    const char* title = WindowTitle("Tempo and bars of this tune", "tempo");
    if (!g.opened) {
        if (!app.haveDocument) {
            *open = false;
            return;
        }
        begin(app);
        ImGui::OpenPopup(title);
    }
    const ImGuiViewport* vp = ImGui::GetMainViewport();
    ImGui::SetNextWindowSize(ImVec2(std::min(px(720.0f), vp->WorkSize.x - px(20.0f)), 0.0f), ImGuiCond_Always);
    ImGui::SetNextWindowPos(vp->GetCenter(), ImGuiCond_Always, ImVec2(0.5f, 0.5f));
    if (!ImGui::BeginPopupModal(title, nullptr, ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoMove)) {
        g.opened = false;
        *open = false;
        return;
    }
    tempo::Choice& c = g.choice;
    const float bh = t.rowHeight + px(2.0f);
    const char* captions[] = {TR("Tempo"), TR("Meter"), TR("Bar 1")};
    float capX = 0.0f;
    for (const char* cap : captions) capX = std::max(capX, ImGui::CalcTextSize(cap).x);
    capX = std::floor(ImGui::GetCursorPosX() + capX + px(14.0f));

    ImGui::PushFont(t.f.bold, 0.0f);
    ImGui::PushTextWrapPos(0.0f);
    ImGui::TextUnformatted(guessSentence().c_str());
    ImGui::PopTextWrapPos();
    ImGui::PopFont();
    ImGui::PushStyleColor(ImGuiCol_Text, t.c.textDim);
    ImGui::PushTextWrapPos(0.0f);
    ImGui::TextUnformatted(TR("A ringtone keeps only milliseconds, so the beat is found from the notes. Check it against the bar lines below and change what is wrong; no note moves in time."));
    ImGui::PopTextWrapPos();
    ImGui::PopStyleColor();
    ImGui::Dummy(ImVec2(0, px(6.0f)));

    // the tempo: the guess and its runners-up, a typed one, tapping along
    rowCaption(TR("Tempo"), capX);
    for (std::size_t i = 0; i < g.reading.candidates.size(); i++) {
        const double bpm = g.reading.candidates[i];
        char text[16];
        std::snprintf(text, sizeof text, "%.0f", bpm);
        ImGui::PushID((int)i);
        bool on = std::fabs(c.bpm - bpm) < 0.05;
        if (toggleButton(text, &on, ImVec2(px(44.0f), bh))) {
            c.bpm = bpm;
            setTyped(bpm);
        }
        hint(TR("Use this tempo, one that Edifon weighed"));
        ImGui::PopID();
        ImGui::SameLine(0, px(3.0f));
    }
    if (!g.reading.candidates.empty()) ImGui::SameLine(0, px(9.0f));
    ImGui::SetNextItemWidth(px(64.0f));
    if (g.typedBad) ImGui::PushStyleColor(ImGuiCol_Text, t.c.bad);
    const bool entered = ImGui::InputText("##bpm", g.typed, sizeof g.typed, ImGuiInputTextFlags_EnterReturnsTrue | ImGuiInputTextFlags_AutoSelectAll);
    if (g.typedBad) ImGui::PopStyleColor();
    hint(TR("Type a tempo in beats per minute, from 40 to 400, and press Enter"));
    if (entered || ImGui::IsItemDeactivatedAfterEdit()) {
        double v = 0.0;
        g.typedBad = !tempo::parseBpm(g.typed, &v);
        if (!g.typedBad) c.bpm = v;
    }
    ImGui::SameLine(0, px(4.0f));
    ImGui::AlignTextToFramePadding();
    label(TR("beats per minute"));
    ImGui::SameLine(0, px(12.0f));
    if (button(TR("Tap"), ImVec2(px(60.0f), bh))) {
        g.tapper.tap(ImGui::GetTime());
        if (g.tapper.taps() >= 3) {
            c.bpm = std::floor(g.tapper.bpm() * 10.0 + 0.5) / 10.0;
            setTyped(c.bpm);
        }
    }
    hint(TR("Click in time with the beat while the tune plays; three clicks or more set the tempo"));
    ImGui::SameLine(0, px(4.0f));
    const bool playing = app.player.playing();
    if (iconTextButton(playing ? TR("Stop") : TR("Play"), playing ? Icon::Stop : Icon::Play, ImVec2(0, bh))) {
        if (playing) app.player.stop();
        else app.player.play();
    }
    hint(playing ? TR("Stop playing") : TR("Play the tune to check the beat or tap along"));

    // the meter
    rowCaption(TR("Meter"), capX);
    for (std::size_t i = 0; i < tempo::meters().size(); i++) {
        const tempo::Meter& m = tempo::meters()[i];
        char text[16];
        std::snprintf(text, sizeof text, "%d/%d", m.numerator, m.denominator);
        ImGui::PushID(100 + (int)i);
        bool on = c.numerator == m.numerator && c.denominator == m.denominator;
        if (toggleButton(text, &on, ImVec2(px(48.0f), bh))) {
            c.numerator = m.numerator;
            c.denominator = m.denominator;
        }
        hint(TR("Choose how many beats a bar has"));
        ImGui::PopID();
        if (i + 1 < tempo::meters().size()) ImGui::SameLine(0, 0.0f);
    }

    // bar 1
    rowCaption(TR("Bar 1"), capX);
    if (button(TR("A beat earlier"), ImVec2(0, bh))) c = tempo::nudgeBar(c, -1, g.reading.endMicros);
    hint(TR("Let bar 1 begin a beat earlier"));
    ImGui::SameLine(0, px(3.0f));
    if (button(TR("A beat later"), ImVec2(0, bh))) c = tempo::nudgeBar(c, 1, g.reading.endMicros);
    hint(TR("Let bar 1 begin a beat later; the notes before it are a pickup"));
    ImGui::SameLine(0, px(10.0f));
    ImGui::AlignTextToFramePadding();
    char at[96];
    std::snprintf(at, sizeof at, TR("begins at %s"), clock(c.firstBarMicros).c_str());
    label(at);

    ImGui::Dummy(ImVec2(0, px(4.0f)));
    strip(app, px(150.0f));
    const double share = tempo::onGridShare(g.reading.notes, c, g.reading.gridMicros);
    char fit[200];
    if (g.reading.notes.empty()) std::snprintf(fit, sizeof fit, "%s", TR("The tune has no notes yet."));
    else std::snprintf(fit, sizeof fit, TR("%d of %d notes start on the beats of this choice."), (int)std::floor(share * (double)g.reading.notes.size() + 0.5), (int)g.reading.notes.size());
    ImGui::PushStyleColor(ImGuiCol_Text, share >= 0.8 ? t.c.good : (share >= 0.5 ? t.c.warn : t.c.textDim));
    ImGui::TextUnformatted(fit);
    ImGui::PopStyleColor();
    hint(TR("With the right tempo and bar 1 almost every note starts on a beat or a part of one"));

    // the buttons
    ImGui::Dummy(ImVec2(0, px(6.0f)));
    const ImVec2 p = ImGui::GetCursorScreenPos();
    drawEtchedH(ImGui::GetWindowDrawList(), p.x, p.x + ImGui::GetContentRegionAvail().x, std::floor(p.y));
    ImGui::Dummy(ImVec2(0, px(6.0f)));
    const bool changed = c != g.reading.suggested;
    ImGui::BeginDisabled(!changed);
    if (button(TR("Back to the guess"), ImVec2(0, bh))) {
        c = g.reading.suggested;
        setTyped(std::floor(c.bpm * 10.0 + 0.5) / 10.0);
    }
    ImGui::EndDisabled();
    hint(TR("Put back what Edifon found"));
    const float bw = px(96.0f), gap = px(6.0f);
    ImGui::SameLine(ImGui::GetWindowWidth() - ImGui::GetStyle().WindowPadding.x - bw * 2.0f - gap);
    bool apply = primaryButton(TR("Apply"), ImVec2(bw, bh));
    hint(TR("Give the tune this tempo and these bars; Undo takes it back"));
    ImGui::SameLine(0, gap);
    bool cancel = button(TR("Cancel"), ImVec2(bw, bh));
    hint(TR("Close and leave the tune as it was"));
    if (dialogEnter()) apply = true;
    if (dialogEscape()) cancel = true;
    if (apply) {
        const tempo::Choice chosen = c;
        const tempo::Reading reading = g.reading;
        app.doc.edit("Change tempo and bars", [&](core::Song& s) { tempo::apply(s, chosen, reading); });
    }
    if (apply || cancel) {
        g.opened = false;
        *open = false;
        ImGui::CloseCurrentPopup();
    }
    ImGui::EndPopup();
}

}  // namespace edifon::app
