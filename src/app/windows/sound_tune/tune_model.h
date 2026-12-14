// "Ringtone from a sound": what the guided dialog decides without drawing anything. A recording is cut to the part
// to keep, made mono or loud, faded, and fitted to a chip at one of three named qualities; the numbers that
// the dialog shows (the length, the size of the finished file, what the chip cannot hold) are worked out here by
// arithmetic, so that they follow every change of an option at once, and the tune that opens is made here: a new
// untitled song with one sound channel whose first note starts the sample.
//
// The SMAF writer is not part of this: the song holds the sample and the note; File > Export finishes the job.
#pragma once
#include <cstdint>
#include <string>
#include <vector>

#include "app/windows/samples/sample_model.h"
#include "core/audio/pcm.h"
#include "core/audio/smafwave.h"
#include "core/model/sample.h"
#include "core/model/song.h"

namespace edifon::app::soundtune {

using core::audio::Sound;
using samples::Translate;
using samples::noTranslation;

enum class Quality { Smaller, Balanced, Best };
const int kQualityCount = 3;

struct Options {
    core::Target target;          // the phone's chip, as chosen (MA-3 FM16 until the user says otherwise)
    Quality quality = Quality::Balanced;
    bool stereo = false;          // two channels where the chip can
    std::size_t first = 0;        // the part to keep, in frames of the recording
    std::size_t count = 0;        // 0 frames: nothing is kept
    int fadeInMs = 0;             // 0: no fade
    int fadeOutMs = 0;
    bool loud = false;            // make the part as loud as it can be
};

// The chips a ringtone can be made for: MA-2, MA-3, MA-5 and MA-7 (nothing writes MA-1 yet).
bool chipUsable(core::Chip chip);
// The kind of wave the chip's tune holds: the audio track of an MA-2, a stream of the later chips.
core::audio::WaveTarget waveTargetOf(const core::Target& target);
bool stereoPossible(const core::Target& target);

// What a quality means on a chip: always 4-bit ADPCM, at the rate and channels given.
struct QualityInfo {
    std::uint32_t rate = 8000;
    int channels = 1;
    double bytesPerSecond = 0.0;
};
QualityInfo qualityInfo(const core::Target& target, Quality quality, bool stereo);
const char* qualityName(Quality quality);         // English: "Smaller", "Balanced", "Best"
const char* qualityDescription(Quality quality);  // one sentence

// The longest a single sound of the chip can be, in seconds, or a negative number when nothing limits it.
double longestSoundSeconds(const core::Target& target, std::uint32_t rate, int channels);

// The part kept, with the changes made to it, at the recording's own rate. The fit to the chip (resampling) is made
// when the sample is encoded, not here.
Sound makeSound(const Sound& source, const Options& options);
// The sample for the song: the made sound with how the chip wants it.
core::Sample makeSample(const Sound& made, const Options& options, const std::string& name);

struct Summary {
    bool canMake = false;
    std::string blocker;                 // why not, one sentence (translated), when canMake is false
    double seconds = 0.0;                // what the ringtone will play: the part, cut where the chip cuts it
    std::uint64_t waveBytes = 0;         // the wave as the file holds it
    std::uint64_t fileBytes = 0;         // the finished file, about
    std::uint32_t rate = 0;
    int channels = 1;
    std::vector<std::string> sayings;    // what the chip cannot hold, and other heads-up, in plain sentences
};
// All of it by arithmetic, so that it can follow every change of an option; no sound is rendered.
Summary summarize(const Sound& source, const Options& options, Translate tr = noTranslation);
// The same sizes measured: the sample is really fitted to the chip. For tests and for the last check.
std::uint64_t measuredWaveBytes(const Sound& source, const Options& options);

// A new untitled tune for the chip with one sound channel (role Audio) whose note, at the start, plays the sample for
// as long as it lasts. The name becomes the tune's title.
core::Song makeTune(const Sound& source, const Options& options, const std::string& name);

// When a recording is chosen, the part kept at first is its start, up to this many seconds: a ringtone is short.
const double kDefaultKeepSeconds = 30.0;
void defaultPart(const Sound& source, Options* options);

// About what a finished file holds besides the wave: the header, the contents information, the sequence.
const std::uint64_t kFileOverheadBytes = 350;

}  // namespace edifon::app::soundtune
