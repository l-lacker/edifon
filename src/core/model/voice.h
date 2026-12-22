// Instrument voices: the data a voice editor edits.
//
// A Voice is one FM, wavetable (Yamaha's tools say "PCM voice") or AL voice as a SMAF file or a voice library
// defines it, for one chip generation. Its parameters are named fields; the bits of the stored bytes whose meaning
// is not established are kept beside them (the "reserved" arrays, the AL block, the MA-1 tail, whole MA-7 voices),
// so that reading a voice and writing it again gives the same bytes. The byte layouts are in core/smaf/voice_msg.h
// and docs/spec/smaf-voices.md.
//
// The parameter table (voiceParams) describes every parameter of a chip and kind: name, range, default, meaning.
// The voice editor is built from it, and voiceParam / setVoiceParam read and write a parameter by its id.
#pragma once
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "core/model/song.h"

namespace edifon::core {

enum class VoiceKind : std::uint8_t {
    Fm,      // frequency modulation, 2 or 4 operators (operatorCount says which)
    Wave,    // wavetable: a recorded wave played at the pitch of the note (MA-3, MA-5)
    AlFm,    // MA-5 AL: the AL block over an FM voice
    AlWave,  // MA-5 AL over a wavetable voice
    Raw,     // a voice whose layout is not established (an unexpected type or size): kept as bytes
};

const char* voiceKindName(VoiceKind kind);  // "FM", "wave", "AL+FM", "AL+wave", "raw"

// Where a voice sits: the bank and program a channel selects it with, and for a drum voice the key it plays on.
//   MA-3, MA-5, MA-7: bankMsb 7C = normal voice, 7D = drum voice; bankLsb and program as the bank select and
//     program change name them; key is the note byte of the message (the drum key; 0 for normal voices). On
//     MA-7 key is also the lowest key of a multi-bank zone (bit 7 set), see Voice::zoneHigh.
//   MA-1, MA-2: the messages have one bank byte, held in bankMsb; bankLsb and key are 0. On MA-2 drum voices
//     have bit 7 of the bank set and the program is the drum key (measured on the corpus, see the notes).
struct VoicePlace {
    std::uint8_t bankMsb = 0x7C;
    std::uint8_t bankLsb = 0;
    std::uint8_t program = 0;
    std::uint8_t key = 0;

    bool operator==(const VoicePlace& o) const { return bankMsb == o.bankMsb && bankLsb == o.bankLsb && program == o.program && key == o.key; }
    bool operator!=(const VoicePlace& o) const { return !(*this == o); }
};

// The fixed frequency of an FM operator (MA-7 operators; MA-5 AL voices keep it in their AL block): when on, the
// operator ignores the note and sounds at a frequency given as an octave block and a 10-bit number.
struct FmFix {
    bool on = false;
    std::uint8_t block = 3;    // 0..7
    std::uint16_t fnum = 714;  // 0..1023; 3/714 is what Yamaha's editors store when the fix is off

