// The checks: what is wrong with a song for its target, in plain words, where, and how to fix it.
//
// Yamaha's tools refused to save a file that broke a chip's rules, with cryptic messages, and left the user to
// compute things by hand. checkSong looks at the song as it sounds (flatten) and returns issues the interface can
// show, jump to and, where there is a fix, repair with one click. The limits come from core/target; the rules are
// in docs/spec/targets.md and docs/spec/checks.md, each with its source.
//
// Severity: Error = the file would not play or the tool refused it; Warning = it plays but not as written, or a
// guideline is broken; Advice = worth knowing. Where two documents disagree the stricter reading is a Warning, never
// an Error, until the emulator has been asked.
//
// Rules are switched off by code prefix: disabling "check.density" turns off every rule whose code begins with it.
#pragma once
#include <functional>
#include <string>
#include <utility>
#include <vector>

#include "core/model/song.h"
#include "core/target.h"

namespace edifon::core {

enum class CheckSeverity : std::uint8_t { Advice, Warning, Error };

// Where an issue is; -1 means the field does not apply. tick is song time; pattern and patternTick say where that
// tick is inside a pattern when a clip of the playlist plays it, so that an editor can open the right pattern.
struct Place {
    int channel = -1;
    Tick tick = -1;
    Tick endTick = -1;  // for an issue about a stretch of time
    int key = -1;
    int voice = -1;     // an index of Song::voices, or a count of the song's voices where one is wanted
    int pattern = -1;
    Tick patternTick = -1;
};

// A repair: a sentence for the button, and a function that returns the song with the repair made. The function
// works on whatever song it is given (the user may have edited since), so it looks things up again.
struct Fix {
    std::string description;  // "Shorten the earliest note"
    std::function<Song(const Song&)> apply;
    bool valid() const { return (bool)apply; }
};

struct Issue {
    CheckSeverity severity = CheckSeverity::Warning;
    std::string code;  // stable, lower-case: "check.polyphony.fm"
    Place place;
    long long found = -1;    // the number that was found ...
    long long allowed = -1;  // ... and the number the target allows; -1 when neither applies
    // The sentence in English as a person would say it, with {0}, {1} ... where the arguments go. The English
    // text is the key the interface translates; args are kept apart so that a translation can reorder them.
    std::string message;
    std::vector<std::string> args;
    Fix fix;
};

// The message with its arguments put in.
std::string issueText(const Issue& issue, const char* language = "en");

// Numbers that are not in the song model yet and that the exporter supplies. -1 = not known, so not checked.
struct StreamUse {
    Tick start = 0;
    Tick end = 0;
    int bytesPerSecond = 0;  // see streamBytesPerSecond in core/target.h
};

struct CheckOptions {
    std::vector<std::string> disabled;  // code prefixes of rules to skip

    int densityWindowMs = 1000;         // the tool offers 100, 200, 500, 1000, 1500 or 2000 (UM5 p.63); its default is not stated
    long long voiceMemoryBytes = -1;    // voice parameters, waves and stream reserve in use
    long long fileBytes = -1;           // the size the file would have
    std::vector<StreamUse> streams;     // stream or audio waves as placed in the song

    bool enabled(const char* code) const;
};

// The rules of a SMAF Phrase (Target::phrase 1 or 2), in the place of a chip's limits: what docs/spec/smaf-phrase.md
// says the phrase player and the authoring tools allow. checkSong uses them for a phrase song instead of the chip's.
struct PhraseProfile {
    int level = 1;
    const char* plays = "";          // which phones play it, in plain words
    int channels = 4;                // each plays one note at a time
    int voices = 4;                  // voice chunks the player uses; -1 = not known (L2 files hold more)
    int tickMs = 20;                 // the only time base the player accepts
    int maxTicks = 16511;            // the longest duration or gate one event can hold
    long long maxBytes = 256000;     // the converted size the MA-3 and MA-5 tools allow
    int voiceRamBytes = -1;          // L2: 1792 bytes of voices (FM 2-op 16, FM 4-op 30, PCM 14); -1 = no limit
    int minLengthMs = 21;            // a phrase must last more than one tick
};
PhraseProfile phraseProfile(int level);

// Every issue for the song's own target, most serious first, then by time. Takes about a millisecond for a
// thousand notes and a few tens of milliseconds for twenty thousand (tests/core/check/test_check_speed.cpp).
std::vector<Issue> checkSong(const Song& song, const CheckOptions& options = CheckOptions());

// Does the chip keep changes of this control? Gl121 p.5 (MA-1: modulation only), Gl100_e p.5-9 and um132_e p.58
// (MA-2), GL-L p.8, GL5 p.9, GL7 p.21 (the rest); fine and coarse tune are MA-7 messages (GL7 p.30). Bank select is
// kept everywhere. The rules and the fit (core/convert/fit.h) both ask here.
bool controlKept(Chip chip, ControlId control);

// Changes of a control that do nothing on a channel of this role: volume, expression, modulation, hold, bend and mono
// on a recorded sound channel (GL-L p.12-16, GL5 p.14-20); modulation, hold and mono on a speech channel (GL5 p.14,
// p.16); pitch bend on an MA-2 drum channel (Gl100_e p.9).
bool controlUselessOnRole(Chip chip, ChannelRole role, ControlId control);

// What kind of voice sounds on a channel. This is the one place that decides it: until voices are merged into the
// song, presets count as FM (4 operator for an MA-2 preset of bank LSB 1), a drum channel plays sampled drums on
// every chip that has sampled voices (FM drums on MA-1 and MA-2), an audio channel plays a stream, a speech
// channel is HV.
enum class VoiceClass : std::uint8_t { Fm2Op, Fm4Op, Pcm, Stream, Hv };
VoiceClass voiceClassOf(const Song& song, int channel);

// --- numbers for the toolbar meters ----------------------------------------------------------------------------

struct Polyphony {
    int fm = 0, pcm = 0, stream = 0, hv = 0;  // the highest number of notes sounding at once of each kind
    int total = 0;                            // the highest number of all kinds together
    Tick totalAt = 0;                         // the first time the total reached its highest
    int operators = 0;                        // the highest sum of operators of the FM notes (2 or 4 per note)
};
Polyphony polyphonyOf(const Song& song);

// Notes sounding at a tick (a note sounds from its start up to, not including, its end), all kinds together.
int polyphonyAt(const Song& song, Tick tick);

// The same for every tick of a song, worked out once: a meter asks many times a second about a song that stays the same.
class SoundingNotes {
public:
    SoundingNotes() = default;
    explicit SoundingNotes(const Song& song);
    int at(Tick tick) const;

private:
    std::vector<std::pair<Tick, int>> steps_;  // from this tick on so many notes sound, by tick
};

struct Density {
    double averageBytesPerSecond = 0;
    double peakBytesPerSecond = 0;  // the busiest window of windowMs
    Tick peakAt = 0;                // where that window begins
};
// The documented estimate: a note costs 6 bytes, a controller 3, a voice change 2, a pitch bend 3, a raw message
// its length plus 2, counted at the time of the event. Chips without a density rule are measured the same way.
Density densityOf(const Song& song, int windowMs);
// Bytes per second in consecutive bins of binMs, for drawing; each bin holds what its own events cost.
std::vector<float> densityCurve(const Song& song, int binMs);

}  // namespace edifon::core
