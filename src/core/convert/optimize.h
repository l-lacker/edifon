// One step from a MIDI file to a ringtone that a chip plays well: the fit, plus what a careful arranger would do by
// hand so that a heavy tune goes under the chip's limits with the least heard loss.
//
// PsmPlayer 5.5 did this for the handsets of its time with a page of options per target (docs/research/psmplay.md 5.3
// and 6.3): it cut the rest at the start, kept the higher notes of a chord, dropped controllers and bends finer than the
// chip or the ear needs, and cut the tune off where the file reached its size. Here the same aims are met by measuring: a step
// goes further only while the tune is still over a limit, and every alteration is listed as a Change like the fit's.
//
//   1. rests       whole bars without a note before the first one and after the last one go
//   2. overlaps    a note that starts while its own key still sounds on the channel ends the earlier one (the chips tie
//                  such notes into one)
//   3. fit         fitSong with KeepMelody: the melody, the bass and the beat stay when notes must go. On MA-3 and MA-5
//                  in the mode of 32 notes of 2 operators when the mode of 16 would lose too many
//   4. voices      more voices than a file of the chip defines (MA-2: 16): the least used play the nearest one of the
//                  same family instead
//   5. controllers points that repeat a value, that nothing sounds under, or that differ from the last kept one by less
//                  than can be heard go. Where the tune sends more data a second than the chip takes, and everywhere
//                  while the file is over the size asked for, the step is coarser (four levels)
//   6. size        doubled notes go, and on request the tune is cut at a bar line, while the file is too big
//
// The numbers behind each step, with their sources, are in docs/spec/fit.md 7.
#pragma once
#include <functional>
#include <vector>

#include "core/convert/fit.h"
#include "core/model/song.h"

namespace edifon::core {

struct OptimizeOptions {
    bool rests = true;
    bool overlaps = true;
    bool voices = true;
    bool controls = true;
    // MA-3 and MA-5 in the mode of 16 FM notes: take the mode of 32 notes of 2 operators when that saves much of the tune.
    bool twoOperators = true;
    // The most bytes the file may have; 0 = the chip's own limit where it has one. Needs fileBytes.
    long long maxBytes = 0;
    bool cutToSize = false;  // cut the tune at a bar line when nothing else brings it under maxBytes
    // The size of the file the song makes, or -1 when it cannot be made. Called a few times (up to about 20 with
    // cutToSize). Null: the size is not looked at.
    std::function<long long(const Song&)> fileBytes;
    // Asked between the steps; true ends the work early, and the result is then of no use. Null: never.
    std::function<bool()> cancelled;
    // The fit's own switches. The polyphony policy starts as KeepMelody; maxNotes sets fewer notes than the chip plays.
    FitOptions fit;

    OptimizeOptions() { fit.polyphonyPolicy = PolyphonyPolicy::KeepMelody; }
};

// The numbers a person compares before and after.
struct OptimizeNumbers {
    long long notes = 0;
    long long controls = 0;       // control points, bends included
    int polyphony = 0;            // the most notes at once
    double averageDensity = 0.0;  // bytes of events a second
    double peakDensity = 0.0;     // in the busiest second
    long long fileBytes = -1;     // -1: not asked for, or the file cannot be made
    double lengthMs = 0.0;
};

struct OptimizeResult {
    Song song;
    std::vector<Change> changes;
    OptimizeNumbers before, after;  // before: the song as it was given, for its own chip
    int level = 1;                  // how coarse the controllers became outside the busy places: 1 (not to be heard) to 4
    long long maxBytes = 0;         // the size that was aimed at, 0 = none
    bool tooBig = false;            // the file is still over it
};

OptimizeResult optimizeSong(const Song& song, const Target& target, const OptimizeOptions& options = OptimizeOptions());

OptimizeNumbers numbersOf(const Song& song, const std::function<long long(const Song&)>& fileBytes);

}  // namespace edifon::core
