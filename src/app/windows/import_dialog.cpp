#include "app/windows/import_dialog.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

#include "app/files.h"
#include "app/tr.h"
#include "app/windows/browser/browser_system.h"
#include "app/windows/chips/chip_rows.h"
#include "app/windows/fit/fit_report.h"
#include "app/windows/fit/fit_report_ui.h"
#include "app/windows/fit/optimize_job.h"
#include "core/convert/fit.h"
#include "core/convert/smf_words.h"
#include "core/gfx/gtr.h"
#include "core/gfx/gtr_lyrics.h"
#include "core/gfx/gtr_words.h"
#include "core/smf/words.h"
#include "platform/file.h"
#include "imgui.h"
#include "imgui_internal.h"
#include "platform/path.h"
#include "ui/draw.h"
#include "ui/theme.h"
#include "ui/widgets.h"

namespace edifon::app {

using namespace edifon::ui;

namespace {

struct ImportState {
    bool raise = false;
    bool open = false;
    std::string path;
    core::Song source;      // as read, for the chip with the most channels
    int notes = 0, channels = 0;
    core::Target target;    // the phone's chip, as chosen
    core::FitOptions options;
    bool optimize = true;   // more than the fit: what a heavy tune needs to play well (core/convert/optimize.h)
    bool working = false;   // the optimiser's answer is still to come; report and fitted hold the one before
    core::OptimizeNumbers before, after;
    bool details = false;
    fit::Report report;
    core::Song fitted;
    // the words of the file, shown on the phone's screen unless left out (core/convert/smf_words.h)
    core::smf::File midi;
    core::smf::Words words;
    bool wordsOut = false;
    float lineLength = (float)core::kDefaultWordsLineLength;
    core::smf::Charset charset = core::smf::Charset::Auto;
    std::shared_ptr<const core::gfx::GtrTrack> wordsTrack;
    int wordLines = 0;
};
ImportState g;

fit::OptimizeJob& job() {
    static fit::OptimizeJob j;
    return j;
}

void refit() {
    if (!g.optimize) {
        job().cancel();
        g.working = false;
        g.after = core::OptimizeNumbers();
        g.report = fit::fitReport(g.source, g.target, g.options, fit::translate, &g.fitted);
        return;
    }
    fit::OptimizeRequest q;
    q.song = g.source;
    q.target = g.target;
    const core::PolyphonyPolicy policy = q.options.fit.polyphonyPolicy;
    q.options.fit = g.options;
    q.options.fit.polyphonyPolicy = policy;
    // the words are timed from the start of the file, so nothing may be cut in front of them
    q.options.rests = g.wordsOut || !g.words.present();
    q.song.graphics = nullptr;
    job().ask(std::move(q));
    g.working = true;
}

void takeOptimized() {
    if (!g.working) return;
    std::shared_ptr<const core::OptimizeResult> r = job().take();
    if (!r) return;
    g.report = fit::makeReport(r->song, r->changes, fit::translate);
    g.fitted = r->song;
    g.before = r->before;
    g.after = r->after;
    g.working = false;
}

void makeWords() {
    g.words = core::smf::readWords(g.midi, g.charset);
    g.wordsTrack = core::wordsTrack(g.midi, g.words, (int)g.lineLength);
    g.wordLines = 0;
    if (g.wordsTrack)
        for (const core::gfx::GtrSequence& q : g.wordsTrack->sequences) g.wordLines += q.number == 0x20 ? (int)q.events.size() : 0;
}

const char* charsetName(core::smf::Charset c) {
    switch (c) {
        case core::smf::Charset::ShiftJis: return TR("Japanese (Shift-JIS)");
        case core::smf::Charset::Utf8: return TR("Unicode (UTF-8)");
        case core::smf::Charset::Windows1251: return TR("Cyrillic (Windows-1251)");
        case core::smf::Charset::Koi8r: return TR("Cyrillic (KOI8-R)");
        default: return TR("Western (Latin-1)");
    }
}

// The row about the file's words, above the buttons: whether they go to the phone's screen, how long a line is, and
// in which letters they are read when the file does not say.
void wordsRow() {
    const Theme& t = theme();
    ImGui::PushFont(t.f.bold, 0.0f);
    ImGui::TextUnformatted(TR("This file has words: they will be shown on the phone's screen"));
    ImGui::PopFont();
    ImGui::SameLine(0.0f, px(16.0f));
    bool out = g.wordsOut;
    if (ImGui::Checkbox(TR("Leave the words out"), &out)) {
        g.wordsOut = out;
        if (g.optimize) refit();
    }
    hint(TR("Leave the words of the MIDI file off the phone's screen"));
    if (g.wordsOut) return;
    if (!g.words.readable) {
        char line[200];
        std::snprintf(line, sizeof line, TR("The words are in a character set Edifon cannot read (%s), so they are left out."), g.words.charsetName.c_str());
        ImGui::PushStyleColor(ImGuiCol_Text, t.c.warnInk);
        ImGui::TextUnformatted(line);
        ImGui::PopStyleColor();
        return;
    }
    ImGui::AlignTextToFramePadding();
    label(TR("Lines of"));
    ImGui::SameLine(0.0f, px(6.0f));
    if (lcdDrag("##linelength", &g.lineLength, (float)core::gfx::kMinLineLength, (float)core::gfx::kMaxLineLength, 0.1f, "%.0f", 40.0f, TR("places"))) {
        g.lineLength = std::floor(g.lineLength + 0.5f);
        makeWords();
    }
    hint(TR("Drag to set how many letters a line holds; a Japanese character takes two places, and 20 fill a phone's screen"));
    if (!g.words.charsetNamed) {
        ImGui::SameLine(0.0f, px(16.0f));
        ImGui::AlignTextToFramePadding();
        label(TR("Letters"));
        ImGui::SameLine(0.0f, px(6.0f));
        ImGui::SetNextItemWidth(px(200.0f));
        if (ImGui::BeginCombo("##charset", charsetName(g.words.charset))) {
            const core::smf::Charset all[] = {core::smf::Charset::Latin1, core::smf::Charset::Windows1251, core::smf::Charset::Koi8r,
                                              core::smf::Charset::ShiftJis, core::smf::Charset::Utf8};
            for (core::smf::Charset c : all)
                if (ImGui::Selectable(charsetName(c), c == g.words.charset)) {
                    g.charset = c;
                    makeWords();
                }
            ImGui::EndCombo();
        }
        hint(TR("Choose the letters the words were written in; the file does not say, so look at the line below"));
    }
    // what will be on the screen: the first line, and what the phone may not show
    std::string first;
    if (g.wordsTrack)
        for (const core::gfx::GtrSequence& q : g.wordsTrack->sequences)
            if (q.number == 0x20 && !q.events.empty()) {
                core::gfx::WordsEvent w;
                if (core::gfx::readWords(*g.wordsTrack, q.events[0], &w)) first = w.utf8;
            }
    char line[300];
    std::snprintf(line, sizeof line, TC("%d {#line|lines} of words, the first: %s", {g.wordLines}).c_str(), g.wordLines, first.c_str());
    chips::wrappedDim(line);
    if (g.wordsTrack && g.wordsTrack->utf8) {
        ImGui::PushStyleColor(ImGuiCol_Text, t.c.warnInk);
        ImGui::PushTextWrapPos(0.0f);
        ImGui::TextUnformatted(TR("Some letters are not in Shift-JIS, the character set of the first phones with pictures: the words are stored as UTF-8, which later phones read. Which phones show them is not known."));
        ImGui::PopTextWrapPos();
        ImGui::PopStyleColor();
    }
}

void count(const core::Song& song, int* notes, int* channels) {
    *notes = 0;
    *channels = 0;
    for (std::size_t ch = 0; ch < song.channels.size(); ch++) {
        int n = 0;
        for (const std::shared_ptr<const core::Pattern>& p : song.patterns) {
            const core::Part* part = p ? p->part((int)ch) : nullptr;
            if (part != nullptr) n += (int)part->notes.size();
        }
        *notes += n;
        if (n > 0) (*channels)++;
    }
}

void stepCaption(const char* number, const char* text) {
    const Theme& t = theme();
    ImGui::PushFont(t.f.bold, 0.0f);
    const ImVec2 p = ImGui::GetCursorScreenPos();
    const float d = ImGui::GetTextLineHeight() + px(4.0f);
    ImGui::GetWindowDrawList()->AddCircleFilled(p + ImVec2(d * 0.5f, d * 0.5f), d * 0.5f, t.c.accent, 0);
    drawTextIn(ImGui::GetWindowDrawList(), p, p + ImVec2(d, d), t.c.accentText, number, ImVec2(0.5f, 0.5f));
    ImGui::SetCursorScreenPos(p + ImVec2(d + px(8.0f), px(2.0f)));
    ImGui::TextUnformatted(text);
    ImGui::PopFont();
    ImGui::SetCursorScreenPos(ImVec2(p.x, p.y + d + px(4.0f)));
    ImGui::Dummy(ImVec2(0, 0));
}

}  // namespace

void beginMidiImport(App&, const std::string& path) {
    Problem problem;
    core::Song song;
    if (!readMidiForImport(path, &song, &problem)) {
        showProblem(problem);
        return;
    }
    g = ImportState();
    g.path = path;
    g.source = std::move(song);
    count(g.source, &g.notes, &g.channels);
    std::vector<std::uint8_t> bytes;
    if (platform::readFile(path, &bytes, nullptr, 64ull * 1024 * 1024)) g.midi = core::smf::read(core::ByteSpan(bytes));
    makeWords();
    g.target = core::Target();  // MA-3 FM16, the chip most phones of the time have
    refit();
    g.raise = true;
}

void midiImportDialog(App& app) {
    // For development: EDIFON_IMPORT_DEMO=<a MIDI file> raises the dialog for that file at the start, so that it can
    // be looked at without the system's Open dialog (tests/ui-scripts/fit).
    static bool devDone = false;
    if (!devDone) {
        devDone = true;
        const std::string dev = browser::environmentValue("EDIFON_IMPORT_DEMO");
        if (!dev.empty()) beginMidiImport(app, dev);
    }
    const Theme& t = theme();
    char title[200];
    std::snprintf(title, sizeof title, "%s###midiimport", TR("Turn a MIDI file into a ringtone"));
    if (g.raise) {
        ImGui::OpenPopup(title);
        g.raise = false;
        g.open = true;
    }
    if (!g.open) return;
    const ImGuiViewport* vp = ImGui::GetMainViewport();
    const float width = std::min(px(1040.0f), dialogRoom().x);
    const float height = std::min(px(640.0f), dialogRoom().y);
    ImGui::SetNextWindowPos(vp->GetCenter(), ImGuiCond_Always, ImVec2(0.5f, 0.5f));
    ImGui::SetNextWindowSize(ImVec2(width, height), ImGuiCond_Always);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(px(16.0f), px(14.0f)));
    const bool visible = ImGui::BeginPopupModal(title, nullptr, ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoMove);
    ImGui::PopStyleVar();
    if (!visible) {
        g.open = false;
        job().cancel();
        return;
    }
    takeOptimized();
    char text[400];
    std::snprintf(text, sizeof text, TC("%s: %d {1#note|notes} on %d {2#channel|channels}.", {0, g.notes, g.channels}).c_str(), platform::baseName(g.path).c_str(), g.notes, g.channels);
    ImGui::PushFont(t.f.bold, 0.0f);
    ImGui::TextUnformatted(text);
    ImGui::PopFont();
    chips::wrappedDim(TR("Choose the chip of the phone the ringtone is for. Edifon fits the tune to it and shows here what that changes. The MIDI file itself stays as it is."));
    ImGui::Dummy(ImVec2(0, px(6.0f)));