    bool operator==(const FmFix& o) const { return on == o.on && block == o.block && fnum == o.fnum; }
    bool operator!=(const FmFix& o) const { return !(*this == o); }
};

// The resonant low-pass filter with its own envelope and LFO: the 16-byte block of MA-7 voices (types 02, 03, 07)
// and the filter part of the MA-5 AL block. The two store it differently (core/smaf/voice_msg.cpp); the values are
// the same. Fields MA-5 AL does not have (xof, sus, keyFollow2) stay as they are there.
struct FilterData {
    std::uint8_t resonance = 0;  // 0..31
    // Cutoff at key-on (fc[0]), after the attack, after the decay, at key-off and at the end of the release:
    // 13-bit, 8184 (1FF8) is fully open.
    std::uint16_t fc[5] = {8184, 8184, 8184, 8184, 8184};
    // Rates of the cutoff envelope (Yamaha's FAR, FDR, FSR, FRR), 0..31, larger is faster. Not named far: <windows.h>
    // defines that word away.
    std::uint8_t attackRate = 31, decayRate = 31, sustainRate = 31, releaseRate = 31;
    std::uint8_t lfoDepth = 0;   // 0..7, 0 = no filter LFO
    std::uint8_t lfoFreq = 0;    // 0..7
    bool lfoMode = false;        // MA-7: set = random (sample and hold) instead of a smooth wave
    bool lfoReset = false;       // the LFO starts again at every note
    bool xof = false;            // MA-7: bit 7 of the FAR byte (ignore key-off, assumed by analogy with the voice EG)
    bool sus = false;            // MA-7: bit 7 of the FDR byte (sustain, assumed)
    bool keyFollow = false;      // the cutoff follows the key (MA-7: bit 7 of the FSR byte; MA-5 AL: byte 26 bit 0)
    bool keyFollow2 = false;     // MA-7: bit 7 of the FRR byte; the MA-5 conversion sets it together with keyFollow
    // Bits of the stored bytes no field covers, at their place in the 16-byte MA-7 block.
    std::uint8_t reserved[16] = {};
};

// The pitch envelope of MA-7 wave voices (type 07): rates and five levels.
struct PitchEgData {
    std::uint8_t par = 31, pdr = 31, psr = 31, prr = 31;  // 0..31
    bool xof = false;  // bit 7 of the PAR byte (assumed by analogy with the filter block)
    bool sus = false;  // bit 7 of the PDR byte (assumed)
    // PEG0..PEG4 as stored: Yamaha's editor treats each as a flag in bit 7 and a 7-bit value (read: AT-MA7.exe);
    // what the value scale is was not established.
    std::uint8_t level[5] = {0, 0, 0, 0, 0};
    std::uint8_t reserved[9] = {};
};

// The MA-5 AL block, 27 bytes in front of the FM or wave data of an AL voice.
struct AlData {
    std::uint8_t source = 2;  // byte 0 bits 4-3: 2 in every AL voice over FM, 3 in every AL voice over a wave
    bool noise = false;       // byte 0 bit 1: the wave voice sounds as noise (name assumed; ignored for FM)
    FilterData filter;        // resonance, Fc0..Fc4, the four rates, LFO, key follow
    FmFix fix[4];             // the fixed frequency of operators 1..4 (FM only)
    std::uint8_t reserved[27] = {};
};

// One FM operator. Not every chip has every field: MA-1 has multi (0..7), evb (VIB), egt, sus, rr, dr, ar, sl,
// tl, ws (WAV, 0..1) and fb (FL); MA-2 adds ksr, ksl, dvb, dam, eam (AM) and has ws 0..7 and one fb for the voice,
// kept in operator 1; MA-3 and MA-5 have all but egt. MA-7 rates (ar, dr, sr, rr) have 5 bits (0..31), its dt 4,
// and every MA-7 operator has a fixed frequency.
struct FmOperator {
    std::uint8_t multi = 1;  // frequency multiplier
    std::uint8_t dt = 0;     // detune
    std::uint8_t ar = 15;    // attack rate
    std::uint8_t dr = 0;     // decay rate
    std::uint8_t sr = 0;     // sustain rate
    std::uint8_t rr = 8;     // release rate
    std::uint8_t sl = 0;     // sustain level
    std::uint8_t tl = 0;     // total level (attenuation)
    std::uint8_t ksl = 0;    // key scaling of level
    std::uint8_t dam = 0;    // amplitude modulation depth
    std::uint8_t dvb = 0;    // vibrato depth
    std::uint8_t fb = 0;     // self feedback
    std::uint8_t ws = 0;     // waveform
    bool eam = false;        // amplitude modulation on
    bool evb = false;        // vibrato on
    bool xof = false;        // ignore key-off
    bool sus = false;        // sustain
    bool ksr = false;        // key scaling of rates
    bool egt = false;        // MA-1, MA-2: envelope type, set = sustained tone, clear = decaying tone
    FmFix fix;               // MA-7
    // Bits of the operator's stored bytes that no field covers, at their place in the chip's layout (MA-3/MA-5:
    // the 7 operator bytes; MA-7: 10). Zero in a voice made here.
    std::uint8_t reserved[10] = {0, 0, 0, 0, 0, 0, 0, 0, 0, 0};
};

struct FmData {
    std::uint8_t lfo = 0;      // LFO rate 0..3
    std::uint8_t alg = 0;      // algorithm 0..7; 0 and 1 have 2 operators
    std::uint8_t bo = 1;       // basic octave: 0 = up one, 1 = normal, 2 = down one, 3 = down two
    std::uint8_t panpot = 16;  // MA-3, MA-5: voice pan 0..31, used when pe is set
    bool pe = false;           // MA-3, MA-5: use the voice's pan instead of the channel's
    bool panLaw = false;       // MA-3, MA-5: bit 4 of the LFO/ALG byte, louder at the centre (measured; name assumed)
    std::uint8_t drumKey = 0;  // the key a drum voice sounds at: byte 0 of the voice data; on MA-2 in no message (the notes carry it), 0 = its own key
    bool filterOn = false;     // MA-7: bit 3 of the LFO/ALG byte, set in every voice with a filter block
    // How many operators the stored data has: 2 or 4. A 2-operator algorithm may come with all four stored (MA-3
    // files and the library files do this); the extra two are kept and do not sound.
    std::uint8_t storedOperators = 2;
    FmOperator op[4];
    // Bits of the common bytes no field covers. MA-3/MA-5: the 3 bytes DrumKey, PANPOT/BO, LFO/PE/ALG; MA-2:
    // [1] = the BO byte; MA-1: [0] = the BO byte.
    std::uint8_t reserved[3] = {0, 0, 0};
};

// A wavetable voice: 16 bytes on MA-3 and MA-5, 17 on MA-7 (with 5-bit rates, a wave byte at the end, and room for
// the filter and pitch envelope blocks in between).
struct WaveData {
    std::uint16_t fs = 8000;   // sampling frequency in Hz at which the wave plays on key 60
    std::uint8_t panpot = 16;
    bool pe = false;
    bool panLaw = false;       // bit 2 of byte 3, louder at the centre (measured; name assumed)
    std::uint8_t lfo = 0;
    std::uint8_t mode = 0;     // wave format: 0 = 4-bit ADPCM, 2 = 8-bit offset binary, 3 = 8-bit two's complement
    std::uint8_t ar = 15, dr = 0, sr = 0, rr = 8, sl = 0, tl = 0;
    std::uint8_t dam = 0, dvb = 0;
    bool eam = false, evb = false, xof = false, sus = false;
    std::uint16_t address = 0;  // wave address in chip RAM, filled in by the driver; 0 in files
    std::uint16_t loop = 0;     // LP: loop point, sample index
    std::uint16_t end = 0;      // EP: end point, sample index
    bool rom = false;           // RM: the wave is one of the chip's ROM waves (7 on MA-3/MA-5, 29 on MA-7)
    std::uint8_t waveId = 0;    // ROM wave, or the ID of a wave the file registers (0..127)
    bool ksr = false;           // MA-7: bit 0 of byte 4 (read: AT-MA7.exe; MA-3/MA-5 keep the bit as reserved)
    std::uint8_t ksl = 0;       // MA-7: bits 1-0 of byte 7 (read: AT-MA7.exe; MA-3/MA-5 keep them as reserved)
    bool filterOn = false;      // MA-7: bit 3 of byte 3, set in every voice with a filter block
    bool pitchEgOn = false;     // MA-7: bit 2 of byte 4, set in every voice with a pitch envelope block
    // Bits of the stored bytes no field covers, at their place (MA-3/MA-5: the 16 bytes; MA-7: the 16 bytes before
    // the blocks, then index 16 for the wave byte).
    std::uint8_t reserved[17] = {};
};

struct Voice {
    std::string name;  // from a library file; SMAF messages carry no name
    Chip chip = Chip::MA5;
    VoiceKind kind = VoiceKind::Fm;
    VoicePlace place;
    std::uint8_t slot = 0;     // MA-1, MA-2: the voice number of the message (0..7, 0..15), chosen by the writer
    FmData fm;                 // Fm, AlFm
    WaveData wave;             // Wave, AlWave
    AlData al;                 // AlFm, AlWave (MA-5)
    // MA-7: the 16-byte filter block (message types 02, 03, 07) and the pitch envelope of wave voices (type 07).
    bool hasFilter = false;
    FilterData filter;
    bool hasPitchEg = false;
    PitchEgData pitchEg;
    // MA-1: the 4 bytes after the operators (meaning not established). Raw: the voice data as its container
    // stored it; see rawPacked.
    std::vector<std::uint8_t> extra;
    bool rawPacked = false;     // Raw: extra is 7-bit packed, as an MA-3 message stores it (library files do not pack)
    std::uint8_t rawType = 0;   // Raw: the type byte of the message
    std::uint8_t zoneHigh = 0;  // MA-7: byte 4 of the voice header (highest key of a zone)
    // The wave of a wavetable voice that is on its way from a library file into a song (core/voicewave.h); null for
    // every voice of a song, whose waves are the song's samples. Not part of the voice: never compared or saved.
    std::shared_ptr<const Sample> carriedWave;

