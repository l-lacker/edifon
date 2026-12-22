// The Samples window: the recorded sounds of the tune. A list at the left, and for the chosen sound at the right its
// waveform (zoom, selection, play), what the tune's chip will make of it, the tools that edit it and how the tune uses
// it. The decisions (reduction of the waveform, view and selection, the tools, the fit to the chip, the numbers that
// start a sound) are in samples/sample_model.h and are tested; this file draws and turns the mouse into edits.
//
// For development: EDIFON_SAMPLES_DEMO=1 adds a few sounds made in code to the tune when the window first shows, and
// EDIFON_SAMPLES_LOAD=<file>|<file> adds those files (tests/ui-scripts/samples).
#include "app/windows.h"

#include <algorithm>
#include <cfloat>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <map>
#include <memory>
#include <string>
#include <vector>

#include "app/files.h"
#include "app/settings.h"
#include "app/shell.h"
#include "app/tr.h"
#include "app/windows/browser/browser_system.h"
#include "app/windows/export/export_job.h"
#include "app/windows/inspector/inspector_system.h"
#include "app/windows/samples/sample_model.h"
#include "app/windows/samples/wave_view.h"
#include "app/windows/voice/voice_edit.h"
#include "core/audio/wav.h"
#include "core/model/edit.h"
#include "imgui.h"
#include "imgui_internal.h"
#include "platform/dialogs.h"
#include "platform/file.h"
#include "platform/path.h"
#include "ui/draw.h"
#include "ui/icons.h"
#include "ui/theme.h"
#include "ui/widgets.h"

namespace edifon::app {

using namespace edifon::ui;
namespace sm = edifon::app::samples;
using core::Sample;

namespace {

struct Cache {
    std::shared_ptr<const Sample> hold;  // keeps the sample alive while the cache refers to it
    sm::WavePyramid pyramid;
    bool planValid = false;
    core::Target planTarget;
    sm::Plan plan;
};

struct State {
    int selected = -1;
    sm::WaveViewState wave;
    float gainDb = 0.0f;
    float resampleRate = 8000.0f;
    int rateForSample = -2;
    std::map<const Sample*, Cache> cache;

    int renameIndex = -1;
    char renameText[120] = {0};
    bool renameFocus = false;
    int renameSeen = -1;

    int askRemove = -1;
    bool openRemove = false;

    std::string notice;
    double noticeTime = -100.0;