    const bool hasWords = g.words.present();
    const bool wordsWarn = hasWords && !g.wordsOut && g.wordsTrack && g.wordsTrack->utf8;
    const float wordsH = hasWords ? t.rowHeight * 2.0f + ImGui::GetTextLineHeightWithSpacing() * (wordsWarn ? 3.0f : 1.0f) + px(24.0f) : 0.0f;
    const float footer = t.rowHeight + px(2.0f) + px(18.0f) + wordsH;
    const float bodyH = ImGui::GetContentRegionAvail().y - footer;
    const float gap = px(16.0f);
    const float leftW = std::floor(std::min(px(470.0f), (ImGui::GetContentRegionAvail().x - gap) * 0.5f));

    // step 1: the chip
    ImGui::BeginChild("##chips", ImVec2(leftW, bodyH), kDialogChild);
    stepCaption("1", TR("Which chip is the phone's?"));
    const float rowW = ImGui::GetContentRegionAvail().x - ImGui::GetStyle().ScrollbarSize;
    for (core::Chip chip : chips::kChips) {
        const bool current = g.target.chip == chip;
        const bool enabled = chips::canTarget(chip);
        if (chips::chipRow(chip, current, enabled, rowW) && !current) {
            g.target = chips::retarget(g.target, chip);
            refit();
        }
        hint(enabled ? TR("Make the ringtone for this chip; the list at the right shows what changes") : TR("MA-1 files can be played and imported, but not yet written"));
        if (g.target.chip == chip && core::modeCount(chip) > 1) {
            ImGui::Indent(px(38.0f));
            if (chips::modeChoice(&g.target, ImGui::CalcTextSize(TR("Mode")).x + px(10.0f))) refit();
            ImGui::Unindent(px(38.0f));
            ImGui::Dummy(ImVec2(0, px(4.0f)));
        }
        ImGui::Dummy(ImVec2(0, px(1.0f)));
    }
    ImGui::EndChild();

