// A SMAF file (.mmf) becomes a Song.
//
// Every generation: MA-1 and MA-2 (HandyPhone Standard), MA-3 and MA-5 (Mobile Standard, compressed or not) and
// MA-7. The rules are in docs/spec/conversion.md; in short:
//  - The target is the chip and mode Yamaha's libraries tell from the contents type; the timebase is the score
//    track's.
//  - Time: one song tick is one millisecond (the TimeMap's default of 125 beats per minute), so every event sits
//    exactly where the file has it. A caller may apply a detected tempo afterwards (afterImport).
//  - Channels take what is set before their first note: voice, volume, pan, expression, bend range; events before
//    the start point are folded into that state as the engine plays them. A change on the very tick of the first
//    note, once playing, stays an event (the engine sounds it differently from an earlier one). Lamp, motor and key control come from
//    the channel status (HandyPhone: the lamp from the L2 option), the role from the bank and the HV channel.
//  - Notes keep their gate times as lengths; controllers, pitch bend and pressure become lanes; program changes
//    become voice changes; exclusive messages become raw events of the track's first channel, in order.
//  - Voices defined in the setup data become Song::voices; channels refer to them where bank and program select one.
//  - The play range is Song::markers (start, stop); the pattern is as long as one pass of the file.
//  - Song::source keeps the file and the song made from it, for saving without loss (smaf_source.h).
//
// Finding codes (besides those of core/smaf, which are passed on):
//   convert.smaf.not_smaf          Error    the input is not a SMAF file
//   convert.smaf.unsupported       Error    a SMAF Phrase file or a file whose generation cannot be told
//   convert.smaf.no_score          Warning  the file has no score track of its generation (an audio-only file)
//   convert.smaf.preroll_notes     Note     notes before the start point (the engine does not play them) were dropped
//   convert.smaf.after_stop        Note     events after the stop point (never played) were dropped
//   convert.smaf.zero_gate         Note     notes with a gate time of 0 (not played) were dropped
//   convert.smaf.mono_overlap      Note     HandyPhone notes overlap the next note of their channel (the chip plays
//                                           them only until it starts; the notes keep the file's gate times)
//   convert.smaf.ignored_events    Note     events the engine ignores (HandyPhone pitch bend, key pressure, data
//                                           entry of an unknown parameter) were dropped (one finding, a count)
//   convert.smaf.undecodable       Warning  sequence bytes that form no event were not imported
//   convert.smaf.audio_unplayable  Warning  the audio track's wave type is one no engine plays (kept as it is)
//   convert.smaf.audio_timebase    Warning  the audio track's two time bases differ (the engines refuse the file)
//   convert.smaf.audio_no_sequence Warning  the audio track has no sequence (the engines refuse the file)
//   convert.smaf.audio_no_channel  Note     no channel is free for the audio track's notes; its wave events are written
//                                           back as the file had them, its waves are samples
//   convert.smaf.wave_repeated     Note     wave messages name a wave ID an earlier one has; the last of each counts
//   convert.smaf.setup_many        Note     a setup block of more than 4096 messages: the rest is kept as bytes
//   convert.smaf.sound_not_decoded Warning  sounds longer than a reader decodes (audio::kMaxDecodedValues) keep only
//                                           their bytes: played and saved as they were, not editable
#pragma once
#include <functional>

#include "core/bytes.h"
#include "core/findings.h"
#include "core/model/song.h"

namespace edifon::core {

struct SmafImportOptions {
    // Runs on the finished song after the source snapshot was taken, so that what it changes counts as an edit only
    // where it changes what would be written. The place for detectTempo and applyTempo (core/convert/tempo_detect.h).
    std::function<void(Song&)> afterImport;
};

Song importSmaf(ByteSpan data, const SmafImportOptions& options = SmafImportOptions(), Findings* findings = nullptr);

}  // namespace edifon::core
