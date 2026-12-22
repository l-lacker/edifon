// The song: what the user edits, independent of any one file format.
//
// A song has channels (the rows of the channel rack), patterns (notes and controller curves per channel) and a
// playlist that places patterns in time. A file that was imported is one pattern as long as the tune, placed once.
//
// A Song is a value. Its heavy parts are shared, immutable pieces behind std::shared_ptr<const T>; an edit copies
// the Song and replaces the pieces it changes (see edit.h). Undo is a list of Songs.
#pragma once
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "core/model/music_key.h"
#include "core/model/time.h"

namespace edifon::core {

// --- the target -------------------------------------------------------------------------------------------------

// Midi is no chip: a plain MIDI tune, written as a Standard MIDI File and played by the SoundFont synthesizer
// (engine/synth_core.h). It has none of the chips' limits.
enum class Chip : std::uint8_t { Midi = 0, MA1 = 1, MA2 = 2, MA3 = 3, MA5 = 5, MA7 = 7 };

const char* chipName(Chip chip);  // "MA-3", "MIDI"

// What the song is written for: the chip generation and the choices that go with it. The limits that follow from
// a target (channels, polyphony, wave memory) are answered by core/target, not stored here.
struct Target {
    Chip chip = Chip::MA3;
    // For a MIDI tune: how many ports of 16 channels it has beyond the first, 0..3.
    std::uint8_t fmMode = 0;        // MA-3 and MA-5: 0 = 16 FM voices of 2 or 4 operators, 1 = 32 of 2 operators, 2 = MA-5's 32 FM + 32 wave mode
    std::uint8_t timebaseMs = 4;    // length of one tick of the file's sequence: 4, 5, 10 or 20 ms
    bool compress = false;          // Mobile Standard: write the sequence Huffman-coded (format type 1)
    // SMAF Phrase (.spf): 1 = level L1, 2 = level L2; 0 = a ringtone. A phrase has 4 channels, 20 ms ticks and its own
    // rules (core/check, docs/spec/smaf-phrase.md); chip is then the generation it plays on (MA-3 for L1, MA-5 for L2).
    std::uint8_t phrase = 0;

    bool operator==(const Target& o) const {
        return chip == o.chip && fmMode == o.fmMode && timebaseMs == o.timebaseMs && compress == o.compress && phrase == o.phrase;
    }
    bool operator!=(const Target& o) const { return !(*this == o); }
    bool isMidi() const { return chip == Chip::Midi; }
    static Target midi(int ports = 1) {
        Target t;
        t.chip = Chip::Midi;
        t.fmMode = (std::uint8_t)(ports < 1 ? 0 : (ports > 4 ? 3 : ports - 1));
        return t;
    }
};

// --- events -----------------------------------------------------------------------------------------------------

struct Note {
    Tick start = 0;
    Tick length = 0;              // more than 0
    std::uint8_t key = 60;        // MIDI key number, 60 = middle C
    std::uint8_t velocity = 100;  // 1..127

    Tick end() const { return start + length; }
    bool operator==(const Note& o) const { return start == o.start && length == o.length && key == o.key && velocity == o.velocity; }
};

// What a control point changes. 0..127 are MIDI controller numbers; values above stand for the other channel
// messages, so that one kind of lane holds them all.
typedef std::uint16_t ControlId;
const ControlId kControlBankMsb = 0;
const ControlId kControlModulation = 1;
const ControlId kControlVolume = 7;
const ControlId kControlPan = 10;         // 0..127, 64 is the middle
const ControlId kControlExpression = 11;
const ControlId kControlBankLsb = 32;
const ControlId kControlHold = 64;
const ControlId kControlPitchBend = 128;        // -8192..8191
const ControlId kControlChannelPressure = 129;  // 0..127; on a speech channel, the number of the script to start
const ControlId kControlBendRange = 130;        // semitones (registered parameter 0)
const ControlId kControlFineTune = 131;         // registered parameter 1, -8192..8191
const ControlId kControlCoarseTune = 132;       // registered parameter 2, semitones
const ControlId kControlMono = 133;             // 1 = one note at a time, 0 = chords

const char* controlName(ControlId control);  // English, for the interface to translate
// The value a channel has before the first point of a lane, and the range of values.
int controlDefault(ControlId control);
void controlRange(ControlId control, int* min, int* max);

struct ControlPoint {
    Tick tick = 0;
    std::int32_t value = 0;
    bool operator==(const ControlPoint& o) const { return tick == o.tick && value == o.value; }
};

// A curve of one control. SMAF and MIDI know no ramps: a point holds until the next one.
struct ControlLane {
    ControlId control = kControlVolume;
    std::vector<ControlPoint> points;  // sorted by tick
};

// A voice by where it comes from: one of the chip's own, or one the song defines.
struct VoiceRef {
    enum class Source : std::uint8_t { None, Preset, Song };
    Source source = Source::Preset;
    std::uint8_t bankMsb = 0;  // a preset: bank and program as the chip numbers them
    std::uint8_t bankLsb = 0;
    std::uint8_t program = 0;
    std::int32_t voice = -1;   // Source::Song: index into Song::voices

