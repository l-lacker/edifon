// What the SMAF commands of edifon-cli (cmd_smaf.cpp, cmd_check.cpp) print for a SMAF Phrase file; in cmd_phrase.cpp.
#pragma once
#include <cstdint>
#include <vector>

namespace edifon::cli {

// The phrase part of "info": level, voices, channels, length. False when the bytes are not a phrase.
bool printPhraseInfo(const std::vector<std::uint8_t>& raw);
// "events" for a phrase: every event of the sequence with its time; channel 1..4 or -1 for all.
bool printPhraseEvents(const std::vector<std::uint8_t>& raw, int channel);
// True when the bytes are a SMAF file whose contents type says SMAF Phrase (CNTI type 0xF0) or that has an MMMG chunk.
bool isPhraseFile(const std::vector<std::uint8_t>& raw);

}  // namespace edifon::cli
