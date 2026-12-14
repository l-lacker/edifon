// The tempo of a tune that knows only milliseconds.
//
// A SMAF file has no tempo: its events sit on a grid of 4, 5, 10 or 20 milliseconds. Almost every such file was made
// from a MIDI file that had one, so apart from the rounding to the grid the note starts fall on fractions of beats.
// detectTempo finds the beats; applyTempo gives a song that was imported at 125 beats per minute (one tick per
// millisecond) its musical time without moving any event in real time.
//
// How it works (details and measurements: docs/spec/tempo-detect.md):
//  1. The note starts are merged into onsets (a chord is one onset).
//  2. The lattice: the coarsest regular grid of times that the onsets sit on. A fast Fourier transform of the onset
//     train shows, for every rate, how many onsets agree on one phase. The lowest rate that is nearly as good as the
//     best one is the lattice (a sixteenth note, an eighth-note triplet, a quarter note, depending on the tune); the
//     file's rounding is part of the model, since it limits how well any rate can agree and how fast a rate can be
//     asked for. The rate is then refined on the whole tune, which pins it to a small fraction of a grid step.
//  3. The beat is a whole number of lattice steps (1, 2, 3, 4, 6, 8, ...) or a part of one. Which one is a question of
//     what a musician would write: a tempo around 110 beats per minute is preferred, 70 to 180 is the range where
//     half and double are decided in favour of the one inside it, and accents (loud, long and drum notes) on the beats
//     break ties.
//  4. The phase of the beat, the meter (3/4 against 4/4 from the accents on the beats) and where the first bar starts.
//  5. A tune that does not fit one tempo is cut where two tempos explain it clearly better.
#pragma once
#include <cstdint>
#include <vector>

#include "core/model/song.h"
#include "core/smf/smf.h"

namespace edifon::core {

struct TimedNote {
    std::int64_t startMicros = 0;
    std::int64_t lengthMicros = 0;
    std::uint8_t channel = 0;
    std::uint8_t velocity = 100;
    bool drum = false;
};

struct TempoDetectOptions {
    std::int64_t gridMicros = 4000;  // the file's time step; each time was rounded to a multiple of it
    double minBpm = 40.0;            // never below 40: see model/time.h
    double maxBpm = 300.0;
    double preferredLowBpm = 70.0;   // half or double of a tempo is chosen so that it falls inside this range
    double preferredHighBpm = 180.0;
    bool detectChanges = true;       // look for a change of tempo in the middle
    int maxRunnersUp = 5;
};

// One stretch of a tune with its own tempo.
struct TempoSegment {
    std::int64_t startMicros = 0;       // where it begins; 0 for the first
    std::uint32_t microsPerQuarter = 500000;
    std::int64_t firstBeatMicros = 0;   // a beat at or after startMicros (the beat grid is firstBeatMicros + k * tempo)
    std::int64_t firstBarMicros = 0;    // the first beat that starts a bar, at or after startMicros
    double fit = 0.0;                   // the share of its onsets that sit on its lattice within the file's rounding
};

struct TempoCandidate {
    std::uint32_t microsPerQuarter = 500000;
    double share = 0.0;  // how much of the belief is on it (the shares of all candidates add up to 1)
};

struct TempoGuess {
    bool found = false;  // false when there are too few notes to say anything
    std::uint32_t microsPerQuarter = 500000;  // the tempo of the first segment
    std::int64_t firstBeatMicros = 0;
    std::int64_t firstBarMicros = 0;          // where the first full bar begins; the notes before it are a pickup
    int meterNumerator = 4;                   // 3 or 4
    int meterDenominator = 4;
    double confidence = 0.0;                  // 0 to 1, see kTempoConfidenceThreshold
    std::vector<TempoSegment> segments;       // one, or more when a change of tempo was found; segments[0] is the tune's start
    std::vector<TempoCandidate> runnersUp;    // other tempos for the whole tune, best first, not including the answer
};

// Below this confidence the importer keeps 125 beats per minute. A short tune (8 to 23 onsets) that sits exactly on one
// lattice is given 0.45: see step 7 of docs/spec/tempo-detect.md. 0.4 is just under the lowest confidence of a right
// answer in the test set (a tune of 12 notes, 0.43); the wrong answers there (a jingle of 20 notes and a tune that was
// not quantised) have 0.76 and 0.57, so the confidence cannot reject them and no higher threshold would help without
// losing right answers. See docs/spec/tempo-detect.md.
extern const double kTempoConfidenceThreshold;

TempoGuess detectTempo(const std::vector<TimedNote>& notes, const TempoDetectOptions& options = TempoDetectOptions());

// The notes of a song in real time, as detectTempo takes them: from the flattened channels, the song's own tempo map,
// drum channels marked.
std::vector<TimedNote> timedNotesOf(const Song& song);

// What a MIDI file's own tempo says about a tune, for measuring the detector: the tempo in force at most of the note starts
// (a tempo that holds only before the first note, like the setup measure of Yamaha's guidelines, does not count) and how
// many different ones the notes see.
struct SmfTempoTruth {
    double bpm = 0.0;
    std::size_t distinctTempos = 0;
};

// The notes of a MIDI file in real time with its own tempo map, each time rounded to a multiple of gridMicros as a SMAF
// would have it; channel 10 is marked as drums. This is the input of the detector with the tempo taken away.
std::vector<TimedNote> timedNotesOfSmf(const smf::File& file, std::int64_t gridMicros, SmfTempoTruth* truth = nullptr);

struct TempoApplied {
    std::size_t notes = 0;     // notes in all patterns
    std::size_t onGrid = 0;    // how many start on a sixteenth or an eighth-note triplet of the bar's beats, within the rounding of the file's grid
    double fit() const { return notes == 0 ? 0.0 : (double)onGrid / (double)notes; }
};

// Gives a song whose times are milliseconds (imported at 125 beats per minute, one tick per millisecond) its musical
// time: the tempo map and the meter of the guess, and every note, control point, voice change, raw event, clip and
// marker moved so that its real time is the one it had, to the nearest tick. The song's timebase (Target::timebaseMs)
// is the grid the real times were on: after the move, every event's time rounded to that grid is what it was, because a
// tick is shorter than half a grid step from 40 beats per minute up. Does nothing when the guess found nothing.
TempoApplied applyTempo(Song& song, const TempoGuess& guess);

}  // namespace edifon::core
