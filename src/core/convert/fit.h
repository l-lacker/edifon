// Fitting a song to a chip: one function instead of Yamaha's converter per pair of formats.
//
// fitSong takes a song and the target it should play on, and returns the song changed only as far as that target
// needs, with every change listed. It is used when a MIDI file is imported for a chip and when the user switches
// the chip of a tune. Yamaha's tools (the SMF filter of each authoring tool, SSC-MA1, LSC-MA7) changed or dropped
// things without saying; here nothing is changed silently. Each alteration is a Change: what, where, why (the
// limit, with its number) and how much, as an English message key with its arguments apart, as the checks do, so
// that the interface can list the changes before the user confirms them and translate them.
//
// The steps run in this order, each its own function (below), each switchable in FitOptions, so that later steps
// see what earlier ones did:
//   1. target     set the target; a timebase or mode the chip lacks becomes one it has
//   2. channels   resize the channel list; channels the target lacks move to free channels, or are dropped
//                 (least used first) when none is free. On MA-7 audio channels live on the 16 audio tracks and
//                 the others on the 16 MIDI channels.
//   3. roles      a channel of recorded sound or speech on a chip without them loses its notes; a melody channel
//                 whose voice is a drum kit becomes a drum channel, as the chip would play it
//   4. keys       melody notes into the playable range by whole octaves: the whole channel when most of it is
//                 out of range, single notes otherwise. Drum, recorded sound and speech notes outside their keys
//                 name nothing the chip has and are dropped.
//   5. lengths    notes longer than the chip's longest note (MA-2) are shortened to it
//   6. voices     every voice becomes one the target has (see mapVoice); voice changes the chip refuses are
//                 dropped (MA-1 after the first voice, MA-2 drum channels); notes still sounding at a voice change
//                 end there. Before polyphony, because the voice decides which notes count as what.
//   7. polyphony  notes sounding at once brought within the target's limits, counted the way the checks count
//                 them (FM, sampled, recorded sound, speech, the total, 4 operator notes, operators; MA-1 one note
//                 per channel), by the policy of FitOptions::polyphony
//   8. stream     the MA-2 recorded sound channel: the first sound one timebase after the start, two timebases
//                 between one sound's end and the next one's start
//   9. controls   controllers the chip ignores or that do nothing on a channel's role are removed, values are
//                 clamped to their ranges, the pitch bend range to 24 semitones, the tempo to the chip's range.
//                 MA-1 keeps one volume per channel: the volume in force at the first note becomes the channel's.
//  10. gaps       volume, pan and expression changes that come less than 22 ms before a note (MA-3, MA-5; on
//                 MA-7 at the same moment) are moved to 22 ms before it
//  11. velocity   velocities the chip makes silent are raised to the quietest that sounds (MA-2: 1 to 3, by its
//                 table; MA-7: 1). On request, velocities are rescaled between the 20 log curve of MA-3 and the
//                 40 log curve of MA-5 and MA-7 so that the loudness stays (FitOptions::rescaleVelocity).
//
// A MIDI tune (Target::isMidi) has no limits: fitting to it only takes out what a MIDI file cannot hold and gives every
// channel its General MIDI instrument (fit_midi.cpp); fitting from it first takes out the messages no chip knows.
//
// What fitting does not do: times are quantised to the file's timebase by the exporter, not here, so that the song
// keeps its musical times. The MA-2 tool turns each velocity into an Expression step through its volume table; the
// exporter does that, so the song keeps its velocities. The density of events, the length of the song, the number
// of voices a song may use and the stream bandwidth are left to the checks and the user.
//
// After fitting, checkSong reports no Error of the rules the steps are responsible for (fitResponsibleFor says
// which). Fitting a song that already fits changes nothing and returns no changes. Fitting is deterministic. The
// steps, their policies and which numbers still need measuring on the emulator are in docs/spec/fit.md.
#pragma once
#include <string>
#include <vector>

#include "core/model/song.h"
#include "core/target.h"

