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

    // The AL block: byte positions and value ranges are measured on the libraries, the names follow the order of
    // the MA-5 editor and are assumed (docs/spec/smaf-voices.md 3.2.5).
    {P::AlSource, G::Al, "SRC", "Source", 0, 3, 2, "Probably the sound source: 2 in every AL voice over FM, 3 in every AL voice over a wave.", false, false},
    {P::AlResonance, G::Al, "RES", "Resonance", 0, 31, 20, "Probably the filter resonance.", false, false},
    {P::AlFc0, G::Al, "Fc0", "Cutoff at key-on", 0, 63, 40, "Probably the filter cutoff when the note starts.", false, false},
    {P::AlRate0, G::Al, "FAR", "Filter attack rate", 0, 127, 92, "Probably how fast the cutoff moves from Fc0 to Fc1.", false, false},
    {P::AlFc1, G::Al, "Fc1", "Cutoff after attack", 0, 63, 63, "Probably the cutoff at the end of the filter attack.", false, false},
    {P::AlRate1, G::Al, "FDR", "Filter decay rate", 0, 127, 120, "Probably how fast the cutoff moves from Fc1 to Fc2.", false, false},
    {P::AlFc2, G::Al, "Fc2", "Cutoff after decay", 0, 63, 48, "Probably the cutoff at the end of the filter decay.", false, false},
    {P::AlRate2, G::Al, "FSR", "Filter sustain rate", 0, 127, 111, "Probably how fast the cutoff moves from Fc2 to Fc3.", false, false},
    {P::AlFc3, G::Al, "Fc3", "Cutoff at key-off", 0, 63, 57, "Probably the cutoff when the key is released.", false, false},
    {P::AlRate3, G::Al, "FRR", "Filter release rate", 0, 127, 106, "Probably how fast the cutoff moves from Fc3 to Fc4.", false, false},
    {P::AlFc4, G::Al, "Fc4", "Cutoff at release end", 0, 63, 2, "Probably the cutoff at the end of the release.", false, false},
    {P::AlRate4, G::Al, "R5", "Fifth rate", 0, 127, 56, "A fifth rate the editor does not show; 34 in unused segments.", false, false},
    {P::AlLfo0, G::Al, "P12", "Modulation 1", 0, 31, 31, "One of the filter LFO and key follow values.", false, false},
    {P::AlLfo1, G::Al, "P13", "Modulation 2", 0, 31, 29, "One of the filter LFO and key follow values; changes the sound strongly.", false, false},
    {P::AlLfo2, G::Al, "P14", "Modulation 3", 0, 31, 27, "One of the filter LFO and key follow values.", false, false},
    {P::AlLfo3, G::Al, "P15", "Modulation 4", 0, 31, 28, "One of the filter LFO and key follow values.", false, false},
    {P::AlFlags, G::Al, "FLG", "Switches", 0, 127, 80, "Seven switches, probably key follow, LFO on and reset, and the frequency fix of each operator.", false, false},
    {P::AlFix1, G::Al, "FIX1", "Fixed frequency 1", 0, 16383, 3786, "Probably the fixed frequency of operator 1.", false, false},
    {P::AlFix2, G::Al, "FIX2", "Fixed frequency 2", 0, 16383, 3786, "Probably the fixed frequency of operator 2.", false, false},
    {P::AlFix3, G::Al, "FIX3", "Fixed frequency 3", 0, 16383, 3786, "Probably the fixed frequency of operator 3.", false, false},
    {P::AlFix4, G::Al, "FIX4", "Fixed frequency 4", 0, 16383, 3786, "Probably the fixed frequency of operator 4.", false, false},
    {P::AlByte25, G::Al, "B25", "Switch 25", 0, 1, 0, "Bit 6 of byte 25, probably AL on or the group setting.", false, false},
    {P::AlByte26, G::Al, "B26", "Switch 26", 0, 1, 0, "Bit 0 of byte 26, probably the group setting or AL on.", false, false},
};

const VoiceParamInfo* baseParam(VoiceParam id) {
    for (const VoiceParamInfo& p : kParams)
        if (p.id == id) return &p;
    return nullptr;
}

// The AL block of a new AL voice: the most frequent block of Yamaha's VLA-MA5 library (19 voices).
const std::uint8_t kDefaultAl[27] = {0x10, 0x14, 0x28, 0x5C, 0x3F, 0x78, 0x30, 0x6F, 0x39, 0x6A, 0x02, 0x38, 0x1F, 0x1D,
                                     0x1B, 0x1C, 0x50, 0x1D, 0x4A, 0x1D, 0x4A, 0x1D, 0x4A, 0x1D, 0x4A, 0x00, 0x00};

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

void addWave(std::vector<VoiceParamInfo>* out) {
    for (const VoiceParamInfo& p : kParams)
        if (p.group == G::Wave) out->push_back(p);
}

