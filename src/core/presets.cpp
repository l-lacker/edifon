#include "core/presets.h"

#include <cstdio>

#include "core/model/voice.h"

namespace edifon::core {

namespace {

// Yamaha's short names of the 128 General MIDI programs. The same in the voice maps of the MA-3, MA-5 and MA-7
// authoring tools (read: ATS-MA3-L UM 5.2.1-5.2.7, ATS-MA5 UM 5.1.1-5.1.4, ATS-MA7 UM 9.1, where the extracted text
// has a few cut or misspelt cells such as "Dulcimar" and "WoodBlo") and in the tools' default voice lists
// (measured: DefMA3_16.vm3, DefMA5_16.vm5 banks 124/0 and 124/10, and default.m7p bank 124/0 carry exactly these).
const char* const kShortNames[128] = {
    "GrandPno", "BritePno", "E.GrandP", "HnkyTonk", "E.Piano1", "E.Piano2", "Harpsi.",  "Clavi.",
    "Celesta",  "Glocken",  "MusicBox", "Vibes",    "Marimba",  "Xylophon", "TubulBel", "Dulcimer",
    "DrawOrgn", "PercOrgn", "RockOrgn", "ChrchOrg", "ReedOrgn", "Acordion", "Harmnica", "TangoAcd",
    "NylonGtr", "SteelGtr", "Jazz Gtr", "CleanGtr", "Mute.Gtr", "Ovrdrive", "Dist.Gtr", "GtrHarmo",
    "Aco.Bass", "FngrBass", "PickBass", "Fretless", "SlapBas1", "SlapBas2", "SynBass1", "SynBass2",
    "Violin",   "Viola",    "Cello",    "ContraBs", "Trem.Str", "Pizz.Str", "Harp",     "Timpani",
    "Strings1", "Strings2", "Syn.Str1", "Syn.Str2", "ChoirAah", "VoiceOoh", "SynVoice", "Orch.Hit",
    "Trumpet",  "Trombone", "Tuba",     "Mute.Trp", "Fr.Horn",  "BrasSect", "SynBras1", "SynBras2",
    "SprnoSax", "Alto Sax", "TenorSax", "Bari.Sax", "Oboe",     "Eng.Horn", "Bassoon",  "Clarinet",
    "Piccolo",  "Flute",    "Recorder", "PanFlute", "Bottle",   "Shakhchi", "Whistle",  "Ocarina",
    "SquareLd", "Saw.Lead", "CaliopLd", "ChiffLd",  "CharanLd", "Voice Ld", "Fifth Ld", "Bass &Ld",
    "NewAgePd", "Warm Pad", "PolySyPd", "ChoirPad", "BowedPad", "MetalPad", "Halo Pad", "SweepPad",
    "Rain",     "SoundTrk", "Crystal",  "Atmosphr", "Bright",   "Goblins",  "Echoes",   "Sci-Fi",
    "Sitar",    "Banjo",    "Shamisen", "Koto",     "Kalimba",  "Bagpipe",  "Fiddle",   "Shanai",
    "TnklBell", "Agogo",    "SteelDrm", "WoodBlok", "TaikoDrm", "MelodTom", "Syn.Drum", "RevCymbl",
    "FretNoiz", "BrthNoiz", "Seashore", "Tweet",    "Telphone", "Helicptr", "Applause", "Gunshot",
};

// The names of a plain MIDI tune: the 128 programs of General MIDI Level 1 as its sound set prints them, and the drums of
// keys 27..87 (35..81 are General MIDI's, the others Roland GS's and General MIDI 2's standard set).
const char* const kGmNames[128] = {
    "Acoustic Grand Piano", "Bright Acoustic Piano", "Electric Grand Piano", "Honky-tonk Piano",
    "Electric Piano 1", "Electric Piano 2", "Harpsichord", "Clavinet",
    "Celesta", "Glockenspiel", "Music Box", "Vibraphone",
    "Marimba", "Xylophone", "Tubular Bells", "Dulcimer",
    "Drawbar Organ", "Percussive Organ", "Rock Organ", "Church Organ",
    "Reed Organ", "Accordion", "Harmonica", "Tango Accordion",
    "Acoustic Guitar (nylon)", "Acoustic Guitar (steel)", "Electric Guitar (jazz)", "Electric Guitar (clean)",
    "Electric Guitar (muted)", "Overdriven Guitar", "Distortion Guitar", "Guitar Harmonics",
    "Acoustic Bass", "Electric Bass (finger)", "Electric Bass (pick)", "Fretless Bass",
    "Slap Bass 1", "Slap Bass 2", "Synth Bass 1", "Synth Bass 2",
    "Violin", "Viola", "Cello", "Contrabass",
    "Tremolo Strings", "Pizzicato Strings", "Orchestral Harp", "Timpani",
    "String Ensemble 1", "String Ensemble 2", "Synth Strings 1", "Synth Strings 2",
    "Choir Aahs", "Voice Oohs", "Synth Voice", "Orchestra Hit",
    "Trumpet", "Trombone", "Tuba", "Muted Trumpet",
    "French Horn", "Brass Section", "Synth Brass 1", "Synth Brass 2",
    "Soprano Sax", "Alto Sax", "Tenor Sax", "Baritone Sax",
    "Oboe", "English Horn", "Bassoon", "Clarinet",
    "Piccolo", "Flute", "Recorder", "Pan Flute",
    "Blown Bottle", "Shakuhachi", "Whistle", "Ocarina",
    "Lead 1 (square)", "Lead 2 (sawtooth)", "Lead 3 (calliope)", "Lead 4 (chiff)",
    "Lead 5 (charang)", "Lead 6 (voice)", "Lead 7 (fifths)", "Lead 8 (bass + lead)",
    "Pad 1 (new age)", "Pad 2 (warm)", "Pad 3 (polysynth)", "Pad 4 (choir)",
    "Pad 5 (bowed)", "Pad 6 (metallic)", "Pad 7 (halo)", "Pad 8 (sweep)",
    "FX 1 (rain)", "FX 2 (soundtrack)", "FX 3 (crystal)", "FX 4 (atmosphere)",
    "FX 5 (brightness)", "FX 6 (goblins)", "FX 7 (echoes)", "FX 8 (sci-fi)",
    "Sitar", "Banjo", "Shamisen", "Koto",
    "Kalimba", "Bagpipe", "Fiddle", "Shanai",
    "Tinkle Bell", "Agogo", "Steel Drums", "Woodblock",
    "Taiko Drum", "Melodic Tom", "Synth Drum", "Reverse Cymbal",
    "Guitar Fret Noise", "Breath Noise", "Seashore", "Bird Tweet",
    "Telephone Ring", "Helicopter", "Applause", "Gunshot",
};
const int kFirstGmDrum = 27, kLastGmDrum = 87;
const char* const kGmDrums[61] = {
    "High Q", "Slap", "Scratch Push", "Scratch Pull",
    "Sticks", "Square Click", "Metronome Click", "Metronome Bell",
    "Acoustic Bass Drum", "Bass Drum 1", "Side Stick", "Acoustic Snare",
    "Hand Clap", "Electric Snare", "Low Floor Tom", "Closed Hi-Hat",
    "High Floor Tom", "Pedal Hi-Hat", "Low Tom", "Open Hi-Hat",
    "Low-Mid Tom", "Hi-Mid Tom", "Crash Cymbal 1", "High Tom",
    "Ride Cymbal 1", "Chinese Cymbal", "Ride Bell", "Tambourine",
    "Splash Cymbal", "Cowbell", "Crash Cymbal 2", "Vibraslap",
    "Ride Cymbal 2", "Hi Bongo", "Low Bongo", "Mute Hi Conga",
    "Open Hi Conga", "Low Conga", "High Timbale", "Low Timbale",
    "High Agogo", "Low Agogo", "Cabasa", "Maracas",
    "Short Whistle", "Long Whistle", "Short Guiro", "Long Guiro",
    "Claves", "Hi Wood Block", "Low Wood Block", "Mute Cuica",
    "Open Cuica", "Mute Triangle", "Open Triangle", "Shaker",
    "Jingle Bell", "Bell Tree", "Castanets", "Mute Surdo",
    "Open Surdo",
};
// The drum kits of GS, General MIDI 2 and (with other names for some) XG, by program.
const struct {
    int program;
    const char* name;
} kGmKits[] = {{0, "Standard kit"}, {8, "Room kit"}, {16, "Power kit"}, {24, "Electronic kit"}, {25, "Analog kit"},
               {32, "Jazz kit"}, {40, "Brush kit"}, {48, "Orchestra kit"}, {56, "Sound effects kit"}};

// MA-2 spells ten of the names differently (read: ATS-MA2 GL 8.3; measured: banks 0 and 1 of fm_temp.vma).
const char* ma2Name(int program) {
    switch (program) {
        case 6: return "Harpsi";
        case 7: return "Clavi";
        case 26: return "JazzGtr";
        case 43: return "Contrabs";
        case 65: return "AltoSax";
        case 85: return "VoiceLd";
        case 86: return "FifthLd";
        case 87: return "Bass&Ld";
        case 89: return "WarmPad";
        case 94: return "HaloPad";
        default: return kShortNames[program];
    }
}

// The drums of the preset and ROM kits, keys 24..84. Read: ATS-MA3-L UM 5.2.5 and 5.2.8 (the MA-5 UM cuts 37, 53,
// 71 and 72 to "Closed Rim", "Ride Cymbal", "Samba Whistle"); measured: the same names in kits 0, 1 and 10 of
// DefMA3_16.vm3 and DefMA5_16.vm5, which call keys 13..23 and 85..91 "Default" (no instrument). The MA-7 UM 9.1
// prints the same names with a few spaces lost ("ClosedRimShot", "Jingle Bell").
struct DrumKey {
    const char* name;
    bool keyOff;  // reacts to key-off ("@" in the voice maps)
    int group;    // exclusive group ("exclusion allotment")
};
const int kFirstDrum = 24, kLastDrum = 84;
const DrumKey kDrums[kLastDrum - kFirstDrum + 1] = {
    {"Seq Click H", false, 0},      {"Brush Tap", false, 0},       {"Brush Swirl", true, 0},     {"Brush Slap", false, 0},
    {"Brush Tap Swirl", true, 0},   {"Snare Roll", true, 0},       {"Castanet", false, 0},       {"Snare L", false, 0},
    {"Sticks", false, 0},           {"Bass Drum L", false, 0},     {"Open Rim Shot", false, 0},  {"Bass Drum M", false, 0},
    {"Bass Drum H", false, 0},      {"Closed Rim Shot", false, 0}, {"Snare M", false, 0},        {"Hand Clap", false, 0},
    {"Snare H", false, 0},          {"Floor Tom L", false, 0},     {"Hi-Hat Closed", false, 1},  {"Floor Tom H", false, 0},
    {"Hi-Hat Pedal", false, 1},     {"Low Tom", false, 0},         {"Hi-Hat Open", false, 1},    {"Mid Tom L", false, 0},
    {"Mid Tom H", false, 0},        {"Crash Cymbal 1", false, 0},  {"High Tom", false, 0},       {"Ride Cymbal 1", false, 0},
    {"Chinese Cymbal", false, 0},   {"Ride Cymbal Cup", false, 0}, {"Tambourine", false, 0},     {"Splash Cymbal", false, 0},
    {"Cowbell", false, 0},          {"Crash Cymbal 2", false, 0},  {"Vibraslap", false, 0},      {"Ride Cymbal 2", false, 0},
    {"Bongo H", false, 0},          {"Bongo L", false, 0},         {"Conga H Mute", false, 0},   {"Conga H Open", false, 0},
    {"Conga L", false, 0},          {"Timbale H", false, 0},       {"Timbale L", false, 0},      {"Agogo H", false, 0},
    {"Agogo L", false, 0},          {"Cabasa", false, 0},          {"Maracas", false, 0},        {"Samba Whistle H", true, 2},
    {"Samba Whistle L", true, 2},   {"Guiro Short", false, 3},     {"Guiro Long", false, 3},     {"Claves", false, 0},
    {"Wood Block H", false, 0},     {"Wood Block L", false, 0},    {"Cuica Mute", false, 4},     {"Cuica Open", false, 4},
    {"Triangle Mute", false, 5},    {"Triangle Open", false, 5},   {"Shaker", false, 0},         {"Jingle Bells", false, 0},
    {"Bell Tree", false, 0},
};

// MA-3 and MA-5: the keys of kits 0 and 10 that play a recorded ROM wave instead of FM (read: the "P" entries of
// ATS-MA3-L UM 5.2.5/5.2.8 and ATS-MA5 UM 5.1.5; the MA-3 middleware's ma_rom_drum_type bitmap; measured: the same
// 21 keys are wave voices in kits 0 and 10 of every Def*.vm3/vm5 list, and kit 1 has none).
// MA-2 drum names that differ (read: ATS-MA2 GL 8.4; measured: bank 11 of fm_temp.vma, bank 10 has "Brash Swirl H").
const char* ma2DrumName(int key) {
    switch (key) {
        case 24: return "SeqClick H";
        case 26: return "Brush Swirl L";
        case 28: return "Brush Swirl H";
        case 83: return "Jingle Bell";
        case 84: return "Belltree";
        default: return kDrums[key - kFirstDrum].name;
    }
}

bool ma35PcmDrum(int key) {
    switch (key) {
        case 31: case 33: case 35: case 36: case 38: case 55: case 57: case 59: return true;
        default: return key >= 40 && key <= 52;
    }
}

const PresetKind K4 = PresetKind::Fm4Op, KP = PresetKind::Pcm,
                 KR = PresetKind::PcmRam, KN = PresetKind::Noise;

// MA-7, read: ATS-MA7-SMAF UM 1.6.0 section 9.1 ("F4", "ROM" = PCM with a ROM wave, "RAM" = PCM with a wave the file
// carries, "Noise"; the manual numbers programs from 1). Bank 124/0 ("Normal"):
const PresetKind kMa7Normal[128] = {
    KP, KP, K4, K4, K4, K4, K4, K4, K4, K4, K4, K4, K4, K4, K4, K4,
    K4, K4, K4, K4, K4, K4, K4, K4, K4, K4, K4, K4, K4, K4, K4, K4,
    K4, K4, K4, K4, K4, K4, K4, K4, K4, K4, K4, K4, KP, KR, K4, KR,
    KP, KP, K4, K4, K4, K4, K4, KR, K4, K4, K4, K4, K4, K4, K4, K4,
    K4, K4, K4, K4, K4, K4, K4, K4, K4, K4, K4, K4, K4, K4, K4, K4,
    K4, K4, K4, K4, K4, K4, K4, K4, K4, K4, K4, K4, K4, K4, K4, K4,
    K4, K4, K4, K4, K4, K4, K4, K4, K4, K4, K4, K4, K4, K4, K4, K4,
    K4, K4, K4, KR, K4, KP, KR, K4, K4, K4, KN, K4, K4, KN, KN, K4,
};
// Bank 124/10 ("Rom"): the RAM-wave programs of the Normal bank are FM here.
const PresetKind kMa7Rom[128] = {
    KP, KP, K4, K4, K4, K4, K4, K4, K4, K4, K4, K4, K4, K4, K4, K4,
    K4, K4, K4, K4, K4, K4, K4, K4, K4, K4, K4, K4, K4, K4, K4, K4,
    K4, K4, K4, K4, K4, K4, K4, K4, K4, K4, K4, K4, KP, K4, K4, K4,
    KP, KP, K4, K4, K4, K4, K4, K4, K4, K4, K4, K4, K4, K4, K4, K4,
    K4, K4, K4, K4, K4, K4, K4, K4, K4, K4, K4, K4, K4, K4, K4, K4,
    K4, K4, K4, K4, K4, K4, K4, K4, K4, K4, K4, K4, K4, K4, K4, K4,
    K4, K4, K4, K4, K4, K4, K4, K4, K4, K4, K4, K4, K4, K4, K4, K4,
    K4, K4, K4, K4, K4, KP, K4, K4, K4, K4, KN, K4, K4, KN, KN, K4,
};
// Drum keys 24..84 of the Normal and the Rom "Standard Kit" (the manual's "WT" for key 30 of the Rom kit is taken
// as a ROM wave: assumed).
const PresetKind kMa7DrumNormal[61] = {
    K4, K4, K4, K4, K4, KP, KR, KP, K4, KP, KP, KP,
    KP, KP, KP, KP, KP, KP, KP, KP, KP, KP, KP, KP,
    KP, KP, KP, KP, KP, K4, KP, KP, KP, KP, KP, KP,
    KP, KP, KP, KP, KP, KP, KP, K4, K4, K4, KP, K4,
    K4, KP, KP, K4, KR, KR, KP, KP, K4, K4, KP, K4,
    K4,
};
const PresetKind kMa7DrumRom[61] = {
    K4, K4, K4, K4, K4, KP, KP, KP, K4, KP, KP, KP,
    KP, KP, KP, KP, KP, KP, KP, KP, KP, KP, KP, KP,
    KP, KP, KP, KP, KP, K4, KP, KP, KP, KP, KP, KP,
    KP, KP, KP, KP, KP, KP, KP, K4, K4, K4, KP, K4,
    K4, KP, KP, K4, K4, K4, KP, KP, K4, K4, KP, K4,
    K4,
};

const char* const kUserNames[10] = {"User 0", "User 1", "User 2", "User 3", "User 4", "User 5", "User 6", "User 7", "User 8", "User 9"};
const char* const kKitNames[10] = {"Kit 0", "Kit 1", "Kit 2", "Kit 3", "Kit 4", "Kit 5", "Kit 6", "Kit 7", "Kit 8", "Kit 9"};

bool ma35(Chip chip) { return chip == Chip::MA3 || chip == Chip::MA5; }
bool layered(Chip chip) { return ma35(chip) || chip == Chip::MA7; }

PresetBank bank(int msb, int lsb, int kit, BankRole role, const char* name, const char* meaning) {
    PresetBank b;
    b.bankMsb = (std::uint8_t)msb;
    b.bankLsb = (std::uint8_t)lsb;
    b.kit = (std::int16_t)kit;
    b.role = role;
    b.name = name;
    b.meaning = meaning;
    return b;
}

// Is this a melody bank with Yamaha's names? 124/0 (the tools' preset bank) and 124/10 (ROM). Read: ATS-MA5 GL
// 4.4.1 table 5 (LSB 0 preset, 1..9 user), the MA-3 middleware (LSB 10 and above select the ROM voice) and the
// MA-7 GL table 4 (LSB 10 = ROM). Only LSB 10 is taken as ROM here, as the tools write it; measured: every
// DefMA3/DefMA5 list holds 124/0 and 124/10. MA-2: 122/0 (2-op) and 122/1 (4-op), the presets of ATS-MA2 (read:
// ATS-MA2 GL 8.3, which numbers programs from 1; measured: banks 0 and 1 of fm_temp.vma, and the corpus's MA-2
// voice messages use bank 0 mostly for 2-op and bank 1 for 4-op voices).
bool namedMelodyBank(Chip chip, int msb, int lsb) {
    if (chip == Chip::MA2) return msb == 122 && (lsb == 0 || lsb == 1);
    return layered(chip) && msb == 124 && (lsb == 0 || lsb == 10);
}

// The preset and ROM kits. MA-3, MA-5 (measured: the default voice lists DefMA3_16.vm3, DefMA5_16.vm5 hold kits 0
// and 1 as presets and kit 10 as the ROM kit; kits 2..9 are in the "U" lists, the user's): 0, 1, 10. MA-7: kit 0
// (assumed: the MA-7 GL 6.3.2 says program 0 of the drum bank cannot be edited, the UM's "Pch# 1 Standard Kit"
// counts from 1) and kit 10 (read: MA-7 GL table 4, "10 ... ROM").
bool namedKit(Chip chip, int kit) {
    // MA-2: kits 0 (2-op) and 1 (4-op) of 123/0 (read: ATS-MA2 GL 8.4, programs counted from 1; measured: drum banks
    // 10 and 11 of fm_temp.vma, and the corpus's drum messages: bank 80 2-op, 81 4-op)
    if (chip == Chip::MA2) return kit == 0 || kit == 1;
    if (ma35(chip)) return kit == 0 || kit == 1 || kit == 10;
    // MA-7: kits 0 and 1 are the same Standard kit on keys 24..84 in default.m7p (measured), and kit 1 is what the
    // tool gives a drum channel without a bank select (read: MA-7 GL table 4, "125/0/1")
    if (chip == Chip::MA7) return kit == 0 || kit == 1 || kit == 10;
    return false;
}

}  // namespace

const char* presetKindName(PresetKind kind) {
    switch (kind) {
        case PresetKind::Fm2Op: return "FM 2-op";
        case PresetKind::Fm4Op: return "FM 4-op";
        case PresetKind::Pcm: return "wave";
        case PresetKind::PcmRam: return "wave (file)";
        case PresetKind::Noise: return "noise";
        case PresetKind::Unknown: break;
    }
    return "";
}

bool hasBuiltInVoices(Chip chip) {
    return layered(chip) || chip == Chip::Midi;
}

const char* presetNote(Chip chip) {
    switch (chip) {
        case Chip::Midi: return "The instruments of General MIDI. How they sound is up to the sound bank that plays them.";
        case Chip::MA1: return "MA-1 has no built-in voices and no documented banks: a file defines every voice it plays.";
        case Chip::MA2:
            return "MA-2 has no voices of its own: a file defines every voice it plays. The preset banks are those of "
                   "Yamaha's tool (the voices of fm_temp.vma), which writes the ones a tune uses into the file.";
        case Chip::MA3:
        case Chip::MA5:
            return "The preset bank and kits are the authoring tool's voices: a file carries the ones it uses. Only the "
                   "ROM bank and kit are inside the chip.";
        case Chip::MA7:
            return "The preset bank and kit are the authoring tool's voices: a file carries the ones it uses. Yamaha's "
                   "MA-7 tool writes even the ROM voices into the file.";
    }
    return "";
}

namespace {

const char* romMeaning(Chip chip, bool kit) {
    switch (chip) {
        case Chip::MA3:
            // read: the MA-3 middleware plays ROM voices for LSB 10 and above
            return kit ? "The chip's built-in drum kit; a file that uses it carries no voice data."
                       : "The chip's built-in General MIDI voices, 2-op; a file that uses them carries no voice data.";
        case Chip::MA5:
            // measured: the MA-5 default lists hold this bank; read: the MA-5 GL table 5 says the tool moves LSB 10 and
            // above to LSB 1 and kits 10 and above to kit 2 when it reads a MIDI file
            return kit ? "The ROM drum kit as Yamaha's default list holds it; Yamaha's MA-5 tool turns it into kit 2."
                       : "The ROM voices as Yamaha's default list holds them, 2-op; Yamaha's MA-5 tool turns this bank into user bank 1.";
        case Chip::MA7:
            // read: MA-7 GL table 4, note 5: the MA-7 SMAF tool replaces ROM voices by RAM voices
            return kit ? "The chip's built-in drum kit; Yamaha's MA-7 tool still writes its voices into the file."
                       : "The chip's built-in voices; Yamaha's MA-7 tool still writes them into the file.";
        default: return "";
    }
}

// measured: Yamaha's tools start these from their user lists (DefMA3_16U.vm3 and the others, banks 1..9 and kits
// 2..9 of default.m7p, banks 2..9 of fm_temp.vma with placeholder voices)
const char* const kUserBank = "For the song's own voices; Yamaha's tool starts it from its user voice list.";
const char* const kUserKit = "For the song's own drum voices; Yamaha's tool starts it from its user voice list.";

}  // namespace

std::vector<PresetBank> melodyBanks(Chip chip) {
    std::vector<PresetBank> out;
    if (chip == Chip::Midi) {
        out.push_back(bank(0, 0, -1, BankRole::Preset, "General MIDI", "The 128 instruments every MIDI player has."));
        return out;
    }
    if (chip == Chip::MA2) {
        // read: ATS-MA2 GL 3.1-3.4 and 8.3, normal banks MSB 122 with LSB 0..9
        out.push_back(bank(122, 0, -1, BankRole::Preset, "Preset 2-op", "The 128 General MIDI voices of Yamaha's tool, 2 operators each."));
        out.push_back(bank(122, 1, -1, BankRole::Preset, "Preset 4-op", "The 128 General MIDI voices of Yamaha's tool, 4 operators each."));
        for (int i = 2; i < 10; i++) out.push_back(bank(122, i, -1, BankRole::User, kUserNames[i], kUserBank));
        return out;
    }
    if (!layered(chip)) return out;
    out.push_back(bank(124, 0, -1, BankRole::Preset, "Preset", "The 128 General MIDI voices of Yamaha's authoring tool."));
    for (int i = 1; i <= 9; i++) out.push_back(bank(124, i, -1, BankRole::User, kUserNames[i], kUserBank));
    out.push_back(bank(124, 10, -1, BankRole::Rom, "ROM", romMeaning(chip, false)));
    return out;
}

std::vector<PresetBank> drumKits(Chip chip) {
    std::vector<PresetBank> out;
    if (chip == Chip::Midi) {
        for (const auto& k : kGmKits)
            out.push_back(bank(0, 0, k.program, BankRole::Preset, k.name, k.program == 0 ? "The drums every MIDI player has." : "A player without this kit plays the standard one."));
        return out;
    }
    if (chip == Chip::MA2) {
        // read: ATS-MA2 GL 3.2 and 8.4, drum kits MSB 123 LSB 0, program 0..9
        out.push_back(bank(123, 0, 0, BankRole::Preset, "Kit 2-op", "The drum kit of Yamaha's tool, 2 operators each."));
        out.push_back(bank(123, 0, 1, BankRole::Preset, "Kit 4-op", "The drum kit of Yamaha's tool, 4 operators each."));
        for (int i = 2; i < 10; i++) out.push_back(bank(123, 0, i, BankRole::User, kKitNames[i], kUserKit));
        return out;
    }
    if (!layered(chip)) return out;
    for (int i = 0; i <= 9; i++) {
        if (namedKit(chip, i)) {
            const bool fmOnly = ma35(chip) && i == 1;
            out.push_back(bank(125, 0, i, BankRole::Preset, fmOnly ? "FM kit" : "Standard kit",
                               fmOnly ? "The authoring tool's preset kit made of FM voices only."
                                      : "The authoring tool's preset kit: recorded drums and cymbals, the rest FM."));
        } else {
            out.push_back(bank(125, 0, i, BankRole::User, kKitNames[i], kUserKit));
        }
    }
    out.push_back(bank(125, 0, 10, BankRole::Rom, "ROM kit", romMeaning(chip, true)));
    return out;
}

const char* presetName(Chip chip, int bankMsb, int bankLsb, int program) {
    if (chip == Chip::Midi) return program < 0 || program > 127 ? "" : kGmNames[program];
    if (program < 0 || program > 127 || !namedMelodyBank(chip, bankMsb, bankLsb)) return "";
    return chip == Chip::MA2 ? ma2Name(program) : kShortNames[program];
}

int kitWithoutBank(Chip chip) {
    return layered(chip) ? 10 : 0;
}

const char* drumName(Chip chip, int kit, int key) {
    if (chip == Chip::Midi) return key < kFirstGmDrum || key > kLastGmDrum ? "" : kGmDrums[key - kFirstGmDrum];
    if (!namedKit(chip, kit) || key < kFirstDrum || key > kLastDrum) return "";
    return chip == Chip::MA2 ? ma2DrumName(key) : kDrums[key - kFirstDrum].name;
}

// MA-7 (read: ATS-MA7-SMAF UM 1.60 e, "MA-7 ROM Wave Map", page 93; the same 29 names in the same order are a string
// resource of MA7VoiceEdit.DLL at file offset 0x10B18C). MA-3 and MA-5 (measured: the wavetable drums of the preset
// kits of DefMA3_16.vm3 and DefMA5_16.vm5 use wave 0 for the bass drums, 1 the snares, 2 the toms, 3 the closed and
// pedal hi-hats, 4 the open hi-hat, 5 the ride cymbals, 6 the crash, Chinese and splash cymbals; no manual names
// them). The first seven of the MA-7 map are the same seven drums, so they share its names.
const char* const kMa7RomWaves[29] = {
    "Kick", "Snare", "TOM", "Hi-Hat Closed", "Hi-Hat Open", "Ride", "Crash", "Open Rim Shot", "Closed Rim Shot",
    "Snare Roll", "Hand Clap", "Tambourine", "Cowbell", "Vibraslap", "Bongo", "Conga Mute", "Conga Open", "Timbale",
    "Guiro", "Cuica Mute", "Cuica Open", "Shaker", "Piano C2", "Piano E3", "Piano G4", "Piano E5", "Strings G2",
    "Strings G4", "Strings C5",
};

int romWaveCount(Chip chip) {
    if (chip == Chip::MA7) return 29;
    if (chip == Chip::MA3 || chip == Chip::MA5) return 7;
    return 0;
}

const char* romWaveName(Chip chip, int wave) {
    if (wave < 0 || wave >= romWaveCount(chip)) return "";
    return kMa7RomWaves[wave];
}

bool drumKeyInfo(Chip chip, int kit, int key, bool* reactsToKeyOff, int* exclusiveGroup) {
    // the MA-2 documents mark neither key-off drums nor exclusive groups
    if (chip == Chip::MA2 || !namedKit(chip, kit) || key < kFirstDrum || key > kLastDrum) return false;
    const DrumKey& d = kDrums[key - kFirstDrum];
    if (reactsToKeyOff != nullptr) *reactsToKeyOff = d.keyOff;
    if (exclusiveGroup != nullptr) *exclusiveGroup = d.group;
    return true;
}

PresetKind presetKind(const Target& target, int bankMsb, int bankLsb, int program) {
    if (program < 0 || program > 127 || !namedMelodyBank(target.chip, bankMsb, bankLsb)) return PresetKind::Unknown;
    if (target.chip == Chip::MA7) return bankLsb == 0 ? kMa7Normal[program] : kMa7Rom[program];
    if (target.chip == Chip::MA2) return bankLsb == 0 ? PresetKind::Fm2Op : PresetKind::Fm4Op;
    // MA-3, MA-5. The ROM bank: 2-op FM (read: ATS-MA3-L UM 5.2.7; MA-3 middleware ROM images of 16 bytes). The
    // preset bank: 4-op in FM16 mode, 2-op in FM32 (read: ATS-MA3-L UM 5.2.1-5.2.4, ATS-MA5-L UM 230 5.1.1-5.1.4;
    // measured: DefMA3_16/32, DefMA5_16/32). The MA-5 ALL64 mode is taken as FM32 (assumed: it has 2-op FM only).
    if (bankLsb == 10) return PresetKind::Fm2Op;
    return target.fmMode == 0 ? PresetKind::Fm4Op : PresetKind::Fm2Op;
}

PresetKind drumKind(const Target& target, int kit, int key) {
    if (!namedKit(target.chip, kit) || key < kFirstDrum || key > kLastDrum) return PresetKind::Unknown;
    if (target.chip == Chip::MA7) return kit != 10 ? kMa7DrumNormal[key - kFirstDrum] : kMa7DrumRom[key - kFirstDrum];
    // MA-2 (measured: fm_temp.vma drum bank 10 is 2-op throughout, bank 11 4-op on keys 24..84)
    if (target.chip == Chip::MA2) return kit == 0 ? PresetKind::Fm2Op : PresetKind::Fm4Op;
    if (kit != 1 && ma35PcmDrum(key)) return PresetKind::Pcm;
    // The ROM kit's FM drums are 2-op (read: ATS-MA3-L UM 5.2.8; the default lists of FM16 mode hold 4-op copies,
    // which a file would carry, measured). The preset kits follow the mode as the preset bank does.
    if (kit == 10) return PresetKind::Fm2Op;
    return target.fmMode == 0 ? PresetKind::Fm4Op : PresetKind::Fm2Op;
}

// --- General MIDI -------------------------------------------------------------------------------------------------

namespace {

const GmGroup kGroups[kGmGroupCount] = {
    {"Piano", 0, 7},          {"Chromatic Percussion", 8, 15}, {"Organ", 16, 23},       {"Guitar", 24, 31},
    {"Bass", 32, 39},         {"Strings", 40, 47},             {"Ensemble", 48, 55},    {"Brass", 56, 63},
    {"Reed", 64, 71},         {"Pipe", 72, 79},                {"Synth Lead", 80, 87},  {"Synth Pad", 88, 95},
    {"Synth Effects", 96, 103}, {"Ethnic", 104, 111},          {"Percussive", 112, 119}, {"Sound Effects", 120, 127},
};

}  // namespace

const GmGroup& gmGroup(int index) {
    if (index < 0) index = 0;
    if (index >= kGmGroupCount) index = kGmGroupCount - 1;
    return kGroups[index];
}

int gmGroupOf(int program) {
    if (program < 0 || program > 127) return -1;
    return program / 8;
}

// --- a channel's voice --------------------------------------------------------------------------------------------

std::string voiceLabel(const Song& song, const VoiceRef& voice) {
    char buf[64];
    switch (voice.source) {
        case VoiceRef::Source::None: return "";
        case VoiceRef::Source::Song: {
            if (voice.voice >= 0 && voice.voice < (int)song.voices.size() && song.voices[(std::size_t)voice.voice]) {
                const Voice& v = *song.voices[(std::size_t)voice.voice];
                if (!v.name.empty()) return v.name;
            }
            std::snprintf(buf, sizeof buf, "Voice %d", voice.voice + 1);
            return buf;
        }
        case VoiceRef::Source::Preset: break;
    }
    const Chip chip = song.target.chip;
    const bool drumBank = (layered(chip) && voice.bankMsb == 125) || (chip == Chip::MA2 && voice.bankMsb == 123);
    if (drumBank) {
        for (const PresetBank& k : drumKits(chip))
            if (k.kit == voice.program) return k.name;
        std::snprintf(buf, sizeof buf, "Kit %d", voice.program);
        return buf;
    }
    const char* name = presetName(chip, voice.bankMsb, voice.bankLsb, voice.program);
    if (chip == Chip::Midi && (voice.bankMsb != 0 || voice.bankLsb != 0)) {
        const bool gm2 = voice.bankMsb == 121;  // GM2's melodic bank: the variation is in the low byte
        if (!gm2 || voice.bankLsb != 0) {
            std::snprintf(buf, sizeof buf, "%s (%d)", name, gm2 || voice.bankMsb == 0 ? voice.bankLsb : voice.bankMsb);
            return buf;
        }
    }
    if (name[0] != 0) return name;
    // a user bank the song defines no voice for: the chip plays its ROM voice of the program (read: MA-3 middleware
    // Bank_Program3, smaf-voices.md 3.4; MA-5 and MA-7 assumed alike, the MA-7 GL maps unknown banks the same way)
    if (layered(chip) && voice.bankMsb == 124 && voice.bankLsb >= 1) {
        name = presetName(chip, 124, 10, voice.program);
        if (name[0] != 0) return name;
    }
    if (voice.bankMsb == 0 && voice.bankLsb == 0) {
        // no bank chosen (a MIDI file, a new channel): the chip plays the General MIDI order of its preset bank
        name = chip == Chip::MA2 ? presetName(chip, 122, 0, voice.program) : presetName(chip, 124, 0, voice.program);
        if (name[0] != 0) return name;
    }
    std::snprintf(buf, sizeof buf, "Bank %d/%d, program %d", voice.bankMsb, voice.bankLsb, voice.program);
    return buf;
}

std::string channelVoiceLabel(const Song& song, int channel, const VoiceRef& voice) {
    if (song.target.isMidi() && channel >= 0 && channel < (int)song.channels.size() && song.channels[(std::size_t)channel].role == ChannelRole::Drums &&
        voice.source == VoiceRef::Source::Preset) {
        const char* near = kGmKits[0].name;
        for (const auto& k : kGmKits) {
            if (k.program == voice.program) return k.name;
            if (k.program < voice.program) near = k.name;  // a variation of the kit below it ("Standard 2" at 1)
        }
        return std::string(near) + " (" + std::to_string(voice.program) + ")";
    }
    return voiceLabel(song, voice);
}

}  // namespace edifon::core
