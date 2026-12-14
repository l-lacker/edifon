// What each chip can do: the limits a file for MA-1, MA-2, MA-3, MA-5 or MA-7 must respect, in one place that the
// checks, the exporters and the interface all ask. Every number is pinned in tests/core/test_target.cpp and
// explained, with its source, in docs/spec/targets.md.
//
// A field that no document states holds kUnknown. A field the chip lacks altogether (an MA-3 has no HV voice)
// holds 0. The comment of a field says which measurement on the emulator would settle it when it is unknown.
// The limits describe a SMAF (.mmf) file; where Yamaha's handset editions (.mld) differ, spec/targets.md says so.
#pragma once
#include <cstdint>

#include "core/model/song.h"

namespace edifon::core {

const int kUnknown = -1;

// Which kinds of voice a chip can play (bits of TargetLimits::voiceTypes).
typedef unsigned VoiceTypeMask;
const VoiceTypeMask kVoiceFm2Op = 1u << 0;   // FM voice of 2 operators
const VoiceTypeMask kVoiceFm4Op = 1u << 1;   // FM voice of 4 operators
const VoiceTypeMask kVoicePcm = 1u << 2;     // sampled (wavetable) voice
const VoiceTypeMask kVoiceAl = 1u << 3;      // voice through the analog-style filter (MA-5)
const VoiceTypeMask kVoiceHv = 1u << 4;      // speech synthesis voice (MA-5, MA-7)
const VoiceTypeMask kVoiceAdpcm = 1u << 5;   // the one ADPCM channel of an MA-2

// The formats a stream (MA-2: ADPCM, MA-7: audio) wave can be stored in.
enum class StreamFormat : std::uint8_t { Adpcm4Mono, Pcm8Mono, Pcm16Mono, Adpcm4Stereo, Pcm8Stereo, Pcm16Stereo };
const int kStreamFormatCount = 6;
typedef unsigned StreamFormatMask;
inline StreamFormatMask streamFormatBit(StreamFormat f) { return 1u << (unsigned)f; }

enum class ChannelKind : std::uint8_t { Melody, Drum, Stream, Hv };

enum class VelocityCurve : std::uint8_t {
    Unknown,
    None,     // the chip has no velocity
    Table32,  // MA-2: velocity becomes an Expression step of a 32 step table
    Log20,    // gain in dB is 20 log(v / 127) (VOLBAL p.4, GL5 p.6; MA-3's channel volume is 20 log(v^2 / 127^2))
    Log40     // gain in dB is 40 log(v / 127)
};

// How a channel's lamp or motor is switched.
enum class LampControl : std::uint8_t {
    Unknown,
    ChipChannel,  // MA-2: follows one chosen channel of the chip, whose number depends on the voice assignment
    PerChannel,   // a flag on each MIDI channel (the channel status event)
    PerTrack      // MA-7: flags on each track (track status), the LED in three colours
};

// The shape of a voice's parameters on a chip, which decides how many bytes they take. Not core/model/voice.h's VoiceKind, which
// says what a stored voice is (FM, wave, AL, raw).
enum class VoiceLayout : std::uint8_t { Fm2Op, Fm4Op, Pcm, AlFm2Op, AlFm4Op, AlPcm, AlNoise };

enum class EventKind : std::uint8_t { Note, ControlChange, ProgramChange, PitchBend, SysEx };

struct TargetLimits {
    Chip chip = Chip::MA3;
    int mode = 0;  // as Target::fmMode, forced into the chip's range

    // --- channels ------------------------------------------------------------------------------------------------
    int midiChannels = kUnknown;           // channels that play notes
    int audioTracks = kUnknown;            // MA-7: tracks of audio notes besides the 16 channels
    int mldTracks = kUnknown;              // handset editions (.mld) pack the channels into this many tracks ...
    int mldChannelsPerTrack = kUnknown;    // ... of this many channels, without gaps

