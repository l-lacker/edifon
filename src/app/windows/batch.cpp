// The "Convert many files" window: the same steps applied to a list of files, written as another kind of file. At the
// left the files, in the middle what to do (a short list of steps, each with a tick and its few settings, then where
// and how to save), at the right the result of a trial on one file or of the run. The run is on a worker thread
// (batch/batch_model.h); the recipe, the transforms and the runner are core/batch.h. See docs/design/ui.md.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include "app/formats.h"
#include "app/settings.h"
#include "app/shell.h"
#include "app/tr.h"
#include "app/windows.h"
#include "app/windows/batch/batch_model.h"
#include "app/windows/browser/browser_files.h"
#include "app/windows/browser/browser_system.h"
#include "app/windows/chips/chip_rows.h"
#include "app/windows/inspector/inspector_system.h"
#include "imgui.h"
#include "imgui_internal.h"
#include "platform/dialogs.h"
#include "platform/file.h"
#include "platform/path.h"
#include "ui/draw.h"
#include "ui/theme.h"
#include "ui/widgets.h"

namespace edifon::app {

using namespace edifon::ui;
namespace bm = edifon::app::batch;

namespace {

enum class ResultsView { Nothing, Trial, Run };

struct State {
    bm::FileList list;
    bm::Plan plan;
    bool started = false;
    int selected = -1;
    char pattern[128] = {0};
    bool patternSynced = false;

    bm::Job job;
    bool running = false;
    bm::Job::Progress progress;
    std::vector<bm::ResultRow> rows;
    std::size_t done = 0, skipped = 0, failed = 0;
    ResultsView view = ResultsView::Nothing;
    bm::ResultRow trial;
    int pickedRow = -1;
    std::string message;          // a line for the bottom bar: recipe saved, files added ...

