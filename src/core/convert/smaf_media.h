// The speech and the pictures of a SMAF file, as the song holds them (Song::scripts, Song::graphics), for the SMAF
// converter (smaf_import.h, smaf_export.h), which calls these functions from its two marked places.
//
// Speech: a Mobile Standard score track (MA-5, MA-7) may carry an "Mthv" chunk: the voice's channel, the voice
// parameters of the file's extended voices and the scripts (docs/spec/hv-script.md 2). The tune starts a script with a
// channel pressure event on the speech channel whose value is the script's number; the converter already reads and
// writes those events as the channel's pressure lane and makes that channel's role Speech.
// Pictures: the "GTR" chunk, read and written by core/gfx without loss.
//
// The converter's rule is that a part that is not edited is written from its original bytes. Each part here has a
// function that says what the song would write for it; the exporter compares that with what the imported song
// (SourceFile::imported) would write, and writes the original bytes where they are equal. Both functions give the
// original bytes for an unchanged song themselves too: the speech chunk keeps the source chunk's layout, unknown
// records and the stored bytes of every script whose text did not change; the graphics track keeps every byte.
// For that, call importSmafMedia before the import takes its snapshot of the song, so that the imported song has
// the scripts and the graphics too.
//
// Finding codes:
//   convert.media.hv_damaged         Warning  an Mthv chunk had parts that could not be read; they are kept as bytes
//   convert.media.graphics_damaged   Warning  the graphics track's header could not be read; its bytes are kept
//   convert.media.hv_tracks          Note     more than one score track has speech; the scripts shown are one track's
#pragma once
#include <cstdint>
#include <vector>

#include "core/findings.h"
#include "core/convert/smaf_source.h"
#include "core/model/song.h"
#include "core/smaf/container.h"

namespace edifon::core {

// Fills Song::scripts and Song::graphics from a SMAF file. The speech channel and its start events are the converter's
// (its role and its pressure lane). Scripts and graphics that are already in the song are replaced.
// The scripts are those of one score track: the one that holds the song's speech channel (source gives the tracks'
// channels), else the first with an Mthv chunk. A start event's value is a number in its own track's list, so the
// lists of two tracks are not joined (review 6); the other tracks keep their speech as it was (hvChunkData).
// Of two Mthv chunks in one track the last counts, as for the exporter and Yamaha's libraries (smaf-container.md 3).
void importSmafMedia(const smaf::File& file, Song* song, Findings* findings = nullptr, const SourceFile* source = nullptr);

// The data of the Mthv chunk the song would write into a score track that holds song channels firstChannel ..
// firstChannel + channelCount - 1: empty when the track has no speech channel or the song no script (then the track
// gets no Mthv chunk). A track that had an Mthv chunk but does not hold the song's speech channel keeps it as it
// was: the song's scripts are another track's. source is the data of the same track's Mthv chunk in the source file (the body of the chunk),
// or null for a new file. Romaji scripts (HV#G) are written as the kana they stand for: the engines refuse HV#G.
std::vector<std::uint8_t> hvChunkData(const Song& song, int firstChannel, int channelCount, const std::vector<std::uint8_t>* source);

// The data of the GTR chunk the song would write (the chunk's ID is "GTR" and a zero byte); empty without one.
std::vector<std::uint8_t> graphicsChunkData(const Song& song);

}  // namespace edifon::core
