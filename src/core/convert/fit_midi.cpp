// Fitting to a plain MIDI tune and away from one. A MIDI tune has none of the chips' limits, so to become one a tune only
// loses what a MIDI file has no place for; to become a ringtone it loses the messages a chip does not know, and then goes
// through the steps of fit.cpp like any other.
#include <algorithm>
#include <cmath>

#include "core/convert/fit.h"
#include "core/convert/fit_internal.h"
#include "core/message.h"
#include "core/model/edit.h"

namespace edifon::core::fit_detail {

namespace {

void add(std::vector<Change>* changes, const char* code, const char* message, std::vector<std::string> args, int channel, long long count) {
    Change c;
    c.code = code;
    c.message = message;
    c.args = std::move(args);
    c.channel = channel;
    c.count = count;
    changes->push_back(std::move(c));
}

std::string num(long long n) { return std::to_string(n); }

VoiceRef midiVoice(const Song& song, const VoiceRef& v, bool drums) {
    if (drums || v.source == VoiceRef::Source::None) return VoiceRef();
    if (v.source == VoiceRef::Source::Song) return VoiceRef::preset(0, 0, songVoiceInfo(song, v.voice).program & 0x7F);
    // every chip numbers its instruments as General MIDI does
    return VoiceRef::preset(0, 0, v.program & 0x7F);
}

}  // namespace

Song midiFromChip(const Song& from, std::vector<Change>* changes) {
    Song song = from;
    const VelocityCurve curve = limitsOf(from.target).velocityCurve;
    song.target = Target::midi();
    song.masterVolume = 127;
    song.midiSystem = MidiSystem::Gm;
    song.voices.clear();
    song.samples.clear();
    song.scripts.clear();
    song.graphics = nullptr;
    song.source = nullptr;
    song.channels.resize((std::size_t)channelCount(song.target));
    long long sounds = 0, own = 0, raw = 0;
    std::vector<char> silent(song.channels.size(), 0);
    for (std::size_t i = 0; i < song.channels.size(); i++) {
        Channel& c = song.channels[i];
        silent[i] = c.role == ChannelRole::Audio || c.role == ChannelRole::Speech;
        if (silent[i]) c.role = i == 9 ? ChannelRole::Drums : ChannelRole::Melody;
        if (i < from.channels.size()) {
            own += c.voice.source == VoiceRef::Source::Song;
            c.voice = midiVoice(from, c.voice, c.role == ChannelRole::Drums);
        } else if (i == 9) {
            c.role = ChannelRole::Drums;
            c.followsKey = false;
        }
        c.lamp = c.motor = false;
    }
    for (std::size_t p = 0; p < song.patterns.size(); p++) {
        for (std::size_t i = song.channels.size(); i < song.patterns[p]->parts.size(); i++)
            if (song.patterns[p]->parts[i]) sounds += (long long)song.patterns[p]->parts[i]->notes.size();
        auto pattern = std::make_shared<Pattern>(*song.patterns[p]);
        pattern->parts.resize(std::min(pattern->parts.size(), song.channels.size()));
        for (std::size_t i = 0; i < pattern->parts.size(); i++) {
            if (!pattern->parts[i]) continue;
            if (silent[i]) {
                sounds += (long long)pattern->parts[i]->notes.size();
                pattern->parts[i] = nullptr;
                continue;
            }
            auto part = std::make_shared<Part>(*pattern->parts[i]);
            raw += (long long)part->raw.size();
            part->raw.clear();
            for (VoiceChange& v : part->voiceChanges) v.voice = midiVoice(from, v.voice, song.channels[i].role == ChannelRole::Drums);
            if (curve == VelocityCurve::Log20)  // the synthesizer follows General MIDI's curve, 40 log: the same loudness
                for (Note& n : part->notes) n.velocity = (std::uint8_t)std::max(1L, std::min(127L, std::lround(127.0 * std::sqrt(n.velocity / 127.0))));
            pattern->parts[i] = part->empty() ? nullptr : std::shared_ptr<const Part>(part);
        }
        song.patterns[p] = pattern;
    }
    if (changes != nullptr) {
        if (own > 0)
            add(changes, "fit.midi.voices", "{0} {0#channel plays a voice|channels play voices} made for {1}; a MIDI tune has the General MIDI instruments, so the one with the same number plays instead.",
                {num(own), chipName(from.target.chip)}, -1, own);
        if (sounds > 0)
            add(changes, "fit.midi.sounds", "{0} {0#note|notes} of recorded sounds or speech {0#was|were} left out: a MIDI file holds no sounds.", {num(sounds)}, -1, sounds);
        if (from.graphics != nullptr) add(changes, "fit.midi.pictures", "The pictures and words for the phone's screen were left out: a MIDI file has no place for them.", {}, -1, 1);
        if (raw > 0) add(changes, "fit.midi.messages", "{0} {0#message|messages} for {1} {0#was|were} left out.", {num(raw), chipName(from.target.chip)}, -1, raw);
    }
    return song;
}

Song chipFromMidi(const Song& from, const Target& to, std::vector<Change>* changes) {
    Song song = from;
    if (song.masterVolume == 127) song.masterVolume = 100;  // what a chip's own tools start with
    song.midiSystem = MidiSystem::None;
    song.soundBank = nullptr;
    long long dropped = 0;
    for (std::shared_ptr<const Pattern>& p : song.patterns) {
        auto pattern = std::make_shared<Pattern>(*p);
        for (std::shared_ptr<const Part>& q : pattern->parts) {
            if (!q) continue;
            auto part = std::make_shared<Part>(*q);
            // texts go without a word, they make no sound; system messages stay, the exporters know which a chip takes
            part->raw.erase(std::remove_if(part->raw.begin(), part->raw.end(), [&](const RawEvent& r) {
                const bool channel = !r.bytes.empty() && r.bytes[0] >= 0x80 && r.bytes[0] < 0xF0;
                dropped += channel;
                return channel || r.bytes.empty() || r.bytes[0] == 0xFF;
            }), part->raw.end());
            part->lanes.erase(std::remove_if(part->lanes.begin(), part->lanes.end(), [&](const ControlLane& l) {
                switch (l.control) {
                    case kControlModulation: case kControlVolume: case kControlPan: case kControlExpression: case kControlHold: return false;
                    default: break;
                }
                if (l.control >= 128) return false;
                dropped += (long long)l.points.size();
                return true;
            }), part->lanes.end());
            q = part->empty() ? nullptr : std::shared_ptr<const Part>(part);
        }
        p = pattern;
    }
    for (Channel& c : song.channels) c.bendRange = std::min<std::uint8_t>(c.bendRange, 24);
    if (dropped > 0 && changes != nullptr)
        add(changes, "fit.controls.midi", "{0} {0#controller message|controller messages} that {1} does not know {0#was|were} left out (effect sends, sound controllers and the like).", {num(dropped), chipName(to.chip)}, -1, dropped);
    return song;
}

}  // namespace edifon::core::fit_detail
