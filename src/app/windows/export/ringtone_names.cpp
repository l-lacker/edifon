#include "app/windows/export/ringtone_names.h"

#include "core/presets.h"

namespace edifon::app::exporting {

bool channelHasOwnName(const core::Song& song, int channel) {
    if (channel < 0 || channel >= (int)song.channels.size()) return false;
    const core::Channel& c = song.channels[(std::size_t)channel];
    if (c.name.empty() || c.name == "Sound" || c.name == "Sounds" || c.name == "Drums") return false;
    if (c.name == core::voiceLabel(song, c.voice)) return false;
    if (c.role == core::ChannelRole::Drums && c.voice.source == core::VoiceRef::Source::Preset)
        for (const core::PresetBank& k : core::drumKits(song.target.chip))
            if (k.kit == c.voice.program && c.name == k.name) return false;
    return true;
}

}  // namespace edifon::app::exporting
