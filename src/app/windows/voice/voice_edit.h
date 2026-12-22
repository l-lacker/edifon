// What the Voice window changes and moves, without Dear ImGui (tests/app/test_voice_edit.cpp): which voice an edit
// writes to (a preset is copied into the tune by the first change), the zones of an MA-7 multi-zone voice, and
// voices in and out of Yamaha's voice files.
#pragma once
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "core/findings.h"
#include "core/model/song.h"
#include "core/model/voice.h"

namespace edifon::app::voiceui {

// --- the voice an edit writes to ----------------------------------------------------------------------------------

// One of the tune's own voices; or, for a channel that plays a preset whose settings are known, that preset: the
// first change then copies it into the tune and gives the copy to the channel, in the same step of the history.
struct VoiceTarget {
    int channel = -1;
    int voice = -1;  // the tune's voice, or -1
    // the preset's settings, when the channel plays a preset: one voice, or every key zone of an MA-7 voice
    std::shared_ptr<const std::vector<core::Voice>> preset;
    int presetZone = 0;  // the zone of the preset that the change is for
    // a sound of a drum kit: the copy goes to the kit's place for its key, and the channel keeps playing the kit
    bool drum = false;
};

// The voice to change in the song. With a preset: when the channel already plays one of the tune's voices (a copy
// made earlier in the same drag, which starts again from the song before it), that voice, or its zone; otherwise a
// new copy of the preset, every zone, given to the channel. A drum sound is found and copied by its place. Null when
// the target fits nothing in the song.
core::Voice* targetVoice(core::Song& song, const VoiceTarget& target);

// --- drum kits ----------------------------------------------------------------------------------------------------
//
// A drum channel plays a kit (bank 125 and the kit as program; MA-2: bank 123), and a kit is a voice per key. The
// sounds of a kit that a tune defines are its own voices at the kit's place: bank 7D, LSB 0, the kit as program and
// the key in place.key (MA-2: bank 80 + kit, the key as program; smaf-voices.md 3.1, 3.4).

// The kit a channel plays: the program of a drum bank, 0 for a drum channel without one; -1 for a melody voice.
int channelKitOf(const core::Song& song, int channel);

// A drum channel that plays one drum of the tune and no kit, as every drum channel of an opened MA-2 ringtone does (the
// notes' keys are its pitches): the index of that drum's voice, or -1.
int oneDrumOf(const core::Song& song, int channel);
// The kit and key of a drum voice of a chip (-1 for a voice that is not a drum).
int drumKitOf(core::Chip chip, const core::Voice& v);
int drumKeyOf(core::Chip chip, const core::Voice& v);
// The place of a kit's sound on a key.
core::VoicePlace drumPlace(core::Chip chip, int kit, int key);
// The tune's voice that is the kit's sound on the key, or -1.
int drumSoundOf(const core::Song& song, int kit, int key);
// The keys a kit editor lists: 24..84 (the keys Yamaha's kits name) and any other key the tune defines a sound for.
std::vector<int> kitKeys(const core::Song& song, int kit);
// Whether a tune may define the sounds of a kit: kits 0..9 (smaf-voices.md 3.4: 7D/0 with program 0..9 are kits
// the file registers; MA-2: kits 0..9 of bank 123). Kit 10 is the chip's ROM kit.
bool kitIsDefinable(core::Chip chip, int kit);
// Makes the kit a drum channel plays one whose sounds the tune can define, and returns it; -1 when the channel plays
// no kit. A channel that names no drum bank gets it: without the bank the chip plays its built-in drums and never the
// tune's (measured on the MA-5 and MA-7 emulators). The built-in ROM kit becomes a free kit of the tune, on which
// every key the tune does not define still plays the built-in drum (measured), so that only the drum given changes.
int editableKit(core::Song& song, int channel);
// A voice as the sound of one key of a kit: at the kit's place for the key, the zone that covers the key of a voice of
// several. A drum voice keeps the pitch it was made for (Drum Key); any other sounds at middle C, as it is tried.
core::Voice asDrumSound(const std::vector<core::Voice>& zones, core::Chip chip, int kit, int key);
// Gives a key of the kit a drum channel plays a voice as its sound, in place of the one the tune had there; the voice's
// index in the tune, or -1. The kit is made the tune's own first (editableKit).
int placeDrumSound(core::Song& song, int channel, int key, const std::vector<core::Voice>& zones);
// The same for a channel that plays one drum of the tune (oneDrumOf): that drum gets the sound.
int replaceOneDrum(core::Song& song, int channel, const std::vector<core::Voice>& zones);
// The other way round: a drum voice as a voice for a melody channel, at a melody place.
core::Voice asMelodyVoice(const core::Voice& voice);
// What a drum of a channel is called: the tune's own voice there, the preset's name, the built-in drum's; "" when
// nothing names it.
std::string drumSoundLabel(const core::Song& song, int channel, int key);

// The tune's voice that is a zone of a voice (the same place and keys), searched from the voice "from" on, or -1.
int zoneVoiceOf(const core::Song& song, const core::Voice& zone, int from);

// The tune's voice a channel plays, or -1.
int songVoiceOf(const core::Song& song, int channel);

// --- multi-zone voices (MA-7) -------------------------------------------------------------------------------------

// A zone of a multi-zone voice: one of the tune's voices, played on keys low..high.
struct VoiceZone {
    int voice = -1;
    int low = 0, high = 127;
};

// The zones of the multi-zone voice that the tune's voice belongs to, lowest first: the MA-7 voices of the tune at
// the same bank and program whose place has the zone flag (bit 7 of the key byte). Empty for a voice that is not a
// zone (it plays on every key).
std::vector<VoiceZone> zonesOf(const core::Song& song, int voice);

// --- voice files --------------------------------------------------------------------------------------------------

struct VoiceFileKind {
    const char* name = "";       // English, for the save dialog: "MA-5 voice list (*.vm5)"
    const char* pattern = "";    // "*.vm5"
    const char* extension = "";  // "vm5"
};

// The kind of Yamaha voice file Edifon can write a voice of this chip to: MA-2 .vma, MA-3 .vm3, MA-5 .vm5. False for
// MA-1 and MA-7 (Edifon reads .m7p files but cannot make one).
bool voiceFileKind(core::Chip chip, VoiceFileKind* out);

// A voice file holding this voice alone. Empty, with an Error finding, when the voice cannot be written (a raw voice,
// a chip without a file kind). A wave voice that plays a wave of the tune is written without the wave, with a Warning
// (voicefile.no_wave).
std::vector<std::uint8_t> voiceFileBytes(const core::Voice& voice, core::Findings* findings);

// The voices of a voice file of any kind Edifon reads (.vma, .vm3, .vm5, .m7p), each with all its zones and the waves
// it plays, named as the file names them, read
// as the voice libraries are (core/voicelib.h). name is the file's name, for its extension. Empty, with findings,
// when the file has none.
std::vector<std::vector<core::Voice>> voicesInFile(const std::string& name, const std::vector<std::uint8_t>& data, core::Findings* findings);

// --- a tune to look at ---------------------------------------------------------------------------------------------

// For development and the scripted pictures (EDIFON_VOICE_TUNE in voice.cpp): a made-up tune for a chip with one
// voice of each kind it has, each on its own channel from channel 0, then a channel playing a preset whose settings
// Yamaha's default voice list has, then a drum channel. MA-3, MA-5 and MA-7 get a wave voice playing a wave built
// into the chip and one playing a wave of the tune (a short made-up sample); MA-5 an AL voice over FM and one over a
// wave; MA-7 voices with the filter, one with the pitch envelope, a multi-zone voice of three zones and a raw one.
core::Song voiceDemoTune(core::Chip chip);

}  // namespace edifon::app::voiceui
