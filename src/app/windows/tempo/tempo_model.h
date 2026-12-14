// The tempo and the bars of a tune that knows only milliseconds, as the "Tempo and bars of this tune" dialog chooses
// them: what the detector guessed and how sure it is, the other tempos it weighed, the user's choice of tempo, meter
// and where bar 1 begins, tapping along, how well the notes sit on a choice's beats, and applying a choice without
// moving any event in real time (core::applyTempo). Nothing here knows Dear ImGui; the tests are in
// tests/app/test_tempo_model.cpp.
#pragma once
#include <cstdint>
#include <string>
#include <vector>

#include "core/convert/tempo_detect.h"
#include "core/model/song.h"

namespace edifon::app::tempo {

// The tempos a user may choose: what a tick of a SMAF's grid allows (core/model/time.h) up to a very fast tune.
constexpr double kMinBpm = 40.0;
constexpr double kMaxBpm = 400.0;
double clampBpm(double bpm);

struct Choice {
    double bpm = 120.0;               // quarter notes per minute
    std::int64_t firstBarMicros = 0;  // where bar 1 begins, in real time from the start
    int numerator = 4;                // 2/4, 3/4, 4/4 or 6/8
    int denominator = 4;
};
bool operator==(const Choice& a, const Choice& b);
inline bool operator!=(const Choice& a, const Choice& b) { return !(a == b); }

// The meters offered, in the order of the chooser.
struct Meter {
    int numerator, denominator;
};
const std::vector<Meter>& meters();

// What the detector says about a song as it is now (in real time, whatever its tempo map), and the choice it
// suggests: the guess when it found one, else the song's own tempo with bar 1 at the start.
struct Reading {
    core::TempoGuess guess;
    Choice suggested;
    std::vector<double> candidates;  // tempos for buttons: the guess and its runners-up, whole numbers, distinct, slow to fast
    std::vector<core::TimedNote> notes;
    std::int64_t firstNoteMicros = 0;
    std::int64_t endMicros = 0;      // where the last note ends
    std::int64_t gridMicros = 4000;  // the file's time step
};
Reading readSong(const core::Song& song);

// How sure the detector was, in four steps for words: sure, fairly sure, unsure, and below the importer's threshold.
enum class Certainty { Sure, Likely, Unsure, NotTold };
Certainty certainty(const core::TempoGuess& guess);

// The length of one beat of the meter (a quarter in x/4, an eighth in 6/8) and of a bar, in microseconds.
double beatMicros(const Choice& c);
double barMicros(const Choice& c);

// A line of the strip under the notes.
struct GridLine {
    std::int64_t micros = 0;
    bool bar = false;  // a bar line, else a beat
    int barNumber = 0; // for bar lines: 1 for bar 1, 0 or less for the pickup before it
};
// The beat and bar lines of a choice from "from" to "to" (micros), at most maxLines of them.
std::vector<GridLine> gridLines(const Choice& c, std::int64_t from, std::int64_t to, std::size_t maxLines = 2000);

// Bar 1 moved by whole beats; it stays inside the tune (from 0 to the end of the last note).
Choice nudgeBar(const Choice& c, int beats, std::int64_t endMicros);

// The share of note starts (0 to 1) that sit on a sixteenth or an eighth-note triplet of the choice's quarter notes,
// counted from bar 1, within half the file's time step: a right tempo and bar 1 put almost every note on it.
double onGridShare(const std::vector<core::TimedNote>& notes, const Choice& c, std::int64_t gridMicros);

// The guess that core::applyTempo takes for a choice. A choice that keeps the detector's tempo and bar 1 keeps its
// changes of tempo too; any other choice is one tempo for the whole tune.
core::TempoGuess toGuess(const Choice& c, const Reading& r);

// Gives the song the choice's tempo and bars. No note, control point, voice change, clip or marker moves in real
// time (to the nearest tick); the song's file grid stays as it was.
void apply(core::Song& song, const Choice& c, const Reading& r);

// Tapping along: the tempo of the taps, from the intervals between the last few. A pause of more than two seconds
// starts again.
class Tapper {
public:
    void tap(double seconds);
    void reset();
    int taps() const { return (int)times_.size(); }
    // 0 until two taps; else the tempo, clamped to kMinBpm to kMaxBpm.
    double bpm() const;

private:
    std::vector<double> times_;
};

// A typed tempo: a number from kMinBpm to kMaxBpm, a comma taken as a point. False for anything else.
bool parseBpm(const std::string& text, double* bpm);

}  // namespace edifon::app::tempo