    // --- polyphony (notes sounding at once) ----------------------------------------------------------------------
    int fmVoices = kUnknown;               // FM notes; a 4 operator note counts as one in FM16 mode
    int pcmVoices = kUnknown;              // sampled notes
    int streamVoices = kUnknown;           // stream or audio waves at once; MA-2: one ADPCM sound at once
    int hvVoices = kUnknown;               // speech notes
    int totalVoices = kUnknown;            // as the documents total them (kUnknown where they do not)
    int alVoices = kUnknown;               // notes through the AL filter at once (0 where AL cannot be used)
    int fmVoicesWithAl = kUnknown;         // FM notes left while an AL note sounds ...
    int pcmVoicesWithAl = kUnknown;        // ... and sampled notes
    int alDefinedMax = kUnknown;           // AL voices a song may define
    int fourOpVoicesMax = kUnknown;        // 4 operator notes at once (0: the mode has none)
    int operatorsMax = kUnknown;           // MA-2: operators over all sounding notes
    VoiceTypeMask voiceTypes = 0;          // 0 where no document says (MA-1)
    int voicesPerSongMax = kUnknown;       // distinct voices one song may use
    int pcmWavesInLibrary = kUnknown;      // sampled waves a voice list holds

    // --- memory --------------------------------------------------------------------------------------------------
    int voiceMemoryBytes = kUnknown;       // voice parameters, waves and stream reserve together. MA-1, MA-2: measure
                                           // by loading ever larger voice sets into the emulator until it stops
    int fmBasicWaveformBytes = kUnknown;   // a user FM waveform

    // --- stream / audio waves ------------------------------------------------------------------------------------
    int streamWaves = kUnknown;            // registered waves (MA-2: ADPCM voices)
    int streamBandwidth = kUnknown;        // bytes per second of all waves sounding together. MA-2: measure
    int streamRateMin = kUnknown;          // Hz
    StreamFormatMask streamFormats = 0;

    // --- HV and karaoke ------------------------------------------------------------------------------------------
    int hvScriptsPerSong = kUnknown;
    int hvExtendVoices = kUnknown;         // user voices of the HV synthesiser
    int hvClauseBytes = kUnknown;          // longest piece of a script between two breaks
    int karaokeSections = kUnknown;
    int karaokeOptionBytes = kUnknown;

    // --- notes ---------------------------------------------------------------------------------------------------
    int melodyKeyMin = kUnknown, melodyKeyMax = kUnknown;
    int drumKeyMin = kUnknown, drumKeyMax = kUnknown;
    int streamKeyLowMax = kUnknown;        // stream notes are 0..streamKeyLowMax ...
    int streamKeyHighMin = kUnknown;       // ... and streamKeyHighMin..streamKeyHighMax
    int streamKeyHighMax = kUnknown;
    int hvKeyMax = kUnknown;               // HV notes are 0..hvKeyMax, the key is the script number

    // --- time ----------------------------------------------------------------------------------------------------
    unsigned timebaseMask = 0;             // bit i set: the timebase kTimebases[i] ms is allowed; 0 where unknown
    int tempoMin = kUnknown, tempoMax = kUnknown, tempoDefault = kUnknown;  // quarter notes per minute
    int totalLengthMinMs = kUnknown;       // a file this short or shorter is refused
    int totalLengthMaxMs = kUnknown;
    int fileSizeMax = kUnknown;            // bytes
    int gateMaxTicks = kUnknown;           // longest note, in ticks of the timebase

    // --- event density -------------------------------------------------------------------------------------------
    int densityAverageMax = kUnknown;      // bytes per second over the whole file
    int densityPeakMax = kUnknown;         // bytes per second inside the window
    int densityWindowMinMs = kUnknown, densityWindowMaxMs = kUnknown;  // the tool offers 100, 200, 500, 1000, 1500, 2000

    // --- level ---------------------------------------------------------------------------------------------------
    VelocityCurve velocityCurve = VelocityCurve::Unknown;
    VelocityCurve streamVelocityCurve = VelocityCurve::Unknown;
    int channelVolumeDefault = kUnknown, expressionDefault = kUnknown, panDefault = kUnknown;
    int masterVolumeDefault = kUnknown;
    int wtStreamBoostDb = kUnknown;        // sampled and stream voices sound this much louder than FM
    int boostInHardware = kUnknown;        // 1: in the chip, 0: the tool or firmware does it in software