    bool dev = false;             // the development switch is set
    int drawnFrame = -1;
    ImVec2 winPos, winSize;
};

State& st() {
    static State s;
    return s;
}

const char* kDropType = "EDIFON_FILE";

// --- adding files ----------------------------------------------------------------------------------------------------------

void addPath(State& s, const std::string& path, int* added) {
    if (platform::dirExists(path)) *added += s.list.addFolder(path, s.plan.subfolders);
    else if (s.list.add(path)) (*added)++;
}

void reportAdded(State& s, int added) {
    char b[96];
    if (added <= 0) s.message = TR("Nothing new to add.");
    else {
        std::snprintf(b, sizeof b, TC("%d {#file|files} added.", {added}).c_str(), added);
        s.message = b;
    }
    s.view = s.view == ResultsView::Run && !s.running ? ResultsView::Nothing : s.view;
}

void chooseFiles(State& s) {
    platform::OpenFileOptions o;
    o.title = TR("Add files");
    o.multiple = true;
    platform::FileFilter known;
    known.name = TR("Ringtones, MIDI files and projects");
    known.pattern = "*.mid;*.midi;*.rmi;*.kar;*.mmf;*.mld;*.pmd;*.cmf;*.imy;*.rtttl;*.rttl;*.rtx;*.xmf;*.mxmf;*.edifon";
    platform::FileFilter any;
    any.name = TR("All files");
    any.pattern = "*.*";
    o.filters = {known, any};
    std::vector<std::string> paths;
    if (!platform::openFileDialog(frameNativeWindow(), o, &paths)) return;
    int added = 0;
    for (const std::string& p : paths) addPath(s, p, &added);
    reportAdded(s, added);
}

void chooseFolderToAdd(State& s) {
    std::string folder;
    if (!platform::chooseFolder(frameNativeWindow(), TR("Choose a folder with the files"), std::string(), &folder)) return;
    int added = 0;
    addPath(s, folder, &added);
    reportAdded(s, added);
}

// --- small pieces -----------------------------------------------------------------------------------------------------------

ImU32 statusColor(core::FileResult::Status st) {
    const Theme& t = theme();
    return st == core::FileResult::Status::Failed ? t.c.bad : (st == core::FileResult::Status::Skipped ? t.c.warn : t.c.good);
}

std::string fitText(const std::string& text, float maxWidth) {
    if (maxWidth <= 0.0f) return std::string();
    if (ImGui::CalcTextSize(text.c_str()).x <= maxWidth) return text;
    std::size_t lo = 0, hi = text.size();
    while (lo < hi) {
        std::size_t mid = (lo + hi + 1) / 2;
        while (mid > lo && (((unsigned char)text[mid]) & 0xC0) == 0x80) mid--;
        if (mid <= lo) break;
        if (ImGui::CalcTextSize((text.substr(0, mid) + "...").c_str()).x <= maxWidth) lo = mid;
        else hi = mid - 1;
    }
    return text.substr(0, lo) + "...";
}

// The next control goes on the same line when it fits, else on the next.
void sameLineIfFits(float nextWidth) {
    const float right = ImGui::GetCursorScreenPos().x + ImGui::GetContentRegionAvail().x;
    if (ImGui::GetItemRectMax().x + ImGui::GetStyle().ItemSpacing.x + nextWidth <= right) ImGui::SameLine();
}

float buttonWidth(const char* text, bool icon) {
    return ImGui::CalcTextSize(text).x + ImGui::GetStyle().FramePadding.x * 2.0f + px(8.0f) + (icon ? px(21.0f) : 0.0f);
}

void dimWrapped(const char* text) {
    chips::wrappedDim(text);
}

void insetBegin(ImVec2 size) {
    const Theme& t = theme();
    const ImVec2 p = ImGui::GetCursorScreenPos();
    drawSurface(ImGui::GetWindowDrawList(), p, p + size, Surface::Inset, t.c.inset, t.rounding);
    ImGui::SetCursorScreenPos(p + ImVec2(1.0f, 1.0f));
}

// A step: its tick, its name and one sentence. Returns true when the tick was changed.
bool stepHeader(const char* id, const char* title, const char* about, bool* on, const char* hintText) {
    const Theme& t = theme();
    ImGui::PushID(id);
    const bool changed = ImGui::Checkbox("##on", on);
    hint(hintText);
    ImGui::SameLine(0, px(4.0f));
    ImGui::PushFont(t.f.bold, 0.0f);
    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted(title);
    ImGui::PopFont();
    hint(hintText);
    ImGui::PopID();
    ImGui::PushStyleColor(ImGuiCol_Text, t.c.textDim);
    ImGui::PushTextWrapPos(0.0f);
    ImGui::SetCursorPosX(ImGui::GetCursorPosX() + px(24.0f));
    ImGui::TextUnformatted(about);
    ImGui::PopTextWrapPos();
    ImGui::PopStyleColor();
    return changed;
}

void stepGap() {
    ImGui::Dummy(ImVec2(0, px(4.0f)));
    const ImVec2 p = ImGui::GetCursorScreenPos();
    drawEtchedH(ImGui::GetWindowDrawList(), p.x, p.x + ImGui::GetContentRegionAvail().x, std::floor(p.y));
    ImGui::Dummy(ImVec2(0, px(6.0f)));
}

// A number the user drags or types: a caption in front, the display, a unit after.
bool number(const char* id, const char* caption, float* value, float lo, float hi, float perPixel, const char* format, float width, const char* unit,
            const char* hintText) {
    ImGui::AlignTextToFramePadding();
    if (caption != nullptr && *caption != 0) {
        label(caption);
        ImGui::SameLine(0, px(6.0f));
    }
    const bool changed = lcdDrag(id, value, lo, hi, perPixel, format, width, nullptr);
    hint(hintText);
    if (unit != nullptr && *unit != 0) {
        ImGui::SameLine(0, px(6.0f));
        ImGui::AlignTextToFramePadding();
        label(unit);
    }
    return changed;
}

// --- the files --------------------------------------------------------------------------------------------------------------

Icon kindIcon(core::FileKind k) {
    switch (k) {
        case core::FileKind::Midi:
        case core::FileKind::Foreign: return Icon::Keys;
        case core::FileKind::Project: return Icon::Playlist;
        case core::FileKind::Smaf: return Icon::Note;
        default: return Icon::File;
    }
}

void drawFiles(State& s, float width, float height) {
    const Theme& t = theme();
    char title[64];
    std::snprintf(title, sizeof title, TR("Files (%u)"), (unsigned)s.list.files().size());
    ImGui::BeginChild("##files", ImVec2(width, height), kDialogChild, ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);
    section(title);
    if (iconTextButton(TR("Add files..."), Icon::Plus)) chooseFiles(s);
    hint(TR("Choose ringtones, MIDI files or projects to add to the list"));
    sameLineIfFits(buttonWidth(TR("Add a folder..."), true));
    if (iconTextButton(TR("Add a folder..."), Icon::Folder)) chooseFolderToAdd(s);
    hint(TR("Add every ringtone, MIDI file and project in a folder"));
    ImGui::Checkbox(TR("With the folders below it"), &s.plan.subfolders);
    hint(TR("Turn this on to add the files in the folders inside it too"));
    const bool has = s.selected >= 0 && s.selected < (int)s.list.files().size();
    ImGui::BeginDisabled(!has);
    if (button(TR("Remove"))) {
        s.list.remove((std::size_t)s.selected);
        s.selected = -1;
    }
    ImGui::EndDisabled();
    hint(TR("Take the chosen file off the list; the file itself stays on the disk"));
    ImGui::SameLine();
    ImGui::BeginDisabled(s.list.files().empty());
    if (button(TR("Clear"))) {
        s.list.clear();
        s.selected = -1;
    }
    ImGui::EndDisabled();
    hint(TR("Take every file off the list"));
    ImGui::Dummy(ImVec2(0, px(2.0f)));

    const ImVec2 avail = ImGui::GetContentRegionAvail();
    insetBegin(avail);
    const float rowH = px(22.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(0, 0));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(px(2.0f), px(2.0f)));
    if (ImGui::BeginChild("##filelist", avail - ImVec2(2.0f, 2.0f), ImGuiChildFlags_None, ImGuiWindowFlags_NoBackground | ImGuiWindowFlags_NoNavInputs)) {
        ImDrawList* dl = ImGui::GetWindowDrawList();
        int remove = -1;
        ImGuiListClipper clipper;
        clipper.Begin((int)s.list.files().size(), rowH);
        while (clipper.Step()) {
            for (int i = clipper.DisplayStart; i < clipper.DisplayEnd; i++) {
                const bm::InputFile& f = s.list.files()[(std::size_t)i];
                const ImVec2 p = ImGui::GetCursorScreenPos();
                const float w = ImGui::GetContentRegionAvail().x;
                ImGui::PushID(i);
                if (ImGui::Selectable("##row", s.selected == i, 0, ImVec2(w, rowH))) s.selected = i;
                if (ImGui::BeginPopupContextItem("##rowmenu")) {
                    s.selected = i;
                    if (ImGui::MenuItem(TR("Remove"))) remove = i;
                    hint(TR("Take this file off the list"));
                    ImGui::EndPopup();
                }
                ImGui::PopID();
                char tip[512];
                if (f.usable) std::snprintf(tip, sizeof tip, "%s. %s", f.path.c_str(), TR("Click to choose it for a trial."));
                else std::snprintf(tip, sizeof tip, "%s. %s.", f.path.c_str(), f.reason.c_str());
                hint(tip);
                const float cy = std::floor(p.y + rowH * 0.5f);
                const ImU32 ink = f.usable ? t.c.text : t.c.textDisabled;
                drawIcon(dl, kindIcon(f.kind), ImVec2(p.x + px(12.0f), cy), px(14.0f), f.usable ? t.c.textDim : t.c.textDisabled);
                const std::string right = f.usable ? core::kindExtension(f.kind) + std::string("  ") + (f.size >= 1024 ? std::to_string(f.size / 1024) + " KB" : std::to_string(f.size) + " B") : f.reason;
                const float rightMax = (w - px(30.0f)) * 0.55f;
                const std::string rightShown = fitText(right, f.usable ? rightMax : (w - px(30.0f)) * 0.5f);
                const float rw = ImGui::CalcTextSize(rightShown.c_str()).x;
                dl->AddText(ImVec2(std::floor(p.x + w - rw - px(6.0f)), std::floor(cy - ImGui::GetFontSize() * 0.5f)), t.c.textDim, rightShown.c_str());
                const std::string name = fitText(f.name, w - px(30.0f) - rw - px(14.0f));
                dl->AddText(ImVec2(p.x + px(24.0f), std::floor(cy - ImGui::GetFontSize() * 0.5f)), ink, name.c_str());
            }
        }
        if (remove >= 0) {
            s.list.remove((std::size_t)remove);
            s.selected = -1;
        }
        if (ImGui::IsWindowFocused() && ImGui::IsKeyPressed(ImGuiKey_Delete) && s.selected >= 0 && s.selected < (int)s.list.files().size()) {
            s.list.remove((std::size_t)s.selected);
            s.selected = -1;
        }
    }
    ImGui::EndChild();
    ImGui::PopStyleVar(2);
    ImGui::EndChild();
}

// --- the steps ----------------------------------------------------------------------------------------------------------------

void fitStep(bm::Plan& p) {
    if (!stepHeader("fit", TR("Fit to a chip"), TR("Changes each tune so that the chosen phone chip can play it."), &p.fit,
                    TR("Fit every tune to a sound chip, and list each change it needs"))) {}
    if (!p.fit) return;
    ImGui::Indent(px(24.0f));
    core::Target& target = p.recipe.fitTarget;
    ImGui::AlignTextToFramePadding();
    label(TR("Chip"));
    ImGui::SameLine(0, px(8.0f));
    for (int i = 0; i < chips::kChipCount; i++) {
        const core::Chip chip = chips::kChips[i];
        const bool enabled = chips::canTarget(chip);
        bool on = target.chip == chip;
        ImGui::PushID(i);
        ImGui::BeginDisabled(!enabled);
        if (toggleButton(core::chipName(chip), &on, ImVec2(px(54.0f), 0)) && on) target = chips::retarget(target, chip);
        ImGui::EndDisabled();
        hint(enabled ? TR("Fit the tunes to this chip") : TR("You can play and import files for this chip, but not write them yet"));
        ImGui::PopID();
        if (i + 1 < chips::kChipCount) ImGui::SameLine(0, px(2.0f));
    }
    chips::modeChoice(&target, px(48.0f));
    dimWrapped(chips::descriptionText(target.chip).c_str());
    ImGui::Checkbox(TR("Optimise for the chip"), &p.recipe.optimize);
    hint(TR("Brings a heavy tune under the chip's limits: keeps the melody, the bass and the beat, and leaves out what is hardly heard. Off: only what the chip cannot play is changed"));
    ImGui::Unindent(px(24.0f));
}

void loudnessStep(bm::Plan& p) {
    stepHeader("loud", TR("Change loudness"), TR("Makes the tunes louder or quieter."), &p.loudness,
               TR("Change how loud every tune is: by a number of decibels, or to a chosen volume"));
    if (!p.loudness) return;
    ImGui::Indent(px(24.0f));
    core::LoudnessOptions& o = p.recipe.loudnessOptions;
    bool relative = !o.absolute;
    bool absolute = o.absolute;
    if (toggleButton(TR("By decibels"), &relative, ImVec2(0, 0)) && relative) o.absolute = false;
    hint(TR("Make every volume louder or quieter by the same number of decibels"));
    ImGui::SameLine(0, px(2.0f));
    if (toggleButton(TR("To a volume"), &absolute, ImVec2(0, 0)) && absolute) o.absolute = true;
    hint(TR("Set the volume to a number from 0 to 127"));
    if (!o.absolute) {
        float db = (float)o.db;
        if (number("##db", TR("Change by"), &db, -60.0f, 60.0f, 0.1f, "%+.1f", 56.0f, TR("dB"), TR("Drag up or down, or double click to type. Below 0 is quieter, above 0 is louder; -6 dB is about half as loud")))
            o.db = (double)std::floor(db * 10.0f + 0.5f) / 10.0;
    } else {
        bool master = o.masterValue >= 0;
        if (ImGui::Checkbox(TR("Master volume"), &master)) o.masterValue = master ? 100 : -1;
        hint(TR("Set the volume of the whole tune"));
        if (master) {
            ImGui::SameLine();
            float v = (float)o.masterValue;
            if (number("##master", "", &v, 0.0f, 127.0f, 0.5f, "%.0f", 34.0f, "", TR("The master volume, from 0 to 127"))) o.masterValue = (int)(v + 0.5f);
        }
        bool channels = o.channelValue >= 0;
        if (ImGui::Checkbox(TR("Volume of every channel"), &channels)) o.channelValue = channels ? 100 : -1;
        hint(TR("Set the volume of every channel that plays, and of every change of volume in it"));
        if (channels) {
            ImGui::SameLine();
            float v = (float)o.channelValue;
            if (number("##channelvol", "", &v, 0.0f, 127.0f, 0.5f, "%.0f", 34.0f, "", TR("The volume of every channel, from 0 to 127"))) o.channelValue = (int)(v + 0.5f);
        }
    }
    ImGui::Unindent(px(24.0f));
}

void cutStep(bm::Plan& p) {
    stepHeader("cut", TR("Cut and fade"), TR("Keeps a part of each tune, adds silence in front, fades the end out."), &p.cut,
               TR("Shorten the tunes, put silence before them or fade them out at the end"));
    if (!p.cut) return;
    ImGui::Indent(px(24.0f));
    core::TrimOptions& tr = p.recipe.trimOptions;
    ImGui::Checkbox(TR("Keep one part"), &p.trim);
    hint(TR("Keep only the part of each tune between two points"));
    if (p.trim) {
        ImGui::Indent(px(20.0f));
        bool seconds = tr.unit != core::TimeUnit::Bars;
        bool bars = !seconds;
        if (toggleButton(TR("Seconds"), &seconds, ImVec2(0, 0)) && seconds) {
            tr.unit = core::TimeUnit::Milliseconds;
            tr.from = 0.0;
            tr.to = -1.0;
        }
        hint(TR("Give the part in seconds"));
        ImGui::SameLine(0, px(2.0f));
        if (toggleButton(TR("Bars"), &bars, ImVec2(0, 0)) && bars) {
            tr.unit = core::TimeUnit::Bars;
            tr.from = 1.0;
            tr.to = -1.0;
        }
        hint(TR("Give the part in bars, counted from 1"));
        const bool inBars = tr.unit == core::TimeUnit::Bars;
        float from = inBars ? (float)tr.from : (float)(tr.from / 1000.0);
        if (number("##from", TR("From"), &from, inBars ? 1.0f : 0.0f, inBars ? 999.0f : 3600.0f, inBars ? 0.1f : 0.05f, inBars ? "%.0f" : "%.2f", 50.0f,
                   inBars ? TR("bar") : TR("s"), TR("Where the kept part starts")))
            tr.from = inBars ? (double)std::floor(from + 0.5f) : (double)from * 1000.0;
        bool toEnd = tr.to < 0.0;
        if (ImGui::Checkbox(TR("Until the end"), &toEnd)) tr.to = toEnd ? -1.0 : (inBars ? tr.from + 3.0 : tr.from + 10000.0);
        hint(TR("Keep everything from the start point to the end of the tune"));
        if (!toEnd) {
            float to = inBars ? (float)tr.to : (float)(tr.to / 1000.0);
            if (number("##to", TR("To"), &to, inBars ? 1.0f : 0.0f, inBars ? 999.0f : 3600.0f, inBars ? 0.1f : 0.05f, inBars ? "%.0f" : "%.2f", 50.0f,
                       inBars ? TR("bar, included") : TR("s"), TR("Where the kept part ends")))
                tr.to = inBars ? (double)std::floor(to + 0.5f) : (double)to * 1000.0;
        }
        ImGui::Unindent(px(20.0f));
    }
    ImGui::Checkbox(TR("Add silence in front"), &p.silence);
    hint(TR("Move everything later by a time of silence"));
    if (p.silence) {
        ImGui::SameLine();
        float sec = (float)(p.recipe.silenceMilliseconds / 1000.0);
        if (number("##silence", "", &sec, 0.0f, 60.0f, 0.02f, "%.2f", 50.0f, TR("s"), TR("How long the silence lasts, in seconds")))
            p.recipe.silenceMilliseconds = (double)sec * 1000.0;
    }
    ImGui::Checkbox(TR("Fade out at the end"), &p.fade);
    hint(TR("Lower the volume of every channel step by step over the last seconds"));
    if (p.fade) {
        ImGui::Indent(px(20.0f));
        float sec = (float)(p.recipe.fadeOptions.milliseconds / 1000.0);
        if (number("##fade", TR("Over the last"), &sec, 0.1f, 60.0f, 0.05f, "%.1f", 44.0f, TR("s"), TR("How long the fade lasts, in seconds")))
            p.recipe.fadeOptions.milliseconds = (double)sec * 1000.0;
        float steps = (float)p.recipe.fadeOptions.steps;
        if (number("##steps", TR("In"), &steps, 1.0f, 127.0f, 0.2f, "%.0f", 34.0f, TR("steps"), TR("How many steps the volume goes down in; more steps sound smoother")))
            p.recipe.fadeOptions.steps = (int)(steps + 0.5f);
        ImGui::Unindent(px(20.0f));
    }
    ImGui::Unindent(px(24.0f));
}

void speedStep(bm::Plan& p) {
    stepHeader("speed", TR("Change speed"), TR("Plays the tunes faster or slower; the notes keep their places in the bars."), &p.speed,
               TR("Change the tempo of every tune by a percentage"));
    if (!p.speed) return;
    ImGui::Indent(px(24.0f));
    float v = (float)p.recipe.speedPercent;
    if (number("##speed", TR("Speed"), &v, 10.0f, 1000.0f, 0.5f, "%.0f", 44.0f, "%", TR("100 is the speed the tunes have now. Above 100 plays faster, below plays slower")))
        p.recipe.speedPercent = (double)std::floor(v + 0.5f);
    static const int quick[] = {50, 75, 125, 150, 200};
    for (int i = 0; i < 5; i++) {
        char b[16];
        std::snprintf(b, sizeof b, "%d %%", quick[i]);
        ImGui::PushID(i);
        if (i == 0) ImGui::SameLine(0, px(10.0f));
        else ImGui::SameLine(0, px(2.0f));
        if (button(b)) p.recipe.speedPercent = quick[i];
        hint(TR("Set this speed"));
        ImGui::PopID();
    }
    ImGui::Unindent(px(24.0f));
}

void transposeStep(bm::Plan& p) {
    stepHeader("transpose", TR("Transpose"), TR("Moves the notes up or down in pitch. Drums stay where they are."), &p.transpose,
               TR("Move the notes of every melody channel by a number of semitones"));
    if (!p.transpose) return;
    ImGui::Indent(px(24.0f));
    float v = (float)p.recipe.semitones;
    if (number("##semi", TR("By"), &v, -120.0f, 120.0f, 0.1f, "%+.0f", 44.0f, TR("semitones"), TR("Drag up or down. Plus is higher, minus is lower; 12 is one octave")))
        p.recipe.semitones = (int)std::floor(v + 0.5f);
    static const int jumps[] = {-12, -1, 1, 12};
    for (int i = 0; i < 4; i++) {
        char b[16];
        std::snprintf(b, sizeof b, "%+d", jumps[i]);
        ImGui::PushID(i);
        ImGui::SameLine(0, i == 0 ? px(10.0f) : px(2.0f));
        if (button(b)) p.recipe.semitones = std::max(-120, std::min(120, p.recipe.semitones + jumps[i]));
        hint(TR("Move the key by this many semitones"));
        ImGui::PopID();
    }
    ImGui::Unindent(px(24.0f));
}

void tidyStep(bm::Plan& p) {
    stepHeader("tidy", TR("Tidy up"), TR("Takes out what a tune does not need."), &p.tidy, TR("Remove leftovers from every tune: empty channels, repeated values, equal voices"));
    if (!p.tidy) return;
    ImGui::Indent(px(24.0f));
    core::TidyOptions& o = p.recipe.tidyOptions;
    ImGui::Checkbox(TR("Empty channels"), &o.emptyChannels);
    hint(TR("Put channels with no notes back to their plain state"));
    ImGui::Checkbox(TR("Repeated controller values"), &o.redundantControls);
    hint(TR("Remove changes of volume, pan and other controllers that repeat the one before"));
    ImGui::Checkbox(TR("Equal voices"), &o.duplicateVoices);
    hint(TR("Make voices that are the same into one"));
    ImGui::Checkbox(TR("Notes with no length"), &o.zeroLengthNotes);
    hint(TR("Remove notes that last no time at all"));
    ImGui::Unindent(px(24.0f));
}

void saveStep(State& s) {
    const Theme& t = theme();
    bm::Plan& p = s.plan;
    core::Recipe& r = p.recipe;
    section(TR("Save as"));
    // the kind
    ImGui::AlignTextToFramePadding();
    label(TR("Kind"));
    ImGui::SameLine(px(96.0f));
    bool first = true;
    for (const Format& f : formats()) {
        if (!first) ImGui::SameLine(0, px(2.0f));
        first = false;
        bool on = r.outputKind == f.kind;
        ImGui::PushID((int)f.kind);
        ImGui::BeginDisabled(!f.canWrite);
        if (toggleButton(formatName(f.kind), &on, ImVec2(0, 0)) && on) r.outputKind = f.kind;
        ImGui::EndDisabled();
        hint(f.canWrite ? TR("Save the results as this kind of file") : TR("You cannot write files of this kind yet"));
        ImGui::PopID();
    }
    // the folder
    ImGui::AlignTextToFramePadding();
    label(TR("Folder"));
    ImGui::SameLine(px(96.0f));
    bool beside = r.outputFolder.empty();
    bool chosen = !beside;
    if (toggleButton(TR("Beside the original"), &beside, ImVec2(0, 0)) && beside) r.outputFolder.clear();
    hint(TR("Save each result in the folder of the file it comes from"));
    ImGui::SameLine(0, px(2.0f));
    if (toggleButton(TR("In one folder"), &chosen, ImVec2(0, 0)) && chosen && r.outputFolder.empty()) {
        std::string folder;
        if (platform::chooseFolder(frameNativeWindow(), TR("Choose the folder for the results"), std::string(), &folder)) r.outputFolder = folder;
    }
    hint(TR("Save every result in one folder that you choose"));
    if (!r.outputFolder.empty()) {
        ImGui::SetCursorPosX(px(96.0f) + ImGui::GetStyle().WindowPadding.x);
        const std::string shown = fitText(r.outputFolder, ImGui::GetContentRegionAvail().x - buttonWidth(TR("Choose..."), false) - px(10.0f));
        ImGui::AlignTextToFramePadding();
        label(shown.c_str());
        hint(r.outputFolder.c_str());
        ImGui::SameLine();
        if (button(TR("Choose..."))) {
            std::string folder;
            if (platform::chooseFolder(frameNativeWindow(), TR("Choose the folder for the results"), r.outputFolder, &folder)) r.outputFolder = folder;
        }
        hint(TR("Choose another folder for the results"));
    }
    // the name
    if (!s.patternSynced) {
        std::snprintf(s.pattern, sizeof s.pattern, "%s", r.namePattern.c_str());
        s.patternSynced = true;
    }
    ImGui::AlignTextToFramePadding();
    label(TR("Name"));
    ImGui::SameLine(px(96.0f));
    ImGui::SetNextItemWidth(std::max(px(120.0f), ImGui::GetContentRegionAvail().x - px(8.0f)));
    if (ImGui::InputText("##pattern", s.pattern, sizeof s.pattern)) r.namePattern = s.pattern;
    hint(TR("Type the name of each result: {name}, {index} and {kind} become the original's name, number and kind"));
    // a live example
    std::string example = "song.mid";
    const std::vector<bm::InputFile>& files = s.list.files();
    std::string source;
    if (s.selected >= 0 && s.selected < (int)files.size() && files[(std::size_t)s.selected].usable) source = files[(std::size_t)s.selected].path;
    else
        for (const bm::InputFile& f : files)
            if (f.usable) {
                source = f.path;
                break;
            }
    std::string line;
    if (!source.empty()) {
        char b[600];
        std::snprintf(b, sizeof b, TR("For example, %s is saved as %s"), platform::baseName(source).c_str(), bm::exampleOutput(p, source, !r.outputFolder.empty()).c_str());
        line = b;
    } else {
        line = TR("Add files to see an example of the name.");
    }
    ImGui::PushStyleColor(ImGuiCol_Text, t.c.textDim);
    ImGui::SetCursorPosX(px(96.0f) + ImGui::GetStyle().WindowPadding.x);
    ImGui::PushTextWrapPos(0.0f);
    ImGui::TextUnformatted(line.c_str());
    ImGui::PopTextWrapPos();
    ImGui::PopStyleColor();
    // when the file exists
    ImGui::AlignTextToFramePadding();
    label(TR("If it exists"));
    ImGui::SameLine(px(96.0f));
    struct Choice { core::OnExists value; const char* text; const char* hintText; };
    const Choice choices[3] = {{core::OnExists::Skip, TR("Skip it"), TR("Leave the old file alone and skip this one")},
                               {core::OnExists::Overwrite, TR("Replace it"), TR("Write over the old file")},
                               {core::OnExists::Number, TR("Add a number"), TR("Keep both: the new file gets a number in its name")}};
    for (int i = 0; i < 3; i++) {
        bool on = r.onExists == choices[i].value;
        ImGui::PushID(i);
        if (i > 0) ImGui::SameLine(0, px(2.0f));
        if (toggleButton(choices[i].text, &on, ImVec2(0, 0)) && on) r.onExists = choices[i].value;
        hint(choices[i].hintText);
        ImGui::PopID();
    }
}

void recipeButtons(State& s) {
    if (button(TR("Save recipe..."))) {
        platform::SaveFileOptions o;
        o.title = TR("Save the recipe");
        platform::FileFilter f;
        f.name = TR("Recipes (*.ini)");
        f.pattern = "*.ini";
        o.filters.push_back(f);
        o.defaultExtension = "ini";
        o.initialName = "recipe.ini";
        std::string path;
        if (platform::saveFileDialog(frameNativeWindow(), o, &path)) {
            std::string error;
            if (bm::savePlanTo(s.plan, path, &error)) s.message = TR("The recipe was saved.");
            else s.message = std::string(TR("The recipe could not be saved: ")) + error;
        }
    }
    hint(TR("Keep the steps and settings in a small file, to use again or with the command line"));
    ImGui::SameLine();
    if (button(TR("Load recipe..."))) {
        platform::OpenFileOptions o;
        o.title = TR("Load a recipe");
        platform::FileFilter f;
        f.name = TR("Recipes (*.ini)");
        f.pattern = "*.ini";
        platform::FileFilter any;
        any.name = TR("All files");
        any.pattern = "*.*";
        o.filters = {f, any};
        std::vector<std::string> paths;
        if (platform::openFileDialog(frameNativeWindow(), o, &paths) && !paths.empty()) {
            std::string error;
            if (bm::loadPlanFrom(paths[0], &s.plan, &error)) {
                s.message = TR("The recipe was loaded.");
                s.patternSynced = false;
            } else {
                s.message = std::string(TR("The recipe could not be loaded: ")) + error;
            }
        }
    }
    hint(TR("Load steps and settings that were saved before"));
}

void drawPlan(State& s, float width, float height) {
    ImGui::BeginChild("##plan", ImVec2(width, height), kDialogChild);
    // what is made and where it goes come first: a beginner reads them before the steps
    saveStep(s);
    ImGui::Dummy(ImVec2(0, px(8.0f)));
    section(TR("What to do"));
    recipeButtons(s);
    ImGui::Dummy(ImVec2(0, px(4.0f)));
    fitStep(s.plan);
    stepGap();
    loudnessStep(s.plan);
    stepGap();
    cutStep(s.plan);
    stepGap();
    speedStep(s.plan);
    stepGap();
    transposeStep(s.plan);
    stepGap();
    tidyStep(s.plan);
    ImGui::Dummy(ImVec2(0, px(6.0f)));
    ImGui::EndChild();
}

// --- the results ---------------------------------------------------------------------------------------------------------------

void changesList(const bm::ResultRow& r, const char* none) {
    const Theme& t = theme();
    ImGui::PushTextWrapPos(0.0f);
    if (r.changes.empty()) {
        ImGui::PushStyleColor(ImGuiCol_Text, t.c.textDim);
        ImGui::TextUnformatted(none);
        ImGui::PopStyleColor();
    }
    for (const std::string& c : r.changes) {
        ImGui::TextUnformatted(c.c_str());
        ImGui::Dummy(ImVec2(0, px(2.0f)));
    }
    for (const std::string& n : r.notes) {
        ImGui::PushStyleColor(ImGuiCol_Text, t.c.warnInk);
        ImGui::TextUnformatted(n.c_str());
        ImGui::PopStyleColor();
    }
    ImGui::PopTextWrapPos();
}

// "It becomes a ringtone for MA-3 of about 4 KB.": what the trial on a file says the file turns into.
std::string becomesText(const bm::ResultRow& r) {
    char text[300];
    const std::string size = r.outputBytes > 0 ? browser::formatSize(r.outputBytes) : std::string("0 B");
    switch (r.outputKind) {
        case core::FileKind::Smaf:
            if (r.hasOutputChip) std::snprintf(text, sizeof text, TR("It becomes a ringtone for %s of about %s."), core::chipName(r.outputChip), size.c_str());
            else std::snprintf(text, sizeof text, TR("It becomes a ringtone of about %s."), size.c_str());
            break;
        case core::FileKind::Midi: std::snprintf(text, sizeof text, TR("It becomes a MIDI file of about %s."), size.c_str()); break;
        case core::FileKind::Project: std::snprintf(text, sizeof text, TR("It becomes a project of about %s."), size.c_str()); break;
        default: std::snprintf(text, sizeof text, "%s", TR("It becomes a file of another kind.")); break;
    }
    return text;
}

void drawResults(State& s, float width, float height) {
    const Theme& t = theme();
    ImGui::BeginChild("##results", ImVec2(width, height), kDialogChild, ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);
    section(TR("Results"));
    if (s.view == ResultsView::Nothing) {
        ImGui::PushStyleColor(ImGuiCol_Text, t.c.textDim);
        ImGui::PushTextWrapPos(0.0f);
        ImGui::TextUnformatted(TR("Nothing has run yet. Choose a file and press Try on one file: it shows what the steps would change and writes nothing. Then press the main button to convert them all."));
        ImGui::PopTextWrapPos();
        ImGui::PopStyleColor();
    } else if (s.view == ResultsView::Trial) {
        ImGui::PushFont(t.f.bold, 0.0f);
        char head[300];
        std::snprintf(head, sizeof head, TR("Trial on %s"), s.trial.name.c_str());
        ImGui::TextUnformatted(fitText(head, ImGui::GetContentRegionAvail().x).c_str());
        ImGui::PopFont();
        ImGui::PushStyleColor(ImGuiCol_Text, t.c.textDim);
        ImGui::TextUnformatted(TR("Nothing was written."));
        ImGui::PopStyleColor();
        ImGui::Dummy(ImVec2(0, px(4.0f)));
        if (s.trial.status == core::FileResult::Status::Failed) {
            ImGui::PushStyleColor(ImGuiCol_Text, t.c.bad);
            ImGui::PushTextWrapPos(0.0f);
            ImGui::TextUnformatted(s.trial.reason.c_str());
            ImGui::PopTextWrapPos();
            ImGui::PopStyleColor();
        } else {
            // what the file becomes, then what changes in the tune
            const std::string becomes = becomesText(s.trial);
            ImGui::PushFont(t.f.bold, 0.0f);
            ImGui::PushTextWrapPos(0.0f);
            ImGui::TextUnformatted(becomes.c_str());
            ImGui::PopTextWrapPos();
            ImGui::PopFont();
            ImGui::Dummy(ImVec2(0, px(4.0f)));
            const bool converts = s.trial.inputKind != s.trial.outputKind;
            if (!s.trial.changes.empty()) label(TR("These things change:"));
            ImGui::BeginChild("##trialchanges", ImVec2(0, 0), ImGuiChildFlags_Borders);
            changesList(s.trial, converts ? TR("The tune itself stays as it is.") : TR("Nothing in this file would change."));
            ImGui::EndChild();
        }
    } else {
        const std::size_t total = s.progress.total;
        char line[200];
        if (s.running) std::snprintf(line, sizeof line, TC("%u of %u {1#file|files} done", {(long long)s.rows.size(), (long long)total}).c_str(), (unsigned)s.rows.size(), (unsigned)total);
        else std::snprintf(line, sizeof line, "%s", bm::summaryLine(s.done, s.skipped, s.failed).c_str());
        ImGui::PushFont(t.f.bold, 0.0f);
        ImGui::TextUnformatted(line);
        ImGui::PopFont();
        const float footer = t.rowHeight + px(8.0f);
        const float detailH = s.pickedRow >= 0 ? std::min(px(150.0f), ImGui::GetContentRegionAvail().y * 0.4f) : 0.0f;
        const ImVec2 avail = ImGui::GetContentRegionAvail();
        const ImVec2 listSize(avail.x, std::max(px(60.0f), avail.y - footer - detailH - (detailH > 0.0f ? px(4.0f) : 0.0f)));
        insetBegin(listSize);
        ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(0, 0));
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(px(2.0f), px(2.0f)));
        if (ImGui::BeginChild("##resultlist", listSize - ImVec2(2.0f, 2.0f), ImGuiChildFlags_None, ImGuiWindowFlags_NoBackground | ImGuiWindowFlags_NoNavInputs)) {
            ImDrawList* dl = ImGui::GetWindowDrawList();
            const float rowH = px(22.0f);
            ImGuiListClipper clipper;
            clipper.Begin((int)s.rows.size(), rowH);
            while (clipper.Step()) {
                for (int i = clipper.DisplayStart; i < clipper.DisplayEnd; i++) {
                    const bm::ResultRow& r = s.rows[(std::size_t)i];
                    const ImVec2 p = ImGui::GetCursorScreenPos();
                    const float w = ImGui::GetContentRegionAvail().x;
                    ImGui::PushID(i);
                    if (ImGui::Selectable("##r", s.pickedRow == i, 0, ImVec2(w, rowH))) s.pickedRow = s.pickedRow == i ? -1 : i;
                    ImGui::PopID();
                    char tip[700];
                    std::snprintf(tip, sizeof tip, "%s. %s", r.reason.c_str(), r.changes.empty() ? TR("Click to see what was done.") : TR("Click to see what was changed."));
                    hint(tip);
                    const float cy = std::floor(p.y + rowH * 0.5f);
                    const Icon icon = r.status == core::FileResult::Status::Done ? Icon::Check : (r.status == core::FileResult::Status::Skipped ? Icon::Info : Icon::Warning);
                    drawIcon(dl, icon, ImVec2(p.x + px(12.0f), cy), px(13.0f), statusColor(r.status));
                    const float half = (w - px(30.0f)) * 0.4f;
                    const std::string name = fitText(r.name, half);
                    dl->AddText(ImVec2(p.x + px(24.0f), std::floor(cy - ImGui::GetFontSize() * 0.5f)), t.c.text, name.c_str());
                    const float rx = p.x + px(24.0f) + half + px(8.0f);
                    const std::string reason = fitText(r.reason, p.x + w - rx - px(6.0f));
                    dl->AddText(ImVec2(rx, std::floor(cy - ImGui::GetFontSize() * 0.5f)), t.c.textDim, reason.c_str());
                }
            }
        }
        ImGui::EndChild();
        ImGui::PopStyleVar(2);
        if (detailH > 0.0f && s.pickedRow >= 0 && s.pickedRow < (int)s.rows.size()) {
            ImGui::Dummy(ImVec2(0, px(2.0f)));
            ImGui::BeginChild("##resultdetail", ImVec2(0, detailH), ImGuiChildFlags_Borders);
            const bm::ResultRow& r = s.rows[(std::size_t)s.pickedRow];
            ImGui::PushStyleColor(ImGuiCol_Text, statusColor(r.status));
            ImGui::PushTextWrapPos(0.0f);
            ImGui::TextUnformatted(r.reason.c_str());
            ImGui::PopTextWrapPos();
            ImGui::PopStyleColor();
            if (!r.output.empty()) {
                ImGui::PushStyleColor(ImGuiCol_Text, t.c.textDim);
                ImGui::PushTextWrapPos(0.0f);
                ImGui::TextUnformatted(r.output.c_str());
                ImGui::PopTextWrapPos();
                ImGui::PopStyleColor();
            }
            ImGui::Dummy(ImVec2(0, px(2.0f)));
            changesList(r, TR("Nothing was changed in this file."));
            ImGui::EndChild();
        }
        std::string folder;
        for (const bm::ResultRow& r : s.rows)
            if (r.status == core::FileResult::Status::Done && !r.output.empty()) {
                folder = platform::dirName(r.output);
                break;
            }
        ImGui::BeginDisabled(folder.empty());
        if (iconTextButton(TR("Open the output folder"), Icon::Folder)) browser::showInExplorer(folder, true);
        ImGui::EndDisabled();
        hint(TR("Show the folder with the finished files in the system's own window"));
    }
    ImGui::EndChild();
}

