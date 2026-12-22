#include "app/windows/voice/voice_give.h"

#include <algorithm>
#include <cstdio>
#include <cstring>

#include "app/tr.h"
#include "app/windows/browser/browser_voices.h"
#include "app/windows/voice/voice_edit.h"
#include "core/model/edit.h"
#include "core/model/sample.h"
#include "core/voicelib.h"
#include "core/voicewave.h"
#include "imgui.h"
#include "imgui_internal.h"

namespace edifon::app::voiceui {

const char* const kVoiceDragType = "EDIFON_VOICE";

namespace {

// The voice (its zones) and the waves this program copied into the tune last, for a channel or a drum, while they are
// as they were copied. The next voice given to the same place takes them out again when nothing else plays them, so
// that trying one library voice after another does not fill the tune and the chip's memory with the ones passed over.
struct Given {
    int channel = -1;
    int key = -1;  // the drum's, or -1
    std::vector<std::shared_ptr<const core::Voice>> voices;
    std::vector<std::shared_ptr<const core::Sample>> waves;
};
Given g_given;

bool holds(const core::Song& song, const std::shared_ptr<const core::Sample>& sample) {
    return std::find(song.samples.begin(), song.samples.end(), sample) != song.samples.end();
}

// Remembers what an edit added: the voices from voicesBefore on, and the waves that the song before it had not.
void rememberGiven(const core::Song& before, const core::Song& song, int channel, int key, std::size_t voicesBefore) {
    std::vector<std::shared_ptr<const core::Sample>> waves;
    for (const std::shared_ptr<const core::Sample>& w : g_given.waves)
        if (holds(song, w)) waves.push_back(w);  // of voices given to other places
    for (const std::shared_ptr<const core::Sample>& w : song.samples)
        if (!holds(before, w)) waves.push_back(w);
    g_given = Given();
    g_given.channel = channel;
    g_given.key = key;
    g_given.waves = waves;
    for (std::size_t i = voicesBefore; i < song.voices.size(); i++) g_given.voices.push_back(song.voices[i]);
}

// Takes out the waves this program brought in that no voice of the tune plays any more.
void dropIdleWaves(core::Song& s, const Given& given) {
    for (std::size_t i = s.samples.size(); i-- > 0;) {
        if (!s.samples[i] || std::find(given.waves.begin(), given.waves.end(), s.samples[i]) == given.waves.end()) continue;
        bool used = false;
        for (const std::shared_ptr<const core::Voice>& v : s.voices)
            if (v && core::playsRamWave(*v) && v->wave.waveId == s.samples[i]->waveNumber) used = true;
        if (!used) core::removeSample(s, (int)i);
    }
}

bool voicePlayed(const core::Song& song, int voice) {
    auto is = [voice](const core::VoiceRef& r) { return r.source == core::VoiceRef::Source::Song && r.voice == voice; };
    for (const core::Channel& c : song.channels)
        if (is(c.voice)) return true;
    for (const std::shared_ptr<const core::Pattern>& p : song.patterns)
        for (int c = 0; p && c < (int)song.channels.size(); c++)
            if (const core::Part* part = p->part(c))
                for (const core::VoiceChange& v : part->voiceChanges)
                    if (is(v.voice)) return true;
    return false;
}

// Takes out what was given to the channel or drum before, when it is still the tune's last voices, untouched, and no
// channel plays it any more. The channel is about to get another voice.
void takeBackGiven(core::Song& s, const Given& given, int channel, int key) {
    if (given.channel != channel || given.key != key || given.voices.empty() || given.voices.size() > s.voices.size()) return;
    const std::size_t first = s.voices.size() - given.voices.size();
    for (std::size_t i = 0; i < given.voices.size(); i++)
        if (s.voices[first + i] != given.voices[i]) return;
    if (key < 0) {
        const core::VoiceRef was = s.channels[(std::size_t)channel].voice;
        s.channels[(std::size_t)channel].voice.source = core::VoiceRef::Source::None;
        for (std::size_t i = first; i < s.voices.size(); i++)
            if (voicePlayed(s, (int)i)) {
                s.channels[(std::size_t)channel].voice = was;
                return;
            }
    }
    s.voices.resize(first);
}

}  // namespace

std::string giveVoices(App& app, int channel, const std::vector<core::Voice>& given, const char* label, int drumKey) {
    if (given.empty() || channel < 0 || channel >= (int)app.doc.song().channels.size()) return std::string();
    const core::Chip chip = app.doc.song().target.chip;
    const int kit = channelKitOf(app.doc.song(), channel);
    if (kit >= 0 && drumKey < 0) {
        // the whole channel was meant: a drum voice goes to its own key, any other to the drum selected last
        drumKey = given[0].isDrum() ? drumKeyOf(given[0].chip, given[0]) : app.view.drumKey;
        app.view.drumKey = drumKey;
    }
    std::vector<core::Voice> zones = given;
    const bool oneDrum = oneDrumOf(app.doc.song(), channel) >= 0;
    if (kit < 0 && !oneDrum && given[0].isDrum()) zones.assign(1, asMelodyVoice(given[0]));
    core::Song probe = app.doc.song();
    core::Findings said;
    if (core::copyVoicesToSong(probe, zones, &said).source != core::VoiceRef::Source::Song || (kit >= 0 && editableKit(probe, channel) < 0)) {
        char text[200];
        std::snprintf(text, sizeof text, TR("%s cannot play this kind of voice."), core::chipName(chip));
        return text;
    }
    std::size_t voicesBefore = 0;
    const Given last = g_given;
    const core::Song before = app.doc.song();
    int movedFrom = -1;
    if (oneDrum) {
        // the channel plays this one drum: it stays a drum, with another sound
        app.doc.edit(label, [&](core::Song& s) {
            voicesBefore = s.voices.size();
            replaceOneDrum(s, channel, zones);
            dropIdleWaves(s, last);
        });
        rememberGiven(before, app.doc.song(), channel, -1, voicesBefore);
    } else if (kit >= 0) {
        // a drum channel: the voice becomes the kit's sound on the key
        const int key = drumKey & 0x7F;
        if (!kitIsDefinable(chip, kit)) movedFrom = kit;
        app.doc.edit(label, [&](core::Song& s) {
            takeBackGiven(s, last, channel, key);
            voicesBefore = s.voices.size();
            placeDrumSound(s, channel, key, zones);
            dropIdleWaves(s, last);
        });
        rememberGiven(before, app.doc.song(), channel, key, voicesBefore);
    } else {
        app.doc.edit(label, [&](core::Song& s) {
            takeBackGiven(s, last, channel, -1);
            voicesBefore = s.voices.size();
            const core::VoiceRef ref = core::copyVoicesToSong(s, zones, nullptr);
            if (ref.source == core::VoiceRef::Source::Song) s.channels[(std::size_t)channel].voice = ref;
            dropIdleWaves(s, last);
        });
        rememberGiven(before, app.doc.song(), channel, -1, voicesBefore);
    }
    std::string text;
    auto add = [&text](const std::string& sentence) {
        if (!text.empty()) text += " ";
        text += sentence;
    };
    char line[240];
    if (said.has("voicelib.wave_missing")) add(TR("The wave this voice plays is not in its file, so it makes no sound until you choose another wave."));
    if (said.has("voicelib.wave_no_room")) add(TR("The tune has 128 waves already, so the wave of this voice was not copied."));
    if (movedFrom >= 0) add(TR("The channel played the kit built into the chip, which cannot be changed. It plays a kit of the tune now; every drum you have not changed sounds as before."));
    if (zones[0].chip != chip) {
        std::snprintf(line, sizeof line, TR("This voice was made for %s and was adapted to %s."), core::chipName(zones[0].chip), core::chipName(chip));
        add(line);
    }
    return text;
}

std::string giveVoice(App& app, int channel, const core::Voice& v, const char* label) {
    return giveVoices(app, channel, std::vector<core::Voice>(1, v), label);
}

bool readDraggedVoice(const VoiceDrag& drag, std::vector<core::Voice>* out) {
    return browser::voiceFromSource(drag.source, drag.file, drag.voice, out);
}

namespace {

std::string g_dropNote;
unsigned g_drops = 0;

std::string takeDrop(App& app, int channel, int drumKey, const ImGuiPayload* payload) {
    if (payload == nullptr || payload->DataSize != (int)sizeof(VoiceDrag)) return std::string();
    if (channel < 0 || channel >= (int)app.doc.song().channels.size()) return std::string();
    VoiceDrag drag;
    std::memcpy(&drag, payload->Data, sizeof drag);
    std::vector<core::Voice> v;
    if (!readDraggedVoice(drag, &v)) {
        g_drops++;
        return g_dropNote = TR("This voice could not be read from its file.");
    }
    app.view.channel = channel;
    if (drumKey >= 0) app.view.drumKey = drumKey;
    g_drops++;
    g_dropNote = giveVoices(app, channel, v, "Copy a library voice into the tune", drumKey);
    return g_dropNote;
}

}  // namespace

const std::string& lastDropNote() { return g_dropNote; }
unsigned dropCount() { return g_drops; }

std::string acceptVoiceDropOnItem(App& app, int channel, bool* dropped, int drumKey) {
    if (dropped != nullptr) *dropped = false;
    std::string say;
    if (ImGui::BeginDragDropTarget()) {
        if (const ImGuiPayload* p = ImGui::AcceptDragDropPayload(kVoiceDragType)) {
            say = takeDrop(app, channel, drumKey, p);
            if (dropped != nullptr) *dropped = true;
        }
        ImGui::EndDragDropTarget();
    }
    return say;
}

std::string acceptVoiceDropOnWindow(App& app, int channel, bool* dropped) {
    if (dropped != nullptr) *dropped = false;
    std::string say;
    const ImRect inner = ImGui::GetCurrentWindow()->InnerRect;
    if (ImGui::BeginDragDropTargetCustom(inner, ImGui::GetID("##voicedrop"))) {
        if (const ImGuiPayload* p = ImGui::AcceptDragDropPayload(kVoiceDragType)) {
            say = takeDrop(app, channel, -1, p);
            if (dropped != nullptr) *dropped = true;
        }
        ImGui::EndDragDropTarget();
    }
    return say;
}

}  // namespace edifon::app::voiceui
