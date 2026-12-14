// Transforms of a whole tune: the jobs of Yamaha's small converters (the Master Volume Converter and the SMAF Time
// Controller, docs/research/other-tools.md) and a few more, as pure functions from a Song to a Song.
//
// Each returns the changed song and the list of what it changed, in the form fit uses (Change: a stable code, an
// English message with {0} {1} for the arguments, the arguments apart, the channel, the first tick, how many things,
// the limit that stopped it where there was one). Nothing is changed that is not listed. A transform that has nothing
// to do returns the song as it was and no changes. Transforms can be chained: the result of one is the input of the
// next. The rules, with the passages of the old tools they come from and what has not been compared with the old
// tools' output, are in docs/spec/transforms.md.
//
// Codes of the changes (the lists in the .cpp say which arguments each has):
//   loudness.master, loudness.channel, loudness.points, loudness.limit, loudness.none
//   trim.range, trim.cut, trim.dropped, trim.carried, trim.empty, trim.flattened
//   silence.added
//   fade.range, fade.channel, fade.steps, fade.flattened
//   speed.scaled, speed.limit
//   transpose.channel, transpose.folded
//   tidy.channel, tidy.points, tidy.voices, tidy.notes
#pragma once
#include <vector>

#include "core/convert/fit.h"
#include "core/model/song.h"

namespace edifon::core {

struct TransformResult {
    Song song;
    std::vector<Change> changes;
};

// Whether a transform that joins the patterns of a tune into one (trimSong and fadeOut) has anything to join: more than one pattern or
// clip, or a clip that does not start at the beginning and run all of its pattern. The others (loudness, speed, transposing, tidying,
// silence) keep the patterns as they are.
bool hasPatternStructure(const Song& song);

// --- loudness -----------------------------------------------------------------------------------------------------

// What carries the loudness. Yamaha's converter changes the channel volumes of an MA-2 file and the master volume of
// an MA-3, MA-5 and MA-7 file; the master volume is what the song keeps in Song::masterVolume.
enum class LoudnessCarrier : std::uint8_t {
    Auto,            // by the song's chip
    MasterVolume,
    ChannelVolumes,  // every channel that plays: its starting volume and every point of its volume lane
};

struct LoudnessOptions {
    // Relative: every volume value goes up or down by this many decibels, -60 to 60 (the range of the converter). The
    // volume scale is the one of the chips: 40 log of the value, so that -12 dB halves a value (assumed from the
    // converter's log, see transforms.md).
    double db = 0.0;
    // Absolute: set values instead. A value of -1 leaves it alone. masterValue is the master volume; channelValue sets
    // the volume of every channel that plays and every point of its lane, as "all channels" of the converter does;
    // channelValues sets single channels (index = channel), and wins over channelValue for those.
    bool absolute = false;
    int masterValue = -1;
    int channelValue = -1;
    std::vector<int> channelValues;
    LoudnessCarrier carrier = LoudnessCarrier::Auto;
    // On a chip whose loudness is carried by the master volume, recorded sound (audio) channels keep their own volume;
    // this makes them follow the change too, so that the whole tune gets quieter or louder together. Not what the old
    // converter did as far as its manual says (it does not mention them).
    bool audioChannels = true;
};

// A volume value after a change of dB, within 0 to 127: round(value x 10^(dB / 40)).
int volumeAfterDb(int value, double db);

TransformResult changeLoudness(const Song& song, const LoudnessOptions& options);

// --- time ---------------------------------------------------------------------------------------------------------

enum class TimeUnit : std::uint8_t { Milliseconds, Bars, Ticks };

// Keeps a range of the tune. Bars are counted from 1 and both ends are included (from bar 3 to bar 6 keeps four bars).
// In the other units to is the end (not included); a negative to means the end of the tune. Notes that cross a cut are
// shortened to it; what a controller and a voice were at the start of the range is carried to its first tick. The song
// comes back as one pattern (the patterns are flattened: a range of a tune does not have to start where a pattern
// does), with the tempo and the meter of the range.
struct TrimOptions {
    TimeUnit unit = TimeUnit::Milliseconds;
    double from = 0.0;
    double to = -1.0;
};
TransformResult trimSong(const Song& song, const TrimOptions& options);

// Silence at the start, in milliseconds at the tempo of the start: everything moves later, the starting state of the
// channels is what sounds in the silence. (STC's time gap; where it puts it is not said in its manual, see transforms.md.)
TransformResult addSilence(const Song& song, double milliseconds);

// A fade out over the last milliseconds of the tune, in a number of steps of channel volume: the volume of each channel
// that plays in the period goes down in equal steps to 0, never above what the tune had there. The tune becomes one
// pattern, as with trimSong.
struct FadeOptions {
    double milliseconds = 5000.0;  // STC's default
    int steps = 12;                // STC's default, 1 to 127
};
TransformResult fadeOut(const Song& song, const FadeOptions& options);

// Plays the tune faster (above 100) or slower: every tempo goes by 100 / percent, 10 to 1000 percent. The ticks, so the
// notes' places in bars, stay.
TransformResult changeSpeed(const Song& song, double percent);

// Moves the notes of melody channels by semitones (-120 to 120). Drum, recorded sound and speech channels stay. A key
// that would leave 0 to 127 moves by octaves to the nearest place inside, and is counted.
TransformResult transposeSong(const Song& song, int semitones);

// Merges voices that have the same parameters and place into the first of them (what tidySong does with them). target[i] is where
// voice i went. Returns how many were merged; the list is replaced only when some were.
long long mergeEqualVoices(std::vector<std::shared_ptr<const Voice>>* voices, std::vector<int>* target);

// --- tidying ------------------------------------------------------------------------------------------------------

struct TidyOptions {
    bool emptyChannels = true;      // a channel with no note anywhere loses its parts and goes back to the default
    bool redundantControls = true;  // a lane point that repeats the value of the point before it
    bool duplicateVoices = true;    // equal voices of the song become one
    bool zeroLengthNotes = true;    // notes with no length
};
TransformResult tidySong(const Song& song, const TidyOptions& options = TidyOptions());

}  // namespace edifon::core
