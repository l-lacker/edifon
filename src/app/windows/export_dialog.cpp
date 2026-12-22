// The Export dialog: every way a tune leaves Edifon, in one place. The kinds of output are listed at the left, the
// options of the chosen kind at the right, what the checks say and a summary line at the bottom, and Export.
//
// What is decided without a window (the numbers, the compile step, the render job) is in export/export_job.h. A sound
// render runs on a thread of its own with an engine host of its own, so the interface never waits for it; the page
// shows its progress and Cancel. For development runs the environment can set EDIFON_EXPORT_FOLDER (write to that
// folder instead of asking with the system's Save dialog) and EDIFON_EXPORT_SLOW_MS (wait this long after each 10 ms
// block, so that a render can be looked at while it runs). See docs/design/ui.md.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

#include "app/settings.h"
#include "app/shell.h"
#include "app/tr.h"
#include "app/windows.h"
#include "app/windows/browser/browser_system.h"
#include "app/windows/chips/chip_rows.h"
#include "app/windows/export/export_job.h"
#include "app/windows/export/ringtone_export.h"
#include "core/convert/fit.h"
#include "core/check/check.h"
#include "imgui.h"
#include "imgui_internal.h"
#include "platform/dialogs.h"
#include "platform/file.h"
#include "platform/path.h"
#include "ui/draw.h"
#include "ui/icons.h"
#include "ui/script_items.h"
#include "ui/theme.h"
#include "ui/widgets.h"

namespace edifon::app {

using namespace edifon::ui;
namespace ex = edifon::app::exporting;

namespace {

enum Kind { KRingtone, KMidi, KWav, KCount };
enum Page { POptions, PRendering, PDone, PFailed };

struct Problem {
    std::string title, text, details;
};

struct State {
    bool opened = false;
    int kind = KRingtone;
    int page = POptions;

    // the options
    int midiFormat = 1;
    bool midiMuted = true;
    bool wavWhole = true;
    int passes = 1;
    bool keepTail = true;

    // the ringtone page
    ex::RingtoneOptions rt;
    ex::RingtoneOptions planOptions;
    ex::RingtonePlan plan;
    bool planValid = false;
    std::uint64_t planRevision = 0;
    bool outRingtone = false;
    bool moreOpen = false;

    ex::RenderJob job;

    // what happened
    std::string outPath;
    std::uint64_t outBytes = 0;
    double outSeconds = 0.0;
    int outTracks = 0;
    bool outWav = false;
    bool truncated = false;
    Problem problem;
    bool cancelledNote = false;