// --- the bottom bar -------------------------------------------------------------------------------------------------------------

void startRun(State& s) {
    s.rows.clear();
    s.done = s.skipped = s.failed = 0;
    s.pickedRow = -1;
    s.view = ResultsView::Run;
    s.progress = bm::Job::Progress();
    s.progress.total = s.list.usableCount();
    if (s.job.start(s.list.usablePaths(), bm::toRecipe(s.plan))) {
        s.running = true;
        s.message.clear();
        if (!s.dev) bm::saveLastPlan(s.plan);
    } else {
        s.message = TR("The run could not be started.");
    }
}

void drawBar(State& s) {
    const Theme& t = theme();
    const float h = t.rowHeight + px(4.0f);
    const float width = ImGui::GetContentRegionAvail().x;
    if (s.running) {
        if (button(TR("Cancel"), ImVec2(px(90.0f), h))) s.job.cancel();
        hint(TR("Stop after the file being worked on; the files already done stay done"));
        ImGui::SameLine();
        const ImVec2 p = ImGui::GetCursorScreenPos();
        const float barW = std::max(px(100.0f), width - px(110.0f));
        ImGui::Dummy(ImVec2(barW, h));
        hint(TR("How far the run has come"));
        ImDrawList* dl = ImGui::GetWindowDrawList();
        drawSurface(dl, p, p + ImVec2(barW, h), Surface::Inset, t.c.lcdBack, t.rounding);
        const float k = s.progress.total > 0 ? std::min(1.0f, (float)s.rows.size() / (float)s.progress.total) : 0.0f;
        if (k > 0.0f) dl->AddRectFilled(p + ImVec2(2.0f, 2.0f), ImVec2(p.x + 2.0f + (barW - 4.0f) * k, p.y + h - 2.0f), t.c.accent, t.rounding);
        char text[600];
        std::snprintf(text, sizeof text, TR("%u of %u: %s"), (unsigned)s.rows.size() + (s.rows.size() < s.progress.total ? 1u : 0u), (unsigned)s.progress.total,
                      platform::baseName(s.progress.current).c_str());
        drawTextIn(dl, p + ImVec2(px(8.0f), 0), p + ImVec2(barW - px(8.0f), h), t.c.text, fitText(text, barW - px(16.0f)).c_str(), ImVec2(0.0f, 0.5f));
        return;
    }
    const std::size_t n = s.list.usableCount();
    const bool ok = n > 0;
    char run[96];
    // the button says what it makes
    switch (s.plan.recipe.outputKind) {
        case core::FileKind::Smaf: std::snprintf(run, sizeof run, TC("Make %u {#ringtone|ringtones}", {(long long)n}).c_str(), (unsigned)n); break;
        case core::FileKind::Midi: std::snprintf(run, sizeof run, TC("Make %u {#MIDI file|MIDI files}", {(long long)n}).c_str(), (unsigned)n); break;
        case core::FileKind::Project: std::snprintf(run, sizeof run, TC("Make %u {#project|projects}", {(long long)n}).c_str(), (unsigned)n); break;
        default: std::snprintf(run, sizeof run, TC("Convert %u {#file|files}", {(long long)n}).c_str(), (unsigned)n); break;
    }
    const float runW = std::max(px(150.0f), ImGui::CalcTextSize(run).x + px(30.0f));
    const float tryW = buttonWidth(TR("Try on one file"), false) + px(12.0f);
    ImGui::AlignTextToFramePadding();
    const float msgW = std::max(0.0f, width - runW - tryW - px(24.0f));
    const ImVec2 mp = ImGui::GetCursorScreenPos();
    ImGui::Dummy(ImVec2(msgW, h));
    if (!s.message.empty()) {
        drawTextIn(ImGui::GetWindowDrawList(), mp, mp + ImVec2(msgW, h), t.c.textDim, fitText(s.message, msgW).c_str(), ImVec2(0.0f, 0.5f));
        hint(s.message.c_str());
    }
    ImGui::SameLine();
    const bool canTry = ok && (s.selected < 0 || (s.selected < (int)s.list.files().size() && s.list.files()[(std::size_t)s.selected].usable));
    ImGui::BeginDisabled(!canTry);
    if (button(TR("Try on one file"), ImVec2(tryW, h))) {
        std::string path;
        if (s.selected >= 0 && s.selected < (int)s.list.files().size()) path = s.list.files()[(std::size_t)s.selected].path;
        else path = s.list.usablePaths().front();
        s.trial = bm::tryOnFile(path, bm::toRecipe(s.plan));
        s.view = ResultsView::Trial;
        if (!s.dev) bm::saveLastPlan(s.plan);
    }
    ImGui::EndDisabled();
    hint(TR("Try the steps on the chosen file and see what they change, without writing anything"));
    ImGui::SameLine();
    ImGui::BeginDisabled(!ok);
    if ((primaryButton(run, ImVec2(runW, h)) || dialogEnter()) && ok) startRun(s);
    ImGui::EndDisabled();
    hint(ok ? TR("Run the steps on every file in the list and write the results") : TR("Add files first"));
}

