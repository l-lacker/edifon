// Converting between Japanese HV-Script (HV#J, hiragana) and Global HV-Script (HV#G, romaji), with the tables of
// Yamaha's "Specification of HV-Script Global Format" 1.0.0, tables 13 to 17 (hv-script.md 4.1).
//
// Global to Japanese: lower-case romaji become hiragana (Kunrei and the Hepburn spellings of table 16); everything else
// (marks, commands in capitals, spaces, comments, line ends) is kept; the header becomes HV#J. Japanese to Global:
// hiragana become Kunrei romaji, full-width marks, digits and letters their ASCII forms, and characters that Global
// cannot say (katakana, kanji) are left out with a finding.
//
// Finding codes:
//   hv.romaji.unknown    Warning  lower-case letters that no table entry starts with; kept as they are
//   hv.romaji.dropped    Warning  a character HV#G cannot hold; left out
#pragma once
#include <string>

#include "core/findings.h"

namespace edifon::core::hv {

// Both take and give UTF-8 script text with its header.
std::string globalToJapanese(const std::string& global, Findings* findings);
std::string japaneseToGlobal(const std::string& japanese, Findings* findings);

// The longest romaji at text[at] that the tables know: its hiragana (UTF-8) and its length, or 0.
std::size_t matchRomaji(const std::string& text, std::size_t at, std::string* kana);
// The romaji of a kana or kana unit (UTF-8), empty when the tables have none.
std::string kanaToRomaji(const std::string& kana);

}  // namespace edifon::core::hv
