// The piano roll's tools for notes, the ones FL Studio users reach for: quantize, legato, transpose, velocities,
// lengths, strum, arpeggio, chop, flip. Each acts on the selected notes, or on all notes when none is selected,
// and returns the whole list in the part's order with the flags carried along (new notes take the flags of the
// note they came from), so that the window makes one undoable edit of it. Nothing here knows Dear ImGui; the tests
// are in tests/app/test_roll_tools.cpp.
#pragma once
#include <cstdint>
#include <vector>

#include "app/windows/piano_roll/roll_model.h"

namespace edifon::app::roll {

// Which notes a tool acts on: true for the selected ones, or for all when none is selected.
std::vector<bool> toolTargets(const Notes& n);

// Starts towards the snap grid by strength percent (100 = onto it); with ends, the ends as well.
Notes quantize(const Notes& n, Tick step, int strengthPercent, bool ends);

// Every note lengthened, or shortened, to the start of the next note after it (notes that start together, a chord,
// end together). The last ones keep their length.
Notes legato(const Notes& n);
// Only shortens: no note lasts past the start of the next one.
Notes cutOverlaps(const Notes& n);

// Moves by semitones. keepInRange folds notes that would leave lowKey..highKey back by octaves (and clamps them
// when the range is narrower than an octave); without it notes stop at keys 0 and 127.
Notes transpose(const Notes& n, int semitones, bool keepInRange, int lowKey, int highKey);

Notes scaleVelocities(const Notes& n, int percent);
Notes setVelocities(const Notes& n, int velocity);
// From "from" at the first note to "to" at the last, by their place in time (a crescendo or a diminuendo).
Notes rampVelocities(const Notes& n, int from, int to);
// Each velocity moved by up to "amount" either way; the same seed gives the same result.
Notes randomizeVelocities(const Notes& n, int amount, std::uint32_t seed);

// Lengths times num / den (2/1 doubles, 1/2 halves); never shorter than a tick.
Notes scaleLengths(const Notes& n, int num, int den);
Notes setLengths(const Notes& n, Tick length);
// Stretches the notes in time from the first one's start: starts and lengths times percent / 100.
Notes stretch(const Notes& n, int percent);

// The notes of each chord start one after another, "perNote" ticks apart, from the lowest up (or from the highest
// down); each still ends where it did.
Notes strum(const Notes& n, Tick perNote, bool downwards);

enum class ArpMode { Up, Down, UpDown };
// Each chord becomes a run of its keys, one every "step" ticks, for as long as the chord lasted. Single notes stay.
Notes arpeggio(const Notes& n, Tick step, ArpMode mode);

// Each note cut into pieces "step" ticks long (the last one may be shorter).
Notes chop(const Notes& n, Tick step);

// Mirrors the notes in time (the first becomes the last) or in pitch (the highest becomes the lowest).
Notes flipTime(const Notes& n);
Notes flipPitch(const Notes& n);

}  // namespace edifon::app::roll