namespace edifon::core {

// One alteration of the song.
struct Change {
    std::string code;     // stable, lower-case: "fit.keys.channel_octave"
    // The sentence in English, with {0}, {1} ... where the arguments go; the English text is the key the interface
    // translates, the arguments are kept apart so that a translation can reorder them.
    std::string message;
    std::vector<std::string> args;
    int channel = -1;      // the channel after fitting, -1 for the whole song
    int fromChannel = -1;  // where a moved channel was
    Tick tick = -1;        // the first place affected, -1 for none
    long long count = 0;   // how many things were affected (notes, points, channels)
    long long limit = -1;  // the number of the limit that made the change, -1 where none applies
};

// The message with its arguments put in.
std::string changeText(const Change& change, const char* language = "en");

// Who gives way when more notes would sound at once than the target allows.
enum class PolyphonyPolicy : std::uint8_t {
    // The oldest sounding note ends where the new one starts: what the chips themselves do when they run out of
    // voices (GL5 p.7), done here in advance so that it is visible. Of notes that started together, the quietest
    // gives way first.
    ShortenOldest,
    // The quietest sounding note gives way: dropped if it starts now, ended now if it started earlier. Of equally
    // quiet notes the oldest goes first.
    DropQuietest,
    // A note of the least important channel gives way (the oldest of that channel). Importance, from most to
    // least: the channel that carries the melody, then the others by their number of notes times their average
    // velocity. The melody is the melody channel (not drums, sound or speech) with at least 8 notes, of which at
    // least four in five sound alone in their channel, whose average key is the highest. Of equal channels the
    // one with the lower number is the more important.
    ThinChannels,
    // What a listener would miss least gives way: tails before attacks, drums that have been hit already, notes
    // another channel doubles, inner notes of a chord before its top and its bass, the quiet before the loud. The
    // melody and the bass channel stand above the others. See docs/spec/fit.md 4.
    KeepMelody,
};

struct FitOptions {
    bool target = true;
    bool channels = true;
    bool roles = true;
    bool keys = true;
    bool lengths = true;
    bool voices = true;
    bool polyphony = true;
    bool stream = true;
    bool controls = true;
    bool gaps = true;
    bool velocity = true;

    PolyphonyPolicy polyphonyPolicy = PolyphonyPolicy::ShortenOldest;
    // At most this many notes at once, for a phone that plays fewer than its chip could; 0 = as many as the chip.
    int maxNotes = 0;
    // A melody channel moves as a whole when more than this share of its notes (in percent) is out of range, and
    // when moving it by octaves leaves fewer notes out of range than moving none.
    int wholeChannelPercent = 50;
    // Between MA-3 (20 log of velocity) and MA-5 or MA-7 (40 log): rescale velocities so that a note keeps its
    // loudness. Off by default: the interface offers it, because it changes every note and a round trip is not
    // exact in whole numbers.
    bool rescaleVelocity = false;
};

struct FitResult {
    Song song;
    std::vector<Change> changes;  // in the order the steps made them
};

FitResult fitSong(const Song& song, const Target& target, const FitOptions& options = FitOptions());

// The code prefixes of the check rules whose Errors the fit steps remove. A test asserts that none of them is an
// Error after fitting.
const std::vector<std::string>& fitResponsibleFor();

// Why mapVoice changed a voice.
enum class VoiceMapReason : std::uint8_t {
    None,          // the target has the voice: unchanged
    NotPreset,     // a preset bank or program the target does not have
    NeedsDrumKit,  // a drum channel with a voice that is no drum kit on the target
    SongVoice,     // a voice of the song that the target cannot play
    OtherChipBank, // a preset of another chip's standard bank: the same program of the target's
};

// What a voice becomes on a target. A preset of another chip's standard bank (MA-2 122/0 and 122/1, MA-3 and MA-5
// 124/0, drum kits 123 or 125 programs 0 and 1) becomes the same program of the target's (MA-2 122/0 and kits 123,
// the others 124/0 and kits 125), so that the file names the bank the target's tools and voice sets use. A voice the
// target has stays as it is. A preset the target lacks falls back to
// the same program of the default bank (MSB 0, LSB 0), which every chip fills with the General MIDI order; a drum
// channel's voice falls back to the chip's first drum kit. A voice of the song that the target cannot play becomes
// the preset at its program. Bank and program numbers only: the presets module will give them names.
//
// The banks taken as presets (docs/spec/fit.md says where each comes from):
//   every chip   MSB 0 LSB 0 (no bank select); a drum channel on MIDI channel 10 needs no bank (not on MA-2)
//   MA-1         every bank: the chip has the 128 General MIDI tones and ignores banks
//   MA-2         melody 122/0 (2 operators), 122/1 (4 operators), 124/0; drums 123 or 125, programs 0 and 1
//   MA-3, MA-5   melody 124/0, 122/0; drums 125 or 123, programs 0 and 1
//   MA-7         melody 124/0, 124/1, 122/0; drums 125 or 123, any program
VoiceRef mapVoice(const Song& song, const VoiceRef& voice, ChannelRole role, int channel, const TargetLimits& limits, VoiceMapReason* reason);

// --- the steps ----------------------------------------------------------------------------------------------------

// What every step works with.
struct FitContext {
    Target from;           // the song's target before fitting
    Target to;             // the target it is fitted to
    TargetLimits limits;   // of to, with the timebase and mode the target step settled
    FitOptions options;
    std::vector<Change>* changes = nullptr;
};

namespace fitstep {
void target(Song& song, FitContext& ctx);
void channels(Song& song, FitContext& ctx);
void roles(Song& song, FitContext& ctx);
void keys(Song& song, FitContext& ctx);
void lengths(Song& song, FitContext& ctx);
void voices(Song& song, FitContext& ctx);
void polyphony(Song& song, FitContext& ctx);
void stream(Song& song, FitContext& ctx);
void controls(Song& song, FitContext& ctx);
void gaps(Song& song, FitContext& ctx);
void velocity(Song& song, FitContext& ctx);
}  // namespace fitstep

}  // namespace edifon::core
