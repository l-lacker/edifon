// The parts of the player that need the voice model. Apart from player.cpp because core/model/voice.h and
// core/target.h each declare a VoiceKind of their own.
#include "app/default_voices.h"
#include "app/player_compile.h"

#include "core/convert/smaf_export.h"
#include "core/model/voice.h"

namespace edifon::app {

namespace {

// A file frames a message F0 <variable-length size> 43 ...; a live message is F0 43 ... F7.
std::vector<std::uint8_t> liveFraming(const std::vector<std::uint8_t>& framed) {
    std::size_t at = 1;
    while (at < framed.size() && (framed[at] & 0x80)) at++;
    if (framed.size() < at + 3 || framed[0] != 0xF0 || framed.back() != 0xF7) return std::vector<std::uint8_t>();
    std::vector<std::uint8_t> out(1, 0xF0);
    out.insert(out.end(), framed.begin() + (std::ptrdiff_t)at + 1, framed.end());
    return out;
}

// The drum kit (0..9) a channel plays from a drum bank, or -1.
int kitPlayed(const core::Song& song, const core::Channel& ch) {
    const core::VoiceRef& r = ch.voice;
    if (r.source != core::VoiceRef::Source::Preset || r.program > 9) return -1;
    return r.bankMsb == 125 || (song.target.chip == core::Chip::MA2 && r.bankMsb == 123) ? r.program : -1;
}

// The voice of the song that sounds a key of the channel, or null.
const core::Voice* voiceAt(const core::Song& song, int channel, int key) {
    const core::Channel& ch = song.channels[(std::size_t)channel];
    const int kit = kitPlayed(song, ch);
    if (kit >= 0) {
        for (const std::shared_ptr<const core::Voice>& v : song.voices) {
            if (!v || !v->isDrum()) continue;
            const bool ma2 = v->chip == core::Chip::MA2;
            if ((ma2 ? v->place.bankMsb & 0x7F : v->place.program) == kit && (ma2 ? v->place.program : v->place.key & 0x7F) == key) return v.get();
        }
        return nullptr;
    }
    const core::VoiceRef& ref = ch.voice;
    if (ref.source != core::VoiceRef::Source::Song || ref.voice < 0 || ref.voice >= (int)song.voices.size()) return nullptr;
    const core::Voice* own = song.voices[(std::size_t)ref.voice].get();
    if (own == nullptr || own->chip != core::Chip::MA7 || own->isDrum() || (own->place.key & 0x80) == 0) return own;
    for (const std::shared_ptr<const core::Voice>& v : song.voices)  // the zone of the key
        if (v && !v->isDrum() && (v->place.key & 0x80) != 0 && v->place.bankLsb == own->place.bankLsb && v->place.program == own->place.program &&
            key >= (v->place.key & 0x7F) && key <= v->zoneHigh)
            return v.get();
    return own;
}

// MA-2: the voice of the default set a key plays when the song has none there. The chip has no voices of its own, so a
// file carries these and the engine's built-in ones would sound otherwise. False when the set has none.
bool defaultVoiceAt(const core::Song& song, int channel, int key, core::Voice* out) {
    const core::Channel& ch = song.channels[(std::size_t)channel];
    const core::VoiceRef& r = ch.voice;
    if (song.target.chip != core::Chip::MA2 || r.source != core::VoiceRef::Source::Preset || ch.role == core::ChannelRole::Audio) return false;
    const bool drums = ch.role == core::ChannelRole::Drums || r.bankMsb == 123 || r.bankMsb == 125 || (r.bankMsb & 0x80) != 0;
    const int bank = drums ? 0x80 + (kitPlayed(song, ch) == 1 ? 1 : 0) : r.bankMsb == 122 || r.bankMsb == 0 ? (int)r.bankLsb : (int)r.bankMsb;
    const int program = drums ? key : (int)r.program;
    for (const core::Voice& v : *defaultVoiceSet(song.target))
        if (v.place.bankMsb == bank && v.place.program == program) {
            *out = v;
            return true;
        }
    return false;
}

}  // namespace

LiveVoice liveVoice(const core::Song& song, int channel, int midiChannel, int key, int waveId) {
    LiveVoice out;
    if (channel < 0 || channel >= (int)song.channels.size()) return out;
    const core::Voice* found = voiceAt(song, channel, key);
    core::Voice v;
    if (found != nullptr) v = *found;
    else if (!defaultVoiceAt(song, channel, key, &v)) return out;
    if (v.kind == core::VoiceKind::Raw) return out;
    const bool drum = v.isDrum();
    v.place = core::VoicePlace();
    if (drum) {
        out.bankMsb = 0x7D;
        out.bankLsb = 0;
        out.program = 9;
        v.place.key = (std::uint8_t)(key & 0x7F);
        if (v.chip == core::Chip::MA2 && v.fm.drumKey == 0) v.fm.drumKey = v.place.key;
    } else {
        out.program = midiChannel & 0x7F;  // bank 9, the last user bank, is the workstation's own for keys
    }
    v.place.bankMsb = (std::uint8_t)out.bankMsb;
    v.place.bankLsb = (std::uint8_t)out.bankLsb;
    v.place.program = (std::uint8_t)out.program;
    std::vector<std::uint8_t> wave, definition;
    if (!core::voiceMessages(song, v, core::Chip::MA3, waveId, &wave, &definition)) return out;
    out.wave = wave.empty() ? wave : liveFraming(wave);
    out.voice = liveFraming(definition);
    return out;
}

}  // namespace edifon::app