void addAl(std::vector<VoiceParamInfo>* out) {
    for (const VoiceParamInfo& p : kParams)
        if (p.group == G::Al) out->push_back(p);
}

}  // namespace

std::vector<VoiceParamInfo> voiceParams(Chip chip, VoiceKind kind) {
    std::vector<VoiceParamInfo> out;
    if (kind == VoiceKind::Raw) {
        if (chip == Chip::MA1 || chip == Chip::MA2) {
            addMa12Place(&out, chip);
        } else {
            addMa35Place(&out);
            if (chip == Chip::MA7) {
                last(&out).name = "Key or zone low";
                last(&out).maximum = 255;
                last(&out).meaning = "Drum key, or with bit 7 set the lowest key of a multi-bank zone.";
                add(&out, P::ZoneHigh);
                out[0].minimum = 0;
                out[0].maximum = 127;
            }
        }
        add(&out, P::RawType);
        return out;
    }
    switch (chip) {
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
            for (VoiceParam id : {P::Alg, P::Lfo, P::Fb, P::Bo, P::StoredOperators}) add(&out, id);
            for (VoiceParam id : {P::Multi, P::Ar, P::Dr, P::Sl, P::Rr, P::Tl, P::Ksl, P::Ksr, P::Ws, P::Evb, P::Dvb, P::Eam, P::Dam, P::Sus, P::Egt}) add(&out, id);
            for (VoiceParamInfo& p : out) {
                if (p.id == P::Fb) {
                    p.group = G::Common;
                    p.meaning = "Self modulation of operator 1, from none to strong.";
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
                addAl(&out);
                addFmMa35(&out);
            } else if (chip == Chip::MA5 && kind == VoiceKind::AlWave) {
                addAl(&out);
                for (VoiceParamInfo& p : out)
                    if (p.id == P::AlSource) p.defaultValue = 3;  // 3 in every AL voice over a wave
                addWave(&out);
            } else {
                out.clear();
            }
            return out;
        case Chip::MA7:
            return out;  // MA-7 voices are kept raw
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

int alByte(const Voice& v, int i) { return i < (int)v.al.size() ? v.al[i] : 0; }

int alFix(const Voice& v, int i) { return ((alByte(v, i) & 0x7F) << 7) | (alByte(v, i + 1) & 0x7F); }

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
        case P::AlSource: return (alByte(v, 0) >> 3) & 3;
        case P::AlResonance: return alByte(v, 1);
        case P::AlFc0: return alByte(v, 2);
        case P::AlRate0: return alByte(v, 3);
        case P::AlFc1: return alByte(v, 4);
        case P::AlRate1: return alByte(v, 5);
        case P::AlFc2: return alByte(v, 6);
        case P::AlRate2: return alByte(v, 7);
        case P::AlFc3: return alByte(v, 8);
        case P::AlRate3: return alByte(v, 9);
        case P::AlFc4: return alByte(v, 10);
        case P::AlRate4: return alByte(v, 11);
        case P::AlLfo0: return alByte(v, 12);
        case P::AlLfo1: return alByte(v, 13);
        case P::AlLfo2: return alByte(v, 14);
        case P::AlLfo3: return alByte(v, 15);
        case P::AlFlags: return alByte(v, 16);
        case P::AlFix1: return alFix(v, 17);
        case P::AlFix2: return alFix(v, 19);
        case P::AlFix3: return alFix(v, 21);
        case P::AlFix4: return alFix(v, 23);
        case P::AlByte25: return (alByte(v, 25) >> 6) & 1;
        case P::AlByte26: return alByte(v, 26) & 1;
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
    std::vector<std::uint8_t>& al = v->al;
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
        case P::AlSource: al[0] = (std::uint8_t)((al[0] & ~0x18) | ((value & 3) << 3)); break;
        case P::AlResonance: al[1] = b; break;
        case P::AlFc0: al[2] = b; break;
        case P::AlRate0: al[3] = b; break;
        case P::AlFc1: al[4] = b; break;
        case P::AlRate1: al[5] = b; break;
        case P::AlFc2: al[6] = b; break;
        case P::AlRate2: al[7] = b; break;
        case P::AlFc3: al[8] = b; break;
        case P::AlRate3: al[9] = b; break;
        case P::AlFc4: al[10] = b; break;
        case P::AlRate4: al[11] = b; break;
        case P::AlLfo0: al[12] = b; break;
        case P::AlLfo1: al[13] = b; break;
        case P::AlLfo2: al[14] = b; break;
        case P::AlLfo3: al[15] = b; break;
        case P::AlFlags: al[16] = b; break;
        case P::AlFix1:
        case P::AlFix2:
        case P::AlFix3:
        case P::AlFix4: {
            // two 7-bit halves; bit 7 of each byte is kept as it is
            const int i = 17 + 2 * ((int)id - (int)P::AlFix1);
            al[i] = (std::uint8_t)((al[i] & 0x80) | ((value >> 7) & 0x7F));
            al[i + 1] = (std::uint8_t)((al[i + 1] & 0x80) | (value & 0x7F));
            break;
        }
        case P::AlByte25: al[25] = (std::uint8_t)((al[25] & ~0x40) | (f ? 0x40 : 0)); break;
        case P::AlByte26: al[26] = (std::uint8_t)((al[26] & ~0x01) | (f ? 0x01 : 0)); break;
        case P::Count: break;
    }
}

}  // namespace

