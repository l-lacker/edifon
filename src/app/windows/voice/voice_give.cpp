#include "app/windows/voice/voice_give.h"

#include <cstdio>
#include <cstring>

#include "app/tr.h"
#include "app/windows/browser/browser_voices.h"
#include "app/windows/voice/voice_edit.h"
#include "core/model/edit.h"
#include "core/voicelib.h"
#include "imgui.h"
#include "imgui_internal.h"

namespace edifon::app::voiceui {

const char* const kVoiceDragType = "EDIFON_VOICE";

std::string giveVoices(App& app, int channel, const std::vector<core::Voice>& zones, const char* label, int drumKey) {
    if (zones.empty()) return std::string();
    const core::Voice& v = zones[0];
    core::Song probe = app.doc.song();
    if (core::copyVoicesToSong(probe, zones, nullptr).source != core::VoiceRef::Source::Song) {
        char text[200];
        std::snprintf(text, sizeof text, TR("%s cannot play this kind of voice."), core::chipName(app.doc.song().target.chip));
        return text;
    }
    const int kit = drumKey >= 0 ? channelKitOf(app.doc.song(), channel) : -1;
    if (kit >= 0) {
        // a drum channel: the voice becomes the kit's sound on the key shown
        if (!kitIsDefinable(app.doc.song().target.chip, kit)) return TR("The ROM kit is built into the chip and cannot take sounds of the tune. Choose a preset kit or a kit of the tune first.");
        const int key = drumKey & 0x7F;
        app.doc.edit(label, [kit, key, v](core::Song& s) {
            core::Voice d = v;
            d.place = drumPlace(s.target.chip, kit, key);
            if (d.kind == core::VoiceKind::Fm || d.kind == core::VoiceKind::AlFm) d.fm.drumKey = (std::uint8_t)key;
            const int at = drumSoundOf(s, kit, key);
            if (at >= 0) {
                core::Voice fitted = d;
                if (core::clampVoice(&fitted, s.target.chip)) core::editVoice(s, at) = fitted;
            } else {
                core::copyVoiceToSong(s, d, nullptr, &d.place);
            }
        });
    } else {
        app.doc.edit(label, [channel, zones](core::Song& s) {
            const core::VoiceRef ref = core::copyVoicesToSong(s, zones, nullptr);
            if (ref.source == core::VoiceRef::Source::Song) s.channels[(std::size_t)channel].voice = ref;
        });
    }
    if (v.chip != app.doc.song().target.chip) {
        char text[200];
        std::snprintf(text, sizeof text, TR("This voice was made for %s and was adapted to %s."), core::chipName(v.chip), core::chipName(app.doc.song().target.chip));
        return text;
    }
    return std::string();
}

std::string giveVoice(App& app, int channel, const core::Voice& v, const char* label) {
    return giveVoices(app, channel, std::vector<core::Voice>(1, v), label);
}

bool readDraggedVoice(const VoiceDrag& drag, core::Voice* out) {
    return browser::voiceFromSource(drag.source, drag.file, drag.voice, out);
}

namespace {

std::string g_dropNote;
unsigned g_drops = 0;

std::string takeDrop(App& app, int channel, const ImGuiPayload* payload) {
    if (payload == nullptr || payload->DataSize != (int)sizeof(VoiceDrag)) return std::string();
    if (channel < 0 || channel >= (int)app.doc.song().channels.size()) return std::string();
    VoiceDrag drag;
    std::memcpy(&drag, payload->Data, sizeof drag);
    core::Voice v;
    if (!readDraggedVoice(drag, &v)) {
        g_drops++;
        return g_dropNote = TR("This voice could not be read from its file.");
    }
    app.view.channel = channel;
    g_drops++;
    g_dropNote = giveVoice(app, channel, v, "Copy a library voice into the tune");
    return g_dropNote;
}

}  // namespace

const std::string& lastDropNote() { return g_dropNote; }
unsigned dropCount() { return g_drops; }

std::string acceptVoiceDropOnItem(App& app, int channel, bool* dropped) {
    if (dropped != nullptr) *dropped = false;
    std::string say;
    if (ImGui::BeginDragDropTarget()) {
        if (const ImGuiPayload* p = ImGui::AcceptDragDropPayload(kVoiceDragType)) {
            say = takeDrop(app, channel, p);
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
            say = takeDrop(app, channel, p);
            if (dropped != nullptr) *dropped = true;
        }
        ImGui::EndDragDropTarget();
    }
    return say;
}

}  // namespace edifon::app::voiceui