    // worked out once per change
    bool engineOk[2] = {false, false};   // the MA-1 to MA-5 engine, the MA-7 engine
    std::string engineSearched[2];
    bool synthOk = false;
    bool asMidi = false;   // a ringtone whose engine is missing: the synthesizer renders it, as it plays it
    std::uint64_t checksRevision = 0;
    bool checksValid = false;
    int problemCount = 0;
    std::string firstProblem;
    core::CheckSeverity worst = core::CheckSeverity::Advice;
    std::string summaryKey, summary;
    bool summaryOk = true;
    bool emptyTune = false;
};

State g;

std::string fitText(const std::string& text, float maxWidth) {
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

// A warning in the page: a sign and a sentence.
void notice(const char* text, bool bad) {
    const Theme& t = theme();
    const ImVec2 p = ImGui::GetCursorScreenPos();
    const float side = px(16.0f);
    drawIcon(ImGui::GetWindowDrawList(), Icon::Warning, ImVec2(p.x + side * 0.5f, p.y + ImGui::GetTextLineHeight() * 0.5f), side, bad ? t.c.bad : t.c.warn);
    ImGui::Dummy(ImVec2(side + px(6.0f), 0));
    ImGui::SameLine(0, 0);
    ImGui::BeginGroup();
    wrapped(text, false);
    ImGui::EndGroup();
}

const char* chipFamily(engine::Chip chip) {
    return chip == engine::Chip::Ma7 ? TR("MA-7") : TR("MA-1 to MA-5");
}

engine::Chip chipOf(const core::Song& song) {
    if (song.target.isMidi() || g.asMidi) return engine::Chip::Synth;
    return song.target.chip == core::Chip::MA7 ? engine::Chip::Ma7 : engine::Chip::Ma5;
}

// --- one of the kinds at the left ----------------------------------------------------------------------------------

bool kindRow(const char* id, Icon icon, const char* title, const char* description, bool selected, bool enabled, float width, bool locked) {
    ImGuiWindow* window = ImGui::GetCurrentWindow();
    if (window->SkipItems) return false;
    const Theme& t = theme();
    const float pad = px(8.0f);
    const float iconSide = px(22.0f);
    const float textX = pad + iconSide + px(10.0f);
    const float textW = width - textX - pad;
    ImGui::PushFont(t.f.bold, 0.0f);
    const float titleH = ImGui::GetTextLineHeight();
    ImGui::PopFont();
    const float descH = ImGui::CalcTextSize(description, nullptr, false, textW).y;
    const ImVec2 size(width, std::max(pad * 2.0f + titleH + px(2.0f) + descH, px(56.0f)));
    const ImGuiID wid = window->GetID(id);
    const ImRect bb(window->DC.CursorPos, window->DC.CursorPos + size);
    ImGui::ItemSize(size);
    if (!ImGui::ItemAdd(bb, wid)) return false;
    scriptItemLabel(wid, title);  // a script clicks it by its title
    bool hovered = false, held = false;
    const bool pressed = ImGui::ButtonBehavior(bb, wid, &hovered, &held) && !locked;
    ImDrawList* dl = window->DrawList;
    if (selected) drawSurface(dl, bb.Min, bb.Max, Surface::Pressed, enabled ? mix(t.c.raised, t.c.accent, 0.5f) : t.c.raisedHover, t.rounding);
    else if (hovered && !locked) drawSurface(dl, bb.Min, bb.Max, held ? Surface::Pressed : Surface::Raised, t.c.raisedHover, t.rounding);
    ImGui::RenderNavCursor(bb, wid);
    const ImU32 ink = !enabled ? (selected ? t.c.textDim : t.c.textDisabled) : (selected ? t.c.textBright : t.c.text);
    const ImU32 sub = !enabled ? (selected ? t.c.textDim : t.c.textDisabled) : (selected ? t.c.text : t.c.textDim);
    const ImVec2 ic(bb.Min.x + pad + iconSide * 0.5f, bb.Min.y + pad + titleH * 0.5f + px(2.0f));
    if (enabled) drawIcon(dl, icon, ic + ImVec2(0, 1), iconSide, t.c.textShade);
    drawIcon(dl, icon, ic, iconSide, enabled ? (selected ? t.c.textBright : t.c.textDim) : t.c.textDisabled);
    drawTextIn(dl, ImVec2(bb.Min.x + textX, bb.Min.y + pad), ImVec2(bb.Max.x - pad, bb.Min.y + pad + titleH), ink, title, ImVec2(0.0f, 0.5f), t.f.bold);
    dl->AddText(ImGui::GetFont(), ImGui::GetFontSize(), ImVec2(bb.Min.x + textX, bb.Min.y + pad + titleH + px(2.0f)), sub, description, nullptr, textW);
    return pressed;
}

// --- the page's controls -------------------------------------------------------------------------------------------

bool radio(const char* text, bool active, const char* sentence, const char* hintText) {
    const bool pressed = ImGui::RadioButton(text, active);
    hint(hintText);
    ImGui::Indent(px(24.0f));
    wrapped(sentence, true);
    ImGui::Unindent(px(24.0f));
    ImGui::Dummy(ImVec2(0, px(3.0f)));
    return pressed;
}

// --- work that follows the song ------------------------------------------------------------------------------------

void refresh(App& app) {
    const core::Song& song = app.doc.song();
    if (!g.checksValid || g.checksRevision != app.doc.revision()) {
        if (!app.doc.inGesture()) {
            const std::vector<core::Issue> issues = core::checkSong(song);
            g.problemCount = 0;
            g.firstProblem.clear();
            g.worst = core::CheckSeverity::Advice;
            for (const core::Issue& i : issues) {
                if (i.severity == core::CheckSeverity::Advice) continue;
                if (g.problemCount == 0) g.firstProblem = core::issueText(i);
                if (i.severity > g.worst) g.worst = i.severity;
                g.problemCount++;
            }
            g.checksRevision = app.doc.revision();
            g.checksValid = true;
        }
    }
    char key[96];
    std::snprintf(key, sizeof key, "%llu/%d/%d/%d/%d/%d/%d/%d", (unsigned long long)app.doc.revision(), g.kind, g.midiFormat, g.midiMuted ? 1 : 0,
                  g.wavWhole ? 1 : 0, app.view.pattern, g.passes, g.keepTail ? 1 : 0);
    if (g.summaryKey != key) {
        g.summaryKey = key;
        char text[160];
        g.summaryOk = true;
        g.emptyTune = false;
        if (g.kind == KMidi) {
            const ex::MidiPlan p = ex::planMidi(song, g.midiFormat, g.midiMuted);
            g.summaryOk = p.ok;
            std::snprintf(text, sizeof text, TC("%s, %s, %d {#track|tracks}", {p.tracks}).c_str(), ex::formatSize(p.bytes).c_str(), ex::formatDuration(p.seconds).c_str(), p.tracks);
            g.summary = p.ok ? text : TR("The tune cannot be written as a MIDI file.");
        } else if (g.kind == KWav) {
            const ex::WavPlan p = ex::planWav(song, g.wavWhole, app.view.pattern, g.passes, g.keepTail);
            g.emptyTune = p.empty;
            if (p.empty) g.summary = TR("Nothing to render: the tune has no notes.");
            else {
                std::snprintf(text, sizeof text, TR("About %s, %s, 48 kHz stereo"), ex::formatSize(p.bytes).c_str(), ex::formatDuration(p.seconds).c_str());
                g.summary = text;
            }
        } else {
            g.summaryOk = g.planValid && g.plan.ok;
            if (g.planValid) {
                std::snprintf(text, sizeof text, "%s, %s", ex::formatSize(g.plan.bytes.size()).c_str(), ex::formatDuration(g.plan.seconds).c_str());
                g.summary = g.plan.ok ? text : TR("This tune cannot be written as it is: see the note on the right.");
            }
        }
    }
}

// The file the ringtone page would write, made again on a copy whenever the tune or an option changes (it is fast).
void refreshPlan(App& app) {
    if (g.kind != KRingtone || app.doc.inGesture()) return;
    if (g.planValid && g.planRevision == app.doc.revision() && g.planOptions.textCode == g.rt.textCode && g.planOptions.compress == g.rt.compress &&
        g.planOptions.silencedChannels == g.rt.silencedChannels)
        return;
    g.plan = ex::planRingtone(app.doc.song(), g.rt, T);
    g.planOptions = g.rt;
    g.planRevision = app.doc.revision();
    g.planValid = true;
    g.summaryKey.clear();
}

void begin(App& app) {
    g.job.reset();
    g.opened = true;
    g.kind = KRingtone;
    g.planValid = false;
    g.moreOpen = false;
    g.rt = ex::RingtoneOptions();
    g.rt.compress = app.doc.song().target.compress;
    g.page = POptions;
    g.cancelledNote = false;
    g.checksValid = false;
    g.summaryKey.clear();
    for (int i = 0; i < 2; i++) {
        const engine::Chip chip = i == 0 ? engine::Chip::Ma5 : engine::Chip::Ma7;
        g.engineOk[i] = ex::engineAvailable(chip, &g.engineSearched[i]);
    }
    const core::Song& song = app.doc.song();
    g.synthOk = ex::engineAvailable(engine::Chip::Synth, nullptr, playerSynthOptions());
    g.asMidi = !song.target.isMidi() && g.synthOk && !g.engineOk[song.target.chip == core::Chip::MA7 && song.target.phrase == 0 ? 1 : 0];
    if (song.target.isMidi()) g.kind = KMidi;
}

bool engineReady(App& app) {
    const engine::Chip chip = chipOf(app.doc.song());
    if (chip == engine::Chip::Synth) return g.synthOk;
    return g.engineOk[chip == engine::Chip::Ma7 ? 1 : 0];
}

// --- doing it ----------------------------------------------------------------------------------------------------------

void failWith(const char* title, const char* text, const std::string& details) {
    g.problem.title = title;
    g.problem.text = text;
    g.problem.details = details;
    g.page = PFailed;
}

void failureProblem(ex::Failure f, const std::string& detail, engine::Chip chip) {
    switch (f) {
        case ex::Failure::EngineMissing: {
            if (chip == engine::Chip::Synth) {
                failWith(TR("Edifon cannot play: there is no sound bank."), TR("Choose another sound bank in Settings, Sound: a SoundFont (.sf2, .sf3) or a DLS file."), detail);
                break;
            }
            char text[400];
            std::snprintf(text, sizeof text, TR("Edifon makes its sound with Yamaha's own emulator files for the %s chips. They are not part of Edifon. Put them in a folder named engines beside the program and try again."), chipFamily(chip));
            failWith(TR("The sound engine was not found."), text, detail);
            break;
        }
        case ex::Failure::EngineStart:
            failWith(TR("The sound engine would not start."), TR("Its files may be damaged, or of a build that Edifon does not know. The details say which."), detail);
            break;
        case ex::Failure::TuneRefused:
            failWith(TR("The sound engine refused this tune."), TR("The chip's emulator could not load the tune as it is. The Problems window may say what is wrong with it; the details give the engine's own words."), detail);
            break;
        case ex::Failure::EngineStopped:
            failWith(TR("The sound engine stopped in the middle."), TR("Try again. If it happens every time, the tune may hold something the emulator cannot play."), detail);
            break;
        case ex::Failure::WriteFailed:
            failWith(TR("The file could not be saved."), TR("Check that the folder exists, that the disk has room and that the file is not open in another program. The tune is still open here."), detail);
            break;
        default:
            failWith(TR("The export did not finish."), TR("Nothing was saved."), detail);
            break;
    }
}

std::string startFolder(const App& app) {
    const Settings& s = settings();
    if (!s.lastExportFolder.empty() && platform::dirExists(s.lastExportFolder)) return s.lastExportFolder;
    if (!app.doc.path().empty()) return platform::dirName(app.doc.path());
    return s.lastFolder;
}

std::string suggestedName(const App& app) {
    std::string name = app.doc.path().empty() ? app.doc.song().info.title : platform::stem(app.doc.path());
    if (name.empty()) name = TR("Untitled");
    return name;
}

// Where the file goes: the system's Save dialog, or, in a development run, the folder the environment names. ext is the
// extension without its dot: "mid", "wav", "mmf" or "spf".
bool askPath(const App& app, const std::string& ext, std::string* path) {
    const std::string name = suggestedName(app);
    const std::string dev = browser::environmentValue("EDIFON_EXPORT_FOLDER");
    if (!dev.empty()) {
        *path = platform::join(dev, name + "." + ext);
        return true;
    }
    platform::SaveFileOptions o;
    platform::FileFilter filter;
    if (ext == "wav") { o.title = TR("Export sound"); filter.name = TR("WAV sound (*.wav)"); }
    else if (ext == "mmf") { o.title = TR("Export ringtone"); filter.name = TR("Ringtone (*.mmf)"); }
    else if (ext == "spf") { o.title = TR("Export sound effect"); filter.name = TR("Sound effect (*.spf)"); }
    else { o.title = TR("Export MIDI file"); filter.name = TR("MIDI file (*.mid)"); }
    filter.pattern = "*." + ext;
    o.filters.push_back(filter);
    o.defaultExtension = ext;
    o.startDir = startFolder(app);
    o.initialName = name;
    return platform::saveFileDialog(frameNativeWindow(), o, path) && !path->empty();
}

void rememberFolder(const std::string& path) {
    settings().lastExportFolder = platform::dirName(path);
    saveSettingsLater();
}

void exportMidi(App& app) {
    std::vector<std::uint8_t> bytes;
    std::string details;
    int tracks = 0;
    if (!ex::buildMidi(app.doc.song(), g.midiFormat, g.midiMuted, &bytes, &tracks, &details)) {
        failWith(TR("The tune could not be made into a MIDI file."), TR("Something in the tune cannot be written. The details say what."), details);
        return;
    }
    std::string path;
    if (!askPath(app, "mid", &path)) return;
    std::string error;
    if (!platform::writeFileAtomic(path, bytes, &error)) {
        failureProblem(ex::Failure::WriteFailed, path + "\n" + error, engine::Chip::Ma5);
        return;
    }
    rememberFolder(path);
    g.outPath = path;
    g.outBytes = bytes.size();
    g.outTracks = tracks;
    g.outSeconds = app.doc.song().time.ticksToMs(core::songLength(app.doc.song())) / 1000.0;
    g.outWav = false;
    g.outRingtone = false;
    g.truncated = false;
    g.page = PDone;
}

void exportRingtone(App& app) {
    if (!g.planValid || !g.plan.ok) return;
    std::string path;
    if (!askPath(app, g.plan.phrase ? "spf" : "mmf", &path)) return;
    std::string error;
    if (!platform::writeFileAtomic(path, g.plan.bytes, &error)) {
        failureProblem(ex::Failure::WriteFailed, path + "\n" + error, engine::Chip::Ma5);
        return;
    }
    rememberFolder(path);
    g.outPath = path;
    g.outBytes = g.plan.bytes.size();
    g.outSeconds = g.plan.seconds;
    g.outWav = false;
    g.outRingtone = true;
    g.truncated = false;
    g.page = PDone;
}

void exportWav(App& app) {
    const core::Song song = g.asMidi ? core::fitSong(app.doc.song(), core::Target::midi()).song : app.doc.song();
    ex::JobSpec spec;
    spec.tune.synth = playerSynthOptions();
    std::string details;
    if (!ex::compileForEngine(song, g.wavWhole, app.view.pattern, &spec.tune, &details)) {
        failWith(TR("The tune could not be prepared for the sound engine."), TR("Something in the tune cannot be written for it. The details say what."), details);
        return;
    }
    std::string searched;
    if (!ex::engineAvailable(spec.tune.chip, &searched, spec.tune.synth)) {
        failureProblem(ex::Failure::EngineMissing, searched, spec.tune.chip);
        return;
    }
    std::string path;
    if (!askPath(app, "wav", &path)) return;
    const ex::WavPlan plan = ex::planWav(song, g.wavWhole, app.view.pattern, g.passes, g.keepTail);
    spec.makeSource = ex::makeEngineSource;
    spec.passes = g.passes;
    spec.keepTail = g.keepTail;
    spec.outputPath = path;
    spec.expectedMs = (int)(plan.seconds * 1000.0);
    spec.slowMsPerBlock = std::atoi(browser::environmentValue("EDIFON_EXPORT_SLOW_MS").c_str());
    g.job.reset();
    if (!g.job.start(spec)) {
        failWith(TR("The export could not be started."), TR("The program could not make a thread for it. Close other programs and try again."), std::string());
        return;
    }
    g.page = PRendering;
    g.cancelledNote = false;
}

void pollJob(App& app) {
    if (g.page != PRendering) return;
    const ex::JobStatus s = g.job.status();
    if (s.state == ex::JobState::Done) {
        rememberFolder(s.outputPath);
        g.outPath = s.outputPath;
        g.outBytes = s.fileBytes;
        g.outSeconds = s.lengthMs / 1000.0;
        g.outWav = true;
        g.outRingtone = false;
        g.truncated = s.truncated;
        g.page = PDone;
        g.job.reset();
    } else if (s.state == ex::JobState::Failed) {
        failureProblem(s.failure, s.detail, chipOf(app.doc.song()));
        g.job.reset();
    } else if (s.state == ex::JobState::Cancelled) {
        g.cancelledNote = true;
        g.page = POptions;
        g.job.reset();
    }
}

// --- the pages ---------------------------------------------------------------------------------------------------------

// How full the chip's limit is: an inset bar with a lit part, amber near the limit and red above it.
void sizeBar(double fill, float width) {
    const Theme& t = theme();
    ImGuiWindow* window = ImGui::GetCurrentWindow();
    const ImVec2 size(width, t.rowHeight);
    const ImRect bb(window->DC.CursorPos, window->DC.CursorPos + size);
    ImGui::ItemSize(size);
    if (!ImGui::ItemAdd(bb, 0)) return;
    ImDrawList* dl = window->DrawList;
    drawSurface(dl, bb.Min, bb.Max, Surface::Inset, t.c.inset, t.rounding);
    const float inner = px(2.0f);
    const float w = (bb.GetWidth() - inner * 2.0f) * (float)std::max(0.0, std::min(1.0, fill));
    const ImU32 color = fill >= 1.0 ? t.c.bad : (fill >= 0.8 ? t.c.warn : t.c.good);
    if (w >= 1.0f) drawShaded(dl, ImVec2(bb.Min.x + inner, bb.Min.y + inner), ImVec2(bb.Min.x + inner + std::floor(w), bb.Max.y - inner), lighten(color, 0.12f), darken(color, 0.12f), t.rounding * 0.6f);
}

// A caption in the dim colour and its value beside it, in a column of their own.
void factRow(const char* caption, const std::string& value, float valueX, const char* hintText) {
    ImGui::AlignTextToFramePadding();
    label(caption);
    ImGui::SameLine(valueX);
    ImGui::TextUnformatted(value.c_str());
    hint(hintText);
}

void ringtonePage(App& app, bool* closeDialog) {
    const Theme& t = theme();
    const core::Song& song = app.doc.song();
    const bool phrase = song.target.phrase != 0;
    heading(phrase ? TR("Sound effect (SPF)") : TR("Ringtone (MMF)"));
    wrapped(phrase ? TR("A short sound effect file (SMAF Phrase) that phones can play, written for the chip this tune is made for.")
                   : TR("The file a phone plays: an MMF ringtone, written for the chip this tune is made for. The tune is not changed."),
            true);
    section(TR("Written for"));
    ImGui::AlignTextToFramePadding();
    ImGui::PushFont(t.f.bold, 0.0f);
    ImGui::TextUnformatted(chips::chipLabel(song.target).c_str());
    ImGui::PopFont();
    hint(TR("The chip the file is written for: the chip of this tune"));
    ImGui::SameLine(0, px(10.0f));
    if (button(TR("Change..."))) {
        app.view.openChipChooser = true;
        *closeDialog = true;
    }
    hint(TR("Close this dialog and open the chip chooser, where the tune can be made for another chip"));
    if (!g.planValid) return;
    const ex::RingtonePlan& p = g.plan;

    section(TR("What will be written"));
    const float valueX = std::max({ImGui::CalcTextSize(TR("Length")).x, ImGui::CalcTextSize(TR("Voices of its own")).x, ImGui::CalcTextSize(TR("Recorded sounds")).x}) + px(24.0f);
    char text[200];
    const float barW = std::min(px(300.0f), ImGui::GetContentRegionAvail().x - px(8.0f));
    sizeBar(p.fill(), barW);
    hint(TR("How much of the largest file this chip takes the ringtone fills"));
    if (p.sizeLimit > 0) std::snprintf(text, sizeof text, TR("%s of the %s this chip takes"), ex::formatSize(p.bytes.size()).c_str(), ex::formatSize((std::uint64_t)p.sizeLimit).c_str());
    else std::snprintf(text, sizeof text, TR("%s (this chip has no limit that is known)"), ex::formatSize(p.bytes.size()).c_str());
    label(text);
    ImGui::Dummy(ImVec2(0, px(4.0f)));
    factRow(TR("Length"), ex::formatDuration(p.seconds), valueX, TR("How long the tune plays, in minutes and seconds"));
    if (!p.phrase) {
        if (p.voices == 0 && p.voiceBytes > 0) std::snprintf(text, sizeof text, TR("the chip's standard set, taking %s"), ex::formatSize(p.voiceBytes).c_str());
        else std::snprintf(text, sizeof text, p.voices == 0 ? TR("none, the chip's own are used") : TR("%d, taking %s"), p.voices, ex::formatSize(p.voiceBytes).c_str());
        factRow(TR("Voices of its own"), text, valueX, TR("Voices that belong to the tune and are carried in the file, and the room they take"));
        if (p.sounds == 0) std::snprintf(text, sizeof text, "%s", TR("none"));
        else std::snprintf(text, sizeof text, TR("%d, taking %s"), p.sounds, ex::formatSize(p.soundBytes).c_str());
        factRow(TR("Recorded sounds"), text, valueX, TR("Recorded sounds in the tune and the room they take in the file"));
    }

    for (const std::string& line : p.errors) {
        ImGui::Dummy(ImVec2(0, px(4.0f)));
        notice(line.c_str(), true);
    }
    for (const std::string& line : p.notes) {
        ImGui::Dummy(ImVec2(0, px(4.0f)));
        notice(line.c_str(), false);
    }
    const std::vector<const char*> lost = ex::projectOnlyThings(song);
    if (!lost.empty()) {
        std::string list;
        for (const char* l : lost) list += (list.empty() ? "" : ", ") + std::string(TR(l));
        ImGui::Dummy(ImVec2(0, px(6.0f)));
        // in a string: the Russian sentence with two or three items is longer than the 200 bytes of text, and was cut
        // before its advice, possibly in the middle of a letter
        char big[1024];
        std::snprintf(big, sizeof big, TR("A ringtone file cannot keep: %s. Save the tune as a project to keep them."), list.c_str());
        wrapped(big, true);
    }

    ImGui::Dummy(ImVec2(0, px(6.0f)));
    if (ImGui::TreeNodeEx(TR("More"), g.moreOpen ? ImGuiTreeNodeFlags_DefaultOpen : 0)) {
        g.moreOpen = true;
        ImGui::AlignTextToFramePadding();
        label(TR("Text code"));
        ImGui::SameLine(0, px(10.0f));
        ImGui::SetNextItemWidth(px(220.0f));
        if (ImGui::BeginCombo("##textcode", TR(ex::textCodeName(g.rt.textCode)))) {
            for (int i = 0; i < ex::kTextCodeCount; i++)
                if (ImGui::Selectable(TR(ex::textCodeName((ex::TextCode)i)), g.rt.textCode == (ex::TextCode)i)) g.rt.textCode = (ex::TextCode)i;
            ImGui::EndCombo();
        }
        hint(TR("The character code of the title and the other texts in the file. Automatic picks one that holds them all"));
        const bool canCompress = song.target.chip == core::Chip::MA3 && !p.phrase;
        ImGui::BeginDisabled(!canCompress);
        ImGui::Checkbox(TR("Make the file smaller (MA-3)"), &g.rt.compress);
        ImGui::EndDisabled();
        hint(canCompress ? TR("Write the tune's sequence compressed, which the MA-3 reads. The sound does not change") : TR("Only the MA-3 reads a compressed file"));
        ImGui::Checkbox(TR("Write channels that are silenced"), &g.rt.silencedChannels);
        hint(TR("Leave this off to write the tune as you hear it now, without the channels you muted"));
        // TODO(convert2): more choices of the writer (wt/convert2) go here, each with a hint, as fields of RingtoneOptions.
        ImGui::TreePop();
    } else {
        g.moreOpen = false;
    }
}

void midiPage(const core::Song& song) {
    heading(TR("MIDI file"));
    if (song.target.isMidi()) wrapped(TR("A standard MIDI file, which every music program and player reads. It keeps everything of the tune but its patterns and colours, which a project keeps."), true);
    else wrapped(TR("A standard MIDI file, which other music programs and many phones can play. It keeps the notes, the controllers, the tempo and the voices of the chip. It cannot keep the lamp, the motor, loop markers or voices that belong to the tune alone."), true);
    section(TR("Format"));
    if (radio(TR("Format 1: a track for each channel"), g.midiFormat == 1, TR("The usual choice. Music programs show each channel on a row of its own, and channel names are kept."),
              TR("Write one track for each channel, as most programs expect")))
        g.midiFormat = 1;
    if (radio(TR("Format 0: everything in one track"), g.midiFormat == 0, TR("For older phones and players that read only this. The names of the channels are lost."),
              TR("Write the whole tune in one track, as some older phones need")))
        g.midiFormat = 0;
    section(TR("Channels"));
    ImGui::Checkbox(TR("Include channels that are muted"), &g.midiMuted);
    hint(TR("Leave this off to write the tune as you hear it now, without the channels you muted"));
}

void wavPage(App& app) {
    heading(TR("Sound (WAV)"));
    wrapped(chipOf(app.doc.song()) == engine::Chip::Synth ? TR("Plays the tune and saves what you hear, with the sound bank and the effects chosen in Settings, Sound. The file is 16-bit stereo at 48 kHz.")
                                                          : TR("Plays the tune through the chip's own emulator and saves what it sounds like, as a phone would play it. The file is 16-bit stereo at 48 kHz, as the chip makes it."), true);
    if (g.asMidi) {
        ImGui::Dummy(ImVec2(0, px(4.0f)));
        notice(TR("Yamaha's engine for this chip is missing: the tune plays with General MIDI instruments, not as the phone would."), false);
    }
    ImGui::Dummy(ImVec2(0, px(4.0f)));
    const engine::Chip chip = chipOf(app.doc.song());
    if (!engineReady(app) && chip == engine::Chip::Synth) {
        notice(TR("Edifon cannot play: there is no sound bank."), true);
    } else if (!engineReady(app)) {
        char text[400];
        std::snprintf(text, sizeof text, TR("The sound engine for the %s chips was not found, so the sound cannot be rendered. Edifon makes it with Yamaha's own emulator files, which are not part of Edifon. Put them in a folder named engines beside the program."), chipFamily(chip));
        notice(text, true);
    }
    section(TR("What to render"));
    if (ImGui::RadioButton(TR("The whole tune"), g.wavWhole)) g.wavWhole = true;
    hint(TR("Record the tune from the start of the playlist to its end"));
    const core::Pattern* pattern = app.doc.song().pattern(app.view.pattern);
    char text[160];
    std::snprintf(text, sizeof text, TR("Only the pattern being edited (%s)"), pattern != nullptr && !pattern->name.empty() ? pattern->name.c_str() : "?");
    if (ImGui::RadioButton(text, !g.wavWhole)) g.wavWhole = false;
    hint(TR("Record only the pattern the piano roll shows, once"));
    section(TR("Repeats"));
    ImGui::AlignTextToFramePadding();
    label(TR("Play it"));
    ImGui::SameLine();
    if (iconButton("##fewer", Icon::Minus) && g.passes > 1) g.passes--;
    hint(TR("One time fewer"));
    ImGui::SameLine(0, px(4.0f));
    char passes[8];
    std::snprintf(passes, sizeof passes, "%d", g.passes);
    lcd("##passes", passes, 24.0f);
    hint(TR("Choose how many times the tune plays in the file, from 1 to 9"));
    ImGui::SameLine(0, px(4.0f));
    if (iconButton("##more", Icon::Plus) && g.passes < ex::kMaxPasses) g.passes++;
    hint(TR("One time more"));
    ImGui::SameLine(0, px(6.0f));
    ImGui::AlignTextToFramePadding();
    label(g.passes == 1 ? TR("time") : TR("times in a row"));
    section(TR("The end"));
    ImGui::Checkbox(TR("Keep the sound dying away after the end"), &g.keepTail);
    hint(TR("Let the last notes ring out after the end, for up to three seconds"));
    ImGui::Indent(px(24.0f));
    wrapped(TR("Muted channels stay silent in the file."), true);
    ImGui::Unindent(px(24.0f));
    if (g.emptyTune) {
        ImGui::Dummy(ImVec2(0, px(6.0f)));
        notice(TR("The tune has no notes yet, so there is nothing to render. Add some in the piano roll first."), false);
    }
    if (g.cancelledNote) {
        ImGui::Dummy(ImVec2(0, px(6.0f)));
        wrapped(TR("The render was cancelled. Nothing was saved."), true);
    }
}

void progressBar(float fraction, float width) {
    const Theme& t = theme();
    ImGuiWindow* window = ImGui::GetCurrentWindow();
    const ImVec2 size(width, t.rowHeight);
    const ImRect bb(window->DC.CursorPos, window->DC.CursorPos + size);
    ImGui::ItemSize(size);
    if (!ImGui::ItemAdd(bb, 0)) return;
    ImDrawList* dl = window->DrawList;
    drawSurface(dl, bb.Min, bb.Max, Surface::Inset, t.c.inset, t.rounding);
    const float inner = px(2.0f);
    const float w = (bb.GetWidth() - inner * 2.0f) * std::max(0.0f, std::min(1.0f, fraction));
    if (w >= 1.0f)
        drawShaded(dl, ImVec2(bb.Min.x + inner, bb.Min.y + inner), ImVec2(bb.Min.x + inner + std::floor(w), bb.Max.y - inner), lighten(t.c.accent, 0.12f), darken(t.c.accent, 0.12f), t.rounding * 0.6f);
}

void renderingPage() {
    const ex::JobStatus s = g.job.status();
    heading(TR("Rendering the sound"));
    wrapped(TR("The tune is playing and being recorded, faster than it would sound. You can wait here or cancel; nothing is saved until it is done."), true);
    ImGui::Dummy(ImVec2(0, px(10.0f)));
    float fraction = s.expectedMs > 0 ? (float)s.renderedMs / (float)s.expectedMs : 0.0f;
    if (fraction > 0.99f) fraction = 0.99f;
    progressBar(fraction, ImGui::GetContentRegionAvail().x);
    char text[160];
    if (s.renderedMs == 0) std::snprintf(text, sizeof text, "%s", TR("Starting the sound engine..."));
    else std::snprintf(text, sizeof text, TR("%s of about %s"), ex::formatDuration(s.renderedMs / 1000.0).c_str(), ex::formatDuration(s.expectedMs / 1000.0).c_str());
    ImGui::Dummy(ImVec2(0, px(4.0f)));
    label(text);
}

void donePage() {
    const Theme& t = theme();
    heading(g.outRingtone ? (g.plan.phrase ? TR("The sound effect was saved") : TR("The ringtone was saved")) : (g.outWav ? TR("The sound was saved") : TR("The MIDI file was saved")));
    const ImVec2 p = ImGui::GetCursorScreenPos();
    drawIcon(ImGui::GetWindowDrawList(), Icon::Check, ImVec2(p.x + px(8.0f), p.y + ImGui::GetTextLineHeight() * 0.5f), px(16.0f), t.c.good);
    ImGui::Dummy(ImVec2(px(24.0f), 0));
    ImGui::SameLine(0, 0);
    ImGui::BeginGroup();
    wrapped(g.outPath.c_str(), false);
    ImGui::EndGroup();
    ImGui::Dummy(ImVec2(0, px(6.0f)));
    char text[260];
    if (g.outRingtone) std::snprintf(text, sizeof text, "%s, %s", platform::baseName(g.outPath).c_str(), ex::formatSize(g.outBytes).c_str());
    else if (g.outWav) std::snprintf(text, sizeof text, TR("%s, %s, 48 kHz stereo"), ex::formatSize(g.outBytes).c_str(), ex::formatDuration(g.outSeconds).c_str());
    else std::snprintf(text, sizeof text, TC("%s, %s, %d {#track|tracks}", {g.outTracks}).c_str(), ex::formatSize(g.outBytes).c_str(), ex::formatDuration(g.outSeconds).c_str(), g.outTracks);
    label(text);
    if (g.truncated) {
        ImGui::Dummy(ImVec2(0, px(6.0f)));
        char cut[200];
        std::snprintf(cut, sizeof cut, TR("The sound was longer than %d minutes and was cut there, so that the program does not run out of memory."), ex::kMaxMinutes);
        notice(cut, false);
    }
}

void failedPage() {
    notice(g.problem.title.c_str(), true);
    ImGui::Dummy(ImVec2(0, px(4.0f)));
    wrapped(g.problem.text.c_str(), false);
    if (!g.problem.details.empty()) {
        ImGui::Dummy(ImVec2(0, px(6.0f)));
        if (ImGui::TreeNode(TR("Details"))) {
            wrapped(g.problem.details.c_str(), true);
            ImGui::TreePop();
        }
    }
}

// --- the footer --------------------------------------------------------------------------------------------------------

void checksLine(App& app, bool* closeDialog) {
    const Theme& t = theme();
    const float rowH = t.rowHeight;
    const ImVec2 p = ImGui::GetCursorScreenPos();
    const float width = ImGui::GetContentRegionAvail().x;
    const bool any = g.problemCount > 0;
    const ImU32 color = !any ? t.c.good : (g.worst == core::CheckSeverity::Error ? t.c.bad : t.c.warn);
    drawLamp(ImGui::GetWindowDrawList(), ImVec2(p.x + px(6.0f), p.y + rowH * 0.5f), px(4.5f), color, 1.0f);
    float buttonW = 0.0f;
    if (any) buttonW = ImGui::CalcTextSize(TR("Show problems")).x + ImGui::GetStyle().FramePadding.x * 2.0f + px(8.0f);
    std::string text;
    if (!any) text = app.doc.song().target.isMidi() ? TR("The checks found nothing wrong.") : TR("The checks found nothing wrong for this chip.");
    else {
        char buf[320];
        if (g.problemCount == 1) std::snprintf(buf, sizeof buf, TR("1 problem: %s"), g.firstProblem.c_str());
        else std::snprintf(buf, sizeof buf, TC("%d {#problem|problems}: the first is %s", {g.problemCount}).c_str(), g.problemCount, g.firstProblem.c_str());
        text = buf;
    }
    ImGui::SetCursorScreenPos(ImVec2(p.x + px(18.0f), p.y));
    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted(fitText(text, width - px(18.0f) - buttonW - px(8.0f)).c_str());
    hint(TR("What the checks say about the tune for the chip it is written for"));
    if (any) {
        ImGui::SetCursorScreenPos(ImVec2(p.x + width - buttonW, p.y));
        if (button(TR("Show problems"), ImVec2(buttonW, rowH))) {
            app.view.showProblems = true;
            *closeDialog = true;
        }
        hint(TR("Close this and open the Problems window, which shows where each problem is"));
    }
}

}  // namespace

void exportDialog(App& app, bool* open) {
    if (open == nullptr) return;
    const Theme& t = theme();
    const WindowTitle title("Export", "export");
    if (!g.opened) {
        begin(app);
        ImGui::OpenPopup(title);
    }
    const ImGuiViewport* vp = ImGui::GetMainViewport();
    ImGui::SetNextWindowSize(ImVec2(std::min(px(760.0f), dialogRoom().x), std::min(px(520.0f), dialogRoom().y)), ImGuiCond_Always);
    ImGui::SetNextWindowPos(vp->GetCenter(), ImGuiCond_Always, ImVec2(0.5f, 0.5f));
    if (!ImGui::BeginPopupModal(title, nullptr, ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoMove)) {
        g.job.cancel();
        g.opened = false;
        *open = false;
        return;
    }
    refreshPlan(app);
    refresh(app);
    pollJob(app);

    const bool busy = g.page == PRendering;
    const float footerH = t.rowHeight * 3.0f + px(26.0f);
    const float navW = px(236.0f);
    const float bodyH = ImGui::GetContentRegionAvail().y - footerH;

    // the kinds of output
    ImGui::BeginChild("##kinds", ImVec2(navW, bodyH), kDialogChild, ImGuiWindowFlags_NoScrollbar);
    {
        const ImVec2 p = ImGui::GetCursorScreenPos();
        drawSurface(ImGui::GetWindowDrawList(), p, p + ImVec2(navW, bodyH), Surface::Inset, mix(t.c.inset, t.c.panel, 0.5f), t.rounding);
        ImGui::SetCursorScreenPos(p + ImVec2(px(4.0f), px(4.0f)));
        ImGui::BeginGroup();
        struct Item { const char* title; const char* text; Icon icon; bool enabled; const char* hintText; };
        const bool plainTune = app.doc.song().target.isMidi();
        const Item items[KCount] = {
            {app.doc.song().target.phrase != 0 ? TR("Sound effect (SPF)") : TR("Ringtone (MMF)"), TR("The file for the phone, for the chip of this tune"), Icon::Note, true, TR("Save the file a phone plays, written for the chip this tune is made for")},
            {TR("MIDI file"), TR("For other music programs and many phones"), Icon::Keys, true, TR("Save the tune as a standard MIDI file")},
            {TR("Sound (WAV)"), plainTune ? TR("What you hear, as a recording") : TR("What the chip sounds like, as a recording"), Icon::Wave, true,
             plainTune ? TR("Record the tune as it plays and save it as a WAV file") : TR("Record the tune through the chip's own emulator and save it as a WAV file")},
        };
        for (int i = plainTune ? (int)KMidi : 0; i < KCount; i++) {
            if (kindRow(items[i].title, items[i].icon, items[i].title, items[i].text, g.kind == i, items[i].enabled, navW - px(8.0f), busy)) {
                g.kind = i;
                g.cancelledNote = false;
            }
            hint(items[i].hintText);
            ImGui::Dummy(ImVec2(0, px(2.0f)));
        }
        ImGui::EndGroup();
    }
    ImGui::EndChild();

    // the options of the chosen kind, or what is going on
    ImGui::SameLine(0, px(14.0f));
    bool closeFromPage = false;
    ImGui::BeginChild("##page", ImVec2(0, bodyH), kDialogChild, ImGuiWindowFlags_None);
    switch (g.page) {
        case PRendering: renderingPage(); break;
        case PDone: donePage(); break;
        case PFailed: failedPage(); break;
        default:
            if (g.kind == KRingtone) ringtonePage(app, &closeFromPage);
            else if (g.kind == KMidi) midiPage(app.doc.song());
            else wavPage(app);
            break;
    }
    ImGui::EndChild();

    // what the checks say, the summary, and the buttons
    bool closeDialog = closeFromPage;
    {
        const ImVec2 p = ImGui::GetCursorScreenPos();
        drawEtchedH(ImGui::GetWindowDrawList(), p.x, p.x + ImGui::GetContentRegionAvail().x, std::floor(p.y + px(4.0f)));
        ImGui::Dummy(ImVec2(0, px(10.0f)));
        // a tune the exporter refuses gets no green "nothing wrong" line beside the red note (walks r3-06-export)
        if (g.page == POptions && !(g.kind == KRingtone && g.planValid && !g.plan.ok && g.problemCount == 0)) checksLine(app, &closeDialog);
        else ImGui::Dummy(ImVec2(0, t.rowHeight));
        ImGui::Dummy(ImVec2(0, px(2.0f)));

        const float bh = t.rowHeight + px(2.0f);
        const float bw = px(100.0f);
        const float gap = px(6.0f);
        const float rowY = ImGui::GetCursorPosY();
        ImGui::SetCursorPosY(rowY + (bh - ImGui::GetTextLineHeight()) * 0.5f);
        if (g.page == POptions) label(g.summary.c_str());
        else if (g.page == PRendering) label(TR("Rendering. The interface stays free while it runs."));
        ImGui::SetCursorPosY(rowY);

        bool primary = false, closeNow = false, back = false, show = false, cancel = false;
        const bool canExport = g.page == POptions && (g.kind == KRingtone || g.kind == KMidi ? g.summaryOk : (engineReady(app) && !g.emptyTune));
        int buttons = 0;
        if (g.page == POptions) buttons = 2;
        else if (g.page == PRendering) buttons = 1;
        else buttons = (g.page == PDone && g.outRingtone) ? 3 : 2;
        bool hearFile = false;
        const float total = bw * buttons + gap * (buttons - 1) + (buttons == 3 ? px(40.0f) : 0.0f);
        ImGui::SetCursorPosX(ImGui::GetCursorPosX() + ImGui::GetContentRegionAvail().x - total);
        ImGui::SetCursorPosY(rowY);
        if (g.page == POptions) {
            ImGui::BeginDisabled(!canExport);
            primary = primaryButton(TR("Export"), ImVec2(bw, bh)) && canExport;
            ImGui::EndDisabled();
            if (!canExport) ImGui::GetWindowDrawList()->AddRectFilled(ImGui::GetItemRectMin(), ImGui::GetItemRectMax(), withAlpha(t.c.panel, 0.55f), t.rounding);
            hint(canExport ? TR("Choose a file name and save the tune in this form") : TR("Not possible yet: see the note on the right"));
            ImGui::SameLine(0, gap);
            closeNow = button(TR("Close"), ImVec2(bw, bh));
            hint(TR("Close this dialog without exporting"));
        } else if (g.page == PRendering) {
            cancel = button(TR("Cancel"), ImVec2(bw, bh));
            hint(TR("Stop rendering and throw the recording away"));
        } else if (g.page == PDone && g.outRingtone) {
            const bool hearing = app.player.previewing();
            hearFile = iconTextButton(hearing ? TR("Stop") : TR("Hear the file"), hearing ? Icon::Stop : Icon::Play, ImVec2(bw + px(30.0f), bh));
            hint(hearing ? TR("Stop playing") : TR("Play the file that was just written, through the chip's emulator: the proof that the file itself sounds right"));
            ImGui::SameLine(0, gap);
            show = button(TR("Open the folder"), ImVec2(bw + px(10.0f), bh));
            hint(TR("Open the folder with the new file selected"));
            ImGui::SameLine(0, gap);
            closeNow = button(TR("Close"), ImVec2(bw, bh));
            hint(TR("Close this dialog"));
        } else if (g.page == PDone) {
            show = button(TR("Show in folder"), ImVec2(bw, bh));
            hint(TR("Open the folder with the new file selected"));
            ImGui::SameLine(0, gap);
            closeNow = button(TR("Close"), ImVec2(bw, bh));
            hint(TR("Close this dialog"));
        } else {
            back = button(TR("Back"), ImVec2(bw, bh));
            hint(TR("Go back to the options"));
            ImGui::SameLine(0, gap);
            closeNow = button(TR("Close"), ImVec2(bw, bh));
            hint(TR("Close this dialog"));
        }

        // Enter exports (on the result pages it closes), Escape closes; while rendering Escape cancels the render
        const bool enter = dialogEnter(), escape = dialogEscape();
        if (enter && g.page == POptions && canExport) primary = true;
        else if (enter && g.page != POptions && !busy) closeNow = true;
        if (escape && !busy) closeNow = true;
        else if (escape && g.page == PRendering) cancel = true;
        if (primary) {
            if (g.kind == KRingtone) exportRingtone(app);
            else if (g.kind == KMidi) exportMidi(app);
            else if (g.kind == KWav) exportWav(app);
        }
        if (cancel) g.job.cancel();
        if (hearFile) {
            if (app.player.previewing()) app.player.stopPreview();
            else app.player.previewFile(g.outPath);
        }
        if (show) browser::showInExplorer(g.outPath, false);
        if (back) g.page = POptions;
        if (closeNow) closeDialog = true;
    }
    if (closeDialog) {
        if (g.outRingtone && app.player.previewing()) app.player.stopPreview();
        g.job.cancel();
        g.job.reset();
        g.opened = false;
        *open = false;
        ImGui::CloseCurrentPopup();
    }
    ImGui::EndPopup();
}

}  // namespace edifon::app
