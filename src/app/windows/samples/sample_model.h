// The Samples window's decisions about a sound, kept apart from the drawing so that they can be tested: the
// waveform reduced to one minimum and maximum per pixel column, the view (zoom and scroll) and the selection, the
// time ruler, the tools that edit a sound, what the tune's chip will make of a sound, the numbers and keys that start
// a sound, and putting a sound into the tune. Nothing here knows Dear ImGui.
//
// How a sample and the rest of the tune are linked (this is all there is for now):
//   - Sample::use says how the tune uses it and Sample::waveNumber says which wave it is.
//   - A stream sound (StreamWave) is started by a note on a channel whose role is Audio: key 0..12 starts wave 1..13
//     and key 92..110 starts wave 14..32 (docs/spec/smaf-audio.md, "stream wave sounds when a note-on hits a key").
//   - The wave of a wavetable voice (VoiceWave) is found by the voice's WaveData::waveId, which is the sample's
//     waveNumber, with WaveData::rom false.
//   Nothing yet checks that every note's key has a sample, or that a voice's waveId has one.
#pragma once
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "core/audio/pcm.h"
#include "core/audio/smafwave.h"
#include "core/findings.h"
#include "core/model/sample.h"
#include "core/model/song.h"

namespace edifon::app::samples {

using core::audio::Sound;

// A function that turns an English text into the user's language (ui::T). Formats keep their conversions.
typedef const char* (*Translate)(const char*);
const char* noTranslation(const char* english);

// --- the waveform -------------------------------------------------------------------------------------------------

struct Column {
    std::int16_t lo = 0, hi = 0;
};

// The smallest and largest sample of every block of 16, 256, 4096 ... frames, per channel, so that the minimum and
// maximum over any stretch costs a few dozen reads however long the sound is. It does not keep the sound: every
// function takes it again, and it must be the one the pyramid was built from.
class WavePyramid {
public:
    void build(const Sound& sound);
    // Smallest and largest of the channel over frames [a, b), exact. An empty or outside range gives 0 and 0.
    Column range(const Sound& sound, int channel, std::size_t a, std::size_t b) const;
    // One column for each of count pixels: column i covers frames [first + i * perColumn, first + (i + 1) * perColumn),
    // at least one frame wide. Columns past the end of the sound are 0, 0.
    void columns(const Sound& sound, int channel, double first, double perColumn, int count, std::vector<Column>* out) const;

private:
    struct Level {
        std::vector<std::vector<std::int16_t>> lo, hi;  // by channel
    };
    std::vector<Level> levels_;  // levels_[0] is blocks of 16 frames
};

// --- the view and the selection ----------------------------------------------------------------------------------------

// What part of the sound the picture shows: the frame at its left edge and how many frames a pixel stands for.
struct View {
    double first = 0.0;
    double framesPerPixel = 1.0;
};
const double kMostZoomedIn = 1.0 / 64.0;  // frames per pixel

View fitView(std::size_t frames, double widthPx);
View clampView(View view, std::size_t frames, double widthPx);
// Zooms by the factor (above 1 shows more) and keeps the frame under mouseX where it is.
View zoomAround(View view, double mouseX, double factor, std::size_t frames, double widthPx);
View scrollByPixels(View view, double dx, std::size_t frames, double widthPx);
// The view that shows exactly a range of frames (with a little air).
View viewOfRange(std::size_t first, std::size_t count, std::size_t frames, double widthPx);
double frameAt(const View& view, double x);
double pixelOf(const View& view, double frame);

struct Selection {
    bool has = false;
    std::size_t first = 0;
    std::size_t count = 0;
    std::size_t end() const { return first + count; }
    bool operator==(const Selection& o) const { return has == o.has && (!has || (first == o.first && count == o.count)); }
};
// The selection made by dragging from one frame to another, in either direction, kept inside the sound. Less than
// one frame is no selection.
Selection selectRange(double frameA, double frameB, std::size_t frames);
Selection clampSelection(Selection selection, std::size_t frames);

// --- the time ruler --------------------------------------------------------------------------------------------------

struct RulerTick {
    double seconds = 0.0;
    bool major = false;  // has a label
};
// The smallest 1, 2 or 5 times a power of ten that is at least this long.
double niceStepSeconds(double atLeast);
// Ticks for the part of the sound in view; labels are at least minLabelPx apart.
std::vector<RulerTick> rulerTicks(const View& view, double rate, double widthPx, double minLabelPx);
std::string rulerLabel(double seconds, double stepSeconds);  // "0.25 s", "2 s", "1:02.5"

// --- saying numbers --------------------------------------------------------------------------------------------------

std::string formatRate(std::uint32_t hz, Translate tr = noTranslation);  // "8 kHz", "11.025 kHz", "44.1 kHz"
std::string formatSeconds(double seconds, Translate tr = noTranslation);  // "0.25 s", "3.2 s", "1:05"
std::string channelsText(int channels, Translate tr = noTranslation);  // "mono", "stereo"

// --- the tools -----------------------------------------------------------------------------------------------------------

enum class Tool { TrimToSelection, CutSelection, SilenceBefore, SilenceAfter, Normalise, Gain, FadeIn, FadeOut, RemoveDc, Mono, Reverse, Resample };

struct ToolParams {
    double gainDb = 0.0;
    std::uint32_t rate = 8000;
};

const char* toolUndoLabel(Tool tool);  // English: "Trim sound"
// Why the tool cannot be used now, as an English sentence, or null when it can.
const char* toolBlocked(Tool tool, const Sound& sound, const Selection& selection, const ToolParams& params);
// Applies the tool to the selection, or to the whole sound where the tool has no use for a selection or none is
// made. *after is the selection to keep (none after edits that change the length). False, and nothing changed, when
// the tool is blocked.
bool applyTool(Sound& sound, Tool tool, const Selection& selection, const ToolParams& params, Selection* after);

// What the file had is no longer what the sample sounds like: a writer must encode it again.
void soundChanged(core::Sample& sample);

// --- what the chip will make of it ---------------------------------------------------------------------------------------

struct UseSupport {
    bool stream = false;      // a stream sound started by a note
    bool audioTrack = false;  // MA-1, MA-2: a wave of the audio track
    bool wavetable = false;   // the wave of a wavetable voice
};
UseSupport supportFor(const core::Target& target);
int maxStreamWaves(const core::Target& target);  // 32, or 0

core::audio::WaveTarget waveTargetFor(const core::Target& target, core::Sample::Use use);

struct Plan {
    bool ok = false;
    core::audio::WaveTarget target = core::audio::WaveTarget::StreamMa3;
    core::audio::WaveCoding coding = core::audio::WaveCoding::Adpcm4;
    std::uint32_t rate = 0;
    int channels = 1;
    std::uint64_t bytes = 0;       // of the wave as it goes into the file
    bool converted = false;        // the rate or the channels are not the sound's own
    core::Findings findings;
};
// What fitSound makes of the sample for the tune's target (the target of its use; a stream's for a sample not yet used).
Plan planFor(const core::Sample& sample, const core::Target& target);
// "Will be converted to 8 kHz mono ADPCM, 14 KB" or "Will be stored as 8 kHz mono ADPCM, 14 KB".
std::string planSentence(const Plan& plan, Translate tr = noTranslation);
// The findings of the fit in plain words, one sentence each, worst first (notes are left out).
std::vector<std::string> findingSentences(const Plan& plan, Translate tr = noTranslation);
bool planHasWarning(const Plan& plan);

// --- numbers and keys that start a sound -------------------------------------------------------------------------------

// The first number a sample of this use may take that no other sample of the same use has, or -1 when all are taken.
// except is the sample's own place, which does not count.
int nextFreeWaveNumber(const core::Song& song, core::Sample::Use use, int except);
int maxWaveNumber(core::Sample::Use use);
// The key that starts stream wave n (1..32), or -1; and the wave a key starts, or -1.
int keyForStreamWave(int n);
int streamWaveForKey(int key);
std::string keyName(int key);  // "D0 (2)": the notes' names of the Events window, middle C (60) is C5

// Makes the sample used in a way: gives it a number when it needs one and has none. False when the chip cannot.
bool useSample(core::Song& song, int index, core::Sample::Use use);
// "Add it to the tune": the sample becomes a stream sound, the tune gets a channel for sounds when it has none, and
// a note that starts it is put there at the time. Returns the channel, or -1 with *why (English) when it cannot.
int addToTune(core::Song& song, int index, int pattern, core::Tick at, std::string* why);
// The channel that plays stream sounds: the first with the role Audio, or -1.
int soundChannel(const core::Song& song);
// Makes a wavetable voice that plays the sample, and gives it to the channel. Returns the voice's index or -1.
int addWaveVoice(core::Song& song, int index, int channel, std::string* why);
// Whether anything in the tune starts the sample: a note on the sound channel, or a voice that names its wave.
bool sampleIsPlayed(const core::Song& song, int index);

// --- files and test sounds ------------------------------------------------------------------------------------------------

// Reads a WAV, AIFF, FLAC or MP3 file into a sample. False with a plain English reason and the details.
bool loadSoundFile(const std::string& path, core::Sample* out, std::string* why, std::string* details);
bool isSoundFileName(const std::string& path);  // .wav, .wave, .aif, .aiff, .aifc, .flac, .mp3
// A few sounds made in code, for looking at the window.
std::vector<core::Sample> makeTestSounds();

}  // namespace edifon::app::samples
