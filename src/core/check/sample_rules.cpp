// Rules about the recorded sounds a song holds and the parts of its source file, so that what the SMAF exporter
// would leave out or change is told before the user saves (docs/spec/checks.md; convert.smaf.dropped and
// convert.smaf.part_dropped in core/convert/smaf_export.h say the same at saving).
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "core/audio/smafwave.h"
#include "core/check/check_internal.h"
#include "core/convert/smaf_source.h"
#include "core/model/sample.h"
#include "core/model/voice.h"

namespace edifon::core::check_detail {

namespace {

// MA-2: the preset kits have keys 24 to 84; on any key the tune may have a drum of its own.
bool ma2DrumKeySounds(const Song& song, int key) {
    if (key >= kMa2DrumKeyLow && key <= kMa2DrumKeyHigh) return true;
    for (const std::shared_ptr<const Voice>& v : song.voices)
        if (v && v->isDrum() && v->chip == Chip::MA2 && v->place.program == key) return true;
    return false;
}

bool audioTrackChip(Chip chip) { return chip == Chip::MA1 || chip == Chip::MA2; }

// The use a sample must have to be written for the chip, or None when the chip has no recorded sound of that kind.
Sample::Use soundUse(Chip chip) { return audioTrackChip(chip) ? Sample::Use::AudioTrackWave : Sample::Use::StreamWave; }

audio::WaveTarget waveTarget(Chip chip, Sample::Use use) {
    if (use == Sample::Use::VoiceWave) return chip == Chip::MA3 ? audio::WaveTarget::WavetableMa3 : audio::WaveTarget::WavetableMa5;
    switch (chip) {
        case Chip::MA1:
        case Chip::MA2: return audio::WaveTarget::AudioTrackMa2;
        case Chip::MA5: return audio::WaveTarget::StreamMa5;
        case Chip::MA7: return audio::WaveTarget::StreamMa7;
        default: return audio::WaveTarget::StreamMa3;
    }
}

int highestWave(Sample::Use use) { return use == Sample::Use::AudioTrackWave ? 62 : use == Sample::Use::StreamWave ? 32 : 127; }

std::string sampleName(const Sample& s, int index) { return s.name.empty() ? "sound " + num(index + 1) : "\"" + s.name + "\""; }

}  // namespace

void ruleSamples(Context& c) {
    const Song& song = c.song;
    const Chip chip = song.target.chip;
    // a sound of the other kind, or without a number the chip knows, or with a number another sound has
    if (c.on("check.samples")) {
        // the wave numbers of the sounds before (a set, not a scan of every one before: a song of very many sounds
        // is checked in a blink)
        std::set<std::pair<int, long long>> numbersSeen;
        for (int i = 0; i < (int)song.samples.size(); i++) {
            const Sample* s = song.samples[(std::size_t)i].get();
            if (s == nullptr || s->use == Sample::Use::None) continue;
            const bool clash = !numbersSeen.insert(std::make_pair((int)s->use, (long long)s->waveNumber)).second;
            if ((s->use == Sample::Use::StreamWave || s->use == Sample::Use::AudioTrackWave) && s->use != soundUse(chip)) {
                Issue& is = c.add(CheckSeverity::Warning, "check.samples.kind",
                                  audioTrackChip(chip) ? "{0} is a stream sound, but {1} plays recorded sound from its audio track; it would not be saved."
                                                       : "{0} is an audio-track sound, but {1} plays recorded sound as streams; it would not be saved.",
                                  {sampleName(*s, i), chipName(chip)});
                is.fix.description = "Make it a sound this chip plays";
                const Sample::Use use = soundUse(chip);
                is.fix.apply = [i, use](const Song& in) {
                    Song out = in;
                    if (i < (int)out.samples.size() && out.samples[(std::size_t)i]) editSample(out, i).use = use;
                    return out;
                };
                continue;
            }
            const int low = s->use == Sample::Use::VoiceWave ? 0 : 1;
            if (clash || s->waveNumber < low || s->waveNumber > highestWave(s->use)) {
                Issue& is = c.add(CheckSeverity::Warning, "check.samples.number",
                                  clash ? "{0} has the wave number of another sound; only the first would be saved." : "{0} has no wave number the chip knows (1 to {1}); it would not be saved.",
                                  {sampleName(*s, i), num(highestWave(s->use))});
                is.fix.description = "Give it a free wave number";
                is.fix.apply = [i](const Song& in) {
                    Song out = in;
                    if (i >= (int)out.samples.size() || !out.samples[(std::size_t)i]) return out;
                    const Sample::Use use = out.samples[(std::size_t)i]->use;
                    for (int n = use == Sample::Use::VoiceWave ? 0 : 1; n <= highestWave(use); n++) {
                        bool taken = false;
                        for (int j = 0; j < (int)out.samples.size(); j++)
                            if (j != i && out.samples[(std::size_t)j] && out.samples[(std::size_t)j]->use == use && out.samples[(std::size_t)j]->waveNumber == n) taken = true;
                        if (!taken) {
                            editSample(out, i).waveNumber = n;
                            break;
                        }
                    }
                    return out;
                };
                continue;
            }
            // a rate the chip does not take for the coding: the sound is resampled to the nearest one it does
            if (s->rate != 0 && !audio::targetAcceptsRate(waveTarget(chip, s->use), s->coding, s->rate)) {
                Issue& is = c.add(CheckSeverity::Warning, "check.samples.rate", "{0} asks for {1} Hz, which {2} does not play; it would be saved at the nearest rate it does.",
                                  {sampleName(*s, i), num(s->rate), chipName(chip)});
                is.found = s->rate;
                is.fix.description = "Let the rate be chosen when saving";
                is.fix.apply = [i](const Song& in) {
                    Song out = in;
                    if (i < (int)out.samples.size() && out.samples[(std::size_t)i]) editSample(out, i).rate = 0;
                    return out;
                };
            }
            if (s->sound.empty() && s->fileWave.empty()) {
                c.add(CheckSeverity::Warning, "check.samples.empty", "{0} holds no sound; it would not be saved.", {sampleName(*s, i)});
            }
        }
        // notes of the sound channel that start no sound
        const Sample::Use use = soundUse(chip);
        for (int ch = 0; ch < c.channelCount() && ch < (int)c.flat.size(); ch++) {
            if (c.role(ch) != ChannelRole::Audio) continue;
            for (const Note& n : c.flat[(std::size_t)ch].notes) {
                const int wave = waveForKey(use, n.key);
                bool found = false;
                for (const std::shared_ptr<const Sample>& s : song.samples)
                    if (s && s->use == use && s->waveNumber == wave) found = true;
                if (found) continue;
                Issue& is = c.add(CheckSeverity::Warning, "check.samples.missing",
                                  wave < 0 ? "At {0}, a note on the sound channel {1} has a key that starts no sound; it would be left out."
                                           : "At {0}, a note on the sound channel {1} starts sound {2}, which the tune does not have; it would be left out.",
                                  {c.when(n.start), num(ch + 1), num(wave)});
                is.place = c.placeAt(ch, n.start, n.key);
                const Tick start = n.start;
                const int key = n.key;
                is.fix.description = "Remove the notes that start no sound";
                is.fix.apply = [ch, start, key](const Song& in) {
                    Song out = in;
                    (void)start;
                    (void)key;
                    const Chip ch2 = out.target.chip;
                    const Sample::Use u = soundUse(ch2);
                    forEachPart(out, ch, [&](Part& part) {
                        std::vector<Note> kept;
                        for (const Note& m : part.notes) {
                            const int w = waveForKey(u, m.key);
                            bool has = false;
                            for (const std::shared_ptr<const Sample>& s : out.samples)
                                if (s && s->use == u && s->waveNumber == w) has = true;
                            if (has) kept.push_back(m);
                        }
                        part.notes.swap(kept);
                    });
                    return out;
                };
                break;  // one issue per channel; the fix takes them all
            }
        }
    }
    // A channel that plays a voice of the file's own melody banks (MSB 7C) that the tune does not define:
    // the file then has no voice there and the chip plays another sound in its place. Measured: Dave Bristow's
    // BigBoy.mid converted without his voice 7C/01/52 renders differently, and the same file with Yamaha's setup data
    // put in renders exactly as Yamaha's BigBoy.mmf (docs/spec/conversion.md 7). The default set covers 7C/00 on MA-3 and
    // MA-5 when the file is written (smaf_export.h defaultVoices), so that bank is not counted there.
    if (c.on("check.voices") && (chip == Chip::MA3 || chip == Chip::MA5 || chip == Chip::MA7)) {
        for (int ch = 0; ch < c.channelCount() && ch < (int)c.flat.size(); ch++) {
            if (c.flat[(std::size_t)ch].notes.empty()) continue;
            std::vector<VoiceRef> refs(1, song.channels[(std::size_t)ch].voice);
            for (const VoiceChange& v : c.flat[(std::size_t)ch].voiceChanges) refs.push_back(v.voice);
            for (const VoiceRef& r : refs) {
                // melody banks only: on a key the file does not define a drum kit plays the chip's built-in drum
                if (r.source != VoiceRef::Source::Preset || r.bankMsb != 0x7C) continue;
                if (chip != Chip::MA7 && r.bankLsb == 0) continue;  // from the default set
                bool defined = false;
                for (const std::shared_ptr<const Voice>& v : song.voices)
                    if (v && v->place.bankMsb == r.bankMsb && v->place.bankLsb == r.bankLsb && v->place.program == r.program) defined = true;
                if (defined) continue;
                Issue& is = c.add(CheckSeverity::Warning, "check.voices.undefined",
                                  "Channel {0} plays voice {1}/{2}/{3} of the tune's own banks, which the tune does not define; the phone plays another sound in its place.",
                                  {num(ch + 1), num(r.bankMsb), num(r.bankLsb), num(r.program + 1)});
                is.place = c.placeAt(ch, -1);
                is.fix.description = "Use the built-in voice of the same number";
                const int program = r.program;
                is.fix.apply = [ch, program](const Song& in) {
                    Song out = in;
                    if (ch < (int)out.channels.size()) out.channels[(std::size_t)ch].voice = VoiceRef::preset(0, 0, (std::uint8_t)program);
                    return out;
                };
                break;
            }
        }
    }
    // MA-2: a drum channel of a new file plays one voice of the default set per key, and the MA-2 drum kits have keys
    // 24 to 84 only (fm_temp.vma: 61 voices in each of its two kits, the other places hold a silent placeholder;
    // read with edifon-cli voice-info). A note on another key has no voice, so the exporter leaves it out (smaf_export.h
    // convert.smaf.dropped). A file of MA-2 keeps its own program changes and is not counted.
    if (c.on("check.voices") && chip == Chip::MA2 && (song.source == nullptr || song.source->generation != smaf::Generation::MA2)) {
        for (int ch = 0; ch < c.channelCount() && ch < (int)c.flat.size(); ch++) {
            const Channel& chan = song.channels[(std::size_t)ch];
            if (chan.role == ChannelRole::Audio) continue;
            const VoiceRef& v = chan.voice;
            const bool kit = v.source == VoiceRef::Source::Preset && (v.bankMsb == 123 || v.bankMsb == 125 || (v.bankMsb & 0x80) != 0 || chan.role == ChannelRole::Drums);
            if (!kit) continue;
            long long outside = 0;
            Tick first = -1;
            int firstKey = -1;
            for (const Note& n : c.flat[(std::size_t)ch].notes)
                if (!ma2DrumKeySounds(song, n.key)) {
                    if (outside++ == 0) {
                        first = n.start;
                        firstKey = n.key;
                    }
                }
            if (outside == 0) continue;
            Issue& is = c.add(CheckSeverity::Warning, "check.voices.drum_key",
                              "Channel {0} plays {1} drum {1#note|notes} on keys the MA-2 drum kits have no sound for (they have keys 24 to 84); {1#it is|they are} left out of the file.",
                              {num(ch + 1), num(outside)});
            is.place = c.placeAt(ch, first, firstKey);
            is.found = outside;
            is.fix.description = "Remove these notes";
            is.fix.apply = [ch](const Song& in) {
                Song out = in;
                forEachPart(out, ch, [&in](Part& part) {
                    std::vector<int> drop;
                    for (std::size_t i = 0; i < part.notes.size(); i++)
                        if (!ma2DrumKeySounds(in, part.notes[i].key)) drop.push_back((int)i);
                    removeNotes(part, drop);
                });
                return out;
            };
        }
    }
    // the parts of a SMAF the song came from that a file of another chip cannot hold
    if (c.on("check.source") && song.source != nullptr) {
        const SourceFile& src = *song.source;
        const smaf::Generation now = chip == Chip::MA1 ? smaf::Generation::MA1 : chip == Chip::MA2 ? smaf::Generation::MA2 : chip == Chip::MA5 ? smaf::Generation::MA5
                                     : chip == Chip::MA7 ? smaf::Generation::MA7 : smaf::Generation::MA3;
        if (src.generation != now) {
            std::string parts;
            for (const smaf::Chunk& k : src.file.chunks) {
                // the pictures and the recorded sound are the song's own now and go with it (smaf_media.h, samples)
                const std::string what = k.hasPrefix(smaf::id::kMaster) ? "the master track" : std::string();
                if (!what.empty() && parts.find(what) == std::string::npos) parts += (parts.empty() ? "" : ", ") + what;
                if (k.hasPrefix(smaf::id::kScoreTrack) && chip != Chip::MA5 && chip != Chip::MA7)  // only these speak
                    for (const smaf::Chunk& sub : k.children)
                        if (sub.id == smaf::chunkId('M', 't', 'h', 'v') && parts.find("the speech") == std::string::npos) parts += std::string(parts.empty() ? "" : ", ") + "the speech";
            }
            if (!parts.empty()) {
                Issue& is = c.add(CheckSeverity::Warning, "check.source.parts", "The file this tune came from has {0}, which a file for {1} cannot hold; they would be left out.", {parts, chipName(chip)});
                const Target was = song.target;
                (void)was;
                is.fix.description = "Save it for the chip it came from again";
                const Chip back = src.generation == smaf::Generation::MA1 ? Chip::MA1 : src.generation == smaf::Generation::MA2 ? Chip::MA2 : src.generation == smaf::Generation::MA5 ? Chip::MA5
                                  : src.generation == smaf::Generation::MA7 ? Chip::MA7 : Chip::MA3;
                is.fix.apply = [back](const Song& in) {
                    Song out = in;
                    out.target.chip = back;
                    return out;
                };
            }
        }
    }
}

}  // namespace edifon::core::check_detail
