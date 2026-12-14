// The binary form of a pattern's parts inside a project file.
//
// A pattern can hold a hundred thousand notes, so its notes, lanes, voice changes and raw events are not JSON but
// one packed piece per pattern. Whole numbers are varints (7 bits per byte, low bits first); signed ones are
// zigzag coded; times are stored as the difference from the one before, with wrapping arithmetic so that every
// 64-bit tick survives. The layout is in docs/spec/project-file.md.
#pragma once
#include <cstdint>
#include <vector>

#include "core/bytes.h"
#include "core/findings.h"
#include "core/model/song.h"

namespace edifon::core {

// The most parts a pattern can have on load.
constexpr std::size_t kMaxParts = 4096;

// The packed parts of a pattern; empty when no channel has a part (then nothing needs to be stored).
std::vector<std::uint8_t> packParts(const Pattern& pattern);

// Fills pattern->parts (partCount entries) from the packed bytes. A damaged piece gives the parts read so far and
// a finding; "where" names the pattern in the message.
void unpackParts(ByteSpan packed, std::size_t partCount, Pattern* pattern, Findings* findings, const std::string& where);

}  // namespace edifon::core
