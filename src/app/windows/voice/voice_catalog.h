// What the voice chooser offers for a channel, built from the real sources: the chip's banks and drum kits with
// their names (core/presets.h), the tune's own voices, and the user's voice libraries (core/voicelib.h). Nothing here
// draws; voice_library.h keeps the catalogue of the libraries.
#pragma once
#include <string>
#include <vector>

#include "core/model/song.h"
#include "core/model/voice.h"
#include "core/voicelib.h"

namespace edifon::app::voiceui {

struct ChooserEntry {
    std::string name;       // as shown: "001 GrandPno", "Bell", "Standard kit"
    bool header = false;    // a caption between entries ("Piano"), not a voice
    core::VoiceRef ref;     // a preset or one of the tune's voices: what the channel is set to
    int file = -1;          // a library voice: its file in the catalogue ...
    int voice = -1;         // ... and its index there; it is copied into the tune when chosen
};

struct ChooserGroup {
    std::string section;    // English, the caption above a run of groups: "Built into the chip", "This tune", the library's name
    bool translateSection = true;
    std::string name;       // as shown in the list of groups
    bool translateName = false;
    std::string note;       // English: a sentence about the group (a bank's meaning), may be empty
    int file = -1;          // a library file: its entries come once the file is loaded
    bool loaded = true;     // false while a library file is not read yet
    std::vector<ChooserEntry> entries;
};

// The groups for a channel: on a drum channel the chip's drum kits, on any other its melody banks (each with
// captions by General MIDI family); then the tune's own voices; then the libraries. A library file has its melody
// voices first and its drums after them under a caption; on a drum channel, where a voice becomes the sound of one
// drum, the drums come first. The "Default" library (the tools' own voice lists) is left out: its voices are the
// presets, offered under their names, and Make it my own copies from it. On a drum channel the one that holds the
// preset kits of the chip is offered, for its drums: a drum can take the sound of another.
std::vector<ChooserGroup> chooserGroups(const core::Song& song, bool drums, const core::VoiceCatalogue* libraries);

// The index of the group and entry that the channel's voice is, or -1 when none is.
void findCurrent(const std::vector<ChooserGroup>& groups, const core::VoiceRef& current, int* group, int* entry);

// The voice of the default voice set that a preset of the chip stands for, or false when the set does not have it
// (a ROM voice, a user bank, a chip without a default set). An MA-7 voice of several key zones gives one voice per
// zone, in key order. defaults is what core::defaultVoices returned.
bool presetDefinition(const core::Song& song, const core::VoiceRef& preset, const std::vector<core::Voice>& defaults, std::vector<core::Voice>* out);
// The sound of a preset drum kit on a key, from the default voice set, or false.
bool kitSoundDefinition(const core::Song& song, int kit, int key, const std::vector<core::Voice>& defaults, core::Voice* out);

}  // namespace edifon::app::voiceui