    // --- timing rules of the guidelines --------------------------------------------------------------------------
    int controlToNoteGapMs = kUnknown;     // no volume, pan or expression change this close before a note
    int damperLeadMs = kUnknown;           // hold on at least this long before the note off
    int monoSimultaneityUs = kUnknown;     // in mono mode notes this close count as simultaneous
    int hvNoteSpacingMs = kUnknown;
    int userEventSpacingMs = kUnknown;
    int adpcmGapTicks = kUnknown;          // MA-2: between ADPCM events, in ticks of the timebase
    int adpcmNoteOffToOnTicks = kUnknown;  // MA-2: from a note off to the next note on
    int sfxChangeGuardMs = kUnknown;       // MA-7: silence around an effect change
    int sfxEventSpacingMs = kUnknown;      // MA-7: between two changes of one effect

    // --- lamp and motor ------------------------------------------------------------------------------------------
    LampControl ledControl = LampControl::Unknown;
    LampControl vibrationControl = LampControl::Unknown;
    int ledColors = kUnknown;

    // --- effects and 3D (MA-7) -----------------------------------------------------------------------------------
    int effectUnits = kUnknown;            // effect blocks a file can set (0: none that a guideline or tool offers)
    int sendDryDefault = kUnknown, sendReverbDefault = kUnknown, sendChorusDefault = kUnknown;
    int threeDSources = kUnknown;
    int threeDPatterns = kUnknown;
    int threeDPointsPerPattern = kUnknown;
    int threeDSpacingMs = kUnknown;
};

// The timebases a SMAF file can use, in milliseconds; timebaseMask bit i stands for kTimebases[i].
const int kTimebaseCount = 6;
extern const int kTimebases[kTimebaseCount];  // 1, 2, 4, 5, 10, 20

// --- asking ----------------------------------------------------------------------------------------------------

TargetLimits limitsOf(const Target& target);

// How many modes a chip has (MA-3: FM16, FM32; MA-5: FM16, FM32, ALL64; the others one) and their names.
int modeCount(Chip chip);
const char* modeName(Chip chip, int mode);         // "FM16"; "" for a chip with one mode
const char* modeDescription(Chip chip, int mode);  // one plain sentence

// One plain sentence for the chip chooser of the interface.
const char* chipDescription(Chip chip);

bool timebaseAllowed(const TargetLimits& limits, int ms);

// Can a note with this key sound on a channel of this kind? True when the range is not known, so that a check
// never reports what no document supports.
bool keyPlayable(const TargetLimits& limits, ChannelKind kind, int key);

// Bytes of voice memory one voice's parameters take. A chip that has no such voice: exists is false. MA-7 prints
// two sizes per kind without saying which applies when (the table lost its labels), so it gives min and max.
struct VoiceBytes {
    bool exists = false;
    int min = kUnknown;
    int max = kUnknown;
};
VoiceBytes voiceParameterBytes(const TargetLimits& limits, VoiceLayout kind);

// Bytes a sampled wave takes in voice memory (an odd size is rounded up); kUnknown where the chip's rule is not
// documented. One wave used by several voices is counted once.
int waveformBytes(const TargetLimits& limits, int dataBytes);

// Bytes of voice memory held back for streams when a song reserves this many at once (0, 1 or 2).
int streamReserveBytes(const TargetLimits& limits, int voices);

// Bytes per second one wave of a format takes at a rate in Hz (a mono 4-bit wave at 8000 Hz takes 4000).
int streamBytesPerSecond(StreamFormat format, int rate);

bool streamFormatAllowed(const TargetLimits& limits, StreamFormat format);

// The highest rate a single wave of a format may have: the bandwidth limit divided by what one Hz of the format
// costs. 0 for a format the chip does not take, kUnknown where the bandwidth is unknown.
int streamMaxRate(const TargetLimits& limits, StreamFormat format);

// Is this rate allowed? MA-2 takes only 4000 and 8000 Hz.
bool streamRateAllowed(const TargetLimits& limits, StreamFormat format, int rate);

// What an event costs in the density rule; dataBytes matters for system exclusive messages only. kUnknown where
// the chip has no density rule documented.
int eventDensityBytes(const TargetLimits& limits, EventKind kind, int dataBytes);

}  // namespace edifon::core
