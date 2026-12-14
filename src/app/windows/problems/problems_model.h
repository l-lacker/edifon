// What the Problems window and the toolbar's light decide, without Dear ImGui so that it is tested on its own:
// when the checks run again, how a message is worded, where a double click goes, which rows a filter shows, what
// "fix all" does.
//
// The checks cost a fraction of a millisecond for a small tune and about 50 ms for twenty thousand notes (debug
// build, tests/core/check/test_check_speed.cpp). The cache therefore runs them at once after an edit when the last
// run was quick, and otherwise waits until the song has been still for a moment, always showing the last result
// meanwhile. A drag is a gesture of the document and never runs them: the result of the last still moment stays.
#pragma once
#include <cstdint>
#include <string>
#include <vector>

#include "core/check/check.h"
#include "core/model/song.h"

namespace edifon::app::problems {

struct Result {
    bool valid = false;
    std::uint64_t revision = 0;  // of the document the issues were made for
    core::Target target;
    std::vector<core::Issue> issues;  // worst first
    core::Polyphony polyphony;
    core::Density density;
    int errors = 0, warnings = 0, advice = 0;
    int fixable = 0;
    double milliseconds = 0.0;  // how long the checks took
};

class Cache {
public:
    static constexpr double kSettleSeconds = 0.15;  // how still the song must be before a slow check runs
    static constexpr double kQuickMs = 8.0;         // a check this fast runs at once

    // Called once a frame. now is a time in seconds on any clock that only goes forward. Returns true when a new
    // result replaced the old one.
    bool update(const core::Song& song, std::uint64_t revision, bool inGesture, double now);
    // Runs the checks now (after a fix, or when the interface needs the answer at once).
    void refresh(const core::Song& song, std::uint64_t revision);

    const Result& result() const { return result_; }
    // The song has changed since the result was made: the result is out of date and a frame is wanted to catch up.
    bool stale() const { return result_.valid && seen_ != result_.revision; }
    int runs() const { return runs_; }
    // For tests: how fast a check must have been to run at once after an edit.
    void setQuickLimitMs(double ms) { quickMs_ = ms; }

private:
    double quickMs_ = kQuickMs;
    Result result_;
    std::uint64_t seen_ = 0;
    double changedAt_ = 0.0;
    int runs_ = 0;
};

typedef const char* (*Translate)(const char*);

// The sentence of an issue: its English text translated by translate, with the arguments put in afterwards. The
// arguments are numbers, names of chips and times, which stay as they are.
std::string sentence(const core::Issue& issue, Translate translate);

// The pieces of "Channel 3, bar 12": the window words them in the user's language.
struct PlaceParts {
    bool hasChannel = false;
    int channel = 0;     // from 1
    std::string name;    // the channel's own name, may be empty
    bool hasTime = false;
    int bar = 1;
};
PlaceParts placeParts(const core::Song& song, const core::Place& place);

// What a double click on a row selects and where it moves the play position (-1: leave as it is).
struct Destination {
    int channel = -1;
    int pattern = -1;
    core::Tick tick = -1;
};
Destination destination(const core::Place& place, bool songMode);

// Which rows the three filters show, in the order of the issues.
std::vector<int> visibleRows(const Result& result, bool errors, bool warnings, bool advice);

// Counts and the worst issue (null when there is none).
const core::Issue* worstIssue(const Result& result);

enum class Light { Off, Good, Amber, Red };
Light lightOf(const Result& result);

// The song with all fixes applied one after another, and how many were. An issue whose fix changes nothing counts.
// The checks run again after each round and what can still be fixed is fixed, up to kFixRounds rounds.
const int kFixRounds = 4;
core::Song applyAllFixes(const core::Song& song, const Result& result, int* applied);

}  // namespace edifon::app::problems