    // step 2: what will change
    ImGui::SameLine(0, gap);
    ImGui::BeginChild("##changes", ImVec2(0, bodyH), kDialogChild);
    stepCaption("2", TR("What will change"));
    if (ImGui::Checkbox(TR("Optimise for the chip"), &g.optimize)) refit();
    hint(TR("Brings a heavy tune under the chip's limits: keeps the melody, the bass and the beat, and leaves out what is hardly heard. Off: only what the chip cannot play is changed"));
    const bool first = g.working && g.fitted.patterns.empty();
    if (g.working) std::snprintf(text, sizeof text, "%s", TR("Working it out..."));
    else std::snprintf(text, sizeof text, g.report.empty() ? TR("The tune plays on %s as it is.") : TR("So that the tune plays on %s:"), fit::targetName(g.optimize && !g.working ? g.fitted.target : g.target).c_str());
    chips::wrappedDim(text);
    if (g.optimize && !first && g.after.notes > 0) {
        std::string size;
        if (g.after.fileBytes >= 0) {
            char kb[64];
            std::snprintf(kb, sizeof kb, TR(", file of %.1f KB"), (double)g.after.fileBytes / 1024.0);
            size = kb;
        }
        std::snprintf(text, sizeof text, TR("Notes: %lld before, %lld after. At once: %d before, %d after%s."), g.before.notes, g.after.notes, g.before.polyphony, g.after.polyphony, size.c_str());
        chips::wrappedDim(text);
    }
    const float detailsH = g.details ? (t.rowHeight + px(4.0f)) * (float)((fit::fitSwitches().size() + 1) / 2 + 1) : t.rowHeight + px(4.0f);
    ImGui::BeginDisabled(g.working);
    if (!first) fit::drawReport(g.report, std::max(px(80.0f), ImGui::GetContentRegionAvail().y - detailsH - px(4.0f) - ImGui::GetStyle().ItemSpacing.y * 3.0f));
    ImGui::EndDisabled();
    ImGui::Dummy(ImVec2(0, px(4.0f)));
    if (fit::detailsFold(&g.options, &g.details)) refit();
    ImGui::EndChild();