    static VoiceRef preset(int bankMsb, int bankLsb, int program);
    static VoiceRef song(int index);
    bool operator==(const VoiceRef& o) const { return source == o.source && bankMsb == o.bankMsb && bankLsb == o.bankLsb && program == o.program && voice == o.voice; }
    bool operator!=(const VoiceRef& o) const { return !(*this == o); }
};

// A change of voice in the middle of a tune.
struct VoiceChange {
    Tick tick = 0;
    VoiceRef voice;
};

// An event kept as bytes: a system exclusive message, or anything of a file that has no better home. In a MIDI tune the
// first byte says what it is: F0 or F7 a system exclusive message as a file has it, FF a meta event (its type, then its
// data), 80..EF one or more channel messages, each whole, for the channel the part belongs to (its number in the status
// is not looked at): NRPNs and other parameters, whose messages must stay together, and key pressure.
struct RawEvent {
    Tick tick = 0;
    std::vector<std::uint8_t> bytes;
};

// --- patterns ---------------------------------------------------------------------------------------------------

// What one channel plays inside one pattern.
struct Part {
    std::vector<Note> notes;                // sorted by start, then key
    std::vector<ControlLane> lanes;         // sorted by control, at most one lane per control
    std::vector<VoiceChange> voiceChanges;  // sorted by tick
    std::vector<RawEvent> raw;              // sorted by tick

    bool empty() const { return notes.empty() && lanes.empty() && voiceChanges.empty() && raw.empty(); }
    Tick end() const;  // the end of the last note or the tick of the last event
    const ControlLane* lane(ControlId control) const;
};

struct Pattern {
    std::string name;
    std::uint32_t color = 0;  // 0xAARRGGBB as in the interface, 0 = automatic
    Tick length = 0;          // 0 = as long as its contents, rounded up to a whole bar
    std::vector<std::shared_ptr<const Part>> parts;  // index = channel; null or missing = that channel is silent

