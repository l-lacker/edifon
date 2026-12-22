// What the chips have built in: banks, preset voice names, drum kits and what kind of voice each preset is.
//
// The voice chooser of the interface and the checks ask here. The tables come from Yamaha's manuals and from the
// default voice lists the authoring tools install (docs/spec/smaf-voices.md 3.5, 3.4 and docs/spec/presets.md);
// each table says in presets.cpp whether it is read from a document, measured on Yamaha's files, or assumed.
//
// In short:
//   MA-1: no built-in voices and no documented banks. MA-2: no voices of its own either (hasBuiltInVoices is false):
//     a file defines every voice it uses. Its tool's presets are named here: 122/0 (2-op) and 122/1 (4-op) General
//     MIDI sets, drum kits 0 (2-op) and 1 (4-op) of 123/0; the voices themselves are in fm_temp.vma.
//   MA-3, MA-5: bank 124/0 holds the 128 General MIDI presets of the authoring tool, drum kits 0 and 1 its preset
//     kits; bank 124/10 and kit 10 are the chip's ROM set; 124/1..9 and kits 2..9 belong to the song.
//   MIDI (no chip): the 128 instruments of General MIDI in bank 0 and the drum kits of GS by program.
//   MA-7: the same layout; the kinds differ (the MA-7 presets use recorded waves for some programs).
#pragma once
#include <cstdint>
#include <string>
#include <vector>

#include "core/model/song.h"

namespace edifon::core {

// What a preset is made of, where a document or Yamaha's own voice list says so.
enum class PresetKind : std::uint8_t {
    Unknown,  // no document says, or there is no preset at that place
    Fm2Op,    // FM, 2 operators
    Fm4Op,    // FM, 4 operators
    Pcm,      // a recorded wave of the chip's ROM
    PcmRam,   // a recorded wave the file has to carry (MA-7 "RAM")
    Noise,    // MA-7 "Noise"
};

const char* presetKindName(PresetKind kind);  // "FM 4-op", "wave", "wave (file)", "noise", ""

enum class BankRole : std::uint8_t {
    Preset,  // voices of the authoring tool's default list, named and ready
    Rom,     // the chip's own voices: a file that uses them carries no voice data
    User,    // empty: the song defines what is there
};

// A melody bank or a drum kit.
struct PresetBank {
    std::uint8_t bankMsb = 0;
    std::uint8_t bankLsb = 0;
    std::int16_t kit = -1;    // drum kits: the program that selects the kit; melody banks: -1
    BankRole role = BankRole::User;
    const char* name = "";     // short, for a list: "Preset", "ROM", "User 3", "Kit 0"
    const char* meaning = "";  // one plain sentence
};

// False for MA-1 and MA-2: every voice a file plays is defined in the file.
bool hasBuiltInVoices(Chip chip);
// Why a chip's list is empty or what is special about it; one plain sentence, "" when there is nothing to say.
const char* presetNote(Chip chip);

std::vector<PresetBank> melodyBanks(Chip chip);
std::vector<PresetBank> drumKits(Chip chip);

// The name of a preset melody voice: Yamaha's short name ("GrandPno"), or "" when there is no preset at that place
// (a user bank, MA-1, MA-2).
const char* presetName(Chip chip, int bankMsb, int bankLsb, int program);
// The kit a drum channel plays that names no drum bank: on MA-3, MA-5 and MA-7 the chip's ROM kit, 10, whatever the
// tune defines in the others (measured on the emulators, docs/spec/smaf-voices.md); on MA-2, whose drums are all
// written into the file, kit 0.
int kitWithoutBank(Chip chip);
// The name of a drum of a preset or ROM kit ("Bass Drum H"), or "" (a user kit, a key without an instrument).
const char* drumName(Chip chip, int kit, int key);
// The name of a built-in (ROM) wave of a chip's wavetable voices, or "" when the chip has no such wave. MA-7: the 29
// waves 0..28 as the MA-7 ROM Wave Map names them ("Kick", "Piano C2"). MA-3, MA-5: the 7 waves 0..6, named after the
// drums of the preset kit that play them ("Kick", "Hi-Hat Open"). docs/spec/presets.md 6 gives the sources.
const char* romWaveName(Chip chip, int wave);
int romWaveCount(Chip chip);  // 7 on MA-3 and MA-5, 29 on MA-7, 0 otherwise

// For a preset drum key: whether it reacts to key-off, and its exclusive group (keys of one group cut each other
// off; 0 = none). False when the key has no preset drum.
bool drumKeyInfo(Chip chip, int kit, int key, bool* reactsToKeyOff, int* exclusiveGroup);

// What a preset is made of on a target (MA-3 and MA-5 differ by mode: 4-op presets in FM16, 2-op in FM32).
PresetKind presetKind(const Target& target, int bankMsb, int bankLsb, int program);
PresetKind drumKind(const Target& target, int kit, int key);

// --- General MIDI, for browsing and hints ------------------------------------------------------------------------

// The sixteen instrument families of General MIDI Level 1, eight programs each (read: the program list of
// en.wikipedia.org/wiki/General_MIDI; the MMA's own specification was not reachable).
const int kGmGroupCount = 16;
struct GmGroup {
    const char* name;  // "Piano"
    int first, last;   // programs, inclusive
};
const GmGroup& gmGroup(int index);  // 0..15
int gmGroupOf(int program);         // 0..15, -1 outside 0..127

// --- a channel's voice --------------------------------------------------------------------------------------------

// The name to show for a voice reference of a song: a preset's name ("GrandPno"), the kit's name for a drum bank,
// the name of the song's own voice, or a description when there is no name ("Bank 124/3, program 5", "Voice 2").
std::string voiceLabel(const Song& song, const VoiceRef& voice);
// The same for a voice as a channel plays it. In a MIDI tune the channel decides whether a program is an instrument or a
// drum kit; elsewhere the bank does.
std::string channelVoiceLabel(const Song& song, int channel, const VoiceRef& voice);

}  // namespace edifon::core
