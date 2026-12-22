// Files as MIDI tunes: what the player and the workstation do with everything that is not a ringtone for one of Yamaha's
// chips, and with those where a MIDI tune is wanted.
#pragma once
#include <cstdint>
#include <string>
#include <vector>

#include "core/findings.h"
#include "core/model/song.h"

namespace edifon::app {

// A MIDI file, a tune in another maker's format (core/foreign), a ringtone or a phrase as a MIDI tune. False with an
// error in the findings.
bool readAsMidi(const std::vector<std::uint8_t>& bytes, core::Song* song, core::Findings* findings);

// The same as the bytes of a MIDI file, for the synthesizer: a MIDI file as it is, anything else written anew with the
// bank it brought. False with a sentence.
bool midiFileOf(const std::vector<std::uint8_t>& bytes, const std::string& path, std::vector<std::uint8_t>* midi, std::string* why);

}  // namespace edifon::app