    // the words
    if (hasWords) {
        ImGui::Dummy(ImVec2(0, px(6.0f)));
        ImGui::BeginChild("##words", ImVec2(0, wordsH - px(6.0f) - ImGui::GetStyle().ItemSpacing.y * 2.0f), ImGuiChildFlags_None);
        wordsRow();
        ImGui::EndChild();
    }

    // the buttons
    ImGui::Dummy(ImVec2(0, px(6.0f)));
    const float bw = px(150.0f), bgap = px(6.0f), nowW = px(190.0f);
    ImGui::SetCursorPosX(ImGui::GetWindowWidth() - bw * 2.0f - nowW - bgap * 2.0f - px(16.0f));
    bool close = false;
    // For people who only want the file: the tune opens and the Export dialog at once (walks r3-02-ma2)
    // the words as chosen here, for both ways of opening (the tune was read with them, at the default length and
    // letters; review 6 found the first button opening it so, whatever the row of words said)
    auto withWords = []() {
        g.fitted.graphics = g.wordsOut ? nullptr : g.wordsTrack;
        return std::move(g.fitted);
    };
    ImGui::BeginDisabled(g.working);
    if (button(TR("Make the ringtone now..."), ImVec2(nowW, 0))) {
        openImportedSong(app, withWords(), g.path);
        app.view.showExport = true;
        app.view.showProblems = false;  // the Export dialog is on top and says what stops it
        close = true;
    }
    hint(TR("Open the tune fitted to this chip and go straight to Export, to save the ringtone file"));
    ImGui::SameLine(0, bgap);
    if (primaryButton(TR("Open the tune"), ImVec2(bw, 0)) || (!g.working && dialogEnter())) {
        openImportedSong(app, withWords(), g.path);
        close = true;
    }
    hint(TR("Open the tune fitted to this chip as a new, unsaved tune. The Problems window lists what is still open"));
    ImGui::EndDisabled();
    ImGui::SameLine(0, bgap);
    if (button(TR("Cancel"), ImVec2(bw, 0)) || dialogEscape()) close = true;
    hint(TR("Leave the MIDI file and go back"));
    if (close) {
        job().cancel();
        g = ImportState();
        ImGui::CloseCurrentPopup();
    }
    ImGui::EndPopup();
}

}  // namespace edifon::app
