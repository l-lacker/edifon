// What a tune is made of: numbers about each channel and about the whole tune, set against what its chip allows.
//
// The "About this tune" window and edifon-cli song-info show them. Everything here is counted from the song as it
// sounds (flatten): clips and patterns are resolved, muted clips are left out. The most notes at once of the whole
// tune is the check module's polyphonyOf, so that the window and the problem list can never disagree; the limits
// come from core/target.
#pragma once
#include <cstdint>
#include <string>
#include <vector>

#include "core/check/check.h"
#include "core/convert/smaf_export.h"
#include "core/model/song.h"
#include "core/target.h"

namespace edifon::core {

// A count against what the chip allows. allowed is -1 where the chip has no such limit or none is known.
struct CountVsLimit {
    int found = 0;
    int allowed = -1;
    bool over() const { return allowed >= 0 && found > allowed; }
};

struct ChannelStats {
    int channel = 0;                    // from 0
    ChannelRole role = ChannelRole::Melody;
    VoiceClass voiceClass = VoiceClass::Fm2Op;
    std::string name;                   // the channel's own name; empty when it has none
    std::string voiceName;              // the voice it starts with, by name; empty when no name is known
    int program = -1;                   // a preset's program number, -1 for a voice of the song or none
    long long notes = 0;
    int lowKey = -1, highKey = -1;      // -1 without notes
    int softest = 0, loudest = 0;       // velocities; 0 without notes
    int mostAtOnce = 0;                 // the most notes of this channel sounding together
    Tick firstStart = -1;               // where the first note starts, -1 without notes
    Tick lastStart = -1;                // where the last note starts
    Tick lastEnd = -1;                  // where the last note ends
    std::vector<ControlId> controls;    // the controls with at least one change, in order
    bool changesVoice = false;          // a change of voice inside the tune
    bool lamp = false, motor = false;   // the notes light the lamp, run the motor

    // against the chip (what the checks would say about this channel alone)
    bool keyOver = false;               // a note lies outside the keys the chip plays on this kind of channel
    int keyAllowedLow = -1, keyAllowedHigh = -1;
    CountVsLimit atOnce;                // mostAtOnce against the polyphony of this kind of voice
};

struct TempoPoint {
    Tick tick = 0;
    double bpm = 0;
};

// What the file would weigh, by part, as the exporter reported it.
struct SizeStats {
    bool known = false;
    std::size_t file = 0, sequence = 0, voices = 0, waves = 0;
    int allowedFile = -1;               // the chip's limit for the whole file, -1 when none is known
    bool over() const { return known && allowedFile >= 0 && file > (std::size_t)allowedFile; }
};

struct SongStats {
    Target target;
    Tick lengthTicks = 0;
    std::int64_t lengthMicros = 0;
    std::vector<TempoPoint> tempos;     // at least one
    long long notes = 0;                // in all channels

    // the most notes at once by kind, with the highest total's place
    CountVsLimit fm, pcm, stream, hv, total, operators;
    Tick mostAt = 0;

    // which features of the chip the tune uses
    bool usesFm2Op = false, usesFm4Op = false, usesWaveVoices = false, usesRecordedSound = false, usesSpeech = false, usesPictures = false;
    int songVoices = 0, samples = 0, scripts = 0;  // what the song defines
    int channelsPlaying = 0;

    SizeStats size;
    std::vector<ChannelStats> channels;  // the channels that have anything to play, in channel order
};

// sizes may be null: the file's weight is then left out (known = false). Pure: nothing but the song and the report is read.
SongStats statsOf(const Song& song, const SmafExportReport* sizes = nullptr);

}  // namespace edifon::core
