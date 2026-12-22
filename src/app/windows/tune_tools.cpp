// The tune tools (Tools menu): optimise for a chip, loudness, cut and fade, speed, transpose and tidy up, as one dialog with the tool chosen at
// the left. Each tool is a transform of core/convert/transform.h run on a copy of the tune; the dialog lists what it
// would change, in the words the transform gives, before the button is pressed, and applying is one undo step. What
// is decided without drawing is in tune_tools/tools_model.h. See docs/design/ui.md.
//
// "Hear it" gives the changed tune to the player (Player::previewSong), which plays it as it is, through the engine of its
// chip, so that the lamp, the motor and the tune's own voices are heard as well.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

#include "app/files.h"
#include "app/tr.h"
#include "app/windows.h"
#include "app/windows/browser/browser_system.h"
#include "app/windows/chips/chip_rows.h"
#include "app/windows/fit/fit_report.h"
#include "app/windows/fit/fit_report_ui.h"
#include "app/windows/fit/optimize_job.h"
#include "app/windows/tune_tools/tools_model.h"
#include "imgui.h"
#include "imgui_internal.h"
#include "platform/file.h"
#include "platform/path.h"
#include "ui/draw.h"
#include "ui/icons.h"
#include "ui/theme.h"
#include "ui/widgets.h"

