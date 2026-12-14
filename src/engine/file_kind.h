// What kind of file an engine is given, and the two checks the engines need before a MIDI file goes in. Pure
// C++ on bytes, so it is tested without the DLLs.
#pragma once
#include <cstddef>
#include <cstdint>

#include "core/bytes.h"

namespace edifon::engine {

enum class FileKind { Unknown, Smaf, Midi, Phrase };

// SMAF by its "MMMD" magic, a SMAF Phrase by "MMMD" with the contents type 0xF0 in a first CNTI chunk; a Standard
// MIDI File by "MThd", or a RIFF MIDI file ("RIFF" .... "RMID").
FileKind detectFileKind(core::ByteSpan data);

// Where the Standard MIDI File starts: the whole input for a bare SMF, the "data" chunk of a RIFF MIDI file (whose
// RIFF size is often written wrong, so a chunk running past the end is cut to the end). False when there is no
// "MThd" where it should be.
bool midiSpan(core::ByteSpan data, std::size_t* offset, std::size_t* length);

// True when the file carries SP-MIDI MIP messages (F0 7F 7F 0B 01 {channel, voices}...) and every one of them lists
// only channels that need more than 16 voices. The MA-5 player mutes those channels, so such a file plays in silence
// there; the MA-7 plays it in full (spec section "Standard MIDI Files" of polyfon's engine notes, measured there).
// Reads the file as the converter will, within its bounds.
bool mipMutesAllChannels(core::ByteSpan smf);

}  // namespace edifon::engine
