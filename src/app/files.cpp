#include "app/files.h"
#include "app/files_ringtone.h"

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <deque>

#include "app/settings.h"
#include "app/shell.h"
#include "app/tr.h"
#include "app/windows/browser/browser_files.h"
#include "app/windows/export/ringtone_export.h"
#include "core/convert/fit.h"
#include "core/convert/midi_file.h"
#include "core/findings.h"
#include "core/foreign/foreign.h"
#include "core/convert/smf_export.h"
#include "core/project/project.h"
#include "core/smf/smf.h"
#include "imgui.h"
#include "platform/dialogs.h"
#include "platform/file.h"
#include "platform/path.h"
#include "platform/thread.h"
#include "ui/theme.h"
#include "ui/widgets.h"

#include "core/convert/smf_import.h"
#define EDIFON_HAVE_SMF_IMPORT 1

namespace edifon::app {

using namespace edifon::ui;

namespace {

Problem g_problem;
bool g_problemRaise = false;
std::string g_openRequest;

// What a project file holds that this version does not know (keys and pieces of a newer minor version): kept for as long
// as the document it was read with is open, and written back by the next project save.
core::ProjectExtras g_extras;
std::uint64_t g_extrasGeneration = 0;

// The phrase file the document was opened from, for writing it back byte for byte while nothing changed (a
// ringtone carries its file in Song::source; a phrase song does not yet).
std::string g_phrasePath;
// the ringtone just opened whose tempo could not be told, for the status bar's notice (empty: none)
std::string g_tempoNotice;
std::vector<std::uint8_t> g_phraseBytes;

std::string findingsText(const core::Findings& findings) {
    std::string out;
    for (const core::Finding& f : findings.all()) {
        out += f.severity == core::Severity::Error ? "error  " : (f.severity == core::Severity::Warning ? "warning  " : "note  ");
        out += f.code;
        if (!f.detail.empty()) out += ": " + f.detail;
        out += "\n";
    }
    return out;
}

}  // namespace

// The name of a ringtone format of another maker, by the file's first bytes or else by its name; "" when it is none.
std::string foreignRingtoneName(const std::vector<std::uint8_t>& b, const std::string& path) {
    auto starts = [&](const char* magic) { return b.size() >= std::strlen(magic) && std::memcmp(b.data(), magic, std::strlen(magic)) == 0; };
    if (starts("MCDF")) return "Cyara melody";
    if (starts("mfmp")) return "MFM (Faith)";
    return browser::foreignKindName(path);
}

namespace {

// The paths other processes handed over, checked on a thread of their own. Never destroyed: a thread stuck on a share that
// does not answer must not keep the program from ending.
struct Forwarded {
    platform::Mutex lock;
    platform::Event work;
    platform::Thread thread;
    std::deque<std::string> waiting;  // to be looked at
    std::deque<std::string> ready;    // found to be files
    bool started = false;
    Forwarded() : work(false, false) {}
};

Forwarded& forwarded() {
    static Forwarded* f = new Forwarded;
    return *f;
}

void forwardedWorker() {
    Forwarded& f = forwarded();
    for (;;) {
        f.work.wait();
        for (;;) {
            std::string path;
            {
                platform::LockGuard g(f.lock);
                if (f.waiting.empty()) break;
                path = f.waiting.front();
                f.waiting.pop_front();
            }
            const bool isFile = platform::fileExists(path);  // may take as long as the network takes
            platform::LockGuard g(f.lock);
            if (isFile && f.ready.size() < 16) f.ready.push_back(path);
        }
    }
}

}  // namespace

void requestOpen(const std::string& path) {
    g_openRequest = path;
}

void requestOpenForwarded(const std::string& path) {
    Forwarded& f = forwarded();
    {
        platform::LockGuard g(f.lock);
        if (f.waiting.size() >= 16) return;
        f.waiting.push_back(path);
        if (!f.started) f.started = f.thread.start(forwardedWorker, "forwarded paths");
        if (!f.started) {
            f.waiting.pop_back();
            return;
        }
    }
    f.work.set();
}

std::string takeOpenRequest() {
    std::string path;
    path.swap(g_openRequest);
    if (!path.empty()) return path;
    Forwarded& f = forwarded();
    platform::LockGuard g(f.lock);
    if (!f.ready.empty()) {
        path = f.ready.front();
        f.ready.pop_front();
    }
    return path;
}

FileKind sniffFile(const std::vector<std::uint8_t>& b, const std::string& path) {
    auto starts = [&](const char* magic) { return b.size() >= std::strlen(magic) && std::memcmp(b.data(), magic, std::strlen(magic)) == 0; };
    if (starts("MMMD")) return FileKind::Smaf;
    if (starts("MThd")) return FileKind::Midi;
    if (starts("RIFF") && b.size() >= 12) {
        if (std::memcmp(b.data() + 8, "RMID", 4) == 0) return FileKind::Midi;
        if (std::memcmp(b.data() + 8, "WAVE", 4) == 0) return FileKind::Wave;
    }
    if (starts("FORM") && b.size() >= 12 && std::memcmp(b.data() + 8, "AIF", 3) == 0) return FileKind::Wave;
    if (starts("EDIFON")) return FileKind::Project;
    if (core::foreignKind(core::ByteSpan(b)) != core::ForeignKind::None) return FileKind::Foreign;
    const std::string ext = platform::extension(path);
    if (ext == ".mmf" || ext == ".smaf" || ext == ".spf") return FileKind::Smaf;
    if (ext == ".mid" || ext == ".midi" || ext == ".rmi" || ext == ".kar") return FileKind::Midi;
    if (ext == ".edifon") return FileKind::Project;
    if (ext == ".wav" || ext == ".aif" || ext == ".aiff") return FileKind::Wave;
    return FileKind::Unknown;
}

bool readMidiForImport(const std::string& path, core::Song* out, Problem* problem) {
    Problem local;
    Problem& p = problem != nullptr ? *problem : local;
    p = Problem();
    std::vector<std::uint8_t> bytes;
    std::string error;
    if (!platform::readFile(path, &bytes, &error, 64ull * 1024 * 1024)) {
        p.title = TR("The file could not be read.");
        p.text = TR("Check that it still exists and that another program is not holding it.");
        p.details = path + "\n" + error;
        return false;
    }
    if (sniffFile(bytes, path) == FileKind::Foreign) {
        core::Findings found;
        *out = core::readForeign(core::ByteSpan(bytes), &found);
        if (!found.hasErrors()) {
            if (out->info.title.empty()) out->info.title = platform::stem(path);
            return true;
        }
    }
    if (sniffFile(bytes, path) != FileKind::Midi) {
        p.title = TR("This is not a MIDI file.");
        p.text = TR("Choose a file that ends in .mid. Ringtones and projects open with File, Open.");
        p.details = path;
        return false;
    }
    core::Findings findings;
    const core::smf::File midi = core::smf::read(core::ByteSpan(bytes), &findings);
    if (!findings.hasErrors()) {
        core::SmfImportOptions options;
        options.target.chip = core::Chip::MA7;  // the most channels: the fit to the phone's chip decides what moves
        *out = core::importSmf(midi, options, &findings);
    }
    if (findings.hasErrors()) {
        p.title = TR("This MIDI file could not be read.");
        p.text = TR("It may be damaged or cut short. Try saving it again from the program that made it.");
        p.details = path + "\n" + findingsText(findings);
        return false;
    }
    if (out->info.title.empty()) out->info.title = platform::stem(path);
    return true;
}

void openImportedSong(App& app, core::Song song, const std::string& midiPath) {
    if (song.info.title.empty()) song.info.title = platform::stem(midiPath);
    app.doc.reset(std::move(song), std::string());
    app.view.pattern = 0;
    app.view.channel = 0;
    for (std::size_t i = 0; i < app.doc.song().channels.size(); i++)
        if (!app.doc.song().patterns.empty() && app.doc.song().patterns[0]->part((int)i) != nullptr) {
            app.view.channel = (int)i;
            break;
        }
    app.player.reset();  // a new document: back to the start, as openDocument does (stop kept the old tune's place)
    app.haveDocument = true;
    app.view.showProblems = true;  // what the fit could not settle is listed there
}

bool openDocument(App& app, const std::string& path, Problem* problem) {
    Problem local;
    Problem& p = problem != nullptr ? *problem : local;
    p = Problem();
    const std::string name = platform::baseName(path);
    std::vector<std::uint8_t> bytes;
    std::string error;
    if (!platform::readFile(path, &bytes, &error, 64ull * 1024 * 1024)) {
        p.title = TR("The file could not be read.");
        p.text = TR("Check that it still exists and that another program is not holding it.");
        p.details = path + "\n" + error;
        return false;
    }
    const FileKind kind = sniffFile(bytes, path);
    core::Findings findings;
    core::Song song;
    bool ok = false;
    bool phrase = false;
    bool tempoTold = true;
    core::ProjectExtras loadedExtras;
    switch (kind) {
        case FileKind::Midi: {
#ifdef EDIFON_HAVE_SMF_IMPORT
            // as the MIDI tune it is; "Turn a MIDI file into a ringtone" fits it to a chip
            song = core::readMidiTune(core::ByteSpan(bytes), &findings);
            ok = !findings.hasErrors();
            if (!ok) {
                p.title = TR("This MIDI file could not be read.");
                p.text = TR("It may be damaged or cut short. Try saving it again from the program that made it.");
            }
#else
            p.title = TR("MIDI files cannot be opened yet.");
            p.text = TR("This part of the program is still being built.");
#endif
            break;
        }
        case FileKind::Foreign:
            song = core::readForeign(core::ByteSpan(bytes), &findings);
            ok = !findings.hasErrors();
            if (!ok) {
                char title[200];
                std::snprintf(title, sizeof title, TR("This %s file could not be read."), core::foreignKindName(core::foreignKind(core::ByteSpan(bytes))));
                p.title = title;
                p.text = findings.has("foreign.no_notes") ? TR("It has no notes, only sounds or pictures that a MIDI tune cannot hold.") : TR("It may be damaged or cut short.");
            }
            break;
        case FileKind::Smaf:
            ok = readRingtone(bytes, &song, &findings, &phrase, &tempoTold);
            if (!ok) {
                p.title = TR("This ringtone could not be read.");
                p.text = TR("It may be damaged or cut short. The Inspector (F12) shows what is inside the file.");
            }
            break;
        case FileKind::Wave:
            p.title = TR("This is a sound recording, not a tune.");
            p.text = TR("Open or start a tune first, then drop the recording onto its playlist.");
            break;
        case FileKind::Project:
            song = core::loadProject(core::ByteSpan(bytes), &findings, &loadedExtras);
            ok = !findings.hasErrors();
            if (!ok) {
                p.title = TR("This project could not be read.");
                p.text = TR("It may be damaged, cut short, or made by a newer version of Edifon.");
            }
            break;
        case FileKind::Unknown: {
            const std::string other = foreignRingtoneName(bytes, path);
            if (!other.empty()) {
                // a ringtone of a Japanese phone maker's own format: say what it is, and what Edifon works with
                char title[200];
                std::snprintf(title, sizeof title, TR("This is a ringtone in the %s format."), other.c_str());
                p.title = title;
                p.text = TR("Nobody has published how this format is built, so Edifon cannot read it.");
                break;
            }
            p.title = TR("Edifon does not know this kind of file.");
            p.text = TR("It opens MIDI files, ringtones (.mmf .mld .pmd .imy .rtttl .xmf), sound effects (.spf) and its own projects (.edifon).");
            break;
        }
    }
    if (!ok) {
        p.details = path + "\n" + findingsText(findings);
        return false;
    }
    if (song.info.title.empty()) song.info.title = platform::stem(path);
    app.doc.reset(std::move(song), path);
    g_extras = kind == FileKind::Project ? loadedExtras : core::ProjectExtras();
    g_extrasGeneration = app.doc.generation();
    g_phrasePath = phrase ? path : std::string();
    if (phrase) g_phraseBytes = bytes;
    else g_phraseBytes.clear();
    app.view.pattern = 0;
    app.view.channel = 0;
    for (std::size_t i = 0; i < app.doc.song().channels.size(); i++)
        if (app.doc.song().patterns[0]->part((int)i) != nullptr) {
            app.view.channel = (int)i;
            break;
        }
    app.player.reset();
    app.haveDocument = true;
    g_tempoNotice = tempoTold ? std::string() : path;
    addRecentFile(path);
    saveSettingsLater();
    return true;
}

std::string tempoNotice() {
    return g_tempoNotice;
}

void clearTempoNotice() {
    g_tempoNotice.clear();
}

SaveKind saveKindOf(const std::string& path) {
    const std::string ext = platform::extension(path);
    if (ext == ".mid" || ext == ".midi" || ext == ".rmi" || ext == ".kar") return SaveKind::Midi;
    if (ext == ".mmf" || ext == ".smaf") return SaveKind::Ringtone;
    if (ext == ".spf") return SaveKind::Phrase;
    return SaveKind::Project;
}

std::string projectPartsNotSaved(const core::Findings& findings) {
    // what project_ext.cpp could not write; the file then holds the tune without it (samples and scripts are written
    // since format 1.3, and give these codes only when their pieces could not be added)
    static const char* const kinds[][2] = {{"project.voice_not_saved", "the song's own voices"},
                                           {"project.sample_not_saved", "samples"},
                                           {"project.script_not_saved", "speech scripts"}};
    std::string out;
    for (const auto& k : kinds) {
        bool found = false;
        for (const core::Finding& f : findings.all()) found = found || f.code == k[0];
        if (!found) continue;
        if (!out.empty()) out += ", ";
        out += k[1];
    }
    return out;
}

bool saveDocument(App& app, const std::string& path, SaveKind kind, Problem* problem) {
    Problem local;
    Problem& p = problem != nullptr ? *problem : local;
    p = Problem();
    core::Findings findings;
    std::vector<std::uint8_t> bytes;
    if (kind == SaveKind::Project) bytes = core::saveProject(app.doc.song(), g_extrasGeneration == app.doc.generation() ? &g_extras : nullptr, &findings);
    else if ((kind == SaveKind::Ringtone || kind == SaveKind::Phrase) && app.doc.song().target.isMidi()) {
        p.title = TR("This tune is not made for a phone's chip yet.");
        p.text = TR("Choose the chip first, with the MIDI button in the toolbar; Edifon then shows what has to change. The tune can be saved as a MIDI file or a project as it is.");
        p.details = path;
        return false;
    }
    else if (kind == SaveKind::Ringtone || kind == SaveKind::Phrase) {
        const bool written = kind == SaveKind::Ringtone ? writeRingtone(app.doc.song(), &bytes, &findings)
                                                        : writePhrase(app.doc.song(), !g_phrasePath.empty() && g_phrasePath == app.doc.path() ? &g_phraseBytes : nullptr, &bytes, &findings);
        if (!written) {
            // the tune itself stands in the way, not the disk: say so, and where to look
            p.title = kind == SaveKind::Ringtone ? TR("This tune cannot be written as a ringtone as it is.") : TR("This tune cannot be written as a sound effect as it is.");
            p.text = TR("Something in it has no place in that kind of file. The Problems window (F11) lists what the chip cannot take and offers fixes; the details below name what stopped the writing. The tune is still open here.");
            p.details = path + "\n" + findingsText(findings);
            return false;
        }
    }
    else {
        // a tune for a chip is written with General MIDI's instruments: its own banks mean nothing to other players
        core::MidiFileOptions options;
        options.bank = platform::extension(path) == ".rmi";
        bytes = core::writeMidiFile(app.doc.song().target.isMidi() ? app.doc.song() : core::fitSong(app.doc.song(), core::Target::midi()).song, options, &findings);
    }
    std::string error;
    if (findings.hasErrors() || bytes.empty() || !platform::writeFileAtomic(path, bytes.data(), bytes.size(), &error)) {
        p.title = TR("The file could not be saved.");
        p.text = TR("Check that the folder exists, that the disk has room and that the file is not open in another program. The tune is still open here.");
        p.details = path + "\n" + error + "\n" + findingsText(findings);
        return false;
    }
    app.doc.setPath(path);
    addRecentFile(path);
    saveSettingsLater();
    // A ringtone or a sound effect cannot keep patterns, channel names and drum lines (exporting::projectOnlyThings).
    // Written in place it was marked saved all the same, so closing asked nothing and they were gone (the status
    // bar's notice, if seen at all, was the only word). The file is written; the tune stays marked as changed.
    if ((kind == SaveKind::Ringtone || kind == SaveKind::Phrase) && !exporting::projectOnlyThings(app.doc.song()).empty()) return true;
    // A project that left parts out must not count as saved: the tune would close without a question and they would
    // be gone. The file is kept (it has everything else); the tune stays marked as changed.
    const std::string lost = kind == SaveKind::Project ? projectPartsNotSaved(findings) : std::string();
    if (!lost.empty()) {
        p.title = TR("Part of the tune was not saved.");
        p.text = TR("The project file was written, but some parts of the song could not be kept in it; the details name them. Keep the tune open, or export it as a ringtone, so that they are not lost.");
        p.details = path + "\n" + lost + "\n" + findingsText(findings);
        return false;
    }
    app.doc.markSaved();
    return true;
}

std::string askSavePath(const App& app, SaveKind* kind) {
    platform::SaveFileOptions o;
    o.title = TR("Save as");
    platform::FileFilter project;
    project.name = TR("Edifon project (*.edifon)");
    project.pattern = "*.edifon";
    platform::FileFilter midi;
    midi.name = TR("MIDI file (*.mid)");
    midi.pattern = "*.mid";
    platform::FileFilter ringtone;
    ringtone.name = TR("Ringtone (*.mmf)");
    ringtone.pattern = "*.mmf";
    platform::FileFilter effect;
    effect.name = TR("Sound effect (*.spf)");
    effect.pattern = "*.spf";
    // The kind the tune already is comes first: a ringtone that was opened is saved as a ringtone, a phrase as a
    // phrase, and a tune made here as a project, which keeps its patterns and names (a ringtone file cannot).
    const SaveKind now = app.doc.path().empty() ? SaveKind::Project : saveKindOf(app.doc.path());
    if (app.doc.song().target.isMidi()) {
        if (app.doc.song().soundBank) {
            platform::FileFilter own;
            own.name = TR("MIDI file with its own instruments (*.rmi)");
            own.pattern = "*.rmi";
            o.filters = {midi, own, project};
        } else o.filters = {midi, project};
        o.defaultExtension = "mid";
        if (platform::extension(app.doc.path()) == ".edifon") {
            std::rotate(o.filters.begin(), o.filters.end() - 1, o.filters.end());
            o.defaultExtension = "edifon";
        }
    }
    else if (app.doc.song().target.phrase != 0) {
        o.filters = {effect, project, midi};
        o.defaultExtension = "spf";
    }
    else if (now == SaveKind::Ringtone) {
        o.filters = {ringtone, project, midi};
        o.defaultExtension = "mmf";
    }
    else {
        o.filters = {project, ringtone, midi};
        o.defaultExtension = "edifon";
    }
    o.startDir = !settings().projectFolder.empty() ? settings().projectFolder : settings().lastFolder;
    if (app.doc.path().empty() && !app.doc.suggestedPath().empty()) o.startDir = platform::dirName(app.doc.suggestedPath());  // a recovered tune
    std::string name = app.doc.path().empty() ? app.doc.song().info.title : platform::stem(app.doc.path());
    if (app.doc.path().empty() && name.empty() && !app.doc.suggestedPath().empty()) name = platform::stem(app.doc.suggestedPath());
    if (name.empty()) name = TR("Untitled");
    o.initialName = name;
    std::string path;
    if (!platform::saveFileDialog(frameNativeWindow(), o, &path) || path.empty()) return std::string();
    if (kind != nullptr) *kind = saveKindOf(path);
    return path;
}

std::string askOpenPath(bool midiOnly) {
    platform::OpenFileOptions o;
    o.title = midiOnly ? TR("Choose a MIDI file") : TR("Open");
    platform::FileFilter all;
    all.name = TR("MIDI files, ringtones and projects");
    all.pattern = "*.mid;*.midi;*.rmi;*.kar;*.mmf;*.spf;*.mld;*.pmd;*.cmf;*.imy;*.rtttl;*.rttl;*.rtx;*.xmf;*.mxmf;*.edifon";
    platform::FileFilter mmf;
    mmf.name = TR("Ringtones and sound effects (*.mmf, *.spf)");
    mmf.pattern = "*.mmf;*.spf";
    platform::FileFilter other;
    other.name = TR("Other phones' ringtones (*.mld, *.pmd, *.imy, *.rtttl, *.xmf)");
    other.pattern = "*.mld;*.pmd;*.cmf;*.imy;*.rtttl;*.rttl;*.rtx;*.xmf;*.mxmf";
    platform::FileFilter mid;
    mid.name = TR("MIDI files (*.mid)");
    mid.pattern = "*.mid;*.midi;*.rmi;*.kar";
    platform::FileFilter any;
    any.name = TR("All files");
    any.pattern = "*.*";
    if (midiOnly) o.filters = {mid, all, any};
    else o.filters = {all, mid, mmf, other, any};
    o.startDir = settings().lastFolder;
    std::vector<std::string> paths;
    if (!platform::openFileDialog(frameNativeWindow(), o, &paths) || paths.empty()) return std::string();
    return paths[0];
}

void showProblem(const Problem& problem) {
    g_problem = problem;
    g_problemRaise = true;
}

void problemBox() {
    const Theme& t = theme();
    const char* id = "###problem";
    if (g_problemRaise) {
        ImGui::OpenPopup(id);
        g_problemRaise = false;
    }
    const ImGuiViewport* vp = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(vp->GetCenter(), ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));
    ImGui::SetNextWindowSize(ImVec2(px(460), 0));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(px(16), px(14)));
    char title[96];
    std::snprintf(title, sizeof title, "%s%s", TR("Edifon"), id);
    if (ImGui::BeginPopupModal(title, nullptr, ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoSavedSettings)) {
        ImGui::PushFont(t.f.bold, 0.0f);
        ImGui::PushTextWrapPos(0.0f);
        ImGui::TextUnformatted(g_problem.title.c_str());
        ImGui::PopTextWrapPos();
        ImGui::PopFont();
        ImGui::Dummy(ImVec2(0, px(2)));
        ImGui::PushTextWrapPos(0.0f);
        ImGui::TextUnformatted(g_problem.text.c_str());
        ImGui::PopTextWrapPos();
        if (!g_problem.details.empty()) {
            ImGui::Dummy(ImVec2(0, px(4)));
            if (ImGui::TreeNode(TR("Details"))) {
                ImGui::PushStyleColor(ImGuiCol_Text, t.c.textDim);
                ImGui::PushTextWrapPos(0.0f);
                ImGui::TextUnformatted(g_problem.details.c_str());
                ImGui::PopTextWrapPos();
                ImGui::PopStyleColor();
                ImGui::TreePop();
            }
        }
        ImGui::Dummy(ImVec2(0, px(8)));
        const float w = px(90);
        if (!g_problem.actionLabel.empty() && g_problem.action) {
            // the box's one action is its main button; OK only closes
            const float aw = std::max(w, ImGui::CalcTextSize(g_problem.actionLabel.c_str()).x + ImGui::GetStyle().FramePadding.x * 2.0f + px(16));
            ImGui::SetCursorPosX(ImGui::GetWindowWidth() - aw - px(6) - w - px(16));
            if (primaryButton(g_problem.actionLabel.c_str(), ImVec2(aw, 0)) || dialogEnter()) {
                const std::function<void()> action = g_problem.action;
                ImGui::CloseCurrentPopup();
                action();
            }
            hint(TR("Do this now; the box closes"));
            ImGui::SameLine(0, px(6));
            if (button(TR("OK"), ImVec2(w, 0)) || dialogEscape()) ImGui::CloseCurrentPopup();
            hint(TR("Close the box and do nothing"));
        } else {
            ImGui::SetCursorPosX(ImGui::GetWindowWidth() - w - px(16));
            if (primaryButton(TR("OK"), ImVec2(w, 0)) || dialogEnter() || dialogEscape()) ImGui::CloseCurrentPopup();
        }
        ImGui::EndPopup();
    }
    ImGui::PopStyleVar();
}

}  // namespace edifon::app