    bool devDone = false;
    int drawnFrame = -10;
    ImVec2 winPos, winSize;
};

State& st() {
    static State s;
    return s;
}

void say(const std::string& text) {
    st().notice = text;
    st().noticeTime = ImGui::GetTime();
}

const Sample* sampleAt(const core::Song& song, int index) {
    return index >= 0 && index < (int)song.samples.size() ? song.samples[(std::size_t)index].get() : nullptr;
}

bool sameTarget(const core::Target& a, const core::Target& b) {
    return a == b;
}

Cache& cacheFor(const core::Song& song, int index) {
    State& s = st();
    const Sample* p = sampleAt(song, index);
    Cache& c = s.cache[p];
    if (!c.hold) {
        c.hold = song.samples[(std::size_t)index];
        c.pyramid.build(c.hold->sound);
    }
    if (!c.planValid || !sameTarget(c.planTarget, song.target)) {
        c.plan = sm::planFor(*c.hold, song.target);
        c.planTarget = song.target;
        c.planValid = true;
    }
    return c;
}

void purgeCache(const core::Song& song) {
    State& s = st();
    for (std::map<const Sample*, Cache>::iterator it = s.cache.begin(); it != s.cache.end();) {
        bool live = false;
        for (const std::shared_ptr<const Sample>& p : song.samples)
            if (p.get() == it->first) live = true;
        if (live) ++it;
        else it = s.cache.erase(it);
    }
}

std::string lengthText(const Sample& s) {
    return sm::formatSeconds(s.sound.seconds());
}

// --- changing the tune -----------------------------------------------------------------------------------------------

void addSamples(App& app, const std::vector<Sample>& list) {
    if (list.empty()) return;
    int first = -1;
    app.doc.edit("Add sounds", [&](core::Song& song) {
        for (const Sample& s : list) {
            const int i = core::addSample(song, s);
            if (first < 0) first = i;
        }
    });
    State& s = st();
    s.selected = first + (int)list.size() - 1;
    s.wave.needFit = true;
    s.wave.sel = sm::Selection();
    char buf[96];
    std::snprintf(buf, sizeof buf, TC("Added %d {#sound|sounds}.", {(long long)list.size()}).c_str(), (int)list.size());
    say(buf);
}

// Reads the files; the ones that cannot be read are told about together in the problem box.
void addFiles(App& app, const std::vector<std::string>& paths) {
    std::vector<Sample> loaded;
    std::string details;
    int failed = 0;
    for (const std::string& path : paths) {
        Sample s;
        std::string why, more;
        if (!sm::isSoundFileName(path)) {
            failed++;
            details += path + "\nNot a sound file that Edifon reads.\n";
            continue;
        }
        if (sm::loadSoundFile(path, &s, &why, &more)) loaded.push_back(s);
        else {
            failed++;
            details += more + "\n";
        }
    }
    addSamples(app, loaded);
    if (failed > 0) {
        Problem p;
        p.title = failed == 1 ? TR("A file could not be added.") : TR("Some files could not be added.");
        p.text = TR("Edifon reads WAV, AIFF, FLAC and MP3 recordings. A file may be damaged, cut short, or of another kind.");
        p.details = details;
        showProblem(p);
    }
}

void askForFiles(App& app) {
    platform::OpenFileOptions o;
    o.title = TR("Add sounds");
    platform::FileFilter sounds;
    sounds.name = TR("Sounds (*.wav, *.aif, *.flac, *.mp3)");
    sounds.pattern = "*.wav;*.wave;*.aif;*.aiff;*.aifc;*.flac;*.mp3";
    platform::FileFilter any;
    any.name = TR("All files");
    any.pattern = "*.*";
    o.filters = {sounds, any};
    o.multiple = true;
    o.startDir = settings().lastFolder;
    std::vector<std::string> paths;
    if (platform::openFileDialog(frameNativeWindow(), o, &paths) && !paths.empty()) addFiles(app, paths);
}

void developmentSounds(App& app) {
    State& s = st();
    if (s.devDone || !app.haveDocument) return;
    s.devDone = true;
    if (!browser::environmentValue("EDIFON_SAMPLES_DEMO").empty()) addSamples(app, sm::makeTestSounds());
    const std::string load = browser::environmentValue("EDIFON_SAMPLES_LOAD");
    std::vector<std::string> paths;
    std::size_t i = 0;
    while (!load.empty() && i <= load.size()) {
        std::size_t e = load.find('|', i);
        if (e == std::string::npos) e = load.size();
        if (e > i) paths.push_back(load.substr(i, e - i));
        i = e + 1;
    }
    if (!paths.empty()) addFiles(app, paths);
}

void removeSampleAt(App& app, int index) {
    State& s = st();
    app.doc.edit("Remove sound", [&](core::Song& song) { core::removeSample(song, index); });
    s.selected = std::min(index, (int)app.doc.song().samples.size() - 1);
    s.wave.needFit = true;
    s.wave.sel = sm::Selection();
    s.wave.playing = false;
    app.player.stopPreview();
    say(TR("The sound was removed. Undo brings it back."));
}

void requestRemove(App& app, int index) {
    if (sm::sampleIsPlayed(app.doc.song(), index)) {
        st().askRemove = index;
        st().openRemove = true;
    } else {
        removeSampleAt(app, index);
    }
}

void saveAsWav(App& app, int index) {
    const Sample* smp = sampleAt(app.doc.song(), index);
    if (smp == nullptr) return;
    platform::SaveFileOptions o;
    o.title = TR("Save sound as WAV");
    platform::FileFilter f;
    f.name = TR("WAV sound (*.wav)");
    f.pattern = "*.wav";
    o.filters.push_back(f);
    o.defaultExtension = "wav";
    o.startDir = !smp->sourcePath.empty() ? platform::dirName(smp->sourcePath) : settings().lastFolder;
    o.initialName = smp->name;
    std::string path;
    if (!platform::saveFileDialog(frameNativeWindow(), o, &path) || path.empty()) return;
    const std::vector<std::uint8_t> bytes = core::audio::writeWav(smp->sound);
    std::string error;
    if (!platform::writeFileAtomic(path, bytes, &error)) {
        Problem p;
        p.title = TR("The file could not be saved.");
        p.text = TR("Check that the folder exists, that the disk has room and that the file is not open in another program.");
        p.details = path + "\n" + error;
        showProblem(p);
        return;
    }
    say(std::string(TR("Saved ")) + path);
}

void beginRename(int index, const std::string& name) {
    State& s = st();
    s.renameIndex = index;
    s.renameFocus = true;
    s.renameSeen = ImGui::GetFrameCount();  // so that the rename is not taken for one that is no longer drawn
    std::snprintf(s.renameText, sizeof s.renameText, "%s", name.c_str());
}

void commitRename(App& app) {
    State& s = st();
    const int index = s.renameIndex;
    s.renameIndex = -1;
    const Sample* smp = sampleAt(app.doc.song(), index);
    if (smp == nullptr || smp->name == s.renameText || s.renameText[0] == 0) return;
    const std::string name = s.renameText;
    app.doc.edit("Rename sound", [&](core::Song& song) { core::editSample(song, index).name = name; });
}

bool runTool(App& app, int index, sm::Tool tool, const sm::ToolParams& params) {
    State& s = st();
    const Sample* smp = sampleAt(app.doc.song(), index);
    if (smp == nullptr) return false;
    const char* why = sm::toolBlocked(tool, smp->sound, s.wave.sel, params);
    if (why != nullptr) {
        say(TR(why));
        return false;
    }
    sm::Selection after;
    const std::size_t before = smp->sound.frames();
    const sm::Selection selection = s.wave.sel;
    app.doc.edit(sm::toolUndoLabel(tool), [&](core::Song& song) {
        Sample& e = core::editSample(song, index);
        sm::applyTool(e.sound, tool, selection, params, &after);
        sm::soundChanged(e);
    });
    s.wave.sel = after;
    const Sample* now = sampleAt(app.doc.song(), index);
    if (now != nullptr && now->sound.frames() != before) s.wave.needFit = true;
    s.wave.playing = false;
    app.player.stopPreview();
    return true;
}

void setUse(App& app, int index, Sample::Use use) {
    bool ok = true;
    app.doc.edit("Change sound use", [&](core::Song& song) { ok = sm::useSample(song, index, use); });
    if (!ok) say(TR("The chip cannot use the sound that way, or every number for it is taken."));
}

// --- the waveform --------------------------------------------------------------------------------------------------------

void play(App& app, const Sample& smp) {
    State& s = st();
    std::size_t first = 0, count = smp.sound.frames();
    if (s.wave.sel.has) {
        first = std::min(s.wave.sel.first, count);  // a selection past the end gave an iterator past it
        count = std::min(s.wave.sel.count, count - first);
    }
    core::audio::Sound part;
    part.rate = smp.sound.rate;
    part.channels = smp.sound.channels;
    const std::size_t ch = (std::size_t)smp.sound.channels;
    part.samples.assign(smp.sound.samples.begin() + (std::ptrdiff_t)(first * ch), smp.sound.samples.begin() + (std::ptrdiff_t)((first + count) * ch));
    app.player.previewSound(part);
    sm::beginPlayHead(s.wave, first, count);
    s.wave.follow = true;  // the play position follows what the player has played
    s.wave.heardPlaying = app.player.soundPreviewPlaying();
}

void stopPlaying(App& app) {
    st().wave.playing = false;
    app.player.stopPreview();
}


// --- small controls ----------------------------------------------------------------------------------------------------

// A button that is dim when its tool cannot be used, and says why when the mouse is over it.
bool toolButton(const char* label, const char* reason, const char* hintText, Icon icon = Icon::None) {
    const bool ok = reason == nullptr;
    ImGui::BeginDisabled(!ok);
    const bool pressed = icon != Icon::None ? iconTextButton(label, icon) : button(label);
    ImGui::EndDisabled();
    if (!ok) ImGui::GetWindowDrawList()->AddRectFilled(ImGui::GetItemRectMin(), ImGui::GetItemRectMax(), withAlpha(theme().c.panel, 0.55f), theme().rounding);
    hint(ok ? hintText : TR(reason));
    return pressed && ok;
}

void wrappedText(const char* text, bool dim) {
    if (dim) ImGui::PushStyleColor(ImGuiCol_Text, theme().c.textDim);
    ImGui::PushTextWrapPos(0.0f);
    ImGui::TextUnformatted(text);
    ImGui::PopTextWrapPos();
    if (dim) ImGui::PopStyleColor();
}

// --- the list ------------------------------------------------------------------------------------------------------------

void listPane(App& app, float width, float height) {
    State& s = st();
    const core::Song& song = app.doc.song();
    ImGui::BeginChild("##samplelist", ImVec2(width, height), ImGuiChildFlags_None, ImGuiWindowFlags_NoScrollbar);
    const ImGuiTableFlags flags = ImGuiTableFlags_ScrollY | ImGuiTableFlags_RowBg | ImGuiTableFlags_BordersInnerV | ImGuiTableFlags_SizingStretchProp | ImGuiTableFlags_Resizable;
    if (ImGui::BeginTable("##samples", 4, flags, ImVec2(0, height))) {
        ImGui::TableSetupScrollFreeze(0, 1);
        ImGui::TableSetupColumn(TR("Name"), ImGuiTableColumnFlags_WidthStretch, 2.0f);
        ImGui::TableSetupColumn(TR("Length"), ImGuiTableColumnFlags_WidthStretch, 1.0f);
        ImGui::TableSetupColumn(TR("Rate"), ImGuiTableColumnFlags_WidthStretch, 1.3f);
        ImGui::TableSetupColumn(TR("Size"), ImGuiTableColumnFlags_WidthStretch, 1.0f);
        ImGui::TableHeadersRow();
        for (int i = 0; i < (int)song.samples.size(); i++) {
            const Sample* smp = song.samples[(std::size_t)i].get();
            if (smp == nullptr) continue;
            Cache& cache = cacheFor(song, i);
            ImGui::TableNextRow();
            ImGui::PushID(i);
            ImGui::TableSetColumnIndex(0);
            const bool editing = s.renameIndex == i;
            if (editing) {
                ImGui::SetNextItemWidth(-FLT_MIN);
                ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(ImGui::GetStyle().FramePadding.x, 0.0f));
                if (s.renameFocus) {
                    ImGui::SetKeyboardFocusHere(0);
                    s.renameFocus = false;
                }
                const bool entered = ImGui::InputText("##rename", s.renameText, sizeof s.renameText, ImGuiInputTextFlags_EnterReturnsTrue | ImGuiInputTextFlags_AutoSelectAll);
                ImGui::PopStyleVar();
                s.renameSeen = ImGui::GetFrameCount();
                hint(TR("Type the new name and press Enter; Escape keeps the old one"));
                if (ImGui::IsKeyPressed(ImGuiKey_Escape, false)) s.renameIndex = -1;
                else if (entered || ImGui::IsItemDeactivated()) commitRename(app);
            } else {
                ImGui::Selectable(smp->name.c_str(), s.selected == i, ImGuiSelectableFlags_SpanAllColumns | ImGuiSelectableFlags_AllowOverlap | ImGuiSelectableFlags_AllowDoubleClick);
                hint(TR("Click to see and edit this sound, double-click to rename it"));
                if (ImGui::IsItemClicked(ImGuiMouseButton_Left)) {
                    if (s.selected != i) {
                        s.selected = i;
                        s.wave.needFit = true;
                        s.wave.sel = sm::Selection();
                        stopPlaying(app);
                    }
                    if (ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left)) beginRename(i, smp->name);
                }
            }
            ImGui::TableSetColumnIndex(1);
            ImGui::TextUnformatted(lengthText(*smp).c_str());
            ImGui::TableSetColumnIndex(2);
            ImGui::TextUnformatted(sm::formatRate(smp->sound.rate, T).c_str());
            ImGui::TableSetColumnIndex(3);
            ImGui::TextUnformatted(cache.plan.ok ? exporting::formatSize(cache.plan.bytes).c_str() : "-");
            ImGui::PopID();
        }
        ImGui::EndTable();
    }
    ImGui::EndChild();
}

