// The parts of the player that need the voice model. Apart from player.cpp because core/model/voice.h and
// core/target.h each declare a VoiceKind of their own.
#include "app/player_compile.h"

#include "core/model/voice.h"
#include "core/smaf/voice_msg.h"

namespace edifon::app {

std::vector<std::uint8_t> liveVoiceDefinition(const core::Song& song, int channel, int midiChannel) {
    std::vector<std::uint8_t> out;
    if (channel < 0 || channel >= (int)song.channels.size()) return out;
    const core::VoiceRef& ref = song.channels[(std::size_t)channel].voice;
    if (ref.source != core::VoiceRef::Source::Song || ref.voice < 0 || ref.voice >= (int)song.voices.size() || !song.voices[(std::size_t)ref.voice]) return out;
    core::Voice v = *song.voices[(std::size_t)ref.voice];
    if (v.isDrum() || v.kind != core::VoiceKind::Fm) return out;
    if (v.chip != core::Chip::MA3 && !core::clampVoice(&v, core::Chip::MA3)) return out;
    v.place.bankMsb = 0x7C;
    v.place.bankLsb = 9;  // the last user bank is the workstation's own for keys
    v.place.program = (std::uint8_t)(midiChannel & 0x7F);
    v.place.key = 0;
    const std::vector<std::uint8_t> framed = core::smaf::encodeVoiceMessage(v);
    // a file frames it F0 <variable-length size> 43 ...; a live message is F0 43 ... F7
    std::size_t at = 1;
    while (at < framed.size() && (framed[at] & 0x80)) at++;
    if (framed.size() < at + 3 || framed[0] != 0xF0 || framed.back() != 0xF7) return out;
    out.push_back(0xF0);
    out.insert(out.end(), framed.begin() + (std::ptrdiff_t)at + 1, framed.end());
    return out;
}

}  // namespace edifon::app
