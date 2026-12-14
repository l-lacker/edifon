// Finding the patterns of a tune that has none.
//
// A tune made in Edifon is patterns placed in a playlist. A tune opened from a MIDI file or a ringtone is one long
// pattern, so the pattern tools do not help with it: a change to the chorus has to be made as often as the chorus
// plays. patternize cuts such a tune at bar lines into sections, finds the sections that repeat, makes one pattern
// per distinct section and places a clip wherever it occurs. onePattern goes the other way. Both keep the sound:
// flatten() of the result equals flatten() of the song, which each function checks before it returns, and a result
// that would not sound the same is refused.
//
// The rules:
//   - Bars follow the song's meter from tick 0 (TimeMap::tickOfBar). The sections need not start at the first bar:
//     an upbeat or an intro of a bar or three before the first section is a section of its own, and of the possible
//     starts the one that explains most of the tune is taken.
//   - A section is compared across all its channels at once (one pattern holds every channel of its bars), or, with
//     splitDrums, across the drum channels and across the other channels apart.
//   - Two sections are the same when every channel with something in them has the same notes, controller points,
//     voice changes and raw events, relative to the section's start, and the same state in force at the start: the
//     voice, and the value of every controller the channel uses (volume, pan, expression, bend range, ...), except
//     the ones the section sets itself at its first tick. Tempo and meter belong to the song, not to a pattern, and
//     are not compared.
//   - A note belongs to the section where it starts, with its whole length; one held across the section's end stays
//     with it (the pattern is made long enough for it and its clip overlaps the next one).
//   - A section with nothing in it gets no clip. Runs of sections that occur only once can be joined into one
//     pattern (joinUnique), so that a long unique passage is one pattern and not many.
//   - The tune keeps its length: silence after the last section is a clip of an empty pattern, and a last pattern
//     that would end after the tune's end has a clip that stops there.
//   - What does not sound is not kept: muted clips and patterns no clip plays are left out (and counted).
#pragma once
#include <string>
#include <vector>

#include "core/model/song.h"

namespace edifon::core {

struct PatternizeOptions {
    int sectionBars = 0;      // 1, 2, 4 or 8; 0 = find the length that explains most of the tune with the fewest patterns
                              // (the least bars held in patterns plus clips placed)
    bool splitDrums = false;  // drum channels in patterns of their own
    bool joinUnique = true;   // runs of sections that occur only once become one pattern
    int smallestBars = 1;     // when finding the length: the shortest section to try
};

// A stretch of the tune and the pattern that plays it, for a picture of the tune's form.
struct PatternBlock {
    Tick start = 0, end = 0;
    int pattern = 0;   // index into the result's patterns
    int group = 0;     // 0 the tune (or, with splitDrums, the melody channels), 1 the drum channels
    int bar = 1;       // its first bar, from 1
    int bars = 1;      // how many bars it covers
};

struct PatternizeResult {
    bool ok = false;
    std::string problem;        // English, why nothing was made
    Song song;                  // the tune built of patterns
    int sectionBars = 0;        // the section length used
    int firstBars = 0;          // the bars before the first full section (an upbeat or an intro), a section of their own
    int bars = 0;               // bars of the tune
    int patterns = 0;           // patterns made (the empty one for the tune's end not counted)
    int sections = 0;           // sections with something in them
    int repeatedSections = 0;   // of those, the ones whose pattern occurs more than once
    double repeatedShare = 0.0; // repeatedSections / sections
    int stateDiffers = 0;       // sections with the same events as another but another voice or controller value in force
    int heldAcross = 0;         // notes held across the end of their section
    int mutedClips = 0;         // clips of the song that were muted: they do not sound, so they are not kept
    int unplayedPatterns = 0;   // patterns of the song that no unmuted clip plays: not kept either
    std::vector<PatternBlock> blocks;
    std::vector<int> patternFirstBar;  // per pattern: the bar (from 1) of its first occurrence
    std::vector<int> patternUses;      // per pattern: how many clips play it
    std::vector<int> patternGroup;

    // The result in a few English sentences, for logs and the command line.
    std::string describe() const;
};

PatternizeResult patternize(const Song& song, const PatternizeOptions& options = PatternizeOptions());

// The reverse: the whole tune as one long pattern, placed once. False (and the song unchanged in *out) when the
// result would not sound the same, which should not happen.
bool onePattern(const Song& song, Song* out, std::string* problem = nullptr);

// True when the two songs play the same notes, controller points, voice changes and raw events on every channel.
// difference, when given and they differ, says where first.
bool soundsTheSame(const Song& a, const Song& b, std::string* difference = nullptr);

}  // namespace edifon::core
