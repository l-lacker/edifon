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
#include <string>
#include <vector>

#include "core/model/song.h"

namespace edifon::core {

enum class VoiceKind : std::uint8_t {
    Fm,      // frequency modulation, 2 or 4 operators (operatorCount says which)
    Wave,    // wavetable: a recorded wave played at the pitch of the note (MA-3, MA-5)
    AlFm,    // MA-5 AL: the AL block over an FM voice
    AlWave,  // MA-5 AL over a wavetable voice
    Raw,     // a voice whose layout is not established (MA-7, or an unexpected size): kept as bytes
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

// One FM operator. Not every chip has every field: MA-1 has multi (0..7), evb (VIB), egt, sus, rr, dr, ar, sl,
// tl, ws (WAV, 0..1) and fb (FL); MA-2 adds ksr, ksl, dvb, dam, eam (AM) and has ws 0..7 and one fb for the voice,
// kept in operator 1; MA-3 and MA-5 have all but egt.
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
    // Bits of the operator's stored bytes that no field covers, at their place in the chip's layout (MA-3/MA-5:
    // the 7 operator bytes). Zero in a voice made here.
    std::uint8_t reserved[7] = {0, 0, 0, 0, 0, 0, 0};
};

struct FmData {
    std::uint8_t lfo = 0;      // LFO rate 0..3
    std::uint8_t alg = 0;      // algorithm 0..7; 0 and 1 have 2 operators
    std::uint8_t bo = 1;       // basic octave: 0 = up one, 1 = normal, 2 = down one, 3 = down two
    std::uint8_t panpot = 16;  // MA-3, MA-5: voice pan 0..31, used when pe is set
    bool pe = false;           // MA-3, MA-5: use the voice's pan instead of the channel's
    bool panLaw = false;       // MA-3, MA-5: bit 4 of the LFO/ALG byte, louder at the centre (measured; name assumed)
    std::uint8_t drumKey = 0;  // MA-3, MA-5: byte 0 of the voice data, the key a drum voice sounds at
    // How many operators the stored data has: 2 or 4. A 2-operator algorithm may come with all four stored (MA-3
    // files and the library files do this); the extra two are kept and do not sound.
    std::uint8_t storedOperators = 2;
    FmOperator op[4];
    // Bits of the common bytes no field covers. MA-3/MA-5: the 3 bytes DrumKey, PANPOT/BO, LFO/PE/ALG; MA-2:
    // [1] = the BO byte; MA-1: [0] = the BO byte.
    std::uint8_t reserved[3] = {0, 0, 0};
};

// A wavetable voice (MA-3, MA-5): 16 bytes.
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
    bool rom = false;           // RM: the wave is one of the chip's 7 ROM waves
    std::uint8_t waveId = 0;    // ROM wave 0..6, or the ID of a wave the file registers (0..127)
    // Bits of the 16 bytes no field covers, at their place.
    std::uint8_t reserved[16] = {};
};

struct Voice {
    std::string name;  // from a library file; SMAF messages carry no name
    Chip chip = Chip::MA5;
    VoiceKind kind = VoiceKind::Fm;
    VoicePlace place;
    std::uint8_t slot = 0;     // MA-1, MA-2: the voice number of the message (0..7, 0..15), chosen by the writer
    FmData fm;                 // Fm, AlFm
    WaveData wave;             // Wave, AlWave
    std::vector<std::uint8_t> al;     // AlFm, AlWave: the 27-byte AL block, kept as bytes (layout partly assumed)
    // MA-1: the 4 bytes after the operators (meaning not established). Raw: the voice data as its container
    // stored it; see rawPacked.
    std::vector<std::uint8_t> extra;
    bool rawPacked = false;     // Raw: extra is 7-bit packed, as an MA-3 message stores it (library files do not pack)
    std::uint8_t rawType = 0;   // Raw: the type byte of the message
    std::uint8_t zoneHigh = 0;  // MA-7: byte 4 of the voice header (highest key of a zone)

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
    // AL block (MA-5); positions measured, meanings assumed
    AlSource, AlResonance, AlFc0, AlRate0, AlFc1, AlRate1, AlFc2, AlRate2, AlFc3, AlRate3, AlFc4, AlRate4,
    AlLfo0, AlLfo1, AlLfo2, AlLfo3, AlFlags, AlFix1, AlFix2, AlFix3, AlFix4, AlByte25, AlByte26,
    Count
};

enum class ParamGroup : std::uint8_t {
    Place,     // bank, program, key
    Common,    // one value for the voice
    Operator,  // one value per FM operator
    Wave,      // the wavetable part
    Al,        // the AL block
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

// Reads and writes a parameter. op is the operator (0..3) for ParamGroup::Operator and is ignored otherwise. On
// MA-2 the voice's FB is the Fb of operator 0. setVoiceParam clamps the value to the parameter's range for the
// voice's chip and kind and returns false when the voice does not have the parameter.
int voiceParam(const Voice& voice, VoiceParam id, int op = 0);
bool setVoiceParam(Voice* voice, VoiceParam id, int value, int op = 0);

}  // namespace edifon::core