// --- an empty window ----------------------------------------------------------------------------------------------------------------

void drawEmpty(State& s) {
    emptySay(TR("Add the files or a folder to convert, or drop them on this window"));
    if (primaryButton(TR("Add files..."), ImVec2(px(180.0f), 0)) || dialogEnter()) chooseFiles(s);
    hint(TR("Choose ringtones, MIDI files or projects to convert"));
    ImGui::SameLine();
    if (button(TR("Add a folder..."), ImVec2(px(160.0f), 0))) chooseFolderToAdd(s);
    hint(TR("Add every ringtone, MIDI file and project in a folder"));
    ImGui::Checkbox(TR("With the folders below it"), &s.plan.subfolders);
    hint(TR("Turn this on to add the files in the folders inside it too"));
    if (!s.message.empty()) {
        ImGui::Dummy(ImVec2(0, px(6.0f)));
        label(s.message.c_str());
    }
    emptyAbout(TR("Here many ringtones, MIDI files and projects are converted in one go: fit to a chip, louder or quieter, cut, faster or slower, in another key, tidied, and saved as another kind of file."));
}

}  // namespace

// --- the window -----------------------------------------------------------------------------------------------------------------

bool batchAcceptDrop(const std::vector<std::string>& paths) {
    State& s = st();
    if (s.drawnFrame < ImGui::GetFrameCount() - 2 || s.running) return false;
    float x = 0.0f, y = 0.0f;
    ImVec2 at = ImGui::GetIO().MousePos;
    if (inspector::clientCursor(frameNativeWindow(), &x, &y)) at = ImVec2(x, y);
    if (at.x < s.winPos.x || at.y < s.winPos.y || at.x >= s.winPos.x + s.winSize.x || at.y >= s.winPos.y + s.winSize.y) return false;
    int added = 0;
    for (const std::string& p : paths) addPath(s, p, &added);
    reportAdded(s, added);
    return true;
}

