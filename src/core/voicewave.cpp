#include "core/voicewave.h"

#include <algorithm>
#include <vector>

#include "core/audio/smafwave.h"
#include "core/model/edit.h"

namespace edifon::core {

bool playsRamWave(const Voice& voice) {
    return (voice.kind == VoiceKind::Wave || voice.kind == VoiceKind::AlWave) && !voice.wave.rom;
}

std::shared_ptr<const Sample> makeCarriedWave(const std::string& name, int id, std::uint8_t flags, const std::vector<std::uint8_t>& bytes) {
    auto s = std::make_shared<Sample>();
    s->name = name;
    s->use = Sample::Use::VoiceWave;
    s->waveNumber = id;
    s->fileWave = bytes;
    s->fileHeader = {flags};
    return s;
}

void describeVoiceWave(Sample* sample, const WaveData* wave) {
    audio::WaveDescription d;
    d.coding = audio::WaveCoding::Adpcm4;
    d.rate = 8000;
    if (wave != nullptr) {
        audio::WaveCoding c;
        if (audio::wavetableModeToCoding(wave->mode, &c)) d.coding = c;
        if (wave->fs > 0) d.rate = wave->fs;
    }
    sample->fileDescription = d;
    sample->coding = d.coding;
    sample->rate = d.rate;
}

void loopVoiceWave(Sample* sample, const WaveData& wave) {
    if (sample->sound.frames() == 0) return;
    const std::uint32_t last = (std::uint32_t)sample->sound.frames() - 1;
    const audio::Loop l{std::min<std::uint32_t>(wave.loop, last), std::min<std::uint32_t>(wave.end, last)};
    if (l.start <= l.end) sample->sound.loops.push_back(l);
}

int freeVoiceWaveId(const Song& song) {
    std::vector<bool> taken(128, false);
    for (const std::shared_ptr<const Sample>& s : song.samples)
        if (s && s->use == Sample::Use::VoiceWave && s->waveNumber >= 0 && s->waveNumber < 128) taken[(std::size_t)s->waveNumber] = true;
    for (int i = 0; i < 128; i++)
        if (!taken[(std::size_t)i]) return i;
    return -1;
}

std::shared_ptr<const Sample> voiceWaveOf(const Song& song, const Voice& voice) {
    if (!playsRamWave(voice)) return nullptr;
    for (const std::shared_ptr<const Sample>& s : song.samples)
        if (s && s->use == Sample::Use::VoiceWave && s->waveNumber == voice.wave.waveId) return s;
    return nullptr;
}

bool pointVoiceAtWave(const Song& song, Voice* voice, int waveId) {
    Voice like = *voice;
    like.wave.rom = false;
    like.wave.waveId = (std::uint8_t)waveId;
    const std::shared_ptr<const Sample> s = waveId < 0 || waveId > 127 ? nullptr : voiceWaveOf(song, like);
    if (!s) return false;
    const std::size_t last = std::min<std::size_t>(s->sound.frames() == 0 ? 0 : s->sound.frames() - 1, 65535);
    like.wave.mode = audio::codingToWavetableMode(s->fileWave.empty() ? s->coding : s->fileDescription.coding);
    like.wave.fs = (std::uint16_t)std::max<std::uint32_t>(1, std::min<std::uint32_t>(s->sound.rate, 65535));
    like.wave.loop = like.wave.end = (std::uint16_t)last;
    if (!s->sound.loops.empty()) {
        like.wave.loop = (std::uint16_t)std::min<std::size_t>(s->sound.loops[0].start, last);
        like.wave.end = (std::uint16_t)std::min<std::size_t>(s->sound.loops[0].end, last);
    }
    for (const std::shared_ptr<const Voice>& v : song.voices)
        if (v && playsRamWave(*v) && v->wave.waveId == waveId) {
            like.wave.mode = v->wave.mode;
            like.wave.fs = v->wave.fs;
            like.wave.loop = v->wave.loop;
            like.wave.end = v->wave.end;
            break;
        }
    voice->wave = like.wave;
    voice->carriedWave.reset();
    return true;
}

bool settleCarriedWave(Song& song, Voice* voice, Findings* findings) {
    const std::shared_ptr<const Sample> carried = std::move(voice->carriedWave);
    voice->carriedWave.reset();
    if (!playsRamWave(*voice)) return true;
    if (!carried || carried->fileWave.empty()) {
        // a voice of this song, copied: its wave is here already
        if (voiceWaveOf(song, *voice)) return true;
        if (findings != nullptr) findings->warn("voicelib.wave_missing", "\"" + voice->name + "\" plays a wave that did not come with it");
        return false;
    }
    Sample s = *carried;
    describeVoiceWave(&s, &voice->wave);
    s.sound = audio::decodeWave(ByteSpan(s.fileWave), s.fileDescription, nullptr);
    for (const std::shared_ptr<const Sample>& have : song.samples)
        if (have && have->use == Sample::Use::VoiceWave && have->fileWave == s.fileWave && have->fileDescription.coding == s.fileDescription.coding &&
            (have->sound.empty() || have->sound.samples == s.sound.samples)) {  // the same bytes, and the sound was not edited since
            voice->wave.waveId = (std::uint8_t)have->waveNumber;
            return true;
        }
    loopVoiceWave(&s, voice->wave);
    bool taken = s.waveNumber < 0 || s.waveNumber > 127;
    for (const std::shared_ptr<const Sample>& have : song.samples)
        if (have && have->use == Sample::Use::VoiceWave && have->waveNumber == s.waveNumber) taken = true;
    if (taken) s.waveNumber = freeVoiceWaveId(song);
    if (s.waveNumber < 0) {
        if (findings != nullptr) findings->warn("voicelib.wave_no_room", "the tune has 128 waves already; \"" + voice->name + "\" was copied without its wave");
        return false;
    }
    if (s.name.empty()) s.name = voice->name.empty() ? "Wave " + std::to_string(s.waveNumber) : voice->name;
    voice->wave.waveId = (std::uint8_t)s.waveNumber;
    addSample(song, s);
    return true;
}

}  // namespace edifon::core
