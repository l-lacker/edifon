// The "Set up the sound engines" dialog: finds Yamaha's engine DLLs and voice lists on this computer, says in plain
// words what it found and what using it means, and copies them where Edifon reads them. It searches at once when
// it opens; "Look in another folder..." and files or folders dropped on it search there too. A build that is not
// the reference is used only after a tick. The finding and copying are engine/setup.h and app/setup/voice_setup.h;
// the words are app/setup/engine_words.h. See docs/dev/engines.md and docs/dev/voices.md.
#include "app/windows.h"

#include <algorithm>
#include <atomic>
#include <cstdio>
#include <memory>
#include <set>
#include <string>
#include <vector>

#include "app/setup/engine_words.h"
#include "app/setup/voice_setup.h"
#include "app/shell.h"
#include "app/tr.h"
#include "app/windows/voice/voice_library.h"
#include "engine/setup.h"
#include "imgui.h"
#include "imgui_internal.h"
#include "platform/dialogs.h"
#include "platform/file.h"
#include "platform/path.h"
#include "platform/thread.h"
#include "platform/time.h"
#include "platform/voices_folder.h"
#include "ui/draw.h"
#include "ui/theme.h"
#include "ui/widgets.h"

namespace edifon::app {

using namespace edifon::ui;
namespace es = engine::setup;
namespace vs = voicesetup;

namespace {

enum class Phase { Searching, Results, Installing, Done };

// One engine as the dialog shows it: what plays now, and the best build found that would be an improvement.
struct EngineRow {
    es::EngineState now;
    bool offer = false;
    es::EnginePair pair;
    bool ticked = false;  // the user agreed to a build that is not the reference
};

struct State {
    bool opened = false;
    Phase phase = Phase::Searching;
    // what all searches of this opening found together
    es::FindResult found;
    std::vector<vs::VoiceFile> voiceFiles;
    std::vector<EngineRow> rows;
    vs::Summary voicesNow, voicesFound;
    std::string voicesFolderNow;
    std::vector<std::string> doneLines;  // what "Use these" did, in words
    bool doneOk = true;
    bool searchedElsewhere = false;
    std::vector<std::string> pendingPlaces;  // dropped or chosen while a search ran
    // a search that could not start because the last one was still stopping: started from the frame when it has
    bool retrySearch = false;
    std::vector<std::string> retryFolders;
    bool retryStandard = false;
};

// The copying runs on a worker (review 6): hashing and copying up to thousands of files, maybe on a share, must not
// stop the window. It waits first until the player has ended its engine hosts, which hold the engine files open.
struct Installer {
    platform::Thread thread;
    std::atomic<bool> running{false};
    std::atomic<bool> stopping{false};
    // in
    std::vector<es::EnginePair> pairs;
    bool allowUnknown = false;
    bool voices = false;
    std::vector<vs::VoiceFile> voiceFiles;
    std::string voiceRoot;
    std::shared_ptr<const std::atomic<bool>> enginesReleased;
    // out
    es::InstallResult engineResult;
    bool engineDone = false;
    vs::InstallResult voiceResult;
    bool voiceDone = false;
};
Installer g_installer;

State g;
// the searches run on workers and outlive an opening of the dialog by the moment they need to stop
es::Finder g_engines;
vs::Finder g_voices;

void startSearch(const std::vector<std::string>& folders, bool standard) {
    es::FindOptions eo;
    eo.standard = standard;
    vs::FindOptions vo;
    vo.standard = standard;
    for (const std::string& f : folders) {
        es::Place p;
        p.kind = es::PlaceKind::UserFolder;
        p.path = f;
        p.depth = 6;
        eo.places.push_back(p);
        vo.folders.push_back(f);
    }
    // a finder still stopping from before refuses to start: tried again from the frame (review 6)
    const bool started = g_engines.start(eo) && g_voices.start(vo);
    g.retrySearch = !started;
    if (!started) {
        g.retryFolders = folders;
        g.retryStandard = standard;
    }
    g.phase = Phase::Searching;
}

bool samePair(const es::EnginePair& a, const es::EnginePair& b) {
    return a.chip.sha256 == b.chip.sha256 && a.middleware.sha256 == b.middleware.sha256;
}

// The rows from what plays now and what was found.
void evaluate() {
    g.rows.clear();
    const std::vector<es::EngineState> now = es::state();
    const std::vector<es::EnginePair> best = es::bestPairs(g.found, true);
    for (const es::EngineState& s : now) {
        EngineRow row;
        row.now = s;
        for (const es::EnginePair& p : best) {
            if (p.engine != s.engine) continue;
            // what Edifon's own folders hold is what plays already
            if (p.place.kind == es::PlaceKind::Beside || p.place.kind == es::PlaceKind::AppData || p.place.kind == es::PlaceKind::Environment) continue;
            const bool same = s.playable && s.chip.sha256 == p.chip.sha256 && s.middleware.sha256 == p.middleware.sha256;
            const bool better = !s.playable || (int)p.quality() < (int)s.quality;
            if (!same && (better || s.needsConsent)) {
                row.offer = true;
                row.pair = p;
                break;
            }
        }
        g.rows.push_back(row);
    }
    g.voicesFolderNow = platform::voicesFolder();
    g.voicesNow = vs::present(g.voicesFolderNow);
    g.voicesFound = vs::summarize(g.voiceFiles);
}

void begin() {
    g = State();
    g.opened = true;
    // a search of the last opening that is still stopping: no waiting here; the new one starts when it has
    g_engines.cancel();
    g_voices.cancel();
    evaluate();  // what plays now, shown while the search runs
    startSearch(std::vector<std::string>(), true);
}

void finishInstall();

void collect() {
    if (g.phase == Phase::Installing) {
        if (!g_installer.running.load()) finishInstall();
        return;
    }
    if (g.phase != Phase::Searching || g_engines.running() || g_voices.running()) return;
    if (g.retrySearch) {
        const std::vector<std::string> folders = g.retryFolders;
        startSearch(folders, g.retryStandard);
        return;
    }
    const es::FindResult r = g_engines.result();
    for (const es::EnginePair& p : r.pairs) {
        bool known = false;
        for (const es::EnginePair& q : g.found.pairs) known = known || (samePair(p, q) && p.folder == q.folder);
        if (!known) g.found.pairs.push_back(p);
    }
    g.found.searched.insert(g.found.searched.end(), r.searched.begin(), r.searched.end());
    g.found.cancelled = g.found.cancelled || r.cancelled;
    g.found.limited = g.found.limited || r.limited;
    const vs::FindResult v = g_voices.result();
    // each key once: placeKey asks the file system about every part of a path (review 6: pairs of thousands froze it)
    std::set<std::string> have;
    for (const vs::VoiceFile& h : g.voiceFiles) have.insert(platform::placeKey(h.path));
    for (const vs::VoiceFile& f : v.files)
        if (have.insert(platform::placeKey(f.path)).second) g.voiceFiles.push_back(f);
    g.phase = Phase::Results;
    evaluate();
    if (!g.pendingPlaces.empty()) {
        const std::vector<std::string> next = g.pendingPlaces;
        g.pendingPlaces.clear();
        startSearch(next, false);
    }
}

void searchThere(const std::vector<std::string>& paths) {
    // a file stands for its folder: the partner of a DLL is beside it
    std::vector<std::string> folders;
    for (const std::string& p : paths) {
        const std::string f = platform::dirExists(p) ? p : platform::dirName(p);
        if (!f.empty() && std::find(folders.begin(), folders.end(), f) == folders.end()) folders.push_back(f);
    }
    if (folders.empty()) return;
    g.searchedElsewhere = true;
    if (g.phase == Phase::Searching) g.pendingPlaces.insert(g.pendingPlaces.end(), folders.begin(), folders.end());
    else startSearch(folders, false);
}

bool canUse() {
    if (g.phase != Phase::Results) return false;
    bool any = false;
    for (const EngineRow& r : g.rows)
        if (r.offer && (!enginewords::needsTick(r.pair.quality()) || r.ticked)) any = true;
    return any || vs::addsSomething(g.voicesFound, g.voicesNow);
}

void useThem() {
    if (g_installer.running.load()) return;
    g_installer.thread.join();
    g.doneLines.clear();
    g.doneOk = true;
    Installer& in = g_installer;
    in.pairs.clear();
    in.allowUnknown = false;
    for (const EngineRow& r : g.rows) {
        if (!r.offer || (enginewords::needsTick(r.pair.quality()) && !r.ticked)) continue;
        in.pairs.push_back(r.pair);
        in.allowUnknown = in.allowUnknown || r.pair.quality() == es::Quality::Unknown;
    }
    in.voices = vs::addsSomething(g.voicesFound, g.voicesNow);
    in.voiceFiles = g.voiceFiles;
    in.voiceRoot = in.voices ? vs::installRoot() : std::string();
    in.engineDone = in.voiceDone = false;
    in.stopping = false;
    // the player's hosts hold the engine files open: they end first, and start again at the next sound (review 6)
    in.enginesReleased = !in.pairs.empty() ? app().player.releaseEngines() : std::shared_ptr<const std::atomic<bool>>();
    in.running = true;
    g.phase = Phase::Installing;
    if (!in.thread.start(
            [] {
                Installer& w = g_installer;
                if (w.enginesReleased)
                    for (int i = 0; i < 1500 && !w.enginesReleased->load() && !w.stopping.load(); i++) platform::sleepMs(10);
                if (!w.pairs.empty() && !w.stopping.load()) {
                    es::InstallOptions o;
                    o.allowUnknown = w.allowUnknown;
                    w.engineResult = es::install(w.pairs, o);
                    w.engineDone = true;
                }
                if (w.voices && !w.stopping.load()) {
                    w.voiceResult = vs::install(w.voiceFiles, w.voiceRoot);
                    w.voiceDone = true;
                }
                w.running = false;
            },
            "engine setup")) {
        in.running = false;  // finishInstall says that nothing was done
    }
}

// On the main thread, once the worker has ended: its results in words (translations belong here).
void finishInstall() {
    Installer& in = g_installer;
    in.thread.join();
    if (in.engineDone) {
        g.doneOk = g.doneOk && in.engineResult.ok;
        for (const es::Step& s : in.engineResult.steps) {
            // the English sentence is the key of its translation; the arguments go in afterwards
            es::Step t = s;
            t.message = TR(s.message.c_str());
            g.doneLines.push_back(es::stepText(t));
        }
    }
    if (in.voiceDone) {
        const vs::InstallResult& v = in.voiceResult;
        g.doneOk = g.doneOk && v.ok;
        char text[600];
        std::snprintf(text, sizeof text, TR("%d voice files were copied to %s; %d were there already."), v.copied, v.root.c_str(), v.skipped);
        g.doneLines.push_back(text);
        for (const std::string& line : v.errors) g.doneLines.push_back(line);
        // the Voice window and the MA-2 export read the new lists at once
        voiceui::restartLibraries();
    }
    // the player forgets that the engines were missing; it starts them afresh at the next sound
    app().player.enginesChanged();
    g.phase = Phase::Done;
    evaluate();
}

void wrapped(const char* text, bool dim) {
    if (dim) ImGui::PushStyleColor(ImGuiCol_Text, theme().c.textDim);
    ImGui::PushTextWrapPos(0.0f);
    ImGui::TextUnformatted(text);
    ImGui::PopTextWrapPos();
    if (dim) ImGui::PopStyleColor();
}

// A lamp and a sentence, the sentence wrapped beside the lamp.
void lampLine(const char* id, ImU32 color, const std::string& text, const char* hintText) {
    lamp(id, color, 1.0f);
    hint(hintText);
    ImGui::SameLine(0, px(4.0f));
    ImGui::BeginGroup();
    ImGui::PushTextWrapPos(ImGui::GetCursorPosX() + ImGui::GetContentRegionAvail().x);
    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted(text.c_str());
    ImGui::PopTextWrapPos();
    ImGui::EndGroup();
}

void engineRows() {
    const Theme& t = theme();
    for (std::size_t i = 0; i < g.rows.size(); i++) {
        EngineRow& r = g.rows[i];
        ImGui::PushID((int)i);
        const ImU32 color = r.now.playable ? t.c.good : (r.now.needsConsent || !r.now.folder.empty() ? t.c.warn : t.c.bad);
        lampLine("##now", color, enginewords::stateSentence(r.now),
                 r.now.playable ? TR("This engine plays now") : TR("This engine does not play yet"));
        if (r.offer) {
            ImGui::Indent(px(22.0f));
            ImGui::Dummy(ImVec2(0, px(2.0f)));
            wrapped(enginewords::foundSentence(r.pair).c_str(), false);
            const std::string meaning = enginewords::qualityMeaning(r.pair.quality());
            if (!meaning.empty()) wrapped(meaning.c_str(), true);
            if (enginewords::needsTick(r.pair.quality())) {
                ImGui::Checkbox(TR("Use this build"), &r.ticked);
                hint(TR("Tick to let Edifon play this build, which is not the one it is measured against"));
            }
            ImGui::Unindent(px(22.0f));
        }
        ImGui::Dummy(ImVec2(0, px(6.0f)));
        ImGui::PopID();
    }
}

void voiceRows() {
    const Theme& t = theme();
    const vs::Summary& now = g.voicesNow;
    const vs::Summary& f = g.voicesFound;
    char text[600];
    if (now.ma2Set) std::snprintf(text, sizeof text, "%s", TR("The voice lists are in place: the 128 preset voices of MA-2 can be edited and are written into MA-2 ringtones."));
    else if (now.any())
        std::snprintf(text, sizeof text, "%s", TR("Some of Yamaha's voice lists are in place, but not the one for MA-2 (fm_temp.vma, from ATS-MA2-SMAF): MA-2 tunes cannot be written as ringtones yet."));
    else std::snprintf(text, sizeof text, "%s", TR("Yamaha's voice lists are missing: MA-2 tunes cannot be written as ringtones, and the voice chooser offers the chips' own voices only."));
    lampLine("##voices", now.ma2Set ? t.c.good : t.c.warn, text, now.ma2Set ? TR("The voice lists are there") : TR("The voice lists are not all there yet"));
    if (now.libraryFiles > 0) {
        std::snprintf(text, sizeof text, TR("%d files of Yamaha's voice libraries are in %s."), now.libraryFiles, g.voicesFolderNow.c_str());
        ImGui::Indent(px(22.0f));
        wrapped(text, true);
        ImGui::Unindent(px(22.0f));
    }
    if (g.phase == Phase::Searching) return;
    if (vs::addsSomething(f, now)) {
        ImGui::Indent(px(22.0f));
        ImGui::Dummy(ImVec2(0, px(2.0f)));
        std::string found;
        if (f.ma2Set && !now.ma2Set) found += TR("Found the default voice lists of Yamaha's tools: the 128 preset voices of MA-2 can then be edited and are written into MA-2 ringtones.");
        else if (f.ma2Set || f.ma3Set || f.ma5Set || f.ma7Set) found += TR("Found the default voice lists of Yamaha's tools.");
        if (f.libraryFiles > now.libraryFiles) {
            std::snprintf(text, sizeof text, TR("Found %d files of %d voice libraries: their voices appear in the voice chooser."), f.libraryFiles, f.libraries);
            if (!found.empty()) found += " ";
            found += text;
        }
        wrapped(found.c_str(), false);
        ImGui::Unindent(px(22.0f));
    }
}

}  // namespace

void engineSetupShutdown() {
    // before the program's statics go: the workers read tables that end with them (review 6)
    g_installer.stopping = true;
    g_engines.stop();
    g_voices.cancel();
    for (int i = 0; i < 300 && g_voices.running(); i++) platform::sleepMs(10);
    g_installer.thread.join();
}

void openEngineSetup() {
    app().view.showEngineSetup = true;
}

bool engineSetupAcceptDrop(const std::vector<std::string>& paths) {
    if (!g.opened || paths.empty()) return false;
    searchThere(paths);
    return true;
}

void engineSetupDialog(App&, bool* open) {
    if (open == nullptr) return;
    const Theme& t = theme();
    const char* title = WindowTitle("Set up the sound engines", "enginesetup");
    if (!g.opened) {
        begin();
        ImGui::OpenPopup(title);
    }
    collect();
    const ImGuiViewport* vp = ImGui::GetMainViewport();
    ImGui::SetNextWindowSize(ImVec2(std::min(px(640.0f), vp->WorkSize.x - px(20.0f)), std::min(px(500.0f), vp->WorkSize.y - px(20.0f))), ImGuiCond_Always);
    ImGui::SetNextWindowPos(vp->GetCenter(), ImGuiCond_Always, ImVec2(0.5f, 0.5f));
    if (!ImGui::BeginPopupModal(title, nullptr, ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoScrollbar)) {
        g_engines.cancel();
        g_voices.cancel();
        g.opened = false;
        *open = false;
        return;
    }
    // the etched line, the buttons and the spacing around them
    const float footerH = t.rowHeight + px(2.0f) + px(12.0f) + ImGui::GetStyle().ItemSpacing.y * 2.0f + px(2.0f);
    ImGui::BeginChild("##body", ImVec2(0, ImGui::GetContentRegionAvail().y - footerH), kDialogChild);
    wrapped(TR("Edifon plays through Yamaha's own emulators of the sound chips, the engines, and writes MA-2 ringtones with Yamaha's voice lists. Both come with Yamaha's authoring tools and are not part of Edifon, so Edifon looks for them on this computer and copies what it needs."), true);
    ImGui::Dummy(ImVec2(0, px(6.0f)));

    if (g.phase == Phase::Searching) {
        const es::FindProgress p = g_engines.progress();
        const vs::FindProgress q = g_voices.progress();
        ImGui::PushFont(t.f.bold, 0.0f);
        ImGui::TextUnformatted(TR("Looking for the engines and the voice lists..."));
        ImGui::PopFont();
        char line[1200];
        const std::string& folder = g_engines.running() ? p.folder : q.folder;
        std::snprintf(line, sizeof line, TR("%d folders looked at: %s"), p.foldersVisited + q.foldersVisited, folder.c_str());
        label(line);
        ImGui::Dummy(ImVec2(0, px(6.0f)));
    }

    section(TR("Engines"));
    engineRows();
    bool anyFound = false, anyPlays = false;
    for (const EngineRow& r : g.rows) {
        anyFound = anyFound || r.offer;
        anyPlays = anyPlays || r.now.playable;
    }
    if (g.phase == Phase::Results && !anyFound && g.found.pairs.empty() && !anyPlays) {
        wrapped(TR("Edifon found no engine on this computer. The MA-5 engine comes with Yamaha's SMAF authoring tools such as ATS-MA5-SMAF, ATS-MA3-L or the SMAF Phrase tool; the MA-7 engine with MCP-MA7, SCAS-MA7-SMAF or Wave Sound Decorator. Install one of them, or drop its DLL files on this window."), false);
        ImGui::Dummy(ImVec2(0, px(2.0f)));
        wrapped(TR("Without the engines Edifon does everything but sound: writing, converting, checking and saving work as before."), true);
        ImGui::Dummy(ImVec2(0, px(6.0f)));
    }

    section(TR("Voice lists"));
    voiceRows();

    if (g.phase == Phase::Installing) {
        ImGui::Dummy(ImVec2(0, px(6.0f)));
        ImGui::PushFont(t.f.bold, 0.0f);
        ImGui::TextUnformatted(TR("Copying the files..."));
        ImGui::PopFont();
    }
    if (g.phase == Phase::Done) {
        ImGui::Dummy(ImVec2(0, px(6.0f)));
        section(TR("What was done"));
        for (const std::string& line : g.doneLines) wrapped(line.c_str(), false);
        if (g.doneLines.empty()) wrapped(TR("Nothing needed copying."), true);
    }
    if (g.found.limited && g.phase != Phase::Searching) wrapped(TR("The search stopped at its limit; there may be more. Look in the folder where Yamaha's tool is."), true);
    ImGui::EndChild();

    // the buttons: Use these, Look in another folder, Close
    const ImVec2 p = ImGui::GetCursorScreenPos();
    drawEtchedH(ImGui::GetWindowDrawList(), p.x, p.x + ImGui::GetContentRegionAvail().x, std::floor(p.y + px(6.0f)));
    ImGui::Dummy(ImVec2(0, px(12.0f)));
    const float bh = t.rowHeight + px(2.0f);
    const char* other = TR("Look in another folder...");
    const float otherW = ImGui::CalcTextSize(other).x + ImGui::GetStyle().FramePadding.x * 2.0f + px(12.0f);
    if (button(other, ImVec2(otherW, bh))) {
        std::string folder;
        if (platform::chooseFolder(frameNativeWindow(), TR("The folder where Yamaha's tool or its files are"), std::string(), &folder)) searchThere({folder});
    }
    hint(TR("Choose a folder to search, for example where a Yamaha tool is installed; dropping files or a folder here does the same"));
    const float bw = px(110.0f), gap = px(6.0f);
    ImGui::SameLine(ImGui::GetWindowWidth() - ImGui::GetStyle().WindowPadding.x - bw * 2.0f - gap);
    const bool searching = g.phase == Phase::Searching;
    const bool installing = g.phase == Phase::Installing;
    const bool usable = canUse();
    bool use = false;
    if (g.phase == Phase::Done) {
        ImGui::Dummy(ImVec2(bw, bh));
    } else {
        ImGui::BeginDisabled(!usable);
        use = primaryButton(TR("Use these"), ImVec2(bw, bh));
        ImGui::EndDisabled();
        hint(usable ? TR("Copy what was found to where Edifon reads it; Edifon plays with it at once")
                    : (searching ? TR("Wait for the search to finish") : TR("Nothing better than what Edifon has was found")));
    }
    ImGui::SameLine(0, gap);
    bool close = false;
    if (searching) {
        if (button(TR("Stop"), ImVec2(bw, bh))) {
            g_engines.cancel();
            g_voices.cancel();
        }
        hint(TR("Stop searching and show what was found so far"));
    } else {
        ImGui::BeginDisabled(installing);
        close = button(TR("Close"), ImVec2(bw, bh));
        ImGui::EndDisabled();
        hint(installing ? TR("Wait until the files are copied") : TR("Close this dialog"));
    }
    if (dialogEnter() && usable) use = true;
    if (dialogEscape() && !installing) {
        g_engines.cancel();
        g_voices.cancel();
        close = true;
    }
    if (use && usable) useThem();
    if (close) {
        g.opened = false;
        *open = false;
        ImGui::CloseCurrentPopup();
    }
    ImGui::EndPopup();
}

}  // namespace edifon::app
