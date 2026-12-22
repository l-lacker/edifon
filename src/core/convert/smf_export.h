// A Song becomes a Standard MIDI File.
//
// The song is flattened first (clips and patterns resolved). Format 1 gives a conductor track (title, copyright,
// tempo, meter, master volume, START and STOP cue points) and one track per channel that has something to say; a
// channel track starts with the channel's bank, program, volume, pan, expression and bend range at tick 0. Format 0
// puts all of it in one track. Channels above 15 are written through port meta events. Importing the result gives
// the song back (tests/core/convert checks this).
//
// What a MIDI file cannot hold is left out: channel colour, lamp, motor, solo, the song's own voices and samples,
// loop markers. A channel name needs a track of its own, so format 0 loses channel names. An unnamed channel
// stays unnamed.
//
// A MIDI tune (Target::isMidi) is written for any player: the reset message of its system first, a message for every drum
// channel that is not channel 10 (and for a melodic channel 10), its own messages and texts where they were, its texts
// in UTF-8 where Latin-1 cannot hold them; START only when it is not the beginning. Song::soundBank is not written here:
// core/convert/midi_file.h puts it into a RIFF MIDI file.
//
// Finding codes:
//   convert.smf.text_lossy          Warning  a text had characters that Latin-1 cannot write; they became "?"
//   convert.smf.song_voice_not_written Note  a channel uses a voice the song defines; a MIDI file cannot say that
//   convert.smf.value_cut           Warning  values outside what a MIDI file holds (a velocity above 127, a controller outside its range) were brought into range
//   convert.smf.tick_cut            Warning  events before the start of their pattern were left out; a start marker before it is written at the start
#pragma once
#include "core/findings.h"
#include "core/model/song.h"
#include "core/smf/smf.h"

namespace edifon::core {

struct SmfExportOptions {
    int format = 1;            // 0 or 1
    bool skipMuted = false;    // leave out the channels marked as muted
};

smf::File exportSmf(const Song& song, const SmfExportOptions& options = SmfExportOptions(), Findings* findings = nullptr);

}  // namespace edifon::core