void batchWindow(App&, bool* open) {
    State& s = st();
    if (!s.started) {
        s.started = true;
        // for development: EDIFON_BATCH_FILES=<file or folder>|<file or folder> fills the list at the start ("-" for no
        // file), and keeps the run from reading or writing the last recipe of the real settings
        const std::string dev = browser::environmentValue("EDIFON_BATCH_FILES");
        s.dev = !dev.empty();
        s.plan = bm::defaultPlan(settings().newTuneChip);
        if (!s.dev) bm::loadLastPlan(&s.plan);
        std::size_t at = 0;
        int added = 0;
        while (!dev.empty() && at <= dev.size()) {
            std::size_t end = dev.find('|', at);
            if (end == std::string::npos) end = dev.size();
            if (end > at && dev.substr(at, end - at) != "-") addPath(s, dev.substr(at, end - at), &added);
            at = end + 1;
        }
    }
    // what the worker has finished
    if (s.running || s.job.running()) {
        std::vector<bm::ResultRow> fresh;
        s.progress = s.job.poll(&fresh);
        for (bm::ResultRow& r : fresh) {
            if (r.status == core::FileResult::Status::Done) s.done++;
            else if (r.status == core::FileResult::Status::Skipped) s.skipped++;
            else s.failed++;
            s.rows.push_back(std::move(r));
        }
        if (!s.progress.running) {
            std::vector<bm::ResultRow> rest;
            s.job.poll(&rest);
            for (bm::ResultRow& r : rest) {
                if (r.status == core::FileResult::Status::Done) s.done++;
                else if (r.status == core::FileResult::Status::Skipped) s.skipped++;
                else s.failed++;
                s.rows.push_back(std::move(r));
            }
            s.running = false;
            bm::sortFailedFirst(&s.rows);
        }
    }

    const ImGuiViewport* vp = ImGui::GetMainViewport();
    ImGui::SetNextWindowSize(ImVec2(std::min(px(1120.0f), vp->WorkSize.x - px(40.0f)), std::min(px(660.0f), vp->WorkSize.y - px(40.0f))), ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowPos(vp->GetCenter(), ImGuiCond_FirstUseEver, ImVec2(0.5f, 0.5f));
    const bool visible = beginWindow(WindowTitle("Convert many files", "batch"), open, ImGuiWindowFlags_NoDocking | ImGuiWindowFlags_NoSavedSettings);
    if (visible) {
        s.drawnFrame = ImGui::GetFrameCount();
        s.winPos = ImGui::GetWindowPos();
        s.winSize = ImGui::GetWindowSize();
        if (s.list.files().empty() && !s.running) {
            drawEmpty(s);
        } else {
            const Theme& t = theme();
            const ImVec2 avail = ImGui::GetContentRegionAvail();
            const float barH = t.rowHeight + px(10.0f);
            const float bodyH = std::max(px(120.0f), avail.y - barH);
            const float gap = px(8.0f);
            const float filesW = std::max(px(230.0f), std::floor(avail.x * 0.27f));
            const float resultsW = std::max(px(230.0f), std::floor(avail.x * 0.29f));
            const float planW = std::max(px(260.0f), avail.x - filesW - resultsW - gap * 2.0f);
            const ImVec2 top = ImGui::GetCursorScreenPos();
            drawFiles(s, filesW, bodyH);
            ImGui::SetCursorScreenPos(ImVec2(top.x + filesW + gap, top.y));
            drawPlan(s, planW, bodyH);
            ImGui::SetCursorScreenPos(ImVec2(top.x + filesW + planW + gap * 2.0f, top.y));
            drawResults(s, resultsW, bodyH);
            ImGui::SetCursorScreenPos(ImVec2(top.x, top.y + bodyH + px(4.0f)));
            drawBar(s);
        }
        // Escape closes it, as every dialog (a run goes on to its end with Cancel only)
        if (!s.running && dialogEscape()) *open = false;
        // files dropped from the browser anywhere on the window
        if (!s.running) {
            const ImRect whole(s.winPos, s.winPos + s.winSize);
            if (ImGui::BeginDragDropTargetCustom(whole, ImGui::GetID("##batchdrop"))) {
                if (const ImGuiPayload* payload = ImGui::AcceptDragDropPayload(kDropType)) {
                    const std::string path((const char*)payload->Data);
                    int added = 0;
                    addPath(s, path, &added);
                    reportAdded(s, added);
                }
                ImGui::EndDragDropTarget();
            }
        }
    }
    ImGui::End();
    if (!*open && !s.running && !s.dev) bm::saveLastPlan(s.plan);
}

}  // namespace edifon::app
