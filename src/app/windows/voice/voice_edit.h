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
    int voice = -1;                             // the tune's voice, or -1
    std::shared_ptr<const core::Voice> preset;  // the preset's settings, when the channel plays a preset
};

// The voice to change in the song. With a preset: when the channel already plays one of the tune's voices (a copy
// made earlier in the same drag, which starts again from the song before it), that voice; otherwise a new copy of
// the preset given to the channel. Null when the target fits nothing in the song.
core::Voice* targetVoice(core::Song& song, const VoiceTarget& target);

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

// The voices of a voice file of any kind Edifon reads (.vma, .vm3, .vm5, .m7p), named as the file names them, read
// as the voice libraries are (core/voicelib.h). name is the file's name, for its extension. Empty, with findings,
// when the file has none.
std::vector<core::Voice> voicesInFile(const std::string& name, const std::vector<std::uint8_t>& data, core::Findings* findings);

// --- a tune to look at ---------------------------------------------------------------------------------------------

// For development and the scripted pictures (EDIFON_VOICE_TUNE in voice.cpp): a made-up tune for a chip with one
// voice of each kind it has, each on its own channel from channel 0, then a channel playing a preset whose settings
// Yamaha's default voice list has, then a drum channel. MA-3, MA-5 and MA-7 get a wave voice playing a wave built
// into the chip and one playing a wave of the tune (a short made-up sample); MA-5 an AL voice over FM and one over a
// wave; MA-7 voices with the filter, one with the pitch envelope, a multi-zone voice of three zones and a raw one.
core::Song voiceDemoTune(core::Chip chip);

}  // namespace edifon::app::voiceui