bool setVoiceParam(Voice* v, VoiceParam id, int value, int op) {
    VoiceParamInfo info;
    if (v == nullptr || !findVoiceParam(v->chip, v->kind, id, &info)) return false;
    if (info.group == G::Al && v->al.size() < 27) return false;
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

bool sameParameters(const Voice& a, const Voice& b) {
    if (a.chip != b.chip || a.kind != b.kind) return false;
    const std::vector<VoiceParamInfo> params = voiceParams(a.chip, a.kind);
    const bool fm = a.kind == VoiceKind::Fm || a.kind == VoiceKind::AlFm;
    const int ops = fm ? (storedOps(a) > storedOps(b) ? storedOps(a) : storedOps(b)) : 0;
    for (const VoiceParamInfo& p : params) {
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
        if (a.chip == Chip::MA3 || a.chip == Chip::MA5)
            for (int k = 0; k < ops; k++)
                if (std::memcmp(a.fm.op[k].reserved, b.fm.op[k].reserved, sizeof a.fm.op[k].reserved) != 0) return false;
    }
    if (a.kind == VoiceKind::Wave || a.kind == VoiceKind::AlWave)
        if (std::memcmp(a.wave.reserved, b.wave.reserved, sizeof a.wave.reserved) != 0) return false;
    if (a.kind == VoiceKind::AlFm || a.kind == VoiceKind::AlWave)
        if (a.al != b.al) return false;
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
        else if (p.group != G::Al || v->al.size() >= 27)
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
    if (kind == VoiceKind::AlFm || kind == VoiceKind::AlWave) v.al.assign(kDefaultAl, kDefaultAl + 27);
    if (chip == Chip::MA1) v.extra = {0x00, 0x00, 0x22, 0x44};  // the most common MA-1 tail in the corpus
    applyDefaults(&v);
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

bool clampVoice(Voice* v, Chip chip) {
    if (v == nullptr) return false;
    const bool wave = v->kind == VoiceKind::Wave || v->kind == VoiceKind::AlWave;
    if (v->kind == VoiceKind::Raw) return chip == v->chip;
    if (chip == Chip::MA7) return false;
    if (wave && (chip == Chip::MA1 || chip == Chip::MA2)) return false;

    // MA-3 and MA-5 share their layouts; any other move gives the reserved bits another meaning
    const bool sameLayout = chip == v->chip || ((chip == Chip::MA3 || chip == Chip::MA5) && (v->chip == Chip::MA3 || v->chip == Chip::MA5));
    if (!sameLayout) {
        std::memset(v->fm.reserved, 0, sizeof v->fm.reserved);
        for (FmOperator& o : v->fm.op) std::memset(o.reserved, 0, sizeof o.reserved);
        std::memset(v->wave.reserved, 0, sizeof v->wave.reserved);
        v->extra.clear();
        if (chip == Chip::MA1) v->extra = {0x00, 0x00, 0x22, 0x44};
    }
    v->chip = chip;
    if (chip != Chip::MA5 && (v->kind == VoiceKind::AlFm || v->kind == VoiceKind::AlWave)) {
        v->kind = v->kind == VoiceKind::AlFm ? VoiceKind::Fm : VoiceKind::Wave;
        v->al.clear();
    }
    if ((v->kind == VoiceKind::AlFm || v->kind == VoiceKind::AlWave) && v->al.size() != 27) {
        const std::vector<std::uint8_t> old = v->al;
        v->al.assign(kDefaultAl, kDefaultAl + 27);
        for (std::size_t i = 0; i < old.size() && i < 27; i++) v->al[i] = old[i];
    }
    if (chip == Chip::MA1 && v->extra.size() != 4) {
        // the same as resize(4, 0), written out because GCC 16 reports a false -Wstringop-overflow inside resize here
        std::vector<std::uint8_t> four(4, 0);
        for (std::size_t i = 0; i < v->extra.size() && i < 4; i++) four[i] = v->extra[i];
        v->extra = four;
    }

    for (const VoiceParamInfo& p : voiceParams(chip, v->kind)) {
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
    return true;
}

}  // namespace edifon::core
