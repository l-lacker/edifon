#include "app/windows/patternize/pattern_names.h"

#include <cstdio>

namespace edifon::app::patternize {

namespace {

std::string format1(const std::string& f, const char* s) {
    char out[200];
    std::snprintf(out, sizeof out, f.c_str(), s);
    return out;
}

std::string formatBars(const std::string& f, int a, int b) {
    char out[200];
    std::snprintf(out, sizeof out, f.c_str(), a, b);
    return out;
}

}  // namespace

int patternPaletteIndex(int pattern) {
    // orange, blue, green, violet, red, teal, yellow, pink, then the paler ones
    static const int kOrder[16] = {2, 1, 0, 4, 3, 5, 6, 7, 8, 10, 12, 13, 11, 9, 14, 15};
    return kOrder[((pattern % 16) + 16) % 16];
}

std::string letterOf(int index) {
    std::string s(1, (char)('A' + index % 26));
    if (index >= 26) s += std::to_string(index / 26 + 1);
    return s;
}

std::vector<std::string> patternNames(const core::PatternizeResult& r, const NameWords& w) {
    std::vector<std::string> names;
    if (!r.ok) return names;
    names.resize(r.song.patterns.size());
    // the first and the last block of each group, and how many blocks a group has
    int first[2] = {-1, -1}, last[2] = {-1, -1}, count[2] = {0, 0};
    for (std::size_t i = 0; i < r.blocks.size(); i++) {
        const int g = r.blocks[i].group == 1 ? 1 : 0;
        if (first[g] < 0 || r.blocks[i].start < r.blocks[(std::size_t)first[g]].start) first[g] = (int)i;
        if (last[g] < 0 || r.blocks[i].start >= r.blocks[(std::size_t)last[g]].start) last[g] = (int)i;
        count[g]++;
    }
    int letters[2] = {0, 0};
    std::vector<bool> named(names.size(), false);
    for (std::size_t i = 0; i < r.blocks.size(); i++) {
        const core::PatternBlock& b = r.blocks[i];
        const std::size_t p = (std::size_t)b.pattern;
        if (p >= names.size() || named[p]) continue;
        named[p] = true;
        const int g = b.group == 1 ? 1 : 0;
        const bool drums = g == 1;
        const int uses = p < r.patternUses.size() ? r.patternUses[p] : 1;
        if (uses > 1) {
            names[p] = format1(drums ? w.drumPart : w.part, letterOf(letters[g]++).c_str());
        } else if (count[g] == 1 && b.bar == 1 && !drums) {
            names[p] = w.whole;
        } else if ((int)i == first[g] && b.bar == 1 && count[g] > 1) {
            names[p] = drums ? w.drumIntro : w.intro;
        } else if ((int)i == last[g] && count[g] > 1 && b.bar + b.bars - 1 >= r.bars) {
            names[p] = drums ? w.drumEnding : w.ending;
        } else if (b.bars <= 1) {
            names[p] = formatBars(drums ? w.drumBar : w.bar, b.bar, 0);
        } else {
            names[p] = formatBars(drums ? w.drumBars : w.bars, b.bar, b.bar + b.bars - 1);
        }
    }
    for (std::size_t p = 0; p < names.size(); p++)
        if (!named[p]) names[p] = (int)p >= r.patterns ? w.silence : formatBars("%d", (int)p + 1, 0);
    return names;
}

}  // namespace edifon::app::patternize
