// The tune tools (Tools menu): what the dialog decides without drawing anything. Each tool is one of the transforms
// of core/convert/transform.h, run on a copy of the open tune with the settings of the dialog, so that what it would
// change can be listed and its numbers shown before anything is committed; applying is then one undo step with the
// song the preview already holds.
#pragma once
#include <cstdint>
#include <string>
#include <vector>

#include "core/convert/optimize.h"
#include "core/convert/transform.h"
#include "core/model/song.h"

namespace edifon::app::tunetools {

enum class Tool { Optimize, Loudness, CutFade, Speed, Transpose, Tidy };
const int kToolCount = 6;
const char* toolName(Tool tool);       // English, for the interface to translate: "Loudness"
const char* toolSentence(Tool tool);   // one plain sentence of what it is for
const char* toolUndoLabel(Tool tool);  // the name of the undo step: "Change loudness"

struct Settings {
    // optimise: the chip, the most notes at once (0: all the chip plays) and the most bytes of the file (0: any)
    core::Target target;
    int maxNotes = 0;
    int maxKilobytes = 0;
    bool cutToSize = false;
    bool twoOperators = true;
    // loudness: by decibels, or to a level of the master volume (of the channel volumes on an MA-2)
    bool absolute = false;
    double db = 0.0;
    int level = 100;
    // cut and fade: keep bars fromBar to toBar (both included), silence in front, a fade out in steps
    bool cut = false;
    int fromBar = 1, toBar = 1;
    double silenceMs = 0.0;
    bool fade = false;
    double fadeMs = 5000.0;
    int fadeSteps = 12;
    // speed
    double percent = 100.0;
    // transpose
    int semitones = 0;
    // tidy
    core::TidyOptions tidy;
};
bool sameSettings(const Settings& a, const Settings& b);
// The settings a tool starts from for this tune: all its bars kept, the level it has now.
Settings defaultsFor(const core::Song& song);

// --- facts about a tune ---------------------------------------------------------------------------------------------

double lengthMs(const core::Song& song);
// Bars the tune lasts, counted from 1 (a started bar counts); 0 for an empty tune.
int barCount(const core::Song& song);
bool tuneHasNotes(const core::Song& song);
// The bar whose start line is nearest to a time, from 1.
int nearestBarLine(const core::Song& song, core::Tick tick);
// Puts a kept range right: from 1, to not before from, and not beyond the last bar.
void clampBars(const core::Song& song, int* fromBar, int* toBar);

// The notes of every channel as a strip to draw, at most maxNotes of them (every few are left out when there are more).
struct StripNote {
    core::Tick start = 0, end = 0;
    std::uint8_t key = 60, channel = 0;
};
std::vector<StripNote> stripNotes(const core::Song& song, std::size_t maxNotes);
core::Tick stripLength(const core::Song& song);  // the tune's length, at least one bar

// --- what a tool would do -------------------------------------------------------------------------------------------

struct VolumeRow {
    int channel = -1;  // -1: the master volume
    int before = 0, after = 0;
};

struct TidyCount {
    const char* kind = "";   // English: "Empty channels"
    const char* hint = "";   // one sentence
    bool core::TidyOptions::*flag = nullptr;
    long long count = 0;     // what this kind alone would remove
};

struct Preview {
    core::TransformResult result;   // the tune as it would be, and the changes in the transform's own words
    bool changes = false;           // the tune would differ
    double msBefore = 0.0, msAfter = 0.0;
    double bpmBefore = 0.0, bpmAfter = 0.0;
    std::vector<VolumeRow> volumes; // loudness: every volume that would change
    long long shortenedNotes = 0;   // cut: notes shortened by a cut through them
    long long droppedNotes = 0;     // cut: notes left outside the kept part
    long long outsideChip = 0;      // transpose: notes that would sound outside the keys the chip plays
    std::vector<TidyCount> tidy;    // tidy: what each kind would remove
    core::OptimizeNumbers before, after;  // optimise: what a person compares
    bool tooBig = false;            // optimise: the file is still over the size asked for
};
// Optimising takes longer than the other tools: the dialog has it done on a thread (fit/optimize_job.h) and makes the
// preview of the answer with optimizePreview; preview() runs it at once and leaves the size of the file out.
Preview preview(Tool tool, const core::Song& song, const Settings& settings);
core::OptimizeOptions optimizeOptions(const Settings& settings);
Preview optimizePreview(const core::Song& song, const core::OptimizeResult& result);

// A tune for looking at the dialog: eight bars with a long note that crosses bars, drums, and things to tidy up: a repeated
// controller point, a note with no length and a channel that has only a controller. Used by EDIFON_TUNETOOLS_DEMO and by the tests.
core::Song makeUntidyDemo();

// The tune as a MIDI file, for hearing it through the player's file preview.
std::vector<std::uint8_t> midiBytes(const core::Song& song);

}  // namespace edifon::app::tunetools
