// The instruments of a MIDI tune as a list, without a window: the 128 of General MIDI by family, each with the variations
// the sound bank has, or the drum kits for a drum channel; and what choosing one means for the tune.
#pragma once
#include <string>
#include <vector>

#include "core/model/song.h"
#include "engine/synth_core.h"

namespace edifon::app::instruments {

struct Row {
    enum class Type { Family, Instrument, Variation, Kit } type = Type::Instrument;
    int family = -1;        // 0..15, of a Family and what is in it
    int bank = 0;           // of the sound bank: 0 the General MIDI set, others variations of it
    int program = 0;
    std::string name;       // English for families and General MIDI's names (translated where shown), the bank's own for the rest
    std::string bankName;   // what the sound bank calls it, when that says more
    bool missing = false;   // the bank has no such instrument: another plays
};

// drums: the kits. open: which of the 16 families show their instruments (a search opens all that match). presets may be
// empty (not read yet, or no bank): then only General MIDI's own are listed.
std::vector<Row> rows(const std::vector<engine::BankPreset>& presets, bool drums, const std::string& search, const bool (&open)[16]);

// The voice a row stands for in a tune of this system: the bank number goes where the system looks for it.
core::VoiceRef voiceOf(const Row& row, core::MidiSystem system);
// The row's bank and program of a voice: the reverse, for marking the one that plays.
void placeOf(const core::VoiceRef& voice, core::MidiSystem system, int* bank, int* program);
// Gives it to a channel. A variation needs a system that knows variations: a tune of none, or of plain General MIDI,
// becomes a GS one. Returns true when that changed.
bool give(core::Song* song, int channel, const Row& row);

}  // namespace edifon::app::instruments
