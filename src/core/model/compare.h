// Comparing songs by content.
//
// Songs share their heavy parts behind pointers, so two songs made apart (one loaded from a file, one edited) hold
// different pointers to equal data. These functions compare what the pointers point to. Equality is strict: a
// channel with no part in a pattern is not the same as one with an empty part, and a list keeps its order.
#pragma once
#include <string>

#include "core/model/song.h"

namespace edifon::core {

bool operator==(const Channel& a, const Channel& b);
inline bool operator!=(const Channel& a, const Channel& b) { return !(a == b); }
bool operator==(const Part& a, const Part& b);
bool operator==(const Pattern& a, const Pattern& b);
bool operator==(const Clip& a, const Clip& b);
bool operator==(const Info& a, const Info& b);
bool operator==(const Markers& a, const Markers& b);

bool songsEqual(const Song& a, const Song& b);

// An empty string when the songs are equal, else a short description of the first difference found, for test
// output and logs.
std::string describeDifference(const Song& a, const Song& b);

// Voices, samples, scripts and the source file are types that other modules define; their content comparison
// belongs to them. These functions are called for two non-null, different pointers. Until a type has its own,
// two objects are equal only when they are the same object.
bool contentEqualVoice(const Voice& a, const Voice& b);
bool contentEqualSample(const Sample& a, const Sample& b);
bool contentEqualScript(const Script& a, const Script& b);
bool contentEqualSource(const SourceFile& a, const SourceFile& b);
// Two graphics tracks are equal when they encode to the same bytes.
bool contentEqualGraphics(const gfx::GtrTrack& a, const gfx::GtrTrack& b);

}  // namespace edifon::core
