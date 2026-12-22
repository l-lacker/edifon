// A Standard MIDI File becomes a Song.
//
// What the song model has a place for is kept; the rest is dropped and counted in a finding. Reading never fails:
// whatever the file holds that can be understood ends up in the song.
//
// Rules, in short (the details are in the .cpp):
//  - Time is rescaled to 480 ticks per quarter note, rounding to the nearest tick. A file with SMPTE division is
//    converted through its real time at 120 beats per minute.
//  - MIDI channel n (with the port number of its track, 16 channels per port) is song channel n. Channels the
//    target does not have are dropped. Channel 10 of a port is a drum channel.
//  - Everything on a channel at or before the tick of its first note is its starting state: voice, volume, pan,
//    expression, bend range. Later program changes are voice changes; later controllers are lanes.
//  - A song with no notes on a channel keeps that channel's state and nothing else of the events that set it.
//
// A MIDI tune (Target::isMidi) keeps everything a file says, as it will be written back as a MIDI file:
//  - every controller has a lane; NRPNs and the other parameters whose messages belong together, and key pressure, are
//    raw events of their channel (RawEvent in song.h);
//  - system exclusive messages and texts (lyrics, markers, cue points, key signatures ...) are raw events of the first channel that plays;
//  - the reset message before the first note is Song::midiSystem, a master volume before it Song::masterVolume; later ones
//    stay where they are, so that a fade made with master volume messages is still one;
//  - a channel is a drum channel when the file makes it one: channel 10, a GS or XG part mode message, a drum bank;
//  - the target gets as many ports as the file uses (up to four), and the bank a RIFF file carries is Song::soundBank.
//
// Finding codes:
//   convert.smf.division_rescaled   Note     the division does not divide 480 evenly; events moved by less than a tick
//   convert.smf.smpte               Note     SMPTE division; tempo events were ignored
//   convert.smf.no_tempo            Note     no tempo event; 120 beats per minute assumed
//   convert.smf.format2             Warning  format 2: only the first track was imported
//   convert.smf.channel_dropped     Warning  events on a channel the target does not have (one finding per channel)
//   convert.smf.controllers_dropped Warning  controllers and key pressure the model has no lane for (one finding, a count)
//   convert.smf.meta_dropped        Note     meta events the model has no place for (one finding, a count)
//   convert.smf.reset_dropped       Note     GM, GS or XG reset messages (one finding, a count)
//   convert.smf.sysex_kept          Note     other system exclusive messages kept as raw events (one finding, a count)
//   convert.smf.meter_unsupported   Warning  a time signature the model cannot hold; it was clamped
//   convert.smf.unterminated_note   Warning  note-ons with no note-off ended at the end of the file (one finding, a count)
//   convert.smf.stray_note_off      Note     note-offs with no note-on (one finding, a count)
//   convert.smf.words, convert.smf.words_utf8, convert.smf.words_charset: see core/convert/smf_words.h
#pragma once
#include "core/findings.h"
#include "core/model/song.h"
#include "core/smf/smf.h"
#include "core/smf/words.h"

namespace edifon::core {

struct SmfImportOptions {
    Target target;  // decides how many channels the song has
    // The file's words (lyrics, XF karaoke, KAR text: core/smf/words.h) become the graphics track: lines of this many
    // half-width places that light up as they are sung (core/convert/smf_words.h). Off: they are dropped.
    bool words = true;
    // Not for a MIDI tune (Target::isMidi), which keeps the events themselves.
    int wordsLineLength = 20;
    smf::Charset wordsCharset = smf::Charset::Auto;
};

Song importSmf(const smf::File& file, const SmfImportOptions& options = SmfImportOptions(), Findings* findings = nullptr);

}  // namespace edifon::core