// --- the chosen sound --------------------------------------------------------------------------------------------------

void usedAs(App& app, int index, const Sample& smp, Cache& cache) {
    const core::Song& song = app.doc.song();
    const sm::UseSupport sup = sm::supportFor(song.target);
    const bool byNote = smp.use == Sample::Use::StreamWave || smp.use == Sample::Use::AudioTrackWave;
    const bool byVoice = smp.use == Sample::Use::VoiceWave;
    section(TR("Used as"));
    const bool canNote = sup.stream || sup.audioTrack;
    ImGui::BeginDisabled(!canNote);
    if (ImGui::RadioButton(TR("A sound that a note plays"), byNote)) setUse(app, index, sup.stream ? Sample::Use::StreamWave : Sample::Use::AudioTrackWave);
    ImGui::EndDisabled();
    hint(TR("Start the sound with a note on a sound channel, like a drum hit or a spoken word"));
    ImGui::Indent(px(24.0f));
    wrappedText(canNote ? TR("A note on a sound channel starts it. The program picks the wave number and the key that starts it, and shows them here.")
                        : TR("This chip cannot play recorded sounds."),
                true);
    if (byNote && smp.use == Sample::Use::StreamWave) {
        char text[160];
        std::snprintf(text, sizeof text, TR("Wave %d, started by the key %s on a sound channel."), (int)smp.waveNumber, sm::keyName(sm::keyForStreamWave(smp.waveNumber)).c_str());
        ImGui::AlignTextToFramePadding();
        ImGui::TextUnformatted(text);
        ImGui::SameLine(0, px(10.0f));
        if (primaryButton(TR("Add it to the tune"))) {
            std::string why;
            int channel = -1;
            const core::Tick at = app.view.songMode ? 0 : app.player.position();
            app.doc.edit("Add sound to the tune", [&](core::Song& s2) { channel = sm::addToTune(s2, index, app.view.pattern, at, &why); });
            if (channel >= 0) {
                app.view.channel = channel;
                char note[160];
                std::snprintf(note, sizeof note, TR("A note that starts it is now on channel %d."), channel + 1);
                say(note);
            } else {
                say(TR(why.c_str()));
            }
        }
        hint(TR("Put a note that starts this sound at the play position, on a sound channel"));
    } else if (byNote) {
        wrappedText(TR("On this chip a recording is placed on the audio track at a time. Placing it there is not built yet."), true);
    }
    ImGui::Unindent(px(24.0f));
    ImGui::Dummy(ImVec2(0, px(3.0f)));

    ImGui::BeginDisabled(!sup.wavetable);
    if (ImGui::RadioButton(TR("The wave of a voice"), byVoice)) setUse(app, index, Sample::Use::VoiceWave);
    ImGui::EndDisabled();
    hint(TR("Play the sound at the pitch of each key, like an instrument made from a recording"));
    ImGui::Indent(px(24.0f));
    wrappedText(sup.wavetable ? TR("A wavetable voice of the tune plays it at the pitch of the key, like an instrument made from the recording.") : TR("This chip has no wavetable voices."), true);
    if (byVoice) {
        char text[160];
        std::snprintf(text, sizeof text, TR("It is wave %d of the tune's own waves."), (int)smp.waveNumber);
        ImGui::AlignTextToFramePadding();
        ImGui::TextUnformatted(text);
        ImGui::SameLine(0, px(10.0f));
        if (button(TR("Make a voice from it"))) {
            std::string why;
            int voice = -1;
            const int channel = app.view.channel, drum = app.view.drumKey;
            app.doc.edit("Add wavetable voice", [&](core::Song& s2) {
                if (voiceui::channelKitOf(s2, channel) < 0) {
                    voice = sm::addWaveVoice(s2, index, channel, &why);
                    return;
                }
                // a drum channel keeps its kit: the sound becomes the drum chosen last
                const core::VoiceRef kit = s2.channels[(std::size_t)channel].voice;
                const int made = sm::addWaveVoice(s2, index, channel, &why);
                if (made < 0) return;
                const core::Voice v = *s2.voices[(std::size_t)made];
                s2.voices.pop_back();
                s2.channels[(std::size_t)channel].voice = kit;
                voice = voiceui::placeDrumSound(s2, channel, drum, {v});
            });
            if (voice >= 0) {
                app.view.showVoice = true;
                say(TR("A wavetable voice was made and given to the channel the Voice window shows."));
            } else {
                say(TR(why.c_str()));
            }
        }
        hint(TR("Make a wavetable voice of this sound for the channel in the Voice window"));
    }
    ImGui::Unindent(px(24.0f));
    if (smp.use != Sample::Use::None) {
        ImGui::Dummy(ImVec2(0, px(3.0f)));
        if (button(TR("Stop using it"))) setUse(app, index, Sample::Use::None);
        hint(TR("Keep the sound in the tune without playing it anywhere"));
    }
    (void)cache;
}

