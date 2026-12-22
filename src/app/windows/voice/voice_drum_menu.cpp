#include "app/windows/voice/voice_drum_menu.h"

#include <cstdio>
#include <string>

#include "app/tr.h"
#include "app/windows/voice/voice_edit.h"
#include "app/windows/voice/voice_give.h"
#include "core/model/edit.h"
#include "imgui.h"
#include "ui/widgets.h"

namespace edifon::app::voiceui {

using namespace edifon::ui;

namespace {
bool g_askChooser = false;
}

void askVoiceChooser() { g_askChooser = true; }

bool takeChooserRequest(bool ready) {
    if (!g_askChooser || !ready) return false;
    g_askChooser = false;
    return true;
}

void openDrum(App& app, int channel, int key) {
    app.view.channel = channel;
    app.view.drumKey = key;
    app.view.showVoice = true;
    ImGui::SetWindowFocus("###voice");
}

void drumMenuItems(App& app, int channel, int key, bool inVoiceWindow) {
    const core::Song& song = app.doc.song();
    const int kit = channelKitOf(song, channel);
    if (kit < 0 && oneDrumOf(song, channel) < 0) return;
    char title[160];
    const std::string name = drumSoundLabel(song, channel, key);
    if (name.empty()) std::snprintf(title, sizeof title, TR("Key %d"), key);
    else std::snprintf(title, sizeof title, TR("%s (key %d)"), name.c_str(), key);
    label(title);
    ImGui::Separator();
    if (ImGui::MenuItem(TR("Hear it"))) app.player.noteOn(channel, key, 100);
    const bool editable = song.target.chip != core::Chip::MA1;
    if (ImGui::MenuItem(TR("Choose a sound from the libraries..."), nullptr, false, editable)) {
        openDrum(app, channel, key);
        askVoiceChooser();
    }
    hint(TR("Give this drum a sound of the voice libraries or another drum's. The other drums stay as they are"));
    if (!inVoiceWindow) {
        if (ImGui::MenuItem(TR("Change its sound..."))) openDrum(app, channel, key);
        hint(TR("Open the Voice window at this drum"));
    }
    if (kit < 0) return;  // the only drum of the channel: there is no kit to go back to
    const int own = drumSoundOf(song, kit, key);
    if (ImGui::MenuItem(TR("Back to the chip's own sound"), nullptr, false, own >= 0))
        app.doc.edit("Back to the chip's own drum", [own](core::Song& s) { core::removeVoice(s, own); });
    hint(TR("Take the tune's sound of this drum away: the chip plays its built-in one again"));
}

}  // namespace edifon::app::voiceui