    const Part* part(int channel) const;
    Tick contentEnd() const;
};

// A pattern placed in the playlist.
struct Clip {
    std::int32_t pattern = 0;  // index into Song::patterns
    Tick start = 0;
    Tick offset = 0;           // where in the pattern the clip begins
    Tick length = 0;           // 0 = to the end of the pattern
    std::int32_t row = 0;
    bool muted = false;
};

// --- channels ---------------------------------------------------------------------------------------------------

enum class ChannelRole : std::uint8_t {
    Melody,
    Drums,   // each key is a drum of a kit
    Audio,   // each key starts a recorded wave (stream PCM, ADPCM)
    Speech,  // the synthesized voice (HV)
};

struct Channel {
    std::string name;            // empty = named after its voice
    std::uint32_t color = 0;     // 0 = automatic, by its number
    ChannelRole role = ChannelRole::Melody;
    VoiceRef voice;              // the voice it starts with
    std::uint8_t volume = 100;   // 0..127, sent before the first note
    std::uint8_t pan = 64;       // 0..127, 64 is the middle
    std::uint8_t expression = 127;
    std::uint8_t bendRange = 2;  // semitones
    bool lamp = false;           // its notes light the handset's lamp
    bool motor = false;          // its notes run the vibration motor
    bool followsKey = true;      // the handset's key (transpose) setting moves it; drums do not follow
    bool muted = false;          // for listening; a file is written without a muted channel only on request
    bool solo = false;
    // The drum lines added to a drum channel with "Add a sound": the keys the rack shows as rows even when no pattern
    // hits them yet, in the order they were added, each once. Only the rack and the project file use them.
    std::vector<std::uint8_t> drumLines;
};

// --- everything else a file carries -----------------------------------------------------------------------------

struct Voice;   // core/model/voice.h: an FM, wavetable or AL voice, or a drum kit, that the song defines
struct Sample;  // core/model/sample.h: recorded sound
struct Script;  // core/model/script.h: an HV script

// The contents information of a file: who made it and what a handset may do with it.
struct Info {
    std::string title;
    std::string artist;
    std::string composer;
    std::string lyricist;
    std::string arranger;
    std::string copyright;
    std::string genre;
    std::string vendor;
    std::string carrier;
    std::string management;  // management information, free text
    std::string created;     // dates as the file has them
    std::string revised;
    bool copyAllowed = true;     // may be copied from the handset
    bool saveAllowed = true;
    bool editAllowed = true;
};

struct Markers {
    Tick start = 0;   // where a handset starts playing
    Tick stop = -1;   // where it stops; -1 = at the end
    Tick loopStart = -1, loopEnd = -1;  // for listening while editing; not part of a file
    MusicKey key;  // the key the tune is in, a help for drawing notes; not part of a ringtone
};

// What a MIDI tune asks the synthesizer to be, by the reset message at its start.
enum class MidiSystem : std::uint8_t { None, Gm, Gs, Xg, Gm2 };
const char* midiSystemName(MidiSystem system);  // "General MIDI", "" for None

struct SourceFile;  // the file a song was imported from, kept for saving without loss (core/smaf)

// graphics: what the handset's screen shows while the tune plays (core/gfx/gtr.h, the "GTR" chunk of a SMAF file)
namespace gfx {
struct GtrTrack;
}

struct Song {
    Target target;
    TimeMap time;
    std::vector<Channel> channels;                         // as many as the target has
    std::vector<std::shared_ptr<const Pattern>> patterns;  // never null
    std::vector<Clip> playlist;                            // sorted by start, then row
    std::vector<std::shared_ptr<const Voice>> voices;      // null where one was taken out (edit.h removeVoice)
    std::vector<std::shared_ptr<const Sample>> samples;
    std::vector<std::shared_ptr<const Script>> scripts;
    Info info;
    Markers markers;
    std::uint8_t masterVolume = 100;  // 0..127
    std::shared_ptr<const SourceFile> source;

    // MIDI tunes only
    MidiSystem midiSystem = MidiSystem::None;
    std::shared_ptr<const std::vector<std::uint8_t>> soundBank;  // the instruments the file brought (DLS or SF2), or null

    // graphics: the graphics track, null when the tune shows nothing
    std::shared_ptr<const gfx::GtrTrack> graphics;

    const Pattern* pattern(int index) const;
};

// A new song for a target: its channels, one empty pattern, one clip.
Song makeEmptySong(const Target& target);

// How many channels a target has.
int channelCount(const Target& target);

// --- reading a song ---------------------------------------------------------------------------------------------

// The end of the last clip.
Tick songLength(const Song& song);

// The song as it sounds: every channel's notes and events with absolute times, clips and patterns resolved, muted
// clips left out. Notes cut by the end of their clip are shortened; notes that start outside it are dropped. A clip
// that starts inside its pattern starts with the control values and the voice that are in force there.
struct FlatChannel {
    std::vector<Note> notes;
    std::vector<ControlLane> lanes;
    std::vector<VoiceChange> voiceChanges;
    std::vector<RawEvent> raw;
};
std::vector<FlatChannel> flatten(const Song& song);

// The same for one pattern alone, as "pattern mode" plays it.
std::vector<FlatChannel> flattenPattern(const Song& song, int pattern);

// The length a pattern plays for: its own length, or its contents rounded up to a bar (at least one bar).
Tick patternLength(const Song& song, int pattern);
// Where a pattern lies in the song: *start is the time of its tick 0 at its first clip (below 0 when that clip begins
// inside the pattern). False when the playlist does not play it.
bool patternPlace(const Song& song, int pattern, Tick* start);

}  // namespace edifon::core
