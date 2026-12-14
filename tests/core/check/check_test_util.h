// Helpers for the tests of the checks.
#pragma once
#include <string>
#include <vector>

#include "core/check/check.h"
#include "core/model/edit.h"
#include "core/model/song.h"

namespace checktest {

using namespace edifon::core;

inline Target targetOf(Chip chip, int mode = 0, int timebaseMs = 4) {
    Target t;
    t.chip = chip;
    t.fmMode = (std::uint8_t)mode;
    t.timebaseMs = (std::uint8_t)timebaseMs;
    return t;
}

// An empty song at 125 beats per minute, where one tick is one millisecond.
inline Song emptySong(Chip chip, int mode = 0, int timebaseMs = 4) { return makeEmptySong(targetOf(chip, mode, timebaseMs)); }

inline void put(Song& s, int channel, Tick start, Tick length, int key, int velocity = 100) {
    Note n;
    n.start = start;
    n.length = length;
    n.key = (std::uint8_t)key;
    n.velocity = (std::uint8_t)velocity;
    addNote(editPart(s, 0, channel), n);
}

inline void control(Song& s, int channel, ControlId id, Tick tick, int value) { setControl(editPart(s, 0, channel), id, tick, value); }

// Two notes on the grid of a 4 ms timebase: breaks no rule of any target.
inline Song cleanSong(Chip chip, int mode = 0) {
    Song s = emptySong(chip, mode);
    put(s, 0, 400, 400, 60);
    put(s, 0, 1200, 400, 64);
    return s;
}

inline const Issue* find(const std::vector<Issue>& issues, const std::string& code) {
    for (const Issue& i : issues)
        if (i.code == code) return &i;
    return nullptr;
}

inline bool has(const std::vector<Issue>& issues, const std::string& code) { return find(issues, code) != nullptr; }

inline std::string listCodes(const std::vector<Issue>& issues) {
    std::string s;
    for (const Issue& i : issues) s += i.code + " ";
    return s;
}

// The song after the fix of the first issue with this code; the test fails if there is none.
inline Song fixed(const Song& s, const std::string& code) {
    const std::vector<Issue> issues = checkSong(s);
    const Issue* i = find(issues, code);
    if (i == nullptr || !i->fix.valid()) return s;
    return i->fix.apply(s);
}

}  // namespace checktest
