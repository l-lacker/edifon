// Names for the patterns that "Find the patterns" makes (src/core/convert/patternize.h), by what they are when that
// can be told: a pattern that plays more than once is a part with a letter, as in a song's form (A, B, ...); one that
// plays once is the intro when the tune starts with it, the ending when the tune ends with it, else the bars it
// covers. Drum patterns, when the drums are kept apart, say so. The words come in translated, so that this file needs
// neither Dear ImGui nor the translation tables.
#pragma once
#include <string>
#include <vector>

#include "core/convert/patternize.h"

namespace edifon::app::patternize {

struct NameWords {
    // each takes what its English text shows: %s a letter, %d bar numbers
    std::string part = "Part %s";
    std::string drumPart = "Drums %s";
    std::string intro = "Intro";
    std::string drumIntro = "Drum intro";
    std::string ending = "Ending";
    std::string drumEnding = "Drum ending";
    std::string bar = "Bar %d";
    std::string bars = "Bars %d to %d";
    std::string drumBar = "Drums, bar %d";
    std::string drumBars = "Drums, bars %d to %d";
    std::string whole = "The whole tune";
    std::string silence = "Silence at the end";
};

// One name per pattern of result.song; empty when the result is not ok.
std::vector<std::string> patternNames(const core::PatternizeResult& result, const NameWords& words = NameWords());

// A, B, ..., Z, then A2, B2, ...
std::string letterOf(int index);

// The colour a found pattern gets, as a number of the theme's channel palette (ui::channelColor): an order in which
// patterns next to each other differ in hue. The playlist's automatic colours put two greens at patterns 2 and 3.
int patternPaletteIndex(int pattern);

}  // namespace edifon::app::patternize