void detailPane(App& app, int index, float width, float height) {
    State& s = st();
    const Theme& t = theme();
    ImGui::BeginChild("##sampledetail", ImVec2(width, height), ImGuiChildFlags_None, ImGuiWindowFlags_None);
    const core::Song& song = app.doc.song();
    const Sample* smp = sampleAt(song, index);
    if (smp == nullptr) {
        ImGui::EndChild();
        return;
    }
    Cache& cache = cacheFor(song, index);
    // The edits below replace the song; the cache's hold keeps this sample alive for the rest of the frame. (A copy
    // here copied the whole sound, up to a hundred megabytes, on every frame.)
    const std::shared_ptr<const Sample> held = cache.hold;
    const Sample& copy = *held;
    const core::audio::Sound& sound = copy.sound;
    // an undo or redo may have made the sound shorter than the selection
    if (s.wave.sel.has) s.wave.sel = sm::clampSelection(s.wave.sel, sound.frames());

    // name and facts
    ImGui::PushFont(t.f.bold, ImGui::GetFontSize() * 1.15f);
    ImGui::TextUnformatted(copy.name.c_str());
    ImGui::PopFont();
    char facts[200];
    std::snprintf(facts, sizeof facts, TC("%s, 16-bit, %s, %s, %d {#frame|frames}", {(long long)sound.frames()}).c_str(), sm::formatRate(sound.rate, T).c_str(), sm::channelsText(sound.channels, T).c_str(), lengthText(copy).c_str(), (int)sound.frames());
    label(facts);
    if (!copy.sourcePath.empty()) {
        ImGui::SameLine(0, px(10.0f));
        label(platform::baseName(copy.sourcePath).c_str());
    }
    ImGui::Dummy(ImVec2(0, px(2.0f)));
    if (button(TR("Rename"))) beginRename(index, copy.name);
    hint(TR("Rename the sound; double-clicking its name in the list does the same"));
    ImGui::SameLine(0, px(4.0f));
    if (button(TR("Save as WAV..."))) saveAsWav(app, index);
    hint(TR("Save the sound as a WAV file that any sound program opens"));
    ImGui::SameLine(0, px(4.0f));
    if (button(TR("Remove"))) requestRemove(app, index);
    hint(TR("Take the sound out of the tune; Undo brings it back"));
    ImGui::Dummy(ImVec2(0, px(4.0f)));

    // the picture
    const float waveW = std::max(px(120.0f), ImGui::GetContentRegionAvail().x - px(2.0f));
    s.wave.heard = app.player.soundPreviewFrames();
    s.wave.heardPlaying = app.player.soundPreviewPlaying();
    sm::drawWaveView(s.wave, copy.sound, cache.pyramid, waveW, px(sound.channels > 1 ? 210.0f : 150.0f));
    ImGui::Dummy(ImVec2(0, px(2.0f)));
    const double rate = (double)sound.rate;
    if (s.wave.playing && !sm::playHeadRunning(s.wave, (double)sound.rate)) s.wave.playing = false;
    if (s.wave.playing) {
        if (iconTextButton(TR("Stop"), Icon::Stop)) stopPlaying(app);
        hint(TR("Stop playing the sound"));
    } else {
        if (iconTextButton(s.wave.sel.has ? TR("Play the selection") : TR("Play"), Icon::Play)) play(app, copy);
        hint(s.wave.sel.has ? TR("Plays the selected part of the sound") : TR("Plays the whole sound"));
    }
    ImGui::SameLine(0, px(8.0f));
    if (button(TR("Show it all"))) s.wave.view = sm::fitView(sound.frames(), waveW);
    hint(TR("Zooms out so that the whole sound is in view"));
    ImGui::SameLine(0, px(4.0f));
    ImGui::BeginDisabled(!s.wave.sel.has);
    if (button(TR("Zoom to the selection"))) s.wave.view = sm::viewOfRange(s.wave.sel.first, s.wave.sel.count, sound.frames(), waveW);
    ImGui::EndDisabled();
    hint(TR("Zoom in on the part you selected"));
    char sel[160];
    sel[0] = 0;
    if (s.wave.sel.has) {
        std::snprintf(sel, sizeof sel, TR("Selected: %s to %s, %s long"), sm::formatSeconds((double)s.wave.sel.first / rate).c_str(), sm::formatSeconds((double)s.wave.sel.end() / rate).c_str(),
                      sm::formatSeconds((double)s.wave.sel.count / rate).c_str());
    } else {
        std::snprintf(sel, sizeof sel, "%s", TR("Nothing is selected: the tools work on the whole sound."));
    }
    // beside the buttons when it fits, under them when it does not
    if (ImGui::GetItemRectMax().x + px(10.0f) + ImGui::CalcTextSize(sel).x <= ImGui::GetCurrentWindow()->WorkRect.Max.x) ImGui::SameLine(0, px(10.0f));
    ImGui::AlignTextToFramePadding();
    label(sel);

    // what the chip makes of it
    section(TR("What the chip will make of it"));
    {
        const ImVec2 p = ImGui::GetCursorScreenPos();
        const bool warn = sm::planHasWarning(cache.plan);
        drawLamp(ImGui::GetWindowDrawList(), ImVec2(p.x + px(6.0f), p.y + t.rowHeight * 0.5f), px(4.5f), warn ? t.c.warn : t.c.good, 1.0f);
        ImGui::SetCursorScreenPos(ImVec2(p.x + px(18.0f), p.y));
        ImGui::AlignTextToFramePadding();
        ImGui::TextUnformatted(sm::planSentence(cache.plan, T).c_str());
        hint(TR("What the tune's chip will play: the format, the rate and the size in the file"));
        for (const std::string& line : sm::findingSentences(cache.plan, T)) {
            ImGui::Indent(px(18.0f));
            wrappedText(line.c_str(), true);
            ImGui::Unindent(px(18.0f));
        }
    }

    // the tools
    section(TR("Edit"));
    const sm::ToolParams none;
    sm::ToolParams params;
    params.gainDb = s.gainDb;
    params.rate = (std::uint32_t)s.resampleRate;
    auto tool = [&](const char* label, sm::Tool which, const char* hintText, Icon icon = Icon::None) {
        if (toolButton(label, sm::toolBlocked(which, sound, s.wave.sel, params), hintText, icon)) runTool(app, index, which, params);
    };
    tool(TR("Trim to selection"), sm::Tool::TrimToSelection, TR("Keep only the selected part of the sound and throw the rest away"), Icon::Cut);
    ImGui::SameLine(0, px(4.0f));
    tool(TR("Cut selection"), sm::Tool::CutSelection, TR("Take the selected part out and join what was before it to what was after it"), Icon::Eraser);
    ImGui::SameLine(0, px(4.0f));
    tool(TR("Silence before"), sm::Tool::SilenceBefore, TR("Make everything before the selection silent, keeping the sound's length"));
    ImGui::SameLine(0, px(4.0f));
    tool(TR("Silence after"), sm::Tool::SilenceAfter, TR("Make everything after the selection silent, keeping the sound's length"));
    ImGui::SameLine(0, px(4.0f));
    tool(TR("Reverse"), sm::Tool::Reverse, TR("Turn the sound, or the selection, backwards"));

    section(TR("Level and shape"));
    tool(TR("Normalise"), sm::Tool::Normalise, TR("Make the sound, or the selection, as loud as it can be without distorting"));
    ImGui::SameLine(0, px(4.0f));
    tool(TR("Fade in"), sm::Tool::FadeIn, TR("Bring the sound, or the selection, up from silence smoothly"));
    ImGui::SameLine(0, px(4.0f));
    tool(TR("Fade out"), sm::Tool::FadeOut, TR("Take the sound, or the selection, down to silence smoothly"));
    ImGui::SameLine(0, px(4.0f));
    tool(TR("Remove offset"), sm::Tool::RemoveDc, TR("Take away a constant push of the recording up or down, which clicks at the ends"));
    {
        ImGui::AlignTextToFramePadding();
        label(TR("Gain"));
        ImGui::SameLine(0, px(6.0f));
        KnobOptions ko;
        ko.diameterAt100 = 26.0f;
        ko.bipolar = true;
        ko.format = "%+.1f dB";
        knob("##gain", &s.gainDb, -24.0f, 24.0f, 0.0f, ko);
        hint(TR("Drag up or down to make the sound louder or quieter, in decibels"));
        s.gainDb = std::floor(s.gainDb * 2.0f + 0.5f) / 2.0f;
        ImGui::SameLine(0, px(6.0f));
        char db[24];
        std::snprintf(db, sizeof db, "%+.1f", s.gainDb);
        lcd("##gaindb", db, 46.0f, "dB");
        hint(TR("The change in decibels that Apply gain will make"));
        ImGui::SameLine(0, px(6.0f));
        params.gainDb = s.gainDb;
        if (toolButton(TR("Apply gain"), sm::toolBlocked(sm::Tool::Gain, sound, s.wave.sel, params), TR("Makes the sound, or the selection, louder or quieter by this much"))) {
            runTool(app, index, sm::Tool::Gain, params);
            s.gainDb = 0.0f;
        }
    }

    section(TR("Format"));
    tool(TR("Make mono"), sm::Tool::Mono, TR("Mix the two channels into one, which halves the size in the file"));
    ImGui::SameLine(0, px(12.0f));
    {
        if (s.rateForSample != index) {
            s.rateForSample = index;
            s.resampleRate = cache.plan.ok ? (float)cache.plan.rate : (float)sound.rate;
        }
        ImGui::AlignTextToFramePadding();
        label(TR("Rate"));
        ImGui::SameLine(0, px(6.0f));
        lcdDrag("##rate", &s.resampleRate, 1000.0f, 96000.0f, 40.0f, "%.0f", 58.0f, TR("Hz"));
        hint(TR("Drag up or down to choose the rate in hertz; a lower one is smaller and duller"));
        ImGui::SameLine(0, px(6.0f));
        params.rate = (std::uint32_t)s.resampleRate;
        tool(TR("Resample"), sm::Tool::Resample, TR("Convert the sound to this rate"));
    }
    (void)none;

    usedAs(app, index, copy, cache);
    ImGui::Dummy(ImVec2(0, px(6.0f)));
    ImGui::EndChild();
}

}  // namespace

