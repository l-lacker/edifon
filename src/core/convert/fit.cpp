// Fitting a song to a chip. The steps are described in fit.h and docs/spec/fit.md; each function here says which
// document its numbers come from (short names as in docs/spec/targets.md section 1.2).
#include "core/convert/fit.h"
#include "core/message.h"

#include <algorithm>
#include <cmath>
#include <map>
#include <set>

#include "core/check/check.h"
#include "core/convert/fit_internal.h"
#include "core/convert/fit_notes.h"
#include "core/model/edit.h"
#include "core/model/voice.h"

namespace edifon::core {

using namespace fit_detail;

namespace {

// --- small helpers ----------------------------------------------------------------------------------------------

std::string chipText(const TargetLimits& l) {
    std::string s = chipName(l.chip);
    if (modeCount(l.chip) > 1) s += std::string(" in ") + modeName(l.chip, l.mode) + " mode";
    return s;
}

std::string chipOnly(const TargetLimits& l) { return chipName(l.chip); }

const char* roleWords(ChannelRole r) {
    switch (r) {
        case ChannelRole::Drums: return "drum";
        case ChannelRole::Audio: return "recorded sound";
        case ChannelRole::Speech: return "speech";
        default: return "melody";
    }
}

ChannelKind kindOf(ChannelRole r) {
    switch (r) {
        case ChannelRole::Drums: return ChannelKind::Drum;
        case ChannelRole::Audio: return ChannelKind::Stream;
        case ChannelRole::Speech: return ChannelKind::Hv;
        default: return ChannelKind::Melody;
    }
}

int channelSlots(const Song& song) { return (int)song.channels.size(); }

bool channelHasContent(const Song& s, int ch) {
    for (size_t p = 0; p < s.patterns.size(); p++) {
        const Part* part = partOf(s, p, ch);
        if (part != nullptr && !part->empty()) return true;
    }
    return false;
}

long long patternNoteCount(const Song& s, int ch) {
    long long n = 0;
    for (size_t p = 0; p < s.patterns.size(); p++) {
        const Part* part = partOf(s, p, ch);
        if (part != nullptr) n += (long long)part->notes.size();
    }
    return n;
}

// The smallest tick whose time is at least us, and the largest whose time is at most us.
Tick tickAtLeast(const TimeMap& t, std::int64_t us) {
    Tick k = t.microsToTicks(us);
    while (t.ticksToMicros(k) < us && k < kMaxTick) k++;
    while (k > 0 && t.ticksToMicros(k - 1) >= us) k--;
    return k;
}

Tick tickAtMost(const TimeMap& t, std::int64_t us) {
    Tick k = t.microsToTicks(us);
    while (k > 0 && t.ticksToMicros(k) > us) k--;
    while (k < kMaxTick && t.ticksToMicros(k + 1) <= us) k++;
    return k;
}

// --- voices: what each chip has as presets (see mapVoice in fit.h) ---------------------------------------------

bool isDrumBank(int msb) { return msb == 123 || msb == 125 || msb == 127; }

bool melodyPresetOk(Chip chip, int msb, int lsb) {
    if (msb == 0 && lsb == 0) return true;
    switch (chip) {
        case Chip::Midi: return true;
        case Chip::MA1: return true;  // Gl121 p.5: the program is the tone, of the 128 General MIDI tones built in
        case Chip::MA2: return (msb == 122 && (lsb == 0 || lsb == 1)) || (msb == 124 && lsb == 0);  // um132_e p.65; SSD maps 124 to 122
        case Chip::MA3:
        case Chip::MA5: return (msb == 124 && lsb == 0) || (msb == 122 && lsb == 0);  // GL-L p.11, GL5 p.12: 122 becomes 124
        case Chip::MA7: return (msb == 124 && (lsb == 0 || lsb == 1)) || (msb == 122 && lsb == 0);  // GL7 p.24: 124/1 is the start
    }
    return true;
}

bool drumPresetOk(Chip chip, int msb, int lsb, int program, int channel) {
    (void)lsb;
    if (chip == Chip::MA1) return true;
    // A drum channel on MIDI channel 10 needs no bank select (GL5 p.12-13; GL7 p.24); the MA-2 tool wants bank 123
    // (Gl100_e p.5).
    if (msb == 0 && lsb == 0 && channel == 9 && chip != Chip::MA2) return true;
    if (msb != 123 && msb != 125) return false;
    switch (chip) {
        case Chip::MA2: return program <= 1;   // um132_e p.65, which counts from 1: PC1 a 2 operator kit, PC2 a 4 operator kit, PC3 to 10 hold ADPCM
        case Chip::MA3:
        case Chip::MA5: return program <= 1;   // GL5 p.12: programs 0 and 1 are the presets, 2 to 9 user kits
        default: return true;                  // MA-7: no document limits the program
    }
}

// A preset of another chip's default bank, as the same program of this chip's default bank: Yamaha's tools number
// the General MIDI set of each chip in a bank of its own (MA-2 122/0 with 2 operators and 122/1 with 4, MA-3 and
// MA-5 124/0, MA-7 124/0 and 124/1; drum kits MA-2 123, the others 125, program 0 or 1), and a MIDI file made for one
// chip names that chip's. The voice itself is "the same" only by its General MIDI program. Returns the voice
// unchanged when it is no such preset or already this chip's.
VoiceRef samePresetHere(Chip chip, const VoiceRef& v, bool drums) {
    if (v.source != VoiceRef::Source::Preset || chip == Chip::MA1) return v;
    const bool drumBank = v.bankMsb == 123 || v.bankMsb == 125;
    if (drums || drumBank) {
        if (!drumBank || v.bankLsb != 0 || v.program > 1) return v;
        const std::uint8_t here = chip == Chip::MA2 ? 123 : 125;
        return v.bankMsb == here ? v : VoiceRef::preset(here, 0, v.program);
    }
    if (chip == Chip::MA2) return v.bankMsb == 124 && v.bankLsb == 0 ? VoiceRef::preset(122, 0, v.program) : v;
    if (v.bankMsb == 122 && (v.bankLsb == 0 || v.bankLsb == 1)) return VoiceRef::preset(124, 0, v.program);
    return v;
}

VoiceRef drumDefault(Chip chip) {
    return chip == Chip::MA2 ? VoiceRef::preset(123, 0, 0) : VoiceRef::preset(125, 0, 0);
}

// Whether the song has a drum sound of its own in a kit.
bool songKit(const Song& song, int kit) {
    for (const std::shared_ptr<const Voice>& v : song.voices)
        if (v && v->isDrum() && (v->chip == Chip::MA2 ? v->place.bankMsb & 0x7F : v->place.program) == kit) return true;
    return false;
}

bool songVoiceOk(const fit_detail::SongVoiceInfo& v, const TargetLimits& l) {
    if (!v.exists) return false;
    if (v.raw) return v.chip == l.chip;
    const bool sameFamily = v.chip == l.chip || ((v.chip == Chip::MA3 || v.chip == Chip::MA5) && (l.chip == Chip::MA3 || l.chip == Chip::MA5));
    if (!sameFamily) return false;  // the voice parameters of MA-1, MA-2 and MA-7 are their own (smaf-voices.md)
    if (v.al && (l.chip != Chip::MA5 || l.alDefinedMax <= 0)) return false;
    if (l.voiceTypes != 0) {
        if (v.wave && (l.voiceTypes & kVoicePcm) == 0) return false;
        if (v.fm && v.fourOp && (l.voiceTypes & kVoiceFm4Op) == 0) return false;
    }
    return true;
}

}  // namespace

std::string changeText(const Change& change, const char* language) {
    return formatMessage(change.message, change.args, language);
}

const std::vector<std::string>& fitResponsibleFor() {
    static const std::vector<std::string> codes = {
        "check.timebase", "check.channel", "check.key", "check.timing.long_note", "check.voices.drum_change",
        "check.voices.change_while_sounding", "check.polyphony", "check.adpcm", "check.controls", "check.bend",
    };
    return codes;
}

VoiceRef mapVoice(const Song& song, const VoiceRef& voice, ChannelRole role, int channel, const TargetLimits& limits, VoiceMapReason* reason) {
    if (reason != nullptr) *reason = VoiceMapReason::None;
    if (voice.source == VoiceRef::Source::None) return voice;
    if (role == ChannelRole::Audio || role == ChannelRole::Speech) return voice;  // the waves and scripts decide there
    const bool drums = role == ChannelRole::Drums;
    if (voice.source == VoiceRef::Source::Song) {
        const fit_detail::SongVoiceInfo info = fit_detail::songVoiceInfo(song, voice.voice);
        if (songVoiceOk(info, limits)) return voice;
        if (reason != nullptr) *reason = VoiceMapReason::SongVoice;
        return drums ? drumDefault(limits.chip) : VoiceRef::preset(0, 0, info.program);
    }
    // another chip's default bank: the same program of this chip's (listed by the voices step)
    const VoiceRef here = samePresetHere(limits.chip, voice, drums);
    if (!(here == voice)) {
        if (reason != nullptr) *reason = VoiceMapReason::OtherChipBank;
        return here;
    }
    if (drums) {
        if (drumPresetOk(limits.chip, voice.bankMsb, voice.bankLsb, voice.program, channel)) return voice;
        // a kit the song puts sounds into: its other keys play the chip's own drums (smaf-voices.md)
        if (isDrumBank(voice.bankMsb) && voice.program <= 9 && songKit(song, voice.program)) return voice;
        if (reason != nullptr) *reason = isDrumBank(voice.bankMsb) ? VoiceMapReason::NotPreset : VoiceMapReason::NeedsDrumKit;
        return drumDefault(limits.chip);
    }
    if (isDrumBank(voice.bankMsb)) return voice;  // a drum kit on a melody channel: the roles step decides
    if (melodyPresetOk(limits.chip, voice.bankMsb, voice.bankLsb)) return voice;
    if (reason != nullptr) *reason = VoiceMapReason::NotPreset;
    return VoiceRef::preset(0, 0, voice.program);
}

namespace fitstep {

// --- 1. target --------------------------------------------------------------------------------------------------

// A mode the chip does not have becomes its first; a timebase its files cannot hold becomes the nearest one they
// can (Gl100_e p.11, GL3 p.6, GL5 p.8, UM7 p.9), the shorter one when two are as near.
void target(Song& song, FitContext& ctx) {
    Target t = ctx.to;
    if (t.fmMode >= modeCount(t.chip)) {
        add(ctx, "fit.target.mode", "{0} has no mode {1}; the song uses its first mode, {2}.", {chipName(t.chip), num(t.fmMode), modeCount(t.chip) > 1 ? modeName(t.chip, 0) : "the only one"}, -1, -1, 1, modeCount(t.chip));
        t.fmMode = 0;
    }
    const TargetLimits l = limitsOf(t);
    if (l.timebaseMask != 0 && !timebaseAllowed(l, t.timebaseMs)) {
        int best = -1;
        for (int i = 0; i < kTimebaseCount; i++) {
            if (!timebaseAllowed(l, kTimebases[i])) continue;
            if (best < 0 || std::abs(kTimebases[i] - (int)t.timebaseMs) < std::abs(best - (int)t.timebaseMs)) best = kTimebases[i];
        }
        if (best > 0) {
            add(ctx, "fit.target.timebase", "A timebase of {0} ms is not one {1} files can hold; the song uses {2} ms.", {num(t.timebaseMs), chipText(l), num(best)}, -1, -1, 1, best);
            t.timebaseMs = (std::uint8_t)best;
        }
    }
    song.target = t;
    ctx.to = t;
    ctx.limits = limitsOf(t);
}

// --- 2. channels ------------------------------------------------------------------------------------------------

namespace {

void moveChannel(Song& song, int from, int to) {
    for (size_t p = 0; p < song.patterns.size(); p++) {
        const Pattern* pat = song.patterns[p].get();
        if (pat == nullptr || pat->part(from) == nullptr) continue;
        Pattern& dst = editPattern(song, (int)p);
        if ((int)dst.parts.size() <= to) dst.parts.resize((size_t)to + 1);
        dst.parts[(size_t)to] = dst.parts[(size_t)from];
        dst.parts[(size_t)from].reset();
    }
    song.channels[(size_t)to] = song.channels[(size_t)from];
    song.channels[(size_t)from] = Channel();
}

void dropChannel(Song& song, int ch) {
    for (size_t p = 0; p < song.patterns.size(); p++) {
        const Pattern* pat = song.patterns[p].get();
        if (pat == nullptr || pat->part(ch) == nullptr) continue;
        editPattern(song, (int)p).parts[(size_t)ch].reset();
    }
    song.channels[(size_t)ch].lamp = false;
    song.channels[(size_t)ch].motor = false;
}

}  // namespace

// Gl121 p.3 (MA-1: four channels), Gl100_e p.4, GL5 p.8, GL7 p.10 (16 MIDI channels; MA-7 adds 16 audio tracks).
void channels(Song& song, FitContext& ctx) {
    const TargetLimits& l = ctx.limits;
    const int count = channelCount(ctx.to);
    const bool tracks = l.chip == Chip::MA7 && l.audioTracks > 0 && l.midiChannels != kUnknown;
    const int midi = tracks ? l.midiChannels : count;
    auto audioSlot = [&](int ch) { return tracks && ch >= midi; };

    const std::vector<FlatChannel> flat = flatten(song);
    std::vector<long long> used(song.channels.size(), 0);
    for (size_t ch = 0; ch < flat.size(); ch++) used[ch] = (long long)flat[ch].notes.size();

    std::vector<int> movers;
    for (int ch = 0; ch < channelSlots(song); ch++) {
        if (!channelHasContent(song, ch)) continue;
        const bool wantsAudio = song.channels[(size_t)ch].role == ChannelRole::Audio;
        if (ch >= count || (tracks && audioSlot(ch) != wantsAudio)) movers.push_back(ch);
    }
    if ((int)song.channels.size() < count) song.channels.resize((size_t)count);
    // The channels with the most notes are placed first, so that what is dropped is what is used least.
    std::stable_sort(movers.begin(), movers.end(), [&](int a, int b) {
        const long long ua = (size_t)a < used.size() ? used[(size_t)a] : 0, ub = (size_t)b < used.size() ? used[(size_t)b] : 0;
        return ua != ub ? ua > ub : a < b;
    });
    std::vector<bool> taken((size_t)count, false);
    for (int s = 0; s < count; s++) taken[(size_t)s] = channelHasContent(song, s);
    for (int m : movers) {
        const bool wantsAudio = song.channels[(size_t)m].role == ChannelRole::Audio;
        int slot = -1;
        for (int s = 0; s < count && slot < 0; s++)
            if (!taken[(size_t)s] && (!tracks || audioSlot(s) == wantsAudio)) slot = s;
        const long long notes = patternNoteCount(song, m);
        if (slot >= 0) {
            moveChannel(song, m, slot);
            taken[(size_t)slot] = true;
            if (m < count) taken[(size_t)m] = false;
            Change* c = nullptr;
            if (m >= count)
                c = &add(ctx, "fit.channels.moved", "Channel {0} moved to channel {1}, which was free: {2} has {3} channels.", {num(m + 1), num(slot + 1), chipOnly(l), num(count)}, slot, -1, notes, count);
            else if (wantsAudio)
                c = &add(ctx, "fit.channels.moved_to_track", "Channel {0} plays recorded sound and moved to channel {1}: {2} plays recorded sound on its audio tracks, channels {3} to {4}.",
                         {num(m + 1), num(slot + 1), chipOnly(l), num(midi + 1), num(count)}, slot, -1, notes, midi);
            else
                c = &add(ctx, "fit.channels.moved_from_track", "Channel {0} moved to channel {1}: on {2}, channels {3} to {4} are audio tracks, which play recorded sound only.",
                         {num(m + 1), num(slot + 1), chipOnly(l), num(midi + 1), num(count)}, slot, -1, notes, midi);
            c->fromChannel = m;
        } else {
            dropChannel(song, m);
            Change& c = add(ctx, "fit.channels.dropped", "Channel {0} was left out with its {1} {1#note|notes}: {2} has {3} channels for it and none was free. Channels with fewer notes are left out first.",
                            {num(m + 1), num(notes), chipOnly(l), num(tracks ? (wantsAudio ? count - midi : midi) : count)}, -1, -1, notes, count);
            c.fromChannel = m;
        }
    }
    if ((int)song.channels.size() > count) song.channels.resize((size_t)count);
}

// --- 3. roles ---------------------------------------------------------------------------------------------------

namespace {

long long clearNotes(Song& song, int ch) {
    long long n = 0;
    editParts(song, ch, [&](Part& part, int) {
        if (part.notes.empty()) return false;
        n += (long long)part.notes.size();
        part.notes.clear();
        return true;
    });
    return n;
}

}  // namespace

// Recorded sound needs stream voices and speech the HV voice (targets.md 2 to 6); bank MSB 125 makes a channel a
// drum channel (UM5 p.48, GL5 p.12-13).
void roles(Song& song, FitContext& ctx) {
    const TargetLimits& l = ctx.limits;
    for (int ch = 0; ch < channelSlots(song); ch++) {
        Channel& c = song.channels[(size_t)ch];
        if (c.role == ChannelRole::Audio && l.streamVoices == 0) {
            const long long n = clearNotes(song, ch);
            if (n > 0)
                add(ctx, "fit.roles.no_stream", "{0} {0#note|notes} of channel {1} {0#was|were} removed: {0#it starts a recorded sound|they start recorded sounds}, which {2} cannot play.", {num(n), num(ch + 1), chipText(l)}, ch, -1, n, 0);
        } else if (c.role == ChannelRole::Speech && l.hvVoices == 0) {
            const long long n = clearNotes(song, ch);
            if (n > 0) add(ctx, "fit.roles.no_speech", "{0} {0#note|notes} of channel {1} {0#was|were} removed: {0#it starts speech|they start speech}, which {2} cannot play.", {num(n), num(ch + 1), chipText(l)}, ch, -1, n, 0);
        } else if (c.role == ChannelRole::Melody && c.voice.source == VoiceRef::Source::Preset && isDrumBank(c.voice.bankMsb) && l.chip != Chip::MA1 &&
                   patternNoteCount(song, ch) > 0) {
            c.role = ChannelRole::Drums;
            add(ctx, "fit.roles.drums", "Channel {0} uses a drum kit (bank {1}) as its voice, so {2} plays it as drums; it is now a drum channel.", {num(ch + 1), num(c.voice.bankMsb), chipOnly(l)}, ch, -1, 1, -1);
        }
    }
}

// --- 4. keys ----------------------------------------------------------------------------------------------------

namespace {

std::string rangeText(const TargetLimits& l, ChannelKind kind) {
    switch (kind) {
        case ChannelKind::Melody: return num(l.melodyKeyMin) + " to " + num(l.melodyKeyMax);
        case ChannelKind::Drum: return num(l.drumKeyMin) + " to " + num(l.drumKeyMax);
        case ChannelKind::Stream: return "0 to " + num(l.streamKeyLowMax) + " and " + num(l.streamKeyHighMin) + " to " + num(l.streamKeyHighMax);
        case ChannelKind::Hv: return "0 to " + num(l.hvKeyMax);
    }
    return "";
}

int foldKey(int key, int lo, int hi) {
    while (key < lo) key += 12;
    while (key > hi) key -= 12;
    if (key < lo) key = lo;  // a range narrower than an octave
    return key;
}

}  // namespace

// Keys: Um121 p.10 (MA-1), Gl100_e p.8 (MA-2), GL3 p.8, GL5 p.10, GL7 p.22.
void keys(Song& song, FitContext& ctx) {
    const TargetLimits& l = ctx.limits;
    for (int ch = 0; ch < channelSlots(song); ch++) {
        const ChannelRole role = song.channels[(size_t)ch].role;
        const ChannelKind kind = kindOf(role);
        if ((role == ChannelRole::Audio && l.streamVoices == 0) || (role == ChannelRole::Speech && l.hvVoices == 0)) continue;
        std::vector<int> all;
        long long out = 0;
        Tick firstOut = -1;
        for (size_t p = 0; p < song.patterns.size(); p++) {
            const Part* part = partOf(song, p, ch);
            if (part == nullptr) continue;
            for (const Note& n : part->notes) {
                all.push_back(n.key);
                if (!keyPlayable(l, kind, n.key)) {
                    out++;
                    if (firstOut < 0 || n.start < firstOut) firstOut = n.start;
                }
            }
        }
        if (out == 0) continue;
        if (kind == ChannelKind::Melody) {
            if (l.melodyKeyMin == kUnknown) continue;
            const int lo = l.melodyKeyMin, hi = l.melodyKeyMax;
            auto outAfter = [&](int k) {
                long long o = 0;
                for (int key : all) {
                    const int m = key + 12 * k;
                    if (m < lo || m > hi) o++;
                }
                return o;
            };
            // the octave shift that leaves fewest notes out of range; the smallest shift of equals, down before up
            int bestK = 0;
            long long bestOut = out;
            for (int step = 1; step <= 10; step++)
                for (int sign = -1; sign <= 1; sign += 2) {
                    const long long o = outAfter(sign * step);
                    if (o < bestOut) { bestOut = o; bestK = sign * step; }
                }
            int shift = 0;
            if (out * 100 > (long long)all.size() * ctx.options.wholeChannelPercent && bestK != 0) shift = bestK;
            long long folded = 0;
            editParts(song, ch, [&](Part& part, int) {
                bool changed = false;
                for (Note& n : part.notes) {
                    int k = n.key + 12 * shift;
                    if (k < lo || k > hi) {
                        k = foldKey(k, lo, hi);
                        folded++;
                    }
                    if (k != n.key) { n.key = (std::uint8_t)k; changed = true; }
                }
                return changed;
            });
            if (shift != 0)
                add(ctx, "fit.keys.channel_octave", "The whole of channel {1} ({0} {0#note|notes}) moved {2} {2#octave|octaves} {3}: most of its notes lay outside the keys {4} plays ({5}).",
                    {num((long long)all.size()), num(ch + 1), num(std::abs(shift)), shift < 0 ? "down" : "up", chipOnly(l), rangeText(l, kind)},
                    ch, firstOut, (long long)all.size(), -1);
            if (folded > 0)
                add(ctx, "fit.keys.note_octave", "{0} {0#note|notes} of channel {1} outside the keys {2} plays ({3}) moved by whole octaves into range (first at {4}).",
                    {num(folded), num(ch + 1), chipOnly(l), rangeText(l, kind), when(song, firstOut)}, ch, firstOut, folded, -1);
            continue;
        }
        long long dropped = 0;
        editParts(song, ch, [&](Part& part, int) {
            const size_t before = part.notes.size();
            part.notes.erase(std::remove_if(part.notes.begin(), part.notes.end(), [&](const Note& n) { return !keyPlayable(l, kind, n.key); }), part.notes.end());
            dropped += (long long)(before - part.notes.size());
            return before != part.notes.size();
        });
        const char* what = kind == ChannelKind::Drum ? "drum" : (kind == ChannelKind::Stream ? "recorded sound" : "speech script");
        add(ctx, "fit.keys.dropped", "{0} {0#note|notes} of {1} channel {2} {0#was|were} removed: on {3} the keys outside {4} start no {5} (first at {6}).",
            {num(dropped), roleWords(role), num(ch + 1), chipOnly(l), rangeText(l, kind), what, when(song, firstOut)}, ch, firstOut, dropped, -1);
    }
}

// --- 5. lengths -------------------------------------------------------------------------------------------------

// The MA-2 gate time holds at most 16511 units of the timebase (Gl100_e p.11).
void lengths(Song& song, FitContext& ctx) {
    const TargetLimits& l = ctx.limits;
    if (l.gateMaxTicks == kUnknown || song.target.timebaseMs < 1) return;
    const std::int64_t maxUs = (std::int64_t)l.gateMaxTicks * song.target.timebaseMs * 1000;
    const std::vector<std::vector<FlatNote>> fn = flatNotes(song);
    NoteEdits edits;
    for (const std::vector<FlatNote>& ch : fn)
        for (const FlatNote& f : ch) {
            const std::int64_t a = song.time.ticksToMicros(f.start);
            if (song.time.ticksToMicros(f.end) - a > maxUs) edits.shorten(f, tickAtMost(song.time, a + maxUs));
        }
    if (edits.empty()) return;
    for (const auto& kv : edits.apply(song)) {
        const long long n = kv.second.shortened + kv.second.dropped;
        if (n == 0) continue;
        add(ctx, "fit.lengths.long_note", "{0} {0#note|notes} of channel {1} {0#was|were} shortened to {2} seconds, the longest note {3} can hold with a timebase of {4} ms (first at {5}).",
            {num(n), num(kv.first + 1), num(maxUs / 1000000), chipOnly(l), num(song.target.timebaseMs), when(song, kv.second.first)}, kv.first, kv.second.first, n, l.gateMaxTicks);
    }
}

// Where the chip has no pedal (Hold), the notes themselves last until it goes up, or until their key is struck again.
// Decided in each pattern by its own lane; no note goes past the end of its pattern.
void pedal(Song& song, FitContext& ctx) {
    if (controlKept(ctx.limits.chip, kControlHold)) return;
    for (int ch = 0; ch < channelSlots(song); ch++) {
        if (song.channels[(size_t)ch].role != ChannelRole::Melody) continue;
        long long longer = 0;
        Tick first = -1;
        editParts(song, ch, [&](Part& part, int pattern) {
            const ControlLane* lane = part.lane(kControlHold);
            if (lane == nullptr || lane->points.empty()) return false;
            const std::vector<ControlPoint>& points = lane->points;
            const Tick last = patternLength(song, pattern);
            Tick next[128];
            std::fill(next, next + 128, last);
            bool changed = false;
            for (size_t i = part.notes.size(); i-- > 0;) {
                Note& n = part.notes[i];
                const Tick again = next[n.key & 127];
                if (n.start < again) next[n.key & 127] = n.start;
                // the pedal as the key goes up: the last point before that
                auto p = std::lower_bound(points.begin(), points.end(), n.end(), [](const ControlPoint& c, Tick t) { return c.tick < t; });
                if (p == points.begin() || (p - 1)->value < 64) continue;
                while (p != points.end() && p->value >= 64) ++p;
                const Tick end = std::min(again, p == points.end() ? last : p->tick);
                if (end <= n.end()) continue;
                n.length = end - n.start;
                longer++;
                if (first < 0 || n.start < first) first = n.start;
                changed = true;
            }
            return changed;
        });
        if (longer > 0)
            add(ctx, "fit.pedal.longer", "{0} {0#note|notes} of channel {1} now {0#lasts|last} until the pedal goes up: {2} has no pedal of its own.", {num(longer), num(ch + 1), chipOnly(ctx.limits)}, ch, first, longer, -1);
    }
}

// --- 6. voices --------------------------------------------------------------------------------------------------

namespace {

std::string bankText(const VoiceRef& v) { return num(v.bankMsb) + "/" + num(v.bankLsb); }

}  // namespace

// The banks of mapVoice; voice changes: MA-1 keeps the first voice of a channel (Gl121 p.5), MA-2 refuses voice
// changes on drum channels (Gl100_e p.5), MA-2, MA-3 and MA-5 refuse a voice change while a note sounds (UM5 p.89,
// UM-L p.78, Gl100_e p.5); MA-7 is not documented either way and is left as it is.
void voices(Song& song, FitContext& ctx) {
    const TargetLimits& l = ctx.limits;
    for (int ch = 0; ch < channelSlots(song); ch++) {
        Channel& c = song.channels[(size_t)ch];
        bool hasVoiceChanges = false;
        for (size_t p = 0; p < song.patterns.size(); p++) {
            const Part* part = partOf(song, p, ch);
            if (part != nullptr && !part->voiceChanges.empty()) hasVoiceChanges = true;
        }
        if (patternNoteCount(song, ch) == 0 && !hasVoiceChanges) continue;

        VoiceMapReason reason = VoiceMapReason::None;
        const VoiceRef mapped = mapVoice(song, c.voice, c.role, ch, l, &reason);
        if (reason == VoiceMapReason::SongVoice) {
            add(ctx, "fit.voices.song_voice", "Channel {0} played voice {1} of the song, which {2} cannot play; it now plays the preset at bank {3}, program {4}.",
                {num(ch + 1), num(c.voice.voice + 1), chipText(l), bankText(mapped), num(mapped.program)}, ch, -1, 1, -1);
        } else if (reason == VoiceMapReason::NeedsDrumKit) {
            add(ctx, "fit.voices.drum_kit", "Channel {0} is a drum channel, but bank {1}, program {2} is no drum kit of {3}; it now plays the kit at bank {4}, program {5}.",
                {num(ch + 1), bankText(c.voice), num(c.voice.program), chipOnly(l), bankText(mapped), num(mapped.program)}, ch, -1, 1, -1);
        } else if (reason == VoiceMapReason::OtherChipBank) {
            add(ctx, "fit.voices.bank", "Channel {0}: bank {1}, program {2} is another chip's standard bank; it now plays bank {3}, program {4}, the same program in the standard bank of {5}.",
                {num(ch + 1), bankText(c.voice), num(c.voice.program), bankText(mapped), num(mapped.program), chipOnly(l)}, ch, -1, 1, -1);
        } else if (reason == VoiceMapReason::NotPreset) {
            add(ctx, "fit.voices.preset", "Channel {0}: bank {1}, program {2} is not a preset of {3}; it now plays bank {4}, program {5}, the General MIDI program of the same number.",
                {num(ch + 1), bankText(c.voice), num(c.voice.program), chipOnly(l), bankText(mapped), num(mapped.program)}, ch, -1, 1, -1);
        }
        if (reason != VoiceMapReason::None) c.voice = mapped;

        if (!hasVoiceChanges) continue;
        const bool dropAll = l.chip == Chip::MA1 || (l.chip == Chip::MA2 && c.role == ChannelRole::Drums);
        long long dropped = 0, remapped = 0;
        Tick first = -1;
        editParts(song, ch, [&](Part& part, int) {
            if (part.voiceChanges.empty()) return false;
            if (dropAll) {
                dropped += (long long)part.voiceChanges.size();
                if (first < 0 || part.voiceChanges.front().tick < first) first = part.voiceChanges.front().tick;
                part.voiceChanges.clear();
                return true;
            }
            bool changed = false;
            for (VoiceChange& v : part.voiceChanges) {
                VoiceMapReason r = VoiceMapReason::None;
                const VoiceRef m = mapVoice(song, v.voice, c.role, ch, l, &r);
                if (r == VoiceMapReason::None) continue;
                v.voice = m;
                remapped++;
                if (first < 0 || v.tick < first) first = v.tick;
                changed = true;
            }
            return changed;
        });
        if (dropped > 0 && l.chip == Chip::MA1)
            add(ctx, "fit.voices.changes_dropped", "{0} voice {0#change|changes} of channel {1} {0#was|were} removed: {2} keeps only the first voice of a channel.", {num(dropped), num(ch + 1), chipOnly(l)}, ch, first, dropped, -1);
        else if (dropped > 0)
            add(ctx, "fit.voices.drum_changes_dropped", "{0} voice {0#change|changes} of drum channel {1} {0#was|were} removed: {2} does not change the kit of a drum channel during a song.",
                {num(dropped), num(ch + 1), chipOnly(l)}, ch, first, dropped, -1);
        if (remapped > 0)
            add(ctx, "fit.voices.changes_remapped", "{0} voice {0#change|changes} of channel {1} {0#named a voice|named voices} {2} does not have; {0#it now names a preset|they now name presets} it has (first at {3}).",
                {num(remapped), num(ch + 1), chipText(l), when(song, first)}, ch, first, remapped, -1);
    }

    if (l.chip != Chip::MA2 && l.chip != Chip::MA3 && l.chip != Chip::MA5) return;
    const std::vector<FlatChannel> flat = flatten(song);
    const std::vector<std::vector<FlatNote>> fn = flatNotes(song);
    NoteEdits edits;
    for (size_t ch = 0; ch < fn.size() && ch < flat.size(); ch++)
        for (const VoiceChange& v : flat[ch].voiceChanges)
            for (const FlatNote& f : fn[ch]) {
                if (f.start >= v.tick) break;
                if (f.end > v.tick) edits.shorten(f, v.tick);
            }
    if (edits.empty()) return;
    for (const auto& kv : edits.apply(song)) {
        const long long n = kv.second.shortened + kv.second.dropped;
        if (n == 0) continue;
        add(ctx, "fit.voices.notes_end_at_change", "On channel {0}, {1} {1#note that still sounded when the voice changed now ends|notes that still sounded when the voice changed now end} at the change: {2} does not change a voice while a note sounds (first at {3}).",
            {num(kv.first + 1), num(n), chipOnly(l), when(song, kv.second.first)}, kv.first, kv.second.first, n, -1);
    }
}

// --- 7. polyphony -----------------------------------------------------------------------------------------------

namespace {

// How much a listener would miss each note, for KeepMelody: its loudness at its start (0 to 1), more on the channels
// that carry the melody and the bass, and for the drums that carry the beat.
std::vector<std::vector<double>> noteWorths(const Song& song, const std::vector<std::vector<FlatNote>>& notes) {
    const std::vector<FlatChannel> flat = flatten(song);
    std::vector<std::vector<double>> out(notes.size());
    int melody = -1, bass = -1;
    double best = 0.0, lowest = 52.0;
    for (size_t ch = 0; ch < notes.size(); ch++) {
        const Channel& c = song.channels[ch];
        const ControlLane* volume = nullptr;
        const ControlLane* expression = nullptr;
        if (ch < flat.size())
            for (const ControlLane& l : flat[ch].lanes) {
                if (l.control == kControlVolume) volume = &l;
                if (l.control == kControlExpression) expression = &l;
            }
        size_t vi = 0, ei = 0;
        int v = c.volume, e = c.expression;
        long long alone = 0, keySum = 0;
        double loud = 0.0;
        Tick reach = -1;
        for (const FlatNote& f : notes[ch]) {
            while (volume != nullptr && vi < volume->points.size() && volume->points[vi].tick <= f.start) v = volume->points[vi++].value;
            while (expression != nullptr && ei < expression->points.size() && expression->points[ei].tick <= f.start) e = expression->points[ei++].value;
            const double l = (double)f.velocity * v * e / (127.0 * 127.0 * 127.0);
            out[ch].push_back(l);
            loud += l;
            keySum += f.key;
            if (f.start >= reach) alone++;
            reach = std::max(reach, f.end);
            if (c.role == ChannelRole::Drums) {
                if (f.key == 35 || f.key == 36 || f.key == 38 || f.key == 40) out[ch].back() += 0.4;
                else if (f.key == 42 || f.key == 44 || f.key == 46) out[ch].back() -= 0.1;
            }
        }
        const long long n = (long long)notes[ch].size();
        if (c.role != ChannelRole::Melody || n < 8 || alone * 5 < n * 4) continue;
        const double mean = (double)keySum / (double)n;
        if (mean < lowest) { lowest = mean; bass = (int)ch; continue; }
        const double score = mean / 127.0 + 0.6 * loud / (double)n;
        if (score > best) { best = score; melody = (int)ch; }
    }
    if (melody >= 0) for (double& w : out[(size_t)melody]) w += 0.9;
    if (bass >= 0) for (double& w : out[(size_t)bass]) w += 0.5;
    return out;
}

enum Limit { kPerChannel, kFourOp, kOperators, kFm, kPcm, kStream, kHv, kTotal, kLimitCount };

std::string limitWords(Limit k, const TargetLimits& l) {
    switch (k) {
        case kPerChannel: return "one note at a time on a channel";
        case kFourOp: return counted(l.fourOpVoicesMax, "note of 4 operators|notes of 4 operators");
        case kOperators: return counted(l.operatorsMax, "operator|operators");
        case kFm: return counted(l.fmVoices, "FM note|FM notes");
        case kPcm: return counted(l.pcmVoices, "sampled note|sampled notes");
        case kStream: return counted(l.streamVoices, "recorded sound|recorded sounds");
        case kHv: return counted(l.hvVoices, "speech note|speech notes");
        default: return counted(l.totalVoices, "note in all|notes in all");
    }
}

}  // namespace

// Notes at once (Gl121 p.3, Gl100_e p.4 and um132_e p.56, GL3 p.6, UM5 p.7, UM7 p.8), counted as the checks count
// them: a note sounds from its start up to its end, a note that ends where another starts does not sound with it,
// and the kind of a note is voiceClassOf its channel.
void polyphony(Song& song, FitContext& ctx) {
    const TargetLimits& l = ctx.limits;
    int limit[kLimitCount];
    limit[kPerChannel] = l.chip == Chip::MA1 ? 1 : kUnknown;  // Gl121 p.3: MA-1 is monophonic per tone
    limit[kFourOp] = l.fourOpVoicesMax;
    limit[kOperators] = l.operatorsMax;
    limit[kFm] = l.fmVoices;
    limit[kPcm] = l.pcmVoices;
    limit[kStream] = l.streamVoices;
    limit[kHv] = l.hvVoices;
    limit[kTotal] = l.totalVoices;

    if (ctx.options.maxNotes > 0 && (limit[kTotal] == kUnknown || ctx.options.maxNotes < limit[kTotal])) limit[kTotal] = ctx.options.maxNotes;

    const std::vector<std::vector<FlatNote>> fn = flatNotes(song);
    const bool keepMelody = ctx.options.polyphonyPolicy == PolyphonyPolicy::KeepMelody;
    std::vector<VoiceClass> cls(song.channels.size());
    for (size_t ch = 0; ch < cls.size(); ch++) cls[ch] = voiceClassOf(song, (int)ch);

    // how important each channel is, for ThinChannels; a higher weakness gives way first
    std::vector<int> weakness(song.channels.size(), 0);
    if (ctx.options.polyphonyPolicy == PolyphonyPolicy::ThinChannels) {
        int melody = -1;
        double melodyKey = -1.0;
        std::vector<long long> loud(song.channels.size(), 0);
        for (size_t ch = 0; ch < fn.size(); ch++) {
            long long alone = 0, keySum = 0;
            Tick reach = -1;
            for (const FlatNote& f : fn[ch]) {
                loud[ch] += f.velocity;
                keySum += f.key;
                if (f.start >= reach) alone++;
                reach = std::max(reach, f.end);
            }
            const long long n = (long long)fn[ch].size();
            if (song.channels[ch].role != ChannelRole::Melody || n < 8 || alone * 5 < n * 4) continue;
            const double mean = (double)keySum / (double)n;
            if (mean > melodyKey) { melodyKey = mean; melody = (int)ch; }
        }
        std::vector<int> order(song.channels.size());
        for (size_t i = 0; i < order.size(); i++) order[i] = (int)i;
        std::stable_sort(order.begin(), order.end(), [&](int a, int b) {
            if ((a == melody) != (b == melody)) return a == melody;
            return loud[(size_t)a] > loud[(size_t)b];
        });
        for (size_t rank = 0; rank < order.size(); rank++) weakness[(size_t)order[rank]] = (int)rank;
    }

    std::vector<const FlatNote*> all;
    for (const std::vector<FlatNote>& v : fn)
        for (const FlatNote& f : v) all.push_back(&f);
    std::stable_sort(all.begin(), all.end(), [](const FlatNote* a, const FlatNote* b) {
        if (a->start != b->start) return a->start < b->start;
        if (a->channel != b->channel) return a->channel < b->channel;
        return a->order < b->order;
    });
    std::vector<Tick> end(all.size());
    std::vector<char> dropped(all.size(), 0), shortened(all.size(), 0);
    for (size_t i = 0; i < all.size(); i++) end[i] = all[i]->end;

    // KeepMelody: what each note is worth at its start (see noteWorths); what has sounded of it is taken off below
    std::vector<double> worth;
    std::vector<std::int64_t> startUs;
    if (keepMelody) {
        const std::vector<std::vector<double>> w = noteWorths(song, fn);
        worth.resize(all.size());
        startUs.resize(all.size());
        for (size_t i = 0; i < all.size(); i++) {
            const std::vector<FlatNote>& own = fn[(size_t)all[i]->channel];
            worth[i] = w[(size_t)all[i]->channel][(size_t)(all[i] - own.data())];
            startUs[i] = song.time.ticksToMicros(all[i]->start);
        }
    }

    auto relevant = [&](size_t i, Limit k, size_t newcomer) {
        const VoiceClass c = cls[(size_t)all[i]->channel];
        switch (k) {
            case kPerChannel: return all[i]->channel == all[newcomer]->channel;
            case kFourOp: return c == VoiceClass::Fm4Op;
            case kOperators:
            case kFm: return c == VoiceClass::Fm2Op || c == VoiceClass::Fm4Op;
            case kPcm: return c == VoiceClass::Pcm;
            case kStream: return c == VoiceClass::Stream;
            case kHv: return c == VoiceClass::Hv;
            default: return true;
        }
    };
    auto weight = [&](size_t i, Limit k) {
        if (k == kOperators) return cls[(size_t)all[i]->channel] == VoiceClass::Fm4Op ? 4 : 2;
        return 1;
    };

    struct Report {
        Limit first = kTotal;
        bool any = false;
        Tick at = -1;
    };
    std::map<int, Report> reports;
    std::vector<size_t> active;
    for (size_t i = 0; i < all.size(); i++) {
        const Tick t = all[i]->start;
        active.erase(std::remove_if(active.begin(), active.end(), [&](size_t a) { return end[a] <= t; }), active.end());
        active.push_back(i);
        for (;;) {
            int over = -1;
            for (int k = 0; k < kLimitCount && over < 0; k++) {
                if (limit[k] == kUnknown) continue;
                long long n = 0;
                for (size_t a : active)
                    if (relevant(a, (Limit)k, i)) n += weight(a, (Limit)k);
                if (n > limit[k]) over = k;
            }
            if (over < 0) break;
            // the note that gives way
            size_t victim = active.front();
            bool have = false;
            if (keepMelody) {
                // the top and the bottom note of what sounds, and how often each key and each note name sounds
                int keys[128] = {0}, names[12] = {0}, top = -1, bottom = 128;
                for (size_t a : active) {
                    if (song.channels[(size_t)all[a]->channel].role != ChannelRole::Melody) continue;
                    const int key = all[a]->key & 127;
                    keys[key]++;
                    names[key % 12]++;
                    top = std::max(top, key);
                    bottom = std::min(bottom, key);
                }
                double least = 0.0;
                for (size_t a : active) {
                    if (!relevant(a, (Limit)over, i)) continue;
                    double w = worth[a];
                    const FlatNote& f = *all[a];
                    const int key = f.key & 127;
                    const double heardMs = (double)(startUs[i] - startUs[a]) / 1000.0;
                    if (song.channels[(size_t)f.channel].role == ChannelRole::Melody) {
                        if (key == top) w += 0.4;
                        else if (key == bottom) w += 0.3;
                        if (keys[key] > 1) w -= 0.6;
                        else if (names[key % 12] > 1 && key != top && key != bottom) w -= 0.25;
                        if (heardMs > 0.0) w -= 0.2 + 0.5 * (double)(t - f.start) / (double)std::max<Tick>(1, f.end - f.start) + std::min(0.4, heardMs / 5000.0);
                    } else if (song.channels[(size_t)f.channel].role == ChannelRole::Drums && heardMs >= 100.0) {
                        w -= 1.0;  // the hit has been heard, what is left is its tail
                    }
                    if (!have || w < least || (w == least && f.order > all[victim]->order)) {
                        victim = a;
                        least = w;
                        have = true;
                    }
                }
            } else for (size_t a : active) {
                if (!relevant(a, (Limit)over, i)) continue;
                if (!have) { victim = a; have = true; continue; }
                const FlatNote& x = *all[a];
                const FlatNote& y = *all[victim];
                bool better = false;
                switch (ctx.options.polyphonyPolicy) {
                    case PolyphonyPolicy::ShortenOldest:
                        better = x.start != y.start ? x.start < y.start : (x.velocity != y.velocity ? x.velocity < y.velocity : (x.key != y.key ? x.key < y.key : x.order < y.order));
                        break;
                    case PolyphonyPolicy::DropQuietest:
                        better = x.velocity != y.velocity ? x.velocity < y.velocity : (x.start != y.start ? x.start < y.start : (x.key != y.key ? x.key < y.key : x.order < y.order));
                        break;
                    case PolyphonyPolicy::ThinChannels: {
                        const int wx = weakness[(size_t)x.channel], wy = weakness[(size_t)y.channel];
                        better = wx != wy ? wx > wy : (x.start != y.start ? x.start < y.start : (x.velocity != y.velocity ? x.velocity < y.velocity : x.order < y.order));
                        break;
                    }
                    case PolyphonyPolicy::KeepMelody: break;  // above
                }
                if (better) victim = a;
            }
            // a melody note cut to less than 40 ms would be a click, and of a long note less than a sixteenth is a blip
            const bool sliver = keepMelody && song.channels[(size_t)all[victim]->channel].role != ChannelRole::Drums && startUs[i] - startUs[victim] < 125000 &&
                                t - all[victim]->start < kTicksPerQuarter / 4 && (t - all[victim]->start) * 4 < all[victim]->end - all[victim]->start;
            if (all[victim]->start >= t || (keepMelody && startUs[i] - startUs[victim] < 40000) || sliver) dropped[victim] = 1;
            else {
                end[victim] = t;
                shortened[victim] = 1;
            }
            active.erase(std::find(active.begin(), active.end(), victim));
            Report& r = reports[all[victim]->channel];
            if (!r.any) { r.any = true; r.first = (Limit)over; r.at = t; }
        }
    }
    NoteEdits edits;
    for (size_t i = 0; i < all.size(); i++) {
        if (dropped[i]) edits.drop(*all[i]);
        else if (shortened[i]) edits.shorten(*all[i], end[i]);
    }
    if (edits.empty()) return;
    for (const auto& kv : edits.apply(song)) {
        const NoteEdits::Count& c = kv.second;
        if (c.shortened + c.dropped == 0) continue;
        const Report& r = reports[kv.first];
        if (r.first == kPerChannel)
            add(ctx, "fit.polyphony.mono", "On channel {0}, {1} {1#note was|notes were} shortened and {2} removed: {3} plays one note at a time on a channel (first at {4}).",
                {num(kv.first + 1), num(c.shortened), num(c.dropped), chipOnly(l), when(song, r.at)}, kv.first, r.at, c.shortened + c.dropped, 1);
        else
            add(ctx, "fit.polyphony.over", "On channel {0}, {1} {1#note was|notes were} shortened and {2} removed so that no more than {3} sound at once, as {4} allows (first at {5}).",
                {num(kv.first + 1), num(c.shortened), num(c.dropped), limitWords(r.first, l), chipText(l), when(song, r.at)}, kv.first, r.at, c.shortened + c.dropped, limit[r.first]);
    }
}

// --- 8. stream --------------------------------------------------------------------------------------------------

// The MA-2 recorded sound channel: the first sound at least one timebase after the start, two timebases from one
// sound's end to the next one's start (Gl100_e p.12, um132_e p.64). One sound at a time is the polyphony step's.
void stream(Song& song, FitContext& ctx) {
    const TargetLimits& l = ctx.limits;
    if (l.chip != Chip::MA2 || l.adpcmGapTicks == kUnknown || song.target.timebaseMs < 1) return;
    const std::int64_t tbUs = (std::int64_t)song.target.timebaseMs * 1000;
    const std::int64_t firstUs = tbUs * l.adpcmGapTicks, gapUs = tbUs * l.adpcmNoteOffToOnTicks;
    const std::vector<std::vector<FlatNote>> fn = flatNotes(song);
    NoteEdits edits;
    for (size_t ch = 0; ch < fn.size(); ch++) {
        if (song.channels[ch].role != ChannelRole::Audio || fn[ch].empty()) continue;
        struct Kept {
            const FlatNote* note;
            Tick start, end;
        };
        std::vector<Kept> kept;
        for (const FlatNote& f : fn[ch]) {
            Kept k{&f, f.start, f.end};
            if (kept.empty() && song.time.ticksToMicros(k.start) < firstUs) {
                k.start = tickAtLeast(song.time, firstUs);
                if (k.start >= k.end) { edits.drop(f); continue; }
                edits.moveStart(f, k.start);
            }
            const Tick latestEnd = tickAtMost(song.time, song.time.ticksToMicros(k.start) - gapUs);
            while (!kept.empty() && kept.back().end > latestEnd) {
                Kept& p = kept.back();
                if (latestEnd > p.start && song.time.ticksToMicros(k.start) >= gapUs) {
                    p.end = latestEnd;
                    edits.shorten(*p.note, latestEnd);
                    break;
                }
                edits.drop(*p.note);
                kept.pop_back();
            }
            kept.push_back(k);
        }
    }
    if (edits.empty()) return;
    for (const auto& kv : edits.apply(song)) {
        const NoteEdits::Count& c = kv.second;
        if (c.shortened + c.moved + c.dropped == 0) continue;
        add(ctx, "fit.stream.spacing", "On the recorded sound channel {0}, {1} {1#sound was|sounds were} shortened, {2} started later and {3} removed: {4} needs {5} ms before the first sound and {6} ms from one sound's end to the next one's start (first at {7}).",
            {num(kv.first + 1), num(c.shortened), num(c.moved), num(c.dropped), chipOnly(l), num(firstUs / 1000), num(gapUs / 1000), when(song, c.first)}, kv.first, c.first, c.shortened + c.moved + c.dropped, -1);
    }
}

// --- 9. controls ------------------------------------------------------------------------------------------------

// Which controllers a chip keeps and where they do nothing: controlKept, controlUselessOnRole (core/check). Pitch
// bend range 0 to 24 (Gl100_e p.9, GL-L p.15, GL5 p.18, GL7 p.30). Tempo: Um121 p.19 (MA-1), GL3 p.6, GL5 p.8,
// UM7 p.9. MA-1 keeps one volume per channel, the one in force at the first note (Gl121 p.5).
void controls(Song& song, FitContext& ctx) {
    const TargetLimits& l = ctx.limits;
    const std::vector<FlatChannel> flat = flatten(song);
    for (int ch = 0; ch < channelSlots(song); ch++) {
        Channel& c = song.channels[(size_t)ch];
        if (l.chip == Chip::MA1 && (size_t)ch < flat.size() && !flat[(size_t)ch].notes.empty()) {
            // the volume in force at the first note becomes the channel's own
            const Tick first = flat[(size_t)ch].notes.front().start;
            int value = c.volume;
            for (const ControlLane& lane : flat[(size_t)ch].lanes)
                if (lane.control == kControlVolume)
                    for (const ControlPoint& p : lane.points)
                        if (p.tick <= first) value = std::max(0, std::min(127, (int)p.value));
            if (value != c.volume) {
                add(ctx, "fit.controls.ma1_volume", "Channel {0} now has the volume {1} that was in force at its first note: {2} keeps one volume per channel.", {num(ch + 1), num(value), chipOnly(l)}, ch, first, 1, -1);
                c.volume = (std::uint8_t)value;
            }
        }
        std::map<ControlId, long long> unsupported, useless, clamped;
        std::map<ControlId, Tick> firstAt;
        editParts(song, ch, [&](Part& part, int) {
            bool changed = false;
            for (size_t i = 0; i < part.lanes.size();) {
                ControlLane& lane = part.lanes[i];
                const ControlId id = lane.control;
                const bool gone = !controlKept(l.chip, id) || controlUselessOnRole(l.chip, c.role, id);
                if (gone) {
                    (controlKept(l.chip, id) ? useless : unsupported)[id] += (long long)lane.points.size();
                    if (!lane.points.empty() && (firstAt.find(id) == firstAt.end() || lane.points.front().tick < firstAt[id])) firstAt[id] = lane.points.front().tick;
                    part.lanes.erase(part.lanes.begin() + (long)i);
                    changed = true;
                    continue;
                }
                int lo = 0, hi = 127;
                controlRange(id, &lo, &hi);
                for (ControlPoint& p : lane.points)
                    if (p.value < lo || p.value > hi) {
                        p.value = std::max(lo, std::min(hi, (int)p.value));
                        clamped[id]++;
                        changed = true;
                    }
                i++;
            }
            return changed;
        });
        for (const auto& kv : unsupported)
            add(ctx, "fit.controls.unsupported", "{0} {1} {0#change|changes} of channel {2} {0#was|were} removed: {3} ignores them.", {num(kv.second), controlName(kv.first), num(ch + 1), chipOnly(l)}, ch, firstAt[kv.first], kv.second, -1);
        for (const auto& kv : useless)
            add(ctx, "fit.controls.role", "{0} {1} {0#change|changes} of channel {2} {0#was|were} removed: they do nothing on a {3} channel.", {num(kv.second), controlName(kv.first), num(ch + 1), roleWords(c.role)}, ch, firstAt[kv.first], kv.second, -1);
        for (const auto& kv : clamped) {
            int lo = 0, hi = 127;
            controlRange(kv.first, &lo, &hi);
            add(ctx, "fit.controls.clamped", "{0} {1} {0#value|values} of channel {2} {0#was|were} brought into the range {3} to {4}.", {num(kv.second), controlName(kv.first), num(ch + 1), num(lo), num(hi)}, ch, -1, kv.second, hi);
        }
        if (controlKept(l.chip, kControlBendRange) && c.bendRange > 24) {
            add(ctx, "fit.controls.bend_range", "The pitch bend range of channel {0} was {1} semitones; it is now 24, the most {2} takes.", {num(ch + 1), num(c.bendRange), chipOnly(l)}, ch, -1, 1, 24);
            c.bendRange = 24;
        }
    }
    if (l.tempoMin == kUnknown || l.tempoMax == kUnknown) return;
    long long changed = 0;
    Tick first = -1;
    const std::vector<TempoChange> tempos = song.time.tempos();
    for (const TempoChange& t : tempos) {
        const double bpm = bpmFromMicros(t.microsPerQuarter);
        if (bpm < l.tempoMin - 0.005) song.time.setTempoBpm(t.tick, l.tempoMin);
        else if (bpm > l.tempoMax + 0.005) song.time.setTempoBpm(t.tick, l.tempoMax);
        else continue;
        if (changed++ == 0) first = t.tick;
    }
    if (changed > 0)
        add(ctx, "fit.controls.tempo", "{0} {0#tempo|tempos} outside what {1} can play ({2} to {3} beats per minute) {0#was|were} brought to the nearest end of that range, which changes the song's timing there (first at {4}).",
            {num(changed), chipOnly(l), num(l.tempoMin), num(l.tempoMax), when(song, first)}, -1, first, changed, -1);
}

// --- 10. gaps ---------------------------------------------------------------------------------------------------

// No volume, pan or expression change within 22 ms before a note (GL-L p.22, GL3 p.28, GL5 p.32); MA-7 only says
// "not at the same time as a note" (GL7 p.51), and its changes are moved 22 ms ahead too. The same reading as the
// check check.controls.too_close and its fix. Times are those of the patterns, read with the song's tempo map:
// exact for a pattern placed at the start of the song.
void gaps(Song& song, FitContext& ctx) {
    const TargetLimits& l = ctx.limits;
    if (l.chip == Chip::MA1 || l.chip == Chip::MA2) return;
    const int gap = l.controlToNoteGapMs == kUnknown ? 0 : l.controlToNoteGapMs;
    const int ahead = gap > 0 ? gap : 22;
    const TimeMap& time = song.time;
    for (int ch = 0; ch < channelSlots(song); ch++) {
        const ChannelRole role = song.channels[(size_t)ch].role;
        long long moved = 0;
        Tick first = -1;
        editParts(song, ch, [&](Part& part, int) {
            if (part.notes.empty()) return false;
            bool changed = false;
            for (ControlLane& lane : part.lanes) {
                if (lane.control != kControlVolume && lane.control != kControlPan && lane.control != kControlExpression) continue;
                if (role == ChannelRole::Audio && lane.control != kControlPan) continue;
                bool laneChanged = false;
                for (ControlPoint& p : lane.points) {
                    auto it = std::lower_bound(part.notes.begin(), part.notes.end(), p.tick, [](const Note& n, Tick t) { return n.start < t; });
                    if (it == part.notes.end()) continue;
                    const Tick ns = it->start;
                    const bool close = gap > 0 ? time.ticksToMicros(ns) - time.ticksToMicros(p.tick) < (std::int64_t)gap * 1000 : ns == p.tick;
                    if (!close) continue;
                    const Tick to = tickAtMost(time, std::max<std::int64_t>(0, time.ticksToMicros(ns) - (std::int64_t)ahead * 1000));
                    if (to >= p.tick) continue;
                    if (first < 0 || p.tick < first) first = p.tick;
                    p.tick = to;
                    moved++;
                    laneChanged = true;
                }
                if (!laneChanged) continue;
                std::stable_sort(lane.points.begin(), lane.points.end(), [](const ControlPoint& a, const ControlPoint& b) { return a.tick < b.tick; });
                std::vector<ControlPoint> keep;  // two points on one tick: the later one wins
                for (const ControlPoint& p : lane.points) {
                    if (!keep.empty() && keep.back().tick == p.tick) keep.back() = p;
                    else keep.push_back(p);
                }
                lane.points = keep;
                changed = true;
            }
            return changed;
        });
        if (moved == 0) continue;
        if (gap > 0)
            add(ctx, "fit.gaps.moved", "On channel {0}, {1} volume, pan or expression {1#change that came|changes that came} less than {2} ms before a note now {1#comes|come} {3} ms before it, as the guidelines of {4} ask (first at {5}).",
                {num(ch + 1), num(moved), num(gap), num(ahead), chipOnly(l), when(song, first)}, ch, first, moved, gap);
        else
            add(ctx, "fit.gaps.moved", "On channel {0}, {1} volume, pan or expression {1#change that came|changes that came} at the same moment as a note now {1#comes|come} {2} ms before it, as the guidelines of {3} ask (first at {4}).",
                {num(ch + 1), num(moved), num(ahead), chipOnly(l), when(song, first)}, ch, first, moved, 0);
    }
}

// --- 11. velocity -----------------------------------------------------------------------------------------------

// MA-2: the volume table turns velocities 1 to 3 into silence and 4 to 7 into its quietest step (Gl100_e p.8,
// SSD_GL_MA2 p.10). MA-7: velocity 1 is mute (GL7 p.22). Curves: 20 log(v/127) dB on MA-3 (GL5 p.6, VOLBAL p.4),
// 40 log(v/127) dB on MA-5 and MA-7 (GL5 p.6, GL7 p.22); from the documents, not yet measured on the emulator.
void velocity(Song& song, FitContext& ctx) {
    const TargetLimits& l = ctx.limits;
    int silentMax = 0, raised = 0;  // velocities up to silentMax are silent on the chip; raised is the quietest that sounds
    if (l.chip == Chip::MA2) { silentMax = 3; raised = 4; }
    else if (l.chip == Chip::MA7) { silentMax = 1; raised = 2; }
    const VelocityCurve from = limitsOf(ctx.from).velocityCurve, to = l.velocityCurve;
    const bool up = ctx.options.rescaleVelocity && from == VelocityCurve::Log20 && to == VelocityCurve::Log40;
    const bool down = ctx.options.rescaleVelocity && from == VelocityCurve::Log40 && to == VelocityCurve::Log20;
    for (int ch = 0; ch < channelSlots(song); ch++) {
        const ChannelRole role = song.channels[(size_t)ch].role;
        long long lifted = 0, rescaled = 0;
        Tick first = -1;
        editParts(song, ch, [&](Part& part, int) {
            bool changed = false;
            for (Note& n : part.notes) {
                int v = n.velocity;
                if (up) v = (int)std::lround(127.0 * std::sqrt((double)v / 127.0));
                else if (down) v = (int)std::lround(127.0 * ((double)v / 127.0) * ((double)v / 127.0));
                v = std::max(1, std::min(127, v));
                if (v != n.velocity) rescaled++;
                // MA-2 plays recorded sound at a fixed volume (Gl100_e p.12): its velocity does not matter there
                if (v <= silentMax && !(l.chip == Chip::MA2 && role == ChannelRole::Audio)) {
                    v = raised;
                    lifted++;
                }
                if (v == n.velocity) continue;
                if (first < 0 || n.start < first) first = n.start;
                n.velocity = (std::uint8_t)v;
                changed = true;
            }
            return changed;
        });
        if (rescaled > 0)
            add(ctx, "fit.velocity.rescaled",
                up ? "{0} {0#velocity|velocities} of channel {1} {0#was|were} rescaled from the 20 log curve of {2} to the 40 log curve of {3} so that each note keeps its loudness: new = 127 x sqrt(old / 127). From the documents; not yet measured on the emulator."
                   : "{0} {0#velocity|velocities} of channel {1} {0#was|were} rescaled from the 40 log curve of {2} to the 20 log curve of {3} so that each note keeps its loudness: new = 127 x (old / 127)^2. From the documents; not yet measured on the emulator.",
                {num(rescaled), num(ch + 1), chipName(ctx.from.chip), chipOnly(l)}, ch, first, rescaled, -1);
        if (lifted > 0)
            add(ctx, "fit.velocity.silent", "{0} {0#note|notes} of channel {1} had a velocity of {2} or less, which {3} plays as silence; {0#it now has|they now have} velocity {4}, the quietest that sounds.",
                {num(lifted), num(ch + 1), num(silentMax), chipOnly(l), num(raised)}, ch, first, lifted, raised);
    }
}

}  // namespace fitstep

FitResult fitSong(const Song& song, const Target& target, const FitOptions& options) {
    FitResult r;
    r.song = song;
    if (target.isMidi()) {
        if (!song.target.isMidi()) r.song = fit_detail::midiFromChip(song, &r.changes);
        return r;
    }
    if (song.target.isMidi()) r.song = fit_detail::chipFromMidi(song, target, &r.changes);
    FitContext ctx;
    ctx.from = song.target;
    ctx.to = target;
    ctx.options = options;
    ctx.changes = &r.changes;
    r.song.target = target;
    ctx.limits = limitsOf(target);
    if (options.target) fitstep::target(r.song, ctx);
    if (options.channels) fitstep::channels(r.song, ctx);
    if (options.roles) fitstep::roles(r.song, ctx);
    if (options.keys) fitstep::keys(r.song, ctx);
    if (options.lengths) {
        fitstep::pedal(r.song, ctx);
        fitstep::lengths(r.song, ctx);
    }
    if (options.voices) fitstep::voices(r.song, ctx);
    if (options.polyphony) fitstep::polyphony(r.song, ctx);
    if (options.stream) fitstep::stream(r.song, ctx);
    if (options.controls) fitstep::controls(r.song, ctx);
    if (options.gaps) fitstep::gaps(r.song, ctx);
    if (options.velocity) fitstep::velocity(r.song, ctx);
    return r;
}

}  // namespace edifon::core
