#include "core/model/voice.h"

#include <cstring>

namespace edifon::core {

const char* voiceKindName(VoiceKind kind) {
    switch (kind) {
        case VoiceKind::Fm: return "FM";
        case VoiceKind::Wave: return "wave";
        case VoiceKind::AlFm: return "AL+FM";
        case VoiceKind::AlWave: return "AL+wave";
        case VoiceKind::Raw: return "raw";
    }
    return "?";
}

int algorithmOperators(int alg) {
    return (alg & 7) <= 1 ? 2 : 4;
}

int operatorCount(const Voice& voice) {
    if (voice.kind != VoiceKind::Fm && voice.kind != VoiceKind::AlFm) return 0;
    if (voice.chip == Chip::MA1) return 2;
    return algorithmOperators(voice.fm.alg);
}

bool Voice::isDrum() const {
    switch (chip) {
        case Chip::MA1: return false;  // no drum voices are documented for MA-1
        case Chip::MA2: return (place.bankMsb & 0x80) != 0;
        default: return place.bankMsb == 0x7D;
    }
}

// --- the parameter table ----------------------------------------------------------------------------------------

namespace {

typedef VoiceParam P;
typedef ParamGroup G;

// Every parameter as MA-3 and MA-5 have it. The per-chip lists below take these and change what differs.
const VoiceParamInfo kParams[] = {
    {P::BankMsb, G::Place, "MSB", "Bank MSB", 124, 125, 124, "Bank select MSB: 124 for a normal voice, 125 for a drum voice.", true, false},
    {P::BankLsb, G::Place, "LSB", "Bank LSB", 0, 127, 1, "Bank select LSB: the user banks are 0 to 9.", true, false},
    {P::Program, G::Place, "PC", "Program", 0, 127, 0, "Program change number that selects the voice; for a drum voice, the drum kit.", true, false},
    {P::Key, G::Place, "Note", "Drum key", 0, 127, 0, "For a drum voice, the key of the kit it is played on.", true, false},
    {P::Slot, G::Place, "No", "Voice number", 0, 15, 0, "Number the file gives the voice; any free number works.", true, true},
    {P::ZoneHigh, G::Place, "High", "Zone high key", 0, 127, 0, "Highest key of a multi-bank zone, or 0 or 127 for a voice without zones.", true, false},
    {P::RawType, G::Place, "Type", "Type byte", 0, 255, 0, "Type byte of the voice message, kept as the file has it.", true, true},

    {P::Alg, G::Common, "ALG", "Algorithm", 0, 7, 0, "How the operators are connected; 0 and 1 use two operators, 2 to 7 four.", true, false},
    {P::Lfo, G::Common, "LFO", "LFO speed", 0, 3, 0, "Speed of vibrato and tremolo: 1.8, 4.0, 5.9 or 7.0 Hz.", true, false},
    {P::Bo, G::Common, "BO", "Basic octave", 0, 3, 1, "Octave of the voice: 0 one octave up, 1 as played, 2 one down, 3 two down.", true, false},
    {P::Panpot, G::Common, "PAN", "Pan", 0, 31, 16, "Position of the voice from left (0) to right (31), used when voice pan is on.", true, false},
    {P::Pe, G::Common, "PE", "Voice pan", 0, 1, 0, "Use the voice's own pan and ignore the channel's.", true, false},
    {P::PanLaw, G::Common, "CTR", "Centre boost", 0, 1, 0, "Plays the voice about 3 dB louder at the centre (measured; Yamaha's name for the bit is not known).", true, true},
    {P::DrumKey, G::Common, "DKEY", "Drum key in data", 0, 127, 0, "Key a drum voice sounds at, stored in the first byte of the FM data.", true, false},
    {P::StoredOperators, G::Common, "OPS", "Stored operators", 2, 4, 2, "Operators stored with the voice; a two-operator algorithm may keep all four.", true, true},

    {P::Multi, G::Operator, "MULTI", "Multiplier", 0, 15, 1, "Frequency of the operator against the note: 0 is one half, 1 to 15 multiply (10 and 11 give 10, 12 and 13 give 12, 14 and 15 give 15).", true, false},
    {P::Dt, G::Operator, "DT", "Detune", 0, 7, 0, "Small pitch offset: 0 and 4 none, 1 to 3 one way and 5 to 7 the other, growing.", true, false},
    {P::Ar, G::Operator, "AR", "Attack rate", 0, 15, 15, "How fast the sound rises at the start of a note; larger is faster.", true, false},
    {P::Dr, G::Operator, "DR", "Decay rate", 0, 15, 2, "How fast the level falls from the peak to the sustain level.", true, false},
    {P::Sr, G::Operator, "SR", "Sustain rate", 0, 15, 0, "How fast the level keeps falling after the sustain level; 0 holds it.", true, false},
    {P::Sl, G::Operator, "SL", "Sustain level", 0, 15, 3, "Level at which the decay ends; larger is quieter.", true, false},
    {P::Rr, G::Operator, "RR", "Release rate", 0, 15, 7, "How fast the sound fades after the key is released.", true, false},
    {P::Tl, G::Operator, "TL", "Total level", 0, 63, 0, "Attenuation of the operator; 0 is the loudest, 63 silences it.", true, false},
    {P::Ksl, G::Operator, "KSL", "Level key scaling", 0, 3, 0, "How much quieter higher notes get: none, 3.0, 1.5 or 6.0 dB per octave.", true, false},
    {P::Ksr, G::Operator, "KSR", "Rate key scaling", 0, 1, 0, "Higher notes get a faster envelope.", true, false},
    {P::Ws, G::Operator, "WS", "Waveform", 0, 31, 0, "Wave shape of the operator; 15, 23 and 31 are the user waveforms of the file.", true, false},
    {P::Fb, G::Operator, "FB", "Feedback", 0, 7, 0, "Self modulation, from none to strong; acts on operator 1, and on operator 3 in algorithms 2 and 5.", true, false},
    {P::Evb, G::Operator, "EVB", "Vibrato", 0, 1, 0, "Switches vibrato on for the operator; it must be on for the modulation wheel to act.", true, false},
    {P::Dvb, G::Operator, "DVB", "Vibrato depth", 0, 3, 0, "Depth of the vibrato: 3.4, 6.7, 13.5 or 26.8 cent.", true, false},
    {P::Eam, G::Operator, "EAM", "Tremolo", 0, 1, 0, "Switches amplitude modulation on for the operator.", true, false},
    {P::Dam, G::Operator, "DAM", "Tremolo depth", 0, 3, 0, "Depth of the amplitude modulation: 1.3, 2.8, 5.8 or 11.8 dB.", true, false},
    {P::Xof, G::Operator, "XOF", "Ignore key-off", 0, 1, 0, "The note keeps sounding after the key is released.", true, false},
    {P::Sus, G::Operator, "SUS", "Sustain", 0, 1, 0, "While the damper pedal is held, the sound keeps falling at the sustain rate instead of the release rate.", true, false},
    {P::Egt, G::Operator, "EGT", "Sustained tone", 0, 1, 1, "Set: the tone holds while the key is down; clear: it dies away.", true, false},

    {P::WaveId, G::Wave, "WAVE", "Wave", 0, 127, 0, "Number of the wave: a built-in wave 0 to 6, or a wave the file carries.", true, false},
    {P::WaveRom, G::Wave, "RM", "Built-in wave", 0, 1, 1, "The wave is one of the chip's built-in waves instead of one the file carries.", true, false},
    {P::WaveFs, G::Wave, "Fs", "Sample rate", 1, 48000, 10000, "Sampling frequency in Hz at which the wave plays on key 60.", true, false},
    {P::WaveLoop, G::Wave, "LP", "Loop point", 0, 65535, 937, "Sample that playback goes back to after the end point; the same as the end point means no loop.", true, false},
    {P::WaveEnd, G::Wave, "EP", "End point", 0, 65535, 937, "Last sample of the wave that plays.", true, false},
    {P::WaveMode, G::Wave, "MODE", "Wave format", 0, 3, 0, "How the samples are stored: 0 4-bit ADPCM, 2 8-bit offset binary, 3 8-bit two's complement.", true, true},
    {P::WaveAddress, G::Wave, "ADR", "Wave address", 0, 65535, 0, "Address of the wave in the chip's memory; the driver fills it in and files have 0.", true, true},
    {P::WaveLfo, G::Wave, "LFO", "LFO speed", 0, 3, 0, "Speed of vibrato and tremolo: 1.8, 4.0, 5.9 or 7.0 Hz.", true, false},
    {P::WavePanpot, G::Wave, "PAN", "Pan", 0, 31, 16, "Position of the voice from left (0) to right (31), used when voice pan is on.", true, false},
    {P::WavePe, G::Wave, "PE", "Voice pan", 0, 1, 0, "Use the voice's own pan and ignore the channel's.", true, false},
    {P::WavePanLaw, G::Wave, "CTR", "Centre boost", 0, 1, 0, "Plays the voice about 3 dB louder at the centre (measured; Yamaha's driver calls the bit panoff).", true, true},
    {P::WaveAr, G::Wave, "AR", "Attack rate", 0, 15, 15, "How fast the sound rises at the start of a note; larger is faster.", true, false},
    {P::WaveDr, G::Wave, "DR", "Decay rate", 0, 15, 0, "How fast the level falls from the peak to the sustain level.", true, false},
    {P::WaveSr, G::Wave, "SR", "Sustain rate", 0, 15, 0, "How fast the level keeps falling after the sustain level; 0 holds it.", true, false},
    {P::WaveSl, G::Wave, "SL", "Sustain level", 0, 15, 0, "Level at which the decay ends; larger is quieter.", true, false},
    {P::WaveRr, G::Wave, "RR", "Release rate", 0, 15, 7, "How fast the sound fades after the key is released.", true, false},
    {P::WaveTl, G::Wave, "TL", "Total level", 0, 63, 0, "Attenuation of the voice; 0 is the loudest, 63 silences it.", true, false},
    {P::WaveEvb, G::Wave, "EVB", "Vibrato", 0, 1, 0, "Switches vibrato on; it must be on for the modulation wheel to act.", true, false},
    {P::WaveDvb, G::Wave, "DVB", "Vibrato depth", 0, 3, 0, "Depth of the vibrato: 3.4, 6.7, 13.5 or 26.8 cent.", true, false},
    {P::WaveEam, G::Wave, "EAM", "Tremolo", 0, 1, 0, "Switches amplitude modulation on.", true, false},
    {P::WaveDam, G::Wave, "DAM", "Tremolo depth", 0, 3, 0, "Depth of the amplitude modulation: 1.3, 2.8, 5.8 or 11.8 dB.", true, false},
    {P::WaveXof, G::Wave, "XOF", "Ignore key-off", 0, 1, 0, "The note keeps sounding after the key is released.", true, false},
    {P::WaveSus, G::Wave, "SUS", "Sustain", 0, 1, 0, "While the damper pedal is held, the sound keeps falling at the sustain rate instead of the release rate.", true, false},

    // The fixed frequency of an operator (MA-7; MA-5 AL). Read: the MA-7 middleware's FM register decoder and its
    // conversion of MA-5 AL voices (docs/spec/smaf-voices.md 3.2.5, 3.3).
    {P::FixOn, G::Operator, "FIX", "Fixed frequency", 0, 1, 0, "The operator ignores the note and sounds at its own fixed frequency.", true, false},
    {P::FixBlock, G::Operator, "BLK", "Fixed octave", 0, 7, 3, "Octave block of the fixed frequency.", true, false},
    {P::FixFnum, G::Operator, "FNUM", "Fixed frequency number", 0, 1023, 714, "Frequency number within the octave block; larger is higher.", true, false},

    // MA-7 switches that go with the blocks of the message
    {P::FmFilterOn, G::Common, "FLT", "Filter", 0, 1, 0, "Passes the voice through its resonant filter, which has its own envelope and LFO.", true, false},
    {P::WaveFilterOn, G::Wave, "FLT", "Filter", 0, 1, 0, "Passes the voice through its resonant filter, which has its own envelope and LFO.", true, false},
    {P::WavePitchEgOn, G::Wave, "PEG", "Pitch envelope", 0, 1, 0, "Bends the pitch of each note along its own envelope.", true, false},
    {P::WaveKsr, G::Wave, "KSR", "Rate key scaling", 0, 1, 0, "Higher notes get a faster envelope.", true, false},
    {P::WaveKsl, G::Wave, "KSL", "Level key scaling", 0, 3, 0, "How much quieter higher notes get.", true, false},

    // The filter: MA-7 filter block, MA-5 AL block (read: MA-7 middleware CLpf and FM/WT register decoders; MA-5:
    // the MA-7 middleware's AL conversion and M5_EmuSmw5.dll; measured on the emulators)
    {P::FilterResonance, G::Filter, "RES", "Resonance", 0, 31, 0, "Emphasis at the cutoff; larger is stronger.", true, false},
    {P::FilterFc0, G::Filter, "Fc0", "Cutoff at key-on", 0, 8191, 8184, "Filter cutoff when the note starts; 8184 is fully open, larger is brighter.", true, false},
    {P::FilterAr, G::Filter, "FAR", "Filter attack rate", 0, 31, 31, "How fast the cutoff moves from Fc0 to Fc1; larger is faster.", true, false},
    {P::FilterFc1, G::Filter, "Fc1", "Cutoff after attack", 0, 8191, 8184, "Cutoff at the end of the filter attack.", true, false},
    {P::FilterDr, G::Filter, "FDR", "Filter decay rate", 0, 31, 31, "How fast the cutoff moves from Fc1 to Fc2.", true, false},
    {P::FilterFc2, G::Filter, "Fc2", "Cutoff after decay", 0, 8191, 8184, "Cutoff at the end of the filter decay, held while the key is down.", true, false},
    {P::FilterSr, G::Filter, "FSR", "Filter sustain rate", 0, 31, 31, "How fast the cutoff moves from Fc2 towards Fc3 while the key is held.", true, false},
    {P::FilterFc3, G::Filter, "Fc3", "Cutoff at key-off", 0, 8191, 8184, "Cutoff when the key is released.", true, false},
    {P::FilterRr, G::Filter, "FRR", "Filter release rate", 0, 31, 31, "How fast the cutoff moves from Fc3 to Fc4 after the key is released.", true, false},
    {P::FilterFc4, G::Filter, "Fc4", "Cutoff at release end", 0, 8191, 8184, "Cutoff at the end of the release.", true, false},
    {P::FilterLfoDepth, G::Filter, "LDEP", "Filter LFO depth", 0, 7, 0, "How far the LFO moves the cutoff; 0 switches the filter LFO off.", true, false},
    {P::FilterLfoFreq, G::Filter, "LFRQ", "Filter LFO speed", 0, 7, 0, "Speed of the filter LFO; larger is faster (assumed direction).", false, false},
    {P::FilterLfoMode, G::Filter, "LMOD", "Random LFO", 0, 1, 0, "The filter LFO jumps to random values (sample and hold) instead of moving smoothly.", true, false},
    {P::FilterLfoReset, G::Filter, "LRST", "LFO restart", 0, 1, 0, "The filter LFO starts again with every note.", true, false},
    {P::FilterXof, G::Filter, "FXOF", "Filter ignores key-off", 0, 1, 0, "Bit 7 of the FAR byte; by analogy with the voice envelope, the filter envelope does not go to its release at key-off (assumed).", false, true},
    {P::FilterSus, G::Filter, "FSUS", "Filter sustain", 0, 1, 0, "Bit 7 of the FDR byte; by analogy with the voice envelope, a sustain switch (assumed).", false, true},
    {P::FilterKeyFollow, G::Filter, "KF", "Key follow", 0, 1, 0, "The cutoff rises with higher notes.", true, false},
    {P::FilterKeyFollow2, G::Filter, "KF2", "Key follow (release)", 0, 1, 0, "Bit 7 of the FRR byte; Yamaha's conversion of MA-5 voices sets it together with key follow.", false, true},

    // The pitch envelope of MA-7 wave voices (read: MA-7 middleware wave register decoder; names from the MA-7 UM)
    {P::PitchAr, G::PitchEg, "PAR", "Pitch attack rate", 0, 31, 31, "How fast the pitch moves from the first level to the second; larger is faster.", true, false},
    {P::PitchDr, G::PitchEg, "PDR", "Pitch decay rate", 0, 31, 31, "How fast the pitch moves on to the third level.", true, false},
    {P::PitchSr, G::PitchEg, "PSR", "Pitch sustain rate", 0, 31, 31, "How fast the pitch moves while the key is held.", true, false},
    {P::PitchRr, G::PitchEg, "PRR", "Pitch release rate", 0, 31, 31, "How fast the pitch moves after the key is released.", true, false},
    {P::PitchXof, G::PitchEg, "PXOF", "Pitch ignores key-off", 0, 1, 0, "Bit 7 of the PAR byte (meaning assumed by analogy with the filter block).", false, true},
    {P::PitchSus, G::PitchEg, "PSUS", "Pitch sustain", 0, 1, 0, "Bit 7 of the PDR byte (meaning assumed).", false, true},
    {P::PitchLevel0, G::PitchEg, "PEG0", "Pitch level 0", 0, 255, 0, "First level of the pitch envelope, as stored (its scale is not established).", false, false},
    {P::PitchLevel1, G::PitchEg, "PEG1", "Pitch level 1", 0, 255, 0, "Second level of the pitch envelope, as stored.", false, false},
    {P::PitchLevel2, G::PitchEg, "PEG2", "Pitch level 2", 0, 255, 0, "Third level of the pitch envelope, as stored.", false, false},
    {P::PitchLevel3, G::PitchEg, "PEG3", "Pitch level 3", 0, 255, 0, "Fourth level of the pitch envelope, as stored.", false, false},
    {P::PitchLevel4, G::PitchEg, "PEG4", "Pitch level 4", 0, 255, 0, "Fifth level of the pitch envelope, as stored.", false, false},

    // The MA-5 AL block's own fields
    {P::AlSource, G::Al, "SRC", "Source", 0, 3, 2, "2 in every AL voice over FM, 3 in every AL voice over a wave; other values change the sound strongly (measured).", false, false},
    {P::AlNoise, G::Al, "NOISE", "Noise", 0, 1, 0, "The wave voice sounds as noise (name assumed after the editor's Noise source; ignored for FM, measured).", false, false},
};

const VoiceParamInfo* baseParam(VoiceParam id) {
    for (const VoiceParamInfo& p : kParams)
        if (p.id == id) return &p;
    return nullptr;
}

// The AL block of a new AL voice: the most frequent block of Yamaha's VLA-MA5 library (19 voices), 10 14 28 5C 3F 78
// 30 6F 39 6A 02 38 1F 1D 1B 1C 50 1D 4A 1D 4A 1D 4A 1D 4A 00 00, decoded.
AlData defaultAl() {
    AlData a;
    a.source = 2;
    a.filter.resonance = 20;
    const std::uint16_t fc[5] = {5212, 8184, 6255, 7402, 312};
    for (int i = 0; i < 5; i++) a.filter.fc[i] = fc[i];
    a.filter.attackRate = 31;
    a.filter.decayRate = 29;
    a.filter.sustainRate = 27;
    a.filter.releaseRate = 28;
    a.filter.lfoDepth = 5;
    return a;
}

void add(std::vector<VoiceParamInfo>* out, VoiceParam id) {
    const VoiceParamInfo* p = baseParam(id);
    if (p != nullptr) out->push_back(*p);
}

VoiceParamInfo& last(std::vector<VoiceParamInfo>* out) { return out->back(); }

void addMa12Place(std::vector<VoiceParamInfo>* out, Chip chip) {
    add(out, P::BankMsb);
    last(out).key = "BANK";
    last(out).name = "Bank";
    last(out).minimum = 0;
    last(out).maximum = 255;
    last(out).defaultValue = 0;
    last(out).meaning = chip == Chip::MA2 ? "Bank the channel selects; bit 7 marks a drum voice." : "Bank the channel selects.";
    add(out, P::Program);
    if (chip == Chip::MA2) last(out).meaning = "Program change number that selects the voice; for a drum voice, the key it plays on.";
    else last(out).meaning = "Program change number that selects the voice.";
    add(out, P::Slot);
    if (chip == Chip::MA1) last(out).maximum = 7;
}

void addMa35Place(std::vector<VoiceParamInfo>* out) {
    add(out, P::BankMsb);
    add(out, P::BankLsb);
    add(out, P::Program);
    add(out, P::Key);
}

void addFmMa35(std::vector<VoiceParamInfo>* out) {
    for (VoiceParam id : {P::Alg, P::Lfo, P::Bo, P::Panpot, P::Pe, P::PanLaw, P::DrumKey, P::StoredOperators}) add(out, id);
    for (VoiceParam id : {P::Multi, P::Dt, P::Ar, P::Dr, P::Sr, P::Sl, P::Rr, P::Tl, P::Ksl, P::Ksr, P::Ws, P::Fb, P::Evb, P::Dvb, P::Eam, P::Dam, P::Xof, P::Sus})
        add(out, id);
}

// The wave voice of MA-3 and MA-5 (the MA-7 one adds its switches and fields in voiceParams).
void addWave(std::vector<VoiceParamInfo>* out) {
    for (const VoiceParamInfo& p : kParams)
        if (p.group == G::Wave && p.id != P::WaveFilterOn && p.id != P::WavePitchEgOn && p.id != P::WaveKsr && p.id != P::WaveKsl)
            out->push_back(p);
}

void addGroup(std::vector<VoiceParamInfo>* out, ParamGroup group) {
    for (const VoiceParamInfo& p : kParams)
        if (p.group == group) out->push_back(p);
}

// The MA-5 AL block: its own fields, the filter (as group Al, where the editor shows it), the fixed frequencies of
// an FM voice's operators.
void addAl(std::vector<VoiceParamInfo>* out, bool fm) {
    add(out, P::AlSource);
    if (!fm) {
        add(out, P::AlNoise);
        last(out).defaultValue = 0;
    }
    for (const VoiceParamInfo& p : kParams) {
        if (p.group != G::Filter || p.id == P::FilterXof || p.id == P::FilterSus || p.id == P::FilterKeyFollow2) continue;
        out->push_back(p);
        last(out).group = G::Al;
        if (p.id == P::FilterLfoMode) {
            last(out).established = false;
            last(out).meaning = "Byte 16 bit 3; Yamaha's MA-7 conversion makes it the random LFO switch (name assumed).";
        } else if (p.id == P::FilterLfoReset) {
            last(out).established = false;
            last(out).meaning = "Byte 25 bit 6; Yamaha's MA-7 conversion makes it the LFO restart switch (name assumed).";
        } else if (p.id == P::FilterLfoDepth) {
            last(out).established = false;
        }
    }
    if (fm)
        for (VoiceParam id : {P::FixOn, P::FixBlock, P::FixFnum}) add(out, id);
}

// MA-7: 5-bit rates, a 4-bit DT, every operator with a fixed frequency.
void adaptMa7(std::vector<VoiceParamInfo>* out) {
    for (VoiceParamInfo& p : *out) {
        switch (p.id) {
            case P::Ar: case P::Dr: case P::Sr: case P::Rr:
            case P::WaveAr: case P::WaveDr: case P::WaveSr: case P::WaveRr:
                p.maximum = 31;
                p.defaultValue = p.defaultValue * 2 + (p.defaultValue == 15 ? 1 : 0);
                break;
            case P::Dt:
                p.maximum = 15;
                p.meaning = "Small pitch offset; MA-7 stores 4 bits (what 8 to 15 do is not established).";
                break;
            case P::BankMsb:
                break;
            case P::Pe:
            case P::WavePe:
                p.hidden = true;
                p.meaning = "The voice's pan switch; on MA-7 the voice pan acts without it (measured).";
                break;
            case P::WaveId:
                p.meaning = "Number of the wave: a built-in wave 0 to 28, or a wave the file carries.";
                break;
            case P::WaveLoop:
            case P::WaveEnd:
                p.maximum = 32767;
                break;
            default: break;
        }
    }
}

void addMa7Place(std::vector<VoiceParamInfo>* out) {
    addMa35Place(out);
    last(out).name = "Key or zone low";
    last(out).maximum = 255;
    last(out).meaning = "Drum key, or with bit 7 set the lowest key of a multi-bank zone.";
    add(out, P::ZoneHigh);
}

}  // namespace

std::vector<VoiceParamInfo> voiceParams(Chip chip, VoiceKind kind) {
    std::vector<VoiceParamInfo> out;
    if (kind == VoiceKind::Raw) {
        if (chip == Chip::MA1 || chip == Chip::MA2) {
            addMa12Place(&out, chip);
        } else if (chip == Chip::MA7) {
            addMa7Place(&out);
            out[0].minimum = 0;
            out[0].maximum = 127;
        } else {
            addMa35Place(&out);
        }
        add(&out, P::RawType);
        return out;
    }
    switch (chip) {
        case Chip::Midi: return out;
        case Chip::MA1:
            if (kind != VoiceKind::Fm) return out;
            addMa12Place(&out, chip);
            add(&out, P::Bo);
            for (VoiceParam id : {P::Multi, P::Ar, P::Dr, P::Sl, P::Rr, P::Tl, P::Ws, P::Fb, P::Evb, P::Sus, P::Egt}) add(&out, id);
            for (VoiceParamInfo& p : out) {
                if (p.id == P::Multi) {
                    p.key = "ML";
                    p.maximum = 7;
                    p.meaning = "Frequency of the operator against the note.";
                } else if (p.id == P::Ws) {
                    p.key = "WAV";
                    p.maximum = 1;
                    p.meaning = "Wave shape of the operator, one of two.";
                } else if (p.id == P::Fb) {
                    p.key = "FL";
                    p.meaning = "Self modulation, from none to strong; the chip uses it on operator 1 only.";
                } else if (p.id == P::Evb) {
                    p.key = "VIB";
                    p.meaning = "Switches vibrato on for the operator.";
                } else if (p.id == P::Sus) {
                    p.meaning = "Changes the release when the note ends.";
                }
            }
            return out;
        case Chip::MA2:
            if (kind != VoiceKind::Fm) return out;
            addMa12Place(&out, chip);
            for (VoiceParam id : {P::Alg, P::Lfo, P::Fb, P::Bo, P::DrumKey, P::StoredOperators}) add(&out, id);
            for (VoiceParam id : {P::Multi, P::Ar, P::Dr, P::Sl, P::Rr, P::Tl, P::Ksl, P::Ksr, P::Ws, P::Evb, P::Dvb, P::Eam, P::Dam, P::Sus, P::Egt}) add(&out, id);
            for (VoiceParamInfo& p : out) {
                if (p.id == P::Fb) {
                    p.group = G::Common;
                    p.meaning = "Self modulation of operator 1, from none to strong.";
                } else if (p.id == P::DrumKey) {
                    p.meaning = "Key a drum voice sounds at; 0 = the key it is played on. The notes of the file carry it.";
                } else if (p.id == P::Lfo) {
                    p.meaning = "Speed of vibrato and tremolo: 1.9, 4.2, 6.1 or 7.2 Hz.";
                } else if (p.id == P::Alg) {
                    p.meaning = "How the operators are connected; 0 and 1 use two operators, the others four (Yamaha's library uses 0, 1, 4, 5, 6 and 7).";
                } else if (p.id == P::Ws) {
                    p.maximum = 7;
                    p.meaning = "Wave shape of the operator.";
                } else if (p.id == P::Evb) {
                    p.key = "VIB";
                } else if (p.id == P::Eam) {
                    p.key = "AM";
                } else if (p.id == P::Sus) {
                    p.meaning = "When the note ends, the sound is released at rate 4.";
                }
            }
            return out;
        case Chip::MA3:
        case Chip::MA5:
            addMa35Place(&out);
            if (kind == VoiceKind::Fm) {
                addFmMa35(&out);
            } else if (kind == VoiceKind::Wave) {
                addWave(&out);
            } else if (chip == Chip::MA5 && kind == VoiceKind::AlFm) {
                addAl(&out, true);
                addFmMa35(&out);
            } else if (chip == Chip::MA5 && kind == VoiceKind::AlWave) {
                addAl(&out, false);
                for (VoiceParamInfo& p : out)
                    if (p.id == P::AlSource) p.defaultValue = 3;  // 3 in every AL voice over a wave
                addWave(&out);
                for (VoiceParamInfo& p : out)
                    if (p.id == P::WaveFs) {
                        // measured: 0 in the noise voices of VLA-MA5 (Seashore, RevCymbl, NoizGun ...)
                        p.minimum = 0;
                        p.meaning = "Sampling frequency in Hz at which the wave plays on key 60; the library's noise voices have 0.";
                    }
            } else {
                out.clear();
            }
            return out;
        case Chip::MA7:
            // read: the MA-7 middleware's decoder of message 21 (docs/spec/smaf-voices.md 3.3)
            addMa7Place(&out);
            if (kind == VoiceKind::Fm) {
                addFmMa35(&out);
                for (VoiceParam id : {P::FixOn, P::FixBlock, P::FixFnum}) add(&out, id);
                add(&out, P::FmFilterOn);
                addGroup(&out, G::Filter);
            } else if (kind == VoiceKind::Wave) {
                for (const VoiceParamInfo& p : kParams)
                    if (p.group == G::Wave && p.id != P::WavePanLaw && p.id != P::WavePe) out.push_back(p);
                addGroup(&out, G::Filter);
                addGroup(&out, G::PitchEg);
            } else {
                out.clear();
                return out;
            }
            adaptMa7(&out);
            return out;
    }
    return out;
}

bool findVoiceParam(Chip chip, VoiceKind kind, VoiceParam id, VoiceParamInfo* out) {
    for (const VoiceParamInfo& p : voiceParams(chip, kind))
        if (p.id == id) {
            if (out != nullptr) *out = p;
            return true;
        }
    return false;
}

// --- reading and writing one parameter --------------------------------------------------------------------------

namespace {

bool isAl(const Voice& v) { return v.kind == VoiceKind::AlFm || v.kind == VoiceKind::AlWave; }

// The filter a parameter of the filter group works on: the AL block's for MA-5 AL voices, the voice's otherwise.
const FilterData& filterOf(const Voice& v) { return isAl(v) ? v.al.filter : v.filter; }
FilterData& filterOf(Voice* v) { return isAl(*v) ? v->al.filter : v->filter; }
const FmFix& fixOf(const Voice& v, int op) { return isAl(v) ? v.al.fix[op] : v.fm.op[op].fix; }
FmFix& fixOf(Voice* v, int op) { return isAl(*v) ? v->al.fix[op] : v->fm.op[op].fix; }

}  // namespace

int voiceParam(const Voice& v, VoiceParam id, int op) {
    if (op < 0) op = 0;
    if (op > 3) op = 3;
    if (id == P::Fb && v.chip == Chip::MA2) op = 0;
    const FmOperator& o = v.fm.op[op];
    const WaveData& w = v.wave;
    switch (id) {
        case P::BankMsb: return v.place.bankMsb;
        case P::BankLsb: return v.place.bankLsb;
        case P::Program: return v.place.program;
        case P::Key: return v.place.key;
        case P::Slot: return v.slot;
        case P::ZoneHigh: return v.zoneHigh;
        case P::RawType: return v.rawType;
        case P::Lfo: return v.fm.lfo;
        case P::Alg: return v.fm.alg;
        case P::Bo: return v.fm.bo;
        case P::Panpot: return v.fm.panpot;
        case P::Pe: return v.fm.pe;
        case P::PanLaw: return v.fm.panLaw;
        case P::DrumKey: return v.fm.drumKey;
        case P::StoredOperators: return v.fm.storedOperators;
        case P::Multi: return o.multi;
        case P::Dt: return o.dt;
        case P::Ar: return o.ar;
        case P::Dr: return o.dr;
        case P::Sr: return o.sr;
        case P::Rr: return o.rr;
        case P::Sl: return o.sl;
        case P::Tl: return o.tl;
        case P::Ksl: return o.ksl;
        case P::Dam: return o.dam;
        case P::Eam: return o.eam;
        case P::Dvb: return o.dvb;
        case P::Evb: return o.evb;
        case P::Fb: return o.fb;
        case P::Ws: return o.ws;
        case P::Xof: return o.xof;
        case P::Sus: return o.sus;
        case P::Ksr: return o.ksr;
        case P::Egt: return o.egt;
        case P::WaveFs: return w.fs;
        case P::WavePanpot: return w.panpot;
        case P::WavePe: return w.pe;
        case P::WavePanLaw: return w.panLaw;
        case P::WaveLfo: return w.lfo;
        case P::WaveMode: return w.mode;
        case P::WaveAr: return w.ar;
        case P::WaveDr: return w.dr;
        case P::WaveSr: return w.sr;
        case P::WaveRr: return w.rr;
        case P::WaveSl: return w.sl;
        case P::WaveTl: return w.tl;
        case P::WaveDam: return w.dam;
        case P::WaveEam: return w.eam;
        case P::WaveDvb: return w.dvb;
        case P::WaveEvb: return w.evb;
        case P::WaveXof: return w.xof;
        case P::WaveSus: return w.sus;
        case P::WaveAddress: return w.address;
        case P::WaveLoop: return w.loop;
        case P::WaveEnd: return w.end;
        case P::WaveRom: return w.rom;
        case P::WaveId: return w.waveId;
        case P::FixOn: return fixOf(v, op).on;
        case P::FixBlock: return fixOf(v, op).block;
        case P::FixFnum: return fixOf(v, op).fnum;
        case P::FmFilterOn: return v.hasFilter;
        case P::WaveFilterOn: return v.hasFilter;
        case P::WavePitchEgOn: return v.hasPitchEg;
        case P::WaveKsr: return w.ksr;
        case P::WaveKsl: return w.ksl;
        case P::FilterResonance: return filterOf(v).resonance;
        case P::FilterFc0: return filterOf(v).fc[0];
        case P::FilterFc1: return filterOf(v).fc[1];
        case P::FilterFc2: return filterOf(v).fc[2];
        case P::FilterFc3: return filterOf(v).fc[3];
        case P::FilterFc4: return filterOf(v).fc[4];
        case P::FilterAr: return filterOf(v).attackRate;
        case P::FilterDr: return filterOf(v).decayRate;
        case P::FilterSr: return filterOf(v).sustainRate;
        case P::FilterRr: return filterOf(v).releaseRate;
        case P::FilterLfoDepth: return filterOf(v).lfoDepth;
        case P::FilterLfoFreq: return filterOf(v).lfoFreq;
        case P::FilterLfoMode: return filterOf(v).lfoMode;
        case P::FilterLfoReset: return filterOf(v).lfoReset;
        case P::FilterXof: return filterOf(v).xof;
        case P::FilterSus: return filterOf(v).sus;
        case P::FilterKeyFollow: return filterOf(v).keyFollow;
        case P::FilterKeyFollow2: return filterOf(v).keyFollow2;
        case P::PitchAr: return v.pitchEg.par;
        case P::PitchDr: return v.pitchEg.pdr;
        case P::PitchSr: return v.pitchEg.psr;
        case P::PitchRr: return v.pitchEg.prr;
        case P::PitchXof: return v.pitchEg.xof;
        case P::PitchSus: return v.pitchEg.sus;
        case P::PitchLevel0: return v.pitchEg.level[0];
        case P::PitchLevel1: return v.pitchEg.level[1];
        case P::PitchLevel2: return v.pitchEg.level[2];
        case P::PitchLevel3: return v.pitchEg.level[3];
        case P::PitchLevel4: return v.pitchEg.level[4];
        case P::AlSource: return v.al.source;
        case P::AlNoise: return v.al.noise;
        case P::Count: break;
    }
    return 0;
}

namespace {

// Writes a parameter without looking at ranges; value is already clamped.
void storeParam(Voice* v, VoiceParam id, int value, int op) {
    const std::uint8_t b = (std::uint8_t)value;
    const bool f = value != 0;
    FmOperator& o = v->fm.op[op];
    WaveData& w = v->wave;
    switch (id) {
        case P::BankMsb: v->place.bankMsb = b; break;
        case P::BankLsb: v->place.bankLsb = b; break;
        case P::Program: v->place.program = b; break;
        case P::Key: v->place.key = b; break;
        case P::Slot: v->slot = b; break;
        case P::ZoneHigh: v->zoneHigh = b; break;
        case P::RawType: v->rawType = b; break;
        case P::Lfo: v->fm.lfo = b; break;
        case P::Alg: v->fm.alg = b; break;
        case P::Bo: v->fm.bo = b; break;
        case P::Panpot: v->fm.panpot = b; break;
        case P::Pe: v->fm.pe = f; break;
        case P::PanLaw: v->fm.panLaw = f; break;
        case P::DrumKey: v->fm.drumKey = b; break;
        case P::StoredOperators: v->fm.storedOperators = b; break;
        case P::Multi: o.multi = b; break;
        case P::Dt: o.dt = b; break;
        case P::Ar: o.ar = b; break;
        case P::Dr: o.dr = b; break;
        case P::Sr: o.sr = b; break;
        case P::Rr: o.rr = b; break;
        case P::Sl: o.sl = b; break;
        case P::Tl: o.tl = b; break;
        case P::Ksl: o.ksl = b; break;
        case P::Dam: o.dam = b; break;
        case P::Eam: o.eam = f; break;
        case P::Dvb: o.dvb = b; break;
        case P::Evb: o.evb = f; break;
        case P::Fb: o.fb = b; break;
        case P::Ws: o.ws = b; break;
        case P::Xof: o.xof = f; break;
        case P::Sus: o.sus = f; break;
        case P::Ksr: o.ksr = f; break;
        case P::Egt: o.egt = f; break;
        case P::WaveFs: w.fs = (std::uint16_t)value; break;
        case P::WavePanpot: w.panpot = b; break;
        case P::WavePe: w.pe = f; break;
        case P::WavePanLaw: w.panLaw = f; break;
        case P::WaveLfo: w.lfo = b; break;
        case P::WaveMode: w.mode = b; break;
        case P::WaveAr: w.ar = b; break;
        case P::WaveDr: w.dr = b; break;
        case P::WaveSr: w.sr = b; break;
        case P::WaveRr: w.rr = b; break;
        case P::WaveSl: w.sl = b; break;
        case P::WaveTl: w.tl = b; break;
        case P::WaveDam: w.dam = b; break;
        case P::WaveEam: w.eam = f; break;
        case P::WaveDvb: w.dvb = b; break;
        case P::WaveEvb: w.evb = f; break;
        case P::WaveXof: w.xof = f; break;
        case P::WaveSus: w.sus = f; break;
        case P::WaveAddress: w.address = (std::uint16_t)value; break;
        case P::WaveLoop: w.loop = (std::uint16_t)value; break;
        case P::WaveEnd: w.end = (std::uint16_t)value; break;
        case P::WaveRom: w.rom = f; break;
        case P::WaveId: w.waveId = b; break;
        case P::FixOn: fixOf(v, op).on = f; break;
        case P::FixBlock: fixOf(v, op).block = b; break;
        case P::FixFnum: fixOf(v, op).fnum = (std::uint16_t)value; break;
        // the switch and the block go together: the type of the message says whether the block is there
        case P::FmFilterOn: v->hasFilter = v->fm.filterOn = f; break;
        case P::WaveFilterOn: v->hasFilter = v->wave.filterOn = f; break;
        case P::WavePitchEgOn: v->hasPitchEg = v->wave.pitchEgOn = f; break;
        case P::WaveKsr: w.ksr = f; break;
        case P::WaveKsl: w.ksl = b; break;
        case P::FilterResonance: filterOf(v).resonance = b; break;
        case P::FilterFc0: filterOf(v).fc[0] = (std::uint16_t)value; break;
        case P::FilterFc1: filterOf(v).fc[1] = (std::uint16_t)value; break;
        case P::FilterFc2: filterOf(v).fc[2] = (std::uint16_t)value; break;
        case P::FilterFc3: filterOf(v).fc[3] = (std::uint16_t)value; break;
        case P::FilterFc4: filterOf(v).fc[4] = (std::uint16_t)value; break;
        case P::FilterAr: filterOf(v).attackRate = b; break;
        case P::FilterDr: filterOf(v).decayRate = b; break;
        case P::FilterSr: filterOf(v).sustainRate = b; break;
        case P::FilterRr: filterOf(v).releaseRate = b; break;
        case P::FilterLfoDepth: filterOf(v).lfoDepth = b; break;
        case P::FilterLfoFreq: filterOf(v).lfoFreq = b; break;
        case P::FilterLfoMode: filterOf(v).lfoMode = f; break;
        case P::FilterLfoReset: filterOf(v).lfoReset = f; break;
        case P::FilterXof: filterOf(v).xof = f; break;
        case P::FilterSus: filterOf(v).sus = f; break;
        case P::FilterKeyFollow: filterOf(v).keyFollow = f; break;
        case P::FilterKeyFollow2: filterOf(v).keyFollow2 = f; break;
        case P::PitchAr: v->pitchEg.par = b; break;
        case P::PitchDr: v->pitchEg.pdr = b; break;
        case P::PitchSr: v->pitchEg.psr = b; break;
        case P::PitchRr: v->pitchEg.prr = b; break;
        case P::PitchXof: v->pitchEg.xof = f; break;
        case P::PitchSus: v->pitchEg.sus = f; break;
        case P::PitchLevel0: v->pitchEg.level[0] = b; break;
        case P::PitchLevel1: v->pitchEg.level[1] = b; break;
        case P::PitchLevel2: v->pitchEg.level[2] = b; break;
        case P::PitchLevel3: v->pitchEg.level[3] = b; break;
        case P::PitchLevel4: v->pitchEg.level[4] = b; break;
        case P::AlSource: v->al.source = b; break;
        case P::AlNoise: v->al.noise = f; break;
        case P::Count: break;
    }
}

}  // namespace

bool setVoiceParam(Voice* v, VoiceParam id, int value, int op) {
    VoiceParamInfo info;
    if (v == nullptr || !findVoiceParam(v->chip, v->kind, id, &info)) return false;
    if (info.group != G::Operator) op = 0;
    if (op < 0 || op > 3) return false;
    if (value < info.minimum) value = info.minimum;
    if (value > info.maximum) value = info.maximum;
    if (id == P::StoredOperators) value = value <= 2 ? 2 : 4;  // the data holds two or four, never three
    storeParam(v, id, value, op);
    return true;
}

// --- comparing --------------------------------------------------------------------------------------------------

namespace {

// How many bytes of FmData::reserved the chip's layout has.
int commonReservedCount(Chip chip) {
    switch (chip) {
        case Chip::MA1: return 1;
        case Chip::MA2: return 2;
        default: return 3;
    }
}

int storedOps(const Voice& v) {
    if (v.chip == Chip::MA1) return 2;
    int n = v.fm.storedOperators;
    if (n < 0) n = 0;
    if (n > 4) n = 4;
    return n;
}

}  // namespace

namespace {

bool sameFix(const FmFix* a, const FmFix* b, int n) {
    for (int i = 0; i < n; i++)
        if (a[i] != b[i]) return false;
    return true;
}

}  // namespace

bool sameParameters(const Voice& a, const Voice& b) {
    if (a.chip != b.chip || a.kind != b.kind) return false;
    const std::vector<VoiceParamInfo> params = voiceParams(a.chip, a.kind);
    const bool fm = a.kind == VoiceKind::Fm || a.kind == VoiceKind::AlFm;
    const int ops = fm ? (storedOps(a) > storedOps(b) ? storedOps(a) : storedOps(b)) : 0;
    const bool ma7 = a.chip == Chip::MA7;
    if (ma7 && (a.hasFilter != b.hasFilter || a.hasPitchEg != b.hasPitchEg)) return false;
    for (const VoiceParamInfo& p : params) {
        // the blocks of an MA-7 voice count only when the voice has them
        if (p.group == G::Filter && !a.hasFilter) continue;
        if (p.group == G::PitchEg && !a.hasPitchEg) continue;
        if (p.group == G::Operator) {
            for (int k = 0; k < ops; k++)
                if (voiceParam(a, p.id, k) != voiceParam(b, p.id, k)) return false;
        } else if (voiceParam(a, p.id) != voiceParam(b, p.id)) {
            return false;
        }
    }
    if (fm) {
        const int n = commonReservedCount(a.chip);
        for (int i = 0; i < n; i++)
            if (a.fm.reserved[i] != b.fm.reserved[i]) return false;
        if (a.chip == Chip::MA3 || a.chip == Chip::MA5 || ma7)
            for (int k = 0; k < ops; k++)
                if (std::memcmp(a.fm.op[k].reserved, b.fm.op[k].reserved, sizeof a.fm.op[k].reserved) != 0) return false;
        if (ma7 && a.fm.filterOn != b.fm.filterOn) return false;
    }
    if (a.kind == VoiceKind::Wave || a.kind == VoiceKind::AlWave) {
        if (std::memcmp(a.wave.reserved, b.wave.reserved, sizeof a.wave.reserved) != 0) return false;
        if (ma7 && (a.wave.filterOn != b.wave.filterOn || a.wave.pitchEgOn != b.wave.pitchEgOn)) return false;
    }
    if (ma7 && a.hasFilter && std::memcmp(a.filter.reserved, b.filter.reserved, sizeof a.filter.reserved) != 0) return false;
    if (ma7 && a.hasPitchEg && std::memcmp(a.pitchEg.reserved, b.pitchEg.reserved, sizeof a.pitchEg.reserved) != 0) return false;
    if (a.kind == VoiceKind::AlFm || a.kind == VoiceKind::AlWave) {
        // the fixed frequencies are stored for an AL voice over a wave too, without a parameter
        if (!sameFix(a.al.fix, b.al.fix, 4)) return false;
        if (a.al.noise != b.al.noise) return false;
        if (std::memcmp(a.al.reserved, b.al.reserved, sizeof a.al.reserved) != 0) return false;
    }
    if (a.kind == VoiceKind::Raw || a.chip == Chip::MA1)
        if (a.extra != b.extra) return false;
    if (a.kind == VoiceKind::Raw && a.rawPacked != b.rawPacked) return false;
    return true;
}

bool Voice::operator==(const Voice& o) const {
    return name == o.name && sameParameters(*this, o);
}

// --- new voices -------------------------------------------------------------------------------------------------

namespace {

void applyDefaults(Voice* v) {
    for (const VoiceParamInfo& p : voiceParams(v->chip, v->kind)) {
        if (p.group == G::Operator)
            for (int k = 0; k < 4; k++) storeParam(v, p.id, p.defaultValue, k);
        else
            storeParam(v, p.id, p.defaultValue, 0);
    }
}

// A modulator: quieter, a little feedback on operator 1, decaying brightness.
void makeModulator(FmOperator* o, bool first) {
    o->tl = 26;
    o->dr = 4;
    o->sl = 6;
    o->fb = first ? 3 : 0;
}

}  // namespace

Voice makeVoice(Chip chip, VoiceKind kind, int operators) {
    Voice v;
    v.chip = chip;
    v.kind = kind;
    if (chip == Chip::MA1) v.extra = {0x00, 0x00, 0x22, 0x44};  // the most common MA-1 tail in the corpus
    applyDefaults(&v);
    if (kind == VoiceKind::AlFm || kind == VoiceKind::AlWave) {
        v.al = defaultAl();
        if (kind == VoiceKind::AlWave) v.al.source = 3;
    }
    if (chip == Chip::MA1 || chip == Chip::MA2) {
        v.place.bankMsb = 0;
        v.place.bankLsb = 0;
    }
    if (kind == VoiceKind::Fm || kind == VoiceKind::AlFm) {
        const bool four = operators == 4 && chip != Chip::MA1;
        // two operators: 1 modulates 2; four: two such pairs mixed (algorithm 5)
        v.fm.alg = four ? 5 : 0;
        v.fm.storedOperators = four ? 4 : 2;
        makeModulator(&v.fm.op[0], true);
        if (four) {
            makeModulator(&v.fm.op[2], false);
            v.fm.op[2].multi = 2;
        }
        if (chip == Chip::MA2) {
            for (int k = 1; k < 4; k++) v.fm.op[k].fb = 0;
        }
        if (chip == Chip::MA7) {
            // the modulators' decay in MA-7's 5-bit scale
            v.fm.op[0].dr = 8;
            if (four) v.fm.op[2].dr = 8;
        }
    }
    return v;
}

Voice makeDrumVoice(Chip chip, VoiceKind kind, int key, int operators) {
    Voice v = makeVoice(chip, kind, operators);
    const std::uint8_t k = (std::uint8_t)(key < 0 ? 0 : key > 127 ? 127 : key);
    if (chip == Chip::MA1 || chip == Chip::MA2) {
        // MA-2 drum voices have bit 7 of the bank set and the key as program (measured on the corpus); MA-1 has no
        // documented drum voices, the key goes into the program the same way.
        if (chip == Chip::MA2) v.place.bankMsb = 0x80;
        v.place.program = k;
    } else {
        v.place.bankMsb = 0x7D;
        v.place.bankLsb = 0;
        v.place.program = 0;
        v.place.key = k;
        v.fm.drumKey = k;
    }
    return v;
}

// --- clamping ---------------------------------------------------------------------------------------------------

namespace {

// MA-7 rates have one bit more below the four the other chips have (read: the MA-7 middleware keeps the upper four
// bits where MA-5 has them and adds the lowest one in another byte), so a rate moves by a factor of two.
void scaleRates(Voice* v, bool toMa7) {
    // 15, the fastest of four bits, becomes 31, the fastest of five
    auto scale = [toMa7](std::uint8_t r) { return (std::uint8_t)(toMa7 ? r * 2 + (r >= 15 ? 1 : 0) : r / 2); };
    for (FmOperator& o : v->fm.op) {
        o.ar = scale(o.ar);
        o.dr = scale(o.dr);
        o.sr = scale(o.sr);
        o.rr = scale(o.rr);
    }
    v->wave.ar = scale(v->wave.ar);
    v->wave.dr = scale(v->wave.dr);
    v->wave.sr = scale(v->wave.sr);
    v->wave.rr = scale(v->wave.rr);
}

}  // namespace

bool clampVoice(Voice* v, Chip chip) {
    if (v == nullptr) return false;
    const bool wave = v->kind == VoiceKind::Wave || v->kind == VoiceKind::AlWave;
    if (v->kind == VoiceKind::Raw) return chip == v->chip;
    if (wave && (chip == Chip::MA1 || chip == Chip::MA2)) return false;

    // MA-3 and MA-5 share their layouts; any other move gives the reserved bits another meaning
    const Chip from = v->chip;
    const bool sameLayout = chip == from || ((chip == Chip::MA3 || chip == Chip::MA5) && (from == Chip::MA3 || from == Chip::MA5));
    if (!sameLayout) {
        std::memset(v->fm.reserved, 0, sizeof v->fm.reserved);
        for (FmOperator& o : v->fm.op) std::memset(o.reserved, 0, sizeof o.reserved);
        std::memset(v->wave.reserved, 0, sizeof v->wave.reserved);
        std::memset(v->filter.reserved, 0, sizeof v->filter.reserved);
        std::memset(v->pitchEg.reserved, 0, sizeof v->pitchEg.reserved);
        v->extra.clear();
        if (chip == Chip::MA1) v->extra = {0x00, 0x00, 0x22, 0x44};
    }
    if ((chip == Chip::MA7) != (from == Chip::MA7)) scaleRates(v, chip == Chip::MA7);
    v->chip = chip;
    if (chip != Chip::MA5 && (v->kind == VoiceKind::AlFm || v->kind == VoiceKind::AlWave)) {
        const bool alFm = v->kind == VoiceKind::AlFm;
        if (chip == Chip::MA7) {
            // MA-7 has the AL filter on every voice: as Yamaha's middleware converts an MA-5 AL voice (read:
            // MaMmfCnv_ReqVoice), the filter becomes the voice's filter block and the fixed frequencies its operators'
            v->hasFilter = true;
            v->filter = v->al.filter;
            v->filter.keyFollow2 = v->filter.keyFollow;
            std::memset(v->filter.reserved, 0, sizeof v->filter.reserved);
            if (alFm) {
                v->fm.filterOn = true;
                for (int k = 0; k < 4; k++) v->fm.op[k].fix = v->al.fix[k];
            } else {
                v->wave.filterOn = true;
                if (v->al.noise) v->wave.reserved[3] |= 0x04;  // the converter's place for the Noise bit
            }
        }
        v->kind = alFm ? VoiceKind::Fm : VoiceKind::Wave;
        v->al = AlData();
    }
    if (chip != Chip::MA7) {
        v->hasFilter = v->hasPitchEg = false;
        v->fm.filterOn = v->wave.filterOn = v->wave.pitchEgOn = false;
        for (FmOperator& o : v->fm.op) o.fix = FmFix();
    } else if (v->kind == VoiceKind::Fm) {
        v->hasPitchEg = false;  // the middleware takes no pitch envelope on an FM voice
        v->wave.pitchEgOn = false;
    } else if (v->hasPitchEg && !v->hasFilter) {
        // no file has a pitch envelope without the filter block, so where it would go is not known
        v->hasPitchEg = false;
        v->wave.pitchEgOn = false;
    }
    if (chip == Chip::MA1 && v->extra.size() != 4) {
        // the same as resize(4, 0), written out because GCC 16 reports a false -Wstringop-overflow inside resize here
        std::vector<std::uint8_t> four(4, 0);
        for (std::size_t i = 0; i < v->extra.size() && i < 4; i++) four[i] = v->extra[i];
        v->extra = four;
    }

    for (const VoiceParamInfo& p : voiceParams(chip, v->kind)) {
        // the block switches report the blocks; writing them back would also overwrite the voice's own bits
        if (p.id == P::FmFilterOn || p.id == P::WaveFilterOn || p.id == P::WavePitchEgOn) continue;
        const int ops = p.group == G::Operator ? 4 : 1;
        for (int k = 0; k < ops; k++) {
            int value = voiceParam(*v, p.id, k);
            if (value < p.minimum) value = p.minimum;
            if (value > p.maximum) value = p.maximum;
            storeParam(v, p.id, value, k);
        }
    }
    if (v->kind == VoiceKind::Fm || v->kind == VoiceKind::AlFm) {
        if (chip == Chip::MA1) {
            v->fm.alg = 0;
            v->fm.lfo = 0;
            v->fm.storedOperators = 2;
        } else if (algorithmOperators(v->fm.alg) == 4) {
            v->fm.storedOperators = 4;
        } else if (v->fm.storedOperators != 2 && v->fm.storedOperators != 4) {
            v->fm.storedOperators = 2;
        }
        if (chip == Chip::MA2)
            for (int k = 1; k < 4; k++) v->fm.op[k].fb = 0;
    }
    if (chip == Chip::MA1 || chip == Chip::MA2) {
        v->place.bankLsb = 0;
        v->place.key = 0;
    }
    // MA-7 has 29 ROM waves (read: MaSndDrv_SetVoice rejects 1D and above)
    if (chip == Chip::MA7 && v->kind == VoiceKind::Wave && v->wave.rom && v->wave.waveId > 28) v->wave.waveId = 28;
    return true;
}

}  // namespace edifon::core