namespace edifon::app {

using namespace edifon::ui;
namespace tt = edifon::app::tunetools;

namespace {

struct State {
    bool opened = false;
    tt::Tool tool = tt::Tool::Loudness;
    tt::Settings settings;
    tt::Preview preview;
    tt::Settings previewSettings;
    tt::Tool previewTool = tt::Tool::Loudness;
    std::uint64_t previewRevision = 0;
    bool previewValid = false;
    std::string notice;
    double noticeTime = -100.0;
    int grab = 0;  // the strip's handle being dragged: 1 the start of the kept part, 2 its end
    bool working = false;  // optimise: the answer for these settings is still to come; preview holds the one before
    fit::Report report;    // optimise: the changes in groups
};
State g;

// Made at the first use; its thread ends with the program.
fit::OptimizeJob& job() {
    static fit::OptimizeJob j;
    return j;
}

void say(const std::string& text) {
    g.notice = text;
    g.noticeTime = ImGui::GetTime();
}

std::string lengthText(double ms) {
    if (ms < 0.0) ms = 0.0;
    const long long tenths = (long long)(ms / 100.0 + 0.5);
    char buf[48];
    std::snprintf(buf, sizeof buf, "%lld:%02d.%d", tenths / 600, (int)((tenths / 10) % 60), (int)(tenths % 10));
    return buf;
}

void wrapped(const char* text, bool dim) {
    if (dim) ImGui::PushStyleColor(ImGuiCol_Text, theme().c.textDim);
    ImGui::PushTextWrapPos(0.0f);
    ImGui::TextUnformatted(text);
    ImGui::PopTextWrapPos();
    if (dim) ImGui::PopStyleColor();
}

void heading(const char* text) {
    ImGui::PushFont(theme().f.bold, ImGui::GetFontSize() * 1.15f);
    ImGui::TextUnformatted(text);
    ImGui::PopFont();
    ImGui::Dummy(ImVec2(0, px(2.0f)));
}

Icon iconOf(tt::Tool tool) {
    switch (tool) {
        case tt::Tool::Optimize: return Icon::Chip;
        case tt::Tool::Loudness: return Icon::Speaker;
        case tt::Tool::CutFade: return Icon::Cut;
        case tt::Tool::Speed: return Icon::Metronome;
        case tt::Tool::Transpose: return Icon::Keys;
        case tt::Tool::Tidy: return Icon::Eraser;
    }
    return Icon::None;
}

// --- one of the tools at the left ----------------------------------------------------------------------------------

bool toolRow(tt::Tool tool, bool selected, float width) {
    const Theme& t = theme();
    const float pad = px(8.0f);
    const float iconSide = px(22.0f);
    const float textX = pad + iconSide + px(10.0f);
    const float textW = width - textX - pad;
    const char* name = TR(tt::toolName(tool));
    const char* sentence = TR(tt::toolSentence(tool));
    ImGui::PushFont(t.f.bold, 0.0f);
    const float titleH = ImGui::GetTextLineHeight();
    ImGui::PopFont();
    const float descH = ImGui::CalcTextSize(sentence, nullptr, false, textW).y;
    const ImVec2 size(width, std::max(pad * 2.0f + titleH + px(2.0f) + descH, px(52.0f)));
    char id[48];
    std::snprintf(id, sizeof id, "##tool%d", (int)tool);
    const ImVec2 p = ImGui::GetCursorScreenPos();
    const bool pressed = ImGui::InvisibleButton(id, size);
    const bool hovered = ImGui::IsItemHovered();
    ImDrawList* dl = ImGui::GetWindowDrawList();
    const ImVec2 b = p + size;
    if (selected) drawSurface(dl, p, b, Surface::Pressed, mix(t.c.raised, t.c.accent, 0.5f), t.rounding);
    else if (hovered) drawSurface(dl, p, b, Surface::Raised, t.c.raisedHover, t.rounding);
    const ImU32 ink = selected ? t.c.textBright : t.c.text;
    const ImVec2 ic(p.x + pad + iconSide * 0.5f, p.y + pad + titleH * 0.5f + px(2.0f));
    drawIcon(dl, iconOf(tool), ic + ImVec2(0, 1), iconSide, t.c.textShade);
    drawIcon(dl, iconOf(tool), ic, iconSide, selected ? t.c.textBright : t.c.textDim);
    drawTextIn(dl, ImVec2(p.x + textX, p.y + pad), ImVec2(b.x - pad, p.y + pad + titleH), ink, name, ImVec2(0.0f, 0.5f), t.f.bold);
    dl->AddText(ImGui::GetFont(), ImGui::GetFontSize(), ImVec2(p.x + textX, p.y + pad + titleH + px(2.0f)), selected ? t.c.text : t.c.textDim, sentence, nullptr, textW);
    return pressed;
}

// --- the picture of the tune, with the two handles of the part to keep ------------------------------------------------

void strip(const core::Song& song, tt::Settings* s, float width, float height) {
    const Theme& t = theme();
    const float rulerH = px(16.0f);
    const ImVec2 origin = ImGui::GetCursorScreenPos();
    ImGui::InvisibleButton("##strip", ImVec2(width, height), ImGuiButtonFlags_MouseButtonLeft);
    const bool hovered = ImGui::IsItemHovered();
    hint(TR("Drag the two handles to choose the part of the tune to keep. They stop at bar lines."));
    const core::Tick length = tt::stripLength(song);
    const double perTick = (double)width / (double)length;
    const int bars = std::max(1, tt::barCount(song));
    tt::clampBars(song, &s->fromBar, &s->toBar);
    auto xOf = [&](core::Tick tick) { return origin.x + (float)((double)tick * perTick); };
    const float xFrom = xOf(song.time.tickOfBar(s->fromBar)), xTo = xOf(song.time.tickOfBar(s->toBar + 1));
    const float mouseX = ImGui::GetIO().MousePos.x;
    // the handle nearest to the mouse is taken
    if (ImGui::IsItemActivated()) g.grab = std::fabs(mouseX - xFrom) <= std::fabs(mouseX - xTo) ? 1 : 2;
    if (g.grab != 0) {
        if (ImGui::IsMouseDown(ImGuiMouseButton_Left)) {
            const core::Tick tick = (core::Tick)((double)(mouseX - origin.x) / perTick);
            const int line = tt::nearestBarLine(song, tick);
            if (g.grab == 1) s->fromBar = std::min(line, s->toBar);
            else s->toBar = std::max(line - 1, s->fromBar);
            tt::clampBars(song, &s->fromBar, &s->toBar);
            s->cut = true;
            ImGui::SetMouseCursor(ImGuiMouseCursor_ResizeEW);
        } else {
            g.grab = 0;
        }
    } else if (hovered) {
        ImGui::SetMouseCursor(ImGuiMouseCursor_ResizeEW);
    }

    ImDrawList* dl = ImGui::GetWindowDrawList();
    const ImVec2 end(origin.x + width, origin.y + height);
    drawSurface(dl, origin, ImVec2(end.x, origin.y + rulerH), Surface::Raised);
    const float areaTop = origin.y + rulerH + px(2.0f);
    drawSurface(dl, ImVec2(origin.x, areaTop), end, Surface::Inset, t.c.lcdBack, t.rounding);
    // the bar lines and their numbers
    {
        const float barW = (float)(song.time.ticksPerBarAt(0) * perTick);
        int every = 1;
        while (barW * (float)every < px(30.0f) && every < (1 << 30)) every *= 2;  // barW may be 0 for a strip of no width
        // Every bar gets a line only while bars are at least 3 pixels apart; past that only the labelled ones. A tune of
        // 2^36 ticks has 36 million bars, and a line for each, twice, every frame, did not end.
        const int stride = barW >= px(3.0f) ? 1 : every;
        ImGui::PushFont(nullptr, t.f.smallSize);
        dl->PushClipRect(origin, ImVec2(end.x, origin.y + rulerH), true);
        for (int bar = 1; bar <= bars + 1; bar += stride) {
            const float x = std::floor(xOf(song.time.tickOfBar(bar))) + 0.5f;
            const bool labelled = (bar - 1) % every == 0;
            dl->AddLine(ImVec2(x, origin.y + rulerH - (labelled ? px(6.0f) : px(3.0f))), ImVec2(x, origin.y + rulerH - 1.0f), labelled ? t.c.textDim : t.c.textDisabled);
            if (labelled && bar <= bars) {
                char n[16];
                std::snprintf(n, sizeof n, "%d", bar);
                dl->AddText(ImVec2(x + px(3.0f), origin.y + px(1.0f)), t.c.textDim, n);
            }
        }
        dl->PopClipRect();
        ImGui::PopFont();
        dl->PushClipRect(ImVec2(origin.x, areaTop), end, true);
        for (int bar = 1 + stride; bar <= bars; bar += stride) {
            const float x = std::floor(xOf(song.time.tickOfBar(bar))) + 0.5f;
            dl->AddLine(ImVec2(x, areaTop), ImVec2(x, end.y), mix(t.c.lcdBack, t.c.lcdText, 0.12f));
        }
        // the notes of every channel, by key from low to high
        const std::vector<tt::StripNote> notes = tt::stripNotes(song, 6000);
        int lo = 127, hi = 0;
        for (const tt::StripNote& n : notes) {
            lo = std::min(lo, (int)n.key);
            hi = std::max(hi, (int)n.key);
        }
        if (hi - lo < 12) hi = lo + 12;
        const float noteH = std::max(2.0f, px(2.0f));
        const float span = (end.y - areaTop) - px(6.0f) - noteH;
        for (const tt::StripNote& n : notes) {
            const float x0 = std::floor(xOf(n.start)), x1 = std::max(x0 + 1.0f, std::floor(xOf(n.end)));
            const float y = end.y - px(3.0f) - noteH - span * (float)(n.key - lo) / (float)(hi - lo);
            dl->AddRectFilled(ImVec2(x0, y), ImVec2(x1, y + noteH), channelColor(n.channel));
        }
        // what is not kept is dimmed
        if (s->cut) {
            dl->AddRectFilled(ImVec2(origin.x, areaTop), ImVec2(xFrom, end.y), withAlpha(IM_COL32_BLACK, 0.55f));
            dl->AddRectFilled(ImVec2(xTo, areaTop), ImVec2(end.x, end.y), withAlpha(IM_COL32_BLACK, 0.55f));
        }
        dl->PopClipRect();
    }
    if (s->cut) {
        const float gw = px(8.0f), gh = px(16.0f);
        const ImU32 color = t.c.info;
        for (int h = 1; h <= 2; h++) {
            const float x = std::floor(h == 1 ? xFrom : xTo);
            dl->AddLine(ImVec2(x + 0.5f, areaTop), ImVec2(x + 0.5f, end.y), color);
            const ImVec2 a(h == 1 ? x - gw + 1.0f : x, areaTop), b(h == 1 ? x + 1.0f : x + gw, areaTop + gh);
            drawSurface(dl, a, b, Surface::Raised, (g.grab == h) ? lighten(color, 0.2f) : color, px(2.0f));
        }
    }
}

// --- lists ---------------------------------------------------------------------------------------------------------

std::string placeOf(const core::Song& song, const core::Change& c) {
    return fit::placeText(song, c, fit::translate);
}

// The transform's own list of changes, each in a sentence with its place.
void changeList(const tt::Preview& p) {
    const Theme& t = theme();
    for (const core::Change& c : p.result.changes) {
        if (c.code == "trim.empty" || c.code == "loudness.none") {
            ImGui::PushStyleColor(ImGuiCol_Text, t.c.warnInk);
            wrapped(fit::changeSentence(c, fit::translate).c_str(), false);
            ImGui::PopStyleColor();
            continue;
        }
        wrapped(fit::changeSentence(c, fit::translate).c_str(), false);
        const std::string place = placeOf(p.result.song, c);
        if (!place.empty()) {
            ImGui::Indent(px(12.0f));
            wrapped(place.c_str(), true);
            ImGui::Unindent(px(12.0f));
        }
    }
}

void afterHeading(const tt::Preview& p) {
    section(TR("What will change"));
    if (!p.changes) wrapped(TR("Nothing would change with these settings."), true);
}

// --- the pages -------------------------------------------------------------------------------------------------------

std::string kilobytes(long long bytes) {
    if (bytes < 0) return "-";
    char text[48];
    std::snprintf(text, sizeof text, TR("%.1f KB"), (double)bytes / 1024.0);
    return text;
}

void numberRow(const char* what, const std::string& before, const std::string& after, const char* explain, bool bad = false) {
    ImGui::TableNextRow();
    ImGui::TableSetColumnIndex(0);
    ImGui::TextUnformatted(what);
    hint(explain);
    ImGui::TableSetColumnIndex(1);
    ImGui::TextUnformatted(before.c_str());
    ImGui::TableSetColumnIndex(2);
    if (bad) ImGui::PushStyleColor(ImGuiCol_Text, theme().c.warnInk);
    ImGui::TextUnformatted(after.c_str());
    if (bad) ImGui::PopStyleColor();
}

void optimizePage(const core::Song&) {
    tt::Settings& s = g.settings;
    heading(TR("Optimise for the chip"));
    wrapped(TR("Brings a heavy tune, such as a MIDI file made for a big synthesizer, under the limits of the phone's chip. The melody, the bass and the beat stay; what is hardly heard goes first."), true);
    ImGui::Dummy(ImVec2(0, px(4.0f)));
    ImGui::AlignTextToFramePadding();
    label(TR("For"));
    for (core::Chip chip : chips::kChips) {
        if (!chips::canTarget(chip)) continue;
        ImGui::SameLine(0, px(6.0f));
        bool on = s.target.chip == chip;
        if (toggleButton(core::chipName(chip), &on, ImVec2(px(64.0f), 0)) && on) {
            s.target = chips::retarget(s.target, chip);
            s.maxNotes = 0;
        }
        hint(TR("Optimise the tune for this chip. The tune is then written for it"));
    }
    if (core::modeCount(s.target.chip) > 1) chips::modeChoice(&s.target, ImGui::CalcTextSize(TR("Mode")).x + px(10.0f));
    if (s.target.chip == core::Chip::MA3 || s.target.chip == core::Chip::MA5) {
        ImGui::BeginDisabled(s.target.fmMode != 0);
        ImGui::Checkbox(TR("Simpler voices when too many notes would go"), &s.twoOperators);
        ImGui::EndDisabled();
        hint(TR("Takes the chip's mode of 32 notes of 2 operators when the mode of 16 notes would lose much of the tune"));
    }
    ImGui::Dummy(ImVec2(0, px(2.0f)));
    const int most = std::max(1, chips::notesAtOnce(core::limitsOf(s.target)));
    float notes = (float)(s.maxNotes > 0 ? s.maxNotes : most), size = (float)s.maxKilobytes;
    ImGui::AlignTextToFramePadding();
    label(TR("Notes at once"));
    ImGui::SameLine(0, px(6.0f));
    if (lcdDrag("##maxnotes", &notes, 1.0f, (float)most, 0.1f, "%.0f", 44.0f)) {
        const int n = (int)(notes + 0.5f);
        s.maxNotes = n >= most ? 0 : n;
    }
    hint(TR("The most notes that may sound together. Fewer than the chip plays leave room for the game or the phone's other sounds. Drag, or double-click to type"));
    ImGui::SameLine(0, px(14.0f));
    label(TR("File up to"));
    ImGui::SameLine(0, px(6.0f));
    if (lcdDrag("##maxsize", &size, 0.0f, 4096.0f, 0.25f, s.maxKilobytes > 0 ? "%.0f" : TR("any"), 56.0f, TR("KB"))) s.maxKilobytes = (int)(size + 0.5f);
    hint(TR("The biggest file the phone takes, in kilobytes; 0 is any size. Drag, or double-click to type"));
    ImGui::SameLine(0, px(4.0f));
    if (ImGui::Button(TR("Phones"))) ImGui::OpenPopup("##phones");
    hint(TR("The biggest ringtones the phones of the time took"));
    if (ImGui::BeginPopup("##phones")) {
        // what PsmPlayer 5.5 starts with, rounded down (docs/research/psmplay.md 5.3)
        if (ImGui::MenuItem(TR("J-SKY, 16 notes"), TR("5 KB"))) s.maxKilobytes = 5;
        if (ImGui::MenuItem(TR("MA-3, 40 notes"), TR("11 KB"))) s.maxKilobytes = 11;
        if (ImGui::MenuItem(TR("EZweb, 16 notes"), TR("20 KB"))) s.maxKilobytes = 20;
        ImGui::Separator();
        if (ImGui::MenuItem(TR("Any size"))) s.maxKilobytes = 0;
        ImGui::EndPopup();
    }
    ImGui::SameLine(0, px(10.0f));
    ImGui::BeginDisabled(s.maxKilobytes <= 0);
    ImGui::Checkbox(TR("Cut the tune to fit"), &s.cutToSize);
    ImGui::EndDisabled();
    hint(TR("Shortens the tune at a bar line when nothing else makes the file small enough"));

    const tt::Preview& p = g.preview;
    section(TR("What will change"));
    if (p.after.notes == 0 && p.before.notes == 0) {  // the first answer is on its way
        wrapped(TR("Working it out..."), true);
        return;
    }
    ImGui::BeginDisabled(g.working);
    if (ImGui::BeginTable("##numbers", 3, ImGuiTableFlags_RowBg | ImGuiTableFlags_BordersInnerH | ImGuiTableFlags_SizingStretchProp)) {
        ImGui::TableSetupColumn(g.working ? TR("Working it out...") : "", ImGuiTableColumnFlags_WidthStretch, 2.0f);
        ImGui::TableSetupColumn(TR("Before"), ImGuiTableColumnFlags_WidthStretch, 1.0f);
        ImGui::TableSetupColumn(TR("After"), ImGuiTableColumnFlags_WidthStretch, 1.0f);
        ImGui::TableHeadersRow();
        const core::OptimizeNumbers &a = p.before, &b = p.after;
        numberRow(TR("Most notes at once"), std::to_string(a.polyphony), std::to_string(b.polyphony), TR("How many notes sound together at the busiest moment"));
        numberRow(TR("Notes"), std::to_string(a.notes), std::to_string(b.notes), TR("All the notes of the tune"));
        numberRow(TR("Controller points"), std::to_string(a.controls), std::to_string(b.controls), TR("Volume, pan, bend and other points between the notes"));
        numberRow(TR("Bytes a second at the busiest"), std::to_string((long long)(a.peakDensity + 0.5)), std::to_string((long long)(b.peakDensity + 0.5)), TR("How much the chip has to read in the busiest second. A phone that gets too much plays late or skips notes"));
        numberRow(TR("Size of the file"), kilobytes(a.fileBytes), kilobytes(b.fileBytes), TR("The size of the ringtone file"), p.tooBig);
        numberRow(TR("Length"), lengthText(p.msBefore), lengthText(p.msAfter), TR("The length of the tune before and after, in minutes, seconds and tenths"));
        ImGui::EndTable();
    }
    if (p.tooBig) {
        ImGui::PushStyleColor(ImGuiCol_Text, theme().c.warnInk);
        wrapped(s.maxKilobytes > 0 ? TR("The file is still bigger than you asked for. Allow the tune to be cut, or lower the number of notes.") : TR("The file is still bigger than this chip takes. Set a size and allow the tune to be cut, or cut it yourself."), false);
        ImGui::PopStyleColor();
    }
    ImGui::Dummy(ImVec2(0, px(4.0f)));
    fit::drawReport(g.report, std::max(px(90.0f), ImGui::GetContentRegionAvail().y - px(4.0f)));
    ImGui::EndDisabled();
}

void loudnessPage(const core::Song& song) {
    tt::Settings& s = g.settings;
    heading(TR("Loudness"));
    if (song.target.isMidi()) wrapped(TR("Makes the whole tune louder or quieter, by the volume of every channel."), true);
    else wrapped(TR("Makes the whole tune louder or quieter. On the later chips this moves the tune's master volume; on an MA-2 it moves the volume of every channel."), true);
    ImGui::Dummy(ImVec2(0, px(6.0f)));
    bool byDb = !s.absolute;
    if (toggleButton(TR("By decibels"), &byDb, ImVec2(px(130.0f), 0)) && byDb) s.absolute = false;
    hint(TR("Raises or lowers every volume by the same number of decibels"));
    ImGui::SameLine(0, px(4.0f));
    bool toLevel = s.absolute;
    if (toggleButton(TR("To a level"), &toLevel, ImVec2(px(130.0f), 0)) && toLevel) s.absolute = true;
    hint(TR("Sets the volume to a value you choose"));
    ImGui::Dummy(ImVec2(0, px(6.0f)));
    if (!s.absolute) {
        float db = (float)s.db;
        KnobOptions ko;
        ko.diameterAt100 = 30.0f;
        ko.bipolar = true;
        ko.format = "%+.1f dB";
        float knobDb = std::max(-24.0f, std::min(24.0f, db));
        if (knob("##db", &knobDb, -24.0f, 24.0f, 0.0f, ko)) db = std::floor(knobDb * 2.0f + 0.5f) / 2.0f;
        hint(TR("How much louder or quieter, in decibels. Drag up or down, double-click for no change"));
        ImGui::SameLine(0, px(8.0f));
        if (lcdDrag("##dbvalue", &db, -60.0f, 60.0f, 0.1f, "%+.1f", 64.0f, TR("dB"))) db = std::floor(db * 2.0f + 0.5f) / 2.0f;
        hint(TR("The change in decibels, from minus 60 to plus 60. Drag, or double-click to type"));
        s.db = db;
    } else {
        float level = (float)s.level;
        ImGui::AlignTextToFramePadding();
        label(song.target.chip == core::Chip::MA2 || song.target.isMidi() ? TR("Volume of every channel") : TR("Master volume"));
        ImGui::SameLine(0, px(8.0f));
        if (lcdDrag("##level", &level, 0.0f, 127.0f, 0.5f, "%.0f", 64.0f, TR("of 127"))) s.level = (int)(level + 0.5f);
        hint(TR("The volume to set, from 0 to 127. Drag, or double-click to type"));
    }
    const tt::Preview& p = g.preview;
    afterHeading(p);
    if (!p.volumes.empty() && ImGui::BeginTable("##volumes", 3, ImGuiTableFlags_RowBg | ImGuiTableFlags_BordersInnerH | ImGuiTableFlags_SizingStretchProp)) {
        ImGui::TableSetupColumn(TR("Volume of"), ImGuiTableColumnFlags_WidthStretch, 2.0f);
        ImGui::TableSetupColumn(TR("Before"), ImGuiTableColumnFlags_WidthStretch, 1.0f);
        ImGui::TableSetupColumn(TR("After"), ImGuiTableColumnFlags_WidthStretch, 1.0f);
        ImGui::TableHeadersRow();
        for (const tt::VolumeRow& r : p.volumes) {
            ImGui::TableNextRow();
            ImGui::TableSetColumnIndex(0);
            ImGui::TextUnformatted(r.channel < 0 ? TR("The tune (master volume)") : channelLabel(song, r.channel).c_str());
            ImGui::TableSetColumnIndex(1);
            ImGui::Text("%d", r.before);
            ImGui::TableSetColumnIndex(2);
            ImGui::Text("%d", r.after);
        }
        ImGui::EndTable();
        ImGui::Dummy(ImVec2(0, px(4.0f)));
    }
    changeList(p);
}

void cutFadePage(const core::Song& song) {
    tt::Settings& s = g.settings;
    heading(TR("Cut and fade"));
    wrapped(TR("Keeps one part of the tune, adds silence in front of it, and fades the end out. The three can be used together."), true);
    ImGui::Dummy(ImVec2(0, px(4.0f)));
    strip(song, &s, ImGui::GetContentRegionAvail().x - px(2.0f), px(96.0f));
    ImGui::Dummy(ImVec2(0, px(2.0f)));
    const int bars = std::max(1, tt::barCount(song));
    toggleButton(TR("Keep only a part"), &s.cut);
    hint(TR("Keeps only the bars between the two handles and throws the rest away"));
    ImGui::SameLine(0, px(8.0f));
    ImGui::BeginDisabled(!s.cut);
    float from = (float)s.fromBar, to = (float)s.toBar;
    ImGui::AlignTextToFramePadding();
    label(TR("from bar"));
    ImGui::SameLine(0, px(4.0f));
    if (lcdDrag("##frombar", &from, 1.0f, (float)bars, 0.1f, "%.0f", 44.0f)) s.fromBar = (int)(from + 0.5f);
    hint(TR("The first bar that is kept. Drag, or double-click to type"));
    ImGui::SameLine(0, px(6.0f));
    label(TR("to bar"));
    ImGui::SameLine(0, px(4.0f));
    if (lcdDrag("##tobar", &to, 1.0f, (float)bars, 0.1f, "%.0f", 44.0f)) s.toBar = (int)(to + 0.5f);
    hint(TR("The last bar that is kept, itself included. Drag, or double-click to type"));
    ImGui::EndDisabled();
    tt::clampBars(song, &s.fromBar, &s.toBar);
    ImGui::Dummy(ImVec2(0, px(4.0f)));

    float silence = (float)s.silenceMs;
    ImGui::AlignTextToFramePadding();
    label(TR("Silence in front"));
    ImGui::SameLine(0, px(8.0f));
    if (lcdDrag("##silence", &silence, 0.0f, 10000.0f, 5.0f, "%.0f", 64.0f, TR("ms"))) s.silenceMs = std::floor(silence / 10.0f + 0.5f) * 10.0f;
    hint(TR("Moves the whole tune later by this many thousandths of a second, so that it does not start at once"));
    ImGui::Dummy(ImVec2(0, px(2.0f)));
    toggleButton(TR("Fade out"), &s.fade);
    hint(TR("Takes every channel's volume down to nothing over the end of the tune"));
    ImGui::BeginDisabled(!s.fade);
    ImGui::SameLine(0, px(8.0f));
    float fadeMs = (float)s.fadeMs, steps = (float)s.fadeSteps;
    label(TR("over"));
    ImGui::SameLine(0, px(4.0f));
    if (lcdDrag("##fadems", &fadeMs, 100.0f, 60000.0f, 10.0f, "%.0f", 64.0f, TR("ms"))) s.fadeMs = std::floor(fadeMs / 10.0f + 0.5f) * 10.0f;
    hint(TR("How long the fade lasts, in thousandths of a second, counted back from the end"));
    ImGui::SameLine(0, px(6.0f));
    label(TR("in"));
    ImGui::SameLine(0, px(4.0f));
    if (lcdDrag("##fadesteps", &steps, 1.0f, 127.0f, 0.2f, "%.0f", 44.0f, TR("steps"))) s.fadeSteps = (int)(steps + 0.5f);
    hint(TR("How many steps the volume goes down in. More steps sound smoother and make a bigger file"));
    ImGui::EndDisabled();

    const tt::Preview& p = g.preview;
    ImGui::Dummy(ImVec2(0, px(4.0f)));
    char text[200];
    std::snprintf(text, sizeof text, TR("Length: %s now, %s after"), lengthText(p.msBefore).c_str(), lengthText(p.msAfter).c_str());
    ImGui::PushFont(theme().f.bold, 0.0f);
    ImGui::TextUnformatted(text);
    ImGui::PopFont();
    hint(TR("The length of the tune before and after, in minutes, seconds and tenths"));
    if (p.shortenedNotes > 0) {
        std::snprintf(text, sizeof text, p.shortenedNotes == 1 ? TR("The cut goes through %lld held note, which is shortened.") : TR("The cut goes through %lld held notes, which are shortened."), p.shortenedNotes);
        wrapped(text, false);
    }
    afterHeading(p);
    changeList(p);
}

void speedPage(const core::Song&) {
    tt::Settings& s = g.settings;
    heading(TR("Speed"));
    wrapped(TR("Plays the tune faster or slower. The notes keep their places in the bars; only the tempo changes."), true);
    ImGui::Dummy(ImVec2(0, px(6.0f)));
    float percent = (float)s.percent;
    ImGui::AlignTextToFramePadding();
    label(TR("Speed"));
    ImGui::SameLine(0, px(8.0f));
    if (lcdDrag("##percent", &percent, 10.0f, 1000.0f, 0.5f, "%.0f", 64.0f, TR("percent"))) s.percent = std::floor(percent + 0.5f);
    hint(TR("The new speed as a percent of the old: 200 plays twice as fast, 50 half as fast. Drag, or double-click to type"));
    ImGui::SameLine(0, px(10.0f));
    const double presets[] = {50.0, 75.0, 100.0, 125.0, 150.0, 200.0};
    for (double v : presets) {
        char name[16];
        std::snprintf(name, sizeof name, "%.0f", v);
        bool on = s.percent == v;
        if (toggleButton(name, &on, ImVec2(px(44.0f), 0))) s.percent = v;
        hint(TR("Sets the speed to this many percent"));
        ImGui::SameLine(0, px(3.0f));
    }
    ImGui::NewLine();
    const tt::Preview& p = g.preview;
    ImGui::Dummy(ImVec2(0, px(4.0f)));
    char text[200];
    std::snprintf(text, sizeof text, TR("Tempo: %.1f now, %.1f after (beats a minute)"), p.bpmBefore, p.bpmAfter);
    ImGui::PushFont(theme().f.bold, 0.0f);
    ImGui::TextUnformatted(text);
    ImGui::PopFont();
    hint(TR("The tempo at the start of the tune, before and after"));
    std::snprintf(text, sizeof text, TR("Length: %s now, %s after"), lengthText(p.msBefore).c_str(), lengthText(p.msAfter).c_str());
    ImGui::PushFont(theme().f.bold, 0.0f);
    ImGui::TextUnformatted(text);
    ImGui::PopFont();
    afterHeading(p);
    changeList(p);
}

void transposePage(const core::Song& song) {
    tt::Settings& s = g.settings;
    heading(TR("Transpose"));
    wrapped(TR("Moves every note of the melody channels up or down by semitones. Drums, recorded sounds and speech stay as they are."), true);
    ImGui::Dummy(ImVec2(0, px(6.0f)));
    float semis = (float)s.semitones;
    ImGui::AlignTextToFramePadding();
    label(TR("Move by"));
    ImGui::SameLine(0, px(8.0f));
    if (iconButton("##lower", Icon::Minus)) s.semitones = std::max(-120, s.semitones - 1);
    hint(TR("One semitone lower"));
    ImGui::SameLine(0, px(4.0f));
    if (lcdDrag("##semis", &semis, -48.0f, 48.0f, 0.1f, "%+.0f", 64.0f, TR("semitones"))) s.semitones = (int)std::floor(semis + 0.5f);
    hint(TR("How many semitones to move the notes: 12 is one octave. Drag, or double-click to type"));
    ImGui::SameLine(0, px(4.0f));
    if (iconButton("##higher", Icon::Plus)) s.semitones = std::min(120, s.semitones + 1);
    hint(TR("One semitone higher"));
    ImGui::SameLine(0, px(10.0f));
    if (button(TR("An octave down"))) s.semitones -= 12;
    hint(TR("Moves the notes twelve semitones lower still"));
    ImGui::SameLine(0, px(4.0f));
    if (button(TR("An octave up"))) s.semitones += 12;
    hint(TR("Moves the notes twelve semitones higher still"));
    s.semitones = std::max(-120, std::min(120, s.semitones));
    const tt::Preview& p = g.preview;
    afterHeading(p);
    if (p.outsideChip > 0) {
        char text[300];
        std::snprintf(text, sizeof text, p.outsideChip == 1 ? TR("%lld note would sound outside the keys %s plays.") : TR("%lld notes would sound outside the keys %s plays."), p.outsideChip,
                      core::chipName(song.target.chip));
        ImGui::PushStyleColor(ImGuiCol_Text, theme().c.warn);
        wrapped(text, false);
        ImGui::PopStyleColor();
    }
    changeList(p);
}

void tidyPage(const core::Song&) {
    tt::Settings& s = g.settings;
    heading(TR("Tidy up"));
    wrapped(TR("Removes what the tune does not need. Tick the kinds you want removed."), true);
    ImGui::Dummy(ImVec2(0, px(6.0f)));
    for (const tt::TidyCount& c : g.preview.tidy) {
        ImGui::PushID(c.kind);
        ImGui::Checkbox(TR(c.kind), &(s.tidy.*(c.flag)));
        hint(TR(c.hint));
        ImGui::SameLine(0, px(10.0f));
        char count[64];
        if (c.count > 0) std::snprintf(count, sizeof count, TR("%lld to remove"), c.count);
        else std::snprintf(count, sizeof count, "%s", TR("none"));
        label(count);
        ImGui::Indent(px(24.0f));
        wrapped(TR(c.hint), true);
        ImGui::Unindent(px(24.0f));
        ImGui::PopID();
    }
    afterHeading(g.preview);
    changeList(g.preview);
}

// --- the dialog -------------------------------------------------------------------------------------------------------

void stopHearing(App& app) {
    app.player.stopPreview();
}

void hear(App& app) {
    app.player.previewSong(g.preview.result.song);
}

void refresh(App& app) {
    const core::Song& song = app.doc.song();
    if (g.tool == tt::Tool::Optimize) {
        if (std::shared_ptr<const core::OptimizeResult> r = job().take()) {
            g.preview = tt::optimizePreview(song, *r);
            g.report = fit::makeReport(r->song, r->changes, fit::translate);
            g.working = false;
        }
        if (!g.previewValid || g.previewRevision != app.doc.revision() || g.previewTool != g.tool || !tt::sameSettings(g.previewSettings, g.settings)) {
            if (g.previewTool != g.tool || !g.previewValid) {
                g.preview = tt::Preview();
                g.report = fit::Report();
            }
            fit::OptimizeRequest q;
            q.song = song;
            q.target = g.settings.target;
            q.options = tt::optimizeOptions(g.settings);
            job().ask(std::move(q));
            g.working = true;
            g.previewRevision = app.doc.revision();
            g.previewTool = g.tool;
            g.previewSettings = g.settings;
            g.previewValid = true;
        }
        return;
    }
    if (g.working) {
        job().cancel();
        g.working = false;
    }
    if (!g.previewValid || g.previewRevision != app.doc.revision() || g.previewTool != g.tool || !tt::sameSettings(g.previewSettings, g.settings)) {
        g.preview = tt::preview(g.tool, song, g.settings);
        g.previewRevision = app.doc.revision();
        g.previewTool = g.tool;
        g.previewSettings = g.settings;
        g.previewValid = true;
    }
}

void applyTool(App& app) {
    if (!g.preview.changes || g.working) return;
    core::Song result = g.preview.result.song;
    app.doc.edit(tt::toolUndoLabel(g.tool), [&](core::Song& s) { s = result; });
    app.view.pattern = 0;
    g.settings = tt::defaultsFor(app.doc.song());
    g.previewValid = false;
    stopHearing(app);
    say(TR("Done. Undo (Ctrl+Z) takes it back."));
}

void closeDialog(App& app, bool* open) {
    stopHearing(app);
    if (g.working) job().cancel();
    g.working = false;
    g.opened = false;
    g.previewValid = false;
    *open = false;
}

}  // namespace

void tuneToolsDialog(App& app, bool* open) {
    if (open == nullptr) return;
    const Theme& t = theme();
    const WindowTitle title("Tune tools", "tunetools");
    // For development: EDIFON_TUNETOOLS_DEMO=1 replaces the tune with one that has things to change and to tidy up, at the
    // first time the dialog opens (tests/ui-scripts/tunetools).
    static bool devDone = false;
    if (!devDone) {
        devDone = true;
        if (!browser::environmentValue("EDIFON_TUNETOOLS_DEMO").empty()) {
            app.doc.reset(tt::makeUntidyDemo(), std::string());
            app.view.pattern = 0;
        }
    }
    if (!g.opened) {
        g = State();
        g.opened = true;
        g.tool = (tt::Tool)std::max(0, std::min(tt::kToolCount - 1, app.view.tuneTool));
        g.settings = tt::defaultsFor(app.doc.song());
        ImGui::OpenPopup(title);
    }
    const ImGuiViewport* vp = ImGui::GetMainViewport();
    ImGui::SetNextWindowSize(ImVec2(std::min(px(960.0f), dialogRoom().x), std::min(px(640.0f), dialogRoom().y)), ImGuiCond_Always);
    ImGui::SetNextWindowPos(vp->GetCenter(), ImGuiCond_Always, ImVec2(0.5f, 0.5f));
    if (!ImGui::BeginPopupModal(title, nullptr, ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoMove)) {
        closeDialog(app, open);
        return;
    }
    const core::Song& song = app.doc.song();
    const bool empty = !tt::tuneHasNotes(song);
    if (!empty) refresh(app);

    const float footerH = t.rowHeight * 2.0f + px(30.0f);
    const float navW = px(230.0f);
    const float bodyH = ImGui::GetContentRegionAvail().y - footerH;
    bool closeNow = false;

    if (empty) {
        ImGui::BeginChild("##empty", ImVec2(0, bodyH), ImGuiChildFlags_None);
        heading(TR("Tune tools"));
        wrapped(TR("This tune has no notes yet, so these tools have nothing to work on. Write some in the piano roll, or open a ringtone."), false);
        ImGui::Dummy(ImVec2(0, px(8.0f)));
        if (primaryButton(TR("Open a ringtone..."))) {
            const std::string path = askOpenPath(false);
            if (!path.empty()) {
                requestOpen(path);
                closeNow = true;
            }
        }
        hint(TR("Chooses a ringtone, a MIDI file or a project to open instead of this tune"));
        ImGui::EndChild();
    } else {
        // the tools
        if (song.target.isMidi() && g.tool == tt::Tool::Optimize) g.tool = tt::Tool::Loudness;
        ImGui::BeginChild("##tools", ImVec2(navW, bodyH), ImGuiChildFlags_None, ImGuiWindowFlags_NoScrollbar);
        {
            const ImVec2 p = ImGui::GetCursorScreenPos();
            drawSurface(ImGui::GetWindowDrawList(), p, p + ImVec2(navW, bodyH), Surface::Inset, mix(t.c.inset, t.c.panel, 0.5f), t.rounding);
            ImGui::SetCursorScreenPos(p + ImVec2(px(4.0f), px(4.0f)));
            ImGui::BeginGroup();
            for (int i = 0; i < tt::kToolCount; i++) {
                if (song.target.isMidi() && (tt::Tool)i == tt::Tool::Optimize) continue;  // there is no chip to optimise for
                if (toolRow((tt::Tool)i, g.tool == (tt::Tool)i, navW - px(8.0f)) && g.tool != (tt::Tool)i) {
                    g.tool = (tt::Tool)i;
                    stopHearing(app);
                }
                hint(TR("Chooses this tool; the page at the right shows what it would change"));
                ImGui::Dummy(ImVec2(0, px(2.0f)));
            }
            ImGui::EndGroup();
        }
        ImGui::EndChild();

        ImGui::SameLine(0, px(14.0f));
        ImGui::BeginChild("##page", ImVec2(0, bodyH), ImGuiChildFlags_None);
        switch (g.tool) {
            case tt::Tool::Optimize: optimizePage(song); break;
            case tt::Tool::Loudness: loudnessPage(song); break;
            case tt::Tool::CutFade: cutFadePage(song); break;
            case tt::Tool::Speed: speedPage(song); break;
            case tt::Tool::Transpose: transposePage(song); break;
            case tt::Tool::Tidy: tidyPage(song); break;
        }
        ImGui::EndChild();
    }

    // the buttons
    {
        const ImVec2 p = ImGui::GetCursorScreenPos();
        drawEtchedH(ImGui::GetWindowDrawList(), p.x, p.x + ImGui::GetContentRegionAvail().x, std::floor(p.y + px(4.0f)));
        ImGui::Dummy(ImVec2(0, px(10.0f)));
        const float bh = t.rowHeight + px(2.0f);
        const float bw = px(110.0f);
        const float gap = px(6.0f);
        ImGui::AlignTextToFramePadding();
        if (!empty && ImGui::GetTime() - g.noticeTime < 8.0 && !g.notice.empty()) label(g.notice.c_str());
        else if (!empty && g.preview.changes && !g.working) label(TR("Nothing is changed until you press Apply."));
        else ImGui::Dummy(ImVec2(0, ImGui::GetFrameHeight()));
        const float rowY = ImGui::GetCursorPosY() + px(4.0f);
        ImGui::SetCursorPosY(rowY);
        if (!empty) {
            const bool hearing = app.player.previewing();
            if (hearing) {
                if (iconTextButton(TR("Stop"), Icon::Stop, ImVec2(bw, bh))) stopHearing(app);
                hint(TR("Stops playing"));
            } else if (g.working) {
                ImGui::BeginDisabled();
                iconTextButton(TR("Hear it"), Icon::Play, ImVec2(bw, bh));
                ImGui::EndDisabled();
            } else {
                if (iconTextButton(TR("Hear it"), Icon::Play, ImVec2(bw, bh))) hear(app);
                hint(TR("Plays the tune with this change made, without keeping the change"));
            }
            ImGui::SameLine(0, 0);
        }
        ImGui::SetCursorPosX(ImGui::GetCursorPosX() + ImGui::GetContentRegionAvail().x - bw * 2.0f - gap);
        if (!empty) {
            const bool can = g.preview.changes && !g.working;
            ImGui::BeginDisabled(!can);
            const bool apply = primaryButton(TR("Apply"), ImVec2(bw, bh));
            ImGui::EndDisabled();
            if (!can) ImGui::GetWindowDrawList()->AddRectFilled(ImGui::GetItemRectMin(), ImGui::GetItemRectMax(), withAlpha(t.c.panel, 0.55f), t.rounding);
            hint(can ? TR("Makes the change to the tune, as one step that Undo takes back") : g.working ? TR("Not yet: the change is still being worked out") : TR("Not yet: nothing would change with these settings"));
            if (apply && can) applyTool(app);
        } else {
            ImGui::Dummy(ImVec2(bw, bh));
        }
        ImGui::SameLine(0, gap);
        if (button(TR("Close"), ImVec2(bw, bh))) closeNow = true;
        hint(TR("Closes this dialog and keeps the tune as it is"));
        if (!ImGui::IsAnyItemActive() && ImGui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows) && ImGui::IsKeyPressed(ImGuiKey_Escape, false)) closeNow = true;
    }
    if (closeNow) {
        closeDialog(app, open);
        ImGui::CloseCurrentPopup();
    }
    ImGui::EndPopup();
}

}  // namespace edifon::app