bool samplesAcceptDrop(const std::string& path) {
    State& s = st();
    if (!sm::isSoundFileName(path)) return false;
    if (s.drawnFrame < ImGui::GetFrameCount() - 2) return false;
    // where the files were let go: the mouse as the system has it, since Dear ImGui does not follow a drag from Explorer
    ImVec2 at = ImGui::GetIO().MousePos;
    float x = 0.0f, y = 0.0f;
    if (inspector::clientCursor(frameNativeWindow(), &x, &y)) at = ImVec2(x, y);
    if (at.x < s.winPos.x || at.y < s.winPos.y || at.x >= s.winPos.x + s.winSize.x || at.y >= s.winPos.y + s.winSize.y) return false;
    addFiles(app(), std::vector<std::string>(1, path));
    return true;
}

void showSample(App& app, int index) {
    State& s = st();
    app.view.showSamples = true;
    ImGui::SetWindowFocus("###samples");
    if (index < 0 || index >= (int)app.doc.song().samples.size() || s.selected == index) return;
    s.selected = index;
    s.wave.needFit = true;
    s.wave.sel = sm::Selection();
    stopPlaying(app);
}

void samplesWindow(App& app, bool* open) {
    if (beginWindow(WindowTitle("Samples", "samples"), open)) {
        State& s = st();
        const Theme& t = theme();
        s.drawnFrame = ImGui::GetFrameCount();
        s.winPos = ImGui::GetWindowPos();
        s.winSize = ImGui::GetWindowSize();
        developmentSounds(app);
        const core::Song& song = app.doc.song();
        purgeCache(song);
        const bool empty = song.samples.empty();
        if (s.selected >= (int)song.samples.size()) s.selected = (int)song.samples.size() - 1;
        if (s.selected < 0 && !empty) s.selected = 0;

        // the main action, always at the top; with no sound yet, what to do above it
        if (empty) emptySay(TR("Add a WAV or AIFF file to use a recorded sound in the tune"));
        if (primaryButton(TR("Add a sound..."))) askForFiles(app);
        hint(TR("Chooses sound files (WAV, AIFF, FLAC or MP3), several at once, and adds them to the tune. Dropping files on this window does the same"));
        ImGui::SameLine(0, px(10.0f));
        ImGui::AlignTextToFramePadding();
        label(TR("or drop sound files here"));

        if (empty) {
            const sm::UseSupport sup = sm::supportFor(song.target);
            char text[400];
            if (sup.stream)
                std::snprintf(text, sizeof text,
                              TR("Samples are recordings that the chip plays instead of making the sound itself, such as drum hits and voices. %s can hold up to %d of them as sounds that notes start, and play them as voices of its own too. Add a sound file and Edifon converts it for the chip."),
                              core::chipName(song.target.chip), sm::maxStreamWaves(song.target));
            else
                std::snprintf(text, sizeof text,
                              TR("Samples are recordings that the chip plays instead of making the sound itself, such as drum hits and voices. %s plays them from its audio track. Add a sound file and Edifon converts it for the chip."),
                              core::chipName(song.target.chip));
            emptyAbout(text);
        } else {
            ImGui::Dummy(ImVec2(0, px(2.0f)));
            const float statusH = ImGui::GetTextLineHeight() + ImGui::GetStyle().ItemSpacing.y;
            const float height = std::max(px(80.0f), ImGui::GetContentRegionAvail().y - statusH);
            const float avail = ImGui::GetContentRegionAvail().x;
            const float listW = std::max(px(290.0f), std::min(px(420.0f), avail * 0.36f));
            listPane(app, listW, height);
            ImGui::SameLine(0, px(10.0f));
            detailPane(app, s.selected, avail - listW - px(10.0f), height);
            // a sound that was removed, renamed away from or edited elsewhere while a rename was open
            if (s.renameIndex >= 0 && s.renameSeen < ImGui::GetFrameCount() - 1) s.renameIndex = -1;
            if (s.notice.empty() || ImGui::GetTime() - s.noticeTime > 8.0) {
                char counts[120];
                std::snprintf(counts, sizeof counts, TC("%d {#sound|sounds} in the tune", {(long long)song.samples.size()}).c_str(), (int)song.samples.size());
                label(counts);
            } else {
                ImGui::TextUnformatted(s.notice.c_str());
            }
        }

        // files dragged from the browser
        {
            const ImRect inner = ImGui::GetCurrentWindow()->InnerRect;
            if (ImGui::BeginDragDropTargetCustom(inner, ImGui::GetID("##samplesdrop"))) {
                if (const ImGuiPayload* payload = ImGui::AcceptDragDropPayload("EDIFON_FILE")) {
                    const std::string path((const char*)payload->Data);
                    if (sm::isSoundFileName(path)) addFiles(app, std::vector<std::string>(1, path));
                    else say(TR("That is not a sound file that Edifon reads."));
                }
                ImGui::EndDragDropTarget();
            }
        }

        // removing a sound that the tune still uses asks first
        if (s.openRemove) {
            ImGui::OpenPopup("###removesound");
            s.openRemove = false;
        }
        char title[96];
        std::snprintf(title, sizeof title, "%s###removesound", TR("Remove the sound?"));
        ImGui::SetNextWindowPos(ImGui::GetMainViewport()->GetCenter(), ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));
        if (ImGui::BeginPopupModal(title, nullptr, ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoSavedSettings)) {
            ImGui::PushTextWrapPos(px(380.0f));
            ImGui::TextUnformatted(TR("The tune still plays this sound: a note starts it, or a voice uses it. Removing it leaves them silent. Undo brings it back."));
            ImGui::PopTextWrapPos();
            ImGui::Dummy(ImVec2(0, px(6.0f)));
            if (primaryButton(TR("Remove it"))) {
                removeSampleAt(app, s.askRemove);
                ImGui::CloseCurrentPopup();
            }
            hint(TR("Take the sound out of the tune"));
            ImGui::SameLine(0, px(6.0f));
            if (button(TR("Keep it")) || ImGui::IsKeyPressed(ImGuiKey_Escape, false)) ImGui::CloseCurrentPopup();
            hint(TR("Leave everything as it is"));
            ImGui::EndPopup();
        }

        // keys, when the window has the keyboard and no field does
        if (!ImGui::GetIO().WantTextInput && ImGui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows) && !empty) {
            if (ImGui::IsKeyPressed(ImGuiKey_Delete, false)) requestRemove(app, s.selected);
            if (ImGui::IsKeyPressed(ImGuiKey_F2, false) && sampleAt(app.doc.song(), s.selected) != nullptr) beginRename(s.selected, sampleAt(app.doc.song(), s.selected)->name);
        }
        (void)t;
    }
    ImGui::End();
}

}  // namespace edifon::app