    bool isDrum() const;
    // Same voice: name, place and every stored parameter. Fields the chip and kind do not store are not compared,
    // and neither are the operators beyond storedOperators.
    bool operator==(const Voice& o) const;
    bool operator!=(const Voice& o) const { return !(*this == o); }
};

// How many operators sound: 2 for ALG 0 and 1, 4 otherwise. 0 for a voice that is not FM.
int operatorCount(const Voice& voice);
int algorithmOperators(int alg);

// The same voice apart from its name (what a SMAF message can carry).
bool sameParameters(const Voice& a, const Voice& b);

// A new voice of a kind for a chip, with a plain sound. operators is 2 or 4 for FM kinds. Returns a voice of the
// kind asked for even when the chip cannot play it; clampVoice says so.
Voice makeVoice(Chip chip, VoiceKind kind, int operators = 2);
// The same as a drum voice on a key (bank 7D, or bit 7 of the MA-2 bank).
Voice makeDrumVoice(Chip chip, VoiceKind kind, int key, int operators = 2);

// Brings every parameter into the legal range of the chip, and makes the voice that chip's (voice->chip = chip).
// When the layout changes (any move but between MA-3 and MA-5), the reserved bits are cleared. Fields the new chip
// does not store are left as they are and ignored. This is not a conversion of the sound (MA-2's EGT has no MA-3
// equivalent, for example). An AL voice moved to a chip without AL loses its AL block. Returns false when the chip cannot play the kind at all (wavetable on MA-1 or
// MA-2, a raw voice moved to another chip); the voice is then left as it is.
bool clampVoice(Voice* voice, Chip chip);

// --- the parameter table ----------------------------------------------------------------------------------------

enum class VoiceParam : std::uint8_t {
    // place
    BankMsb, BankLsb, Program, Key, Slot, ZoneHigh, RawType,
    // FM, common
    Lfo, Alg, Bo, Panpot, Pe, PanLaw, DrumKey, StoredOperators,
    // FM, per operator
    Multi, Dt, Ar, Dr, Sr, Rr, Sl, Tl, Ksl, Dam, Eam, Dvb, Evb, Fb, Ws, Xof, Sus, Ksr, Egt,
    // wavetable
    WaveFs, WavePanpot, WavePe, WavePanLaw, WaveLfo, WaveMode, WaveAr, WaveDr, WaveSr, WaveRr, WaveSl, WaveTl,
    WaveDam, WaveEam, WaveDvb, WaveEvb, WaveXof, WaveSus, WaveAddress, WaveLoop, WaveEnd, WaveRom, WaveId,
    // MA-7 operators: the fixed frequency (MA-5 AL voices: the same, kept in the AL block)
    FixOn, FixBlock, FixFnum,
    // MA-7 wave voices
    WaveFilterOn, WavePitchEgOn, WaveKsr, WaveKsl,
    // the filter (MA-7 filter block, MA-5 AL block)
    FilterResonance, FilterFc0, FilterFc1, FilterFc2, FilterFc3, FilterFc4, FilterAr, FilterDr, FilterSr, FilterRr,
    FilterLfoDepth, FilterLfoFreq, FilterLfoMode, FilterLfoReset, FilterXof, FilterSus, FilterKeyFollow, FilterKeyFollow2,
    FmFilterOn,
    // the pitch envelope (MA-7 wave voices, type 07)
    PitchAr, PitchDr, PitchSr, PitchRr, PitchXof, PitchSus, PitchLevel0, PitchLevel1, PitchLevel2, PitchLevel3, PitchLevel4,
    // AL block (MA-5)
    AlSource, AlNoise,
    Count
};

enum class ParamGroup : std::uint8_t {
    Place,     // bank, program, key
    Common,    // one value for the voice
    Operator,  // one value per FM operator
    Wave,      // the wavetable part
    Al,        // the AL block (MA-5): its filter, source and fixed frequencies
    Filter,    // MA-7: the filter block
    PitchEg,   // MA-7: the pitch envelope of a wave voice
};

struct VoiceParamInfo {
    VoiceParam id = VoiceParam::Count;
    ParamGroup group = ParamGroup::Common;
    const char* key = "";      // short stable identifier, Yamaha's abbreviation where there is one: "AR"
    const char* name = "";     // English, for the interface to translate
    int minimum = 0;
    int maximum = 0;
    int defaultValue = 0;      // what makeVoice gives (for operator parameters: the carrier's value)
    const char* meaning = "";  // one plain sentence
    bool established = true;   // false: the position is known, the meaning is assumed
    bool hidden = false;       // kept for a lossless round trip; an editor shows it only on request
};

// Every parameter a voice of this chip and kind stores, in the order an editor shows them. Raw voices have only
// their place.
std::vector<VoiceParamInfo> voiceParams(Chip chip, VoiceKind kind);
// The description of one parameter for a chip and kind; false when that chip and kind do not have it.
bool findVoiceParam(Chip chip, VoiceKind kind, VoiceParam id, VoiceParamInfo* out);

// Reads and writes a parameter. op is the operator (0..3) for ParamGroup::Operator, and for the fixed frequency of an
// AL voice (group Al), and is ignored otherwise. On MA-2 the voice's FB is the Fb of operator 0. setVoiceParam clamps the value to the parameter's range for the
// voice's chip and kind and returns false when the voice does not have the parameter.
int voiceParam(const Voice& voice, VoiceParam id, int op = 0);
bool setVoiceParam(Voice* voice, VoiceParam id, int value, int op = 0);

// The keys of the MA-2 drum kits of the default voice set (fm_temp.vma, kits 0 and 1: 61 voices each; the other
// places of a kit hold a silent placeholder, read with edifon-cli voice-info). A new MA-2 file plays one of these
// voices per drum key, so a drum note on another key has no sound.
constexpr int kMa2DrumKeyLow = 24;
constexpr int kMa2DrumKeyHigh = 84;

}  // namespace edifon::core
