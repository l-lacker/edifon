// A Song becomes a SMAF file (.mmf).
//
// Targets: MA-2 (HandyPhone Standard), MA-3 and MA-5 (Mobile Standard; MA-3 Huffman-compressed when
// Target::compress is set) and MA-7. MA-1 only as the unchanged file a song was imported from. The rules are in
// docs/spec/conversion.md; in short:
//  - The song is flattened; times go to the timebase of the target, rounded to the nearest step (the report says
//    how far the largest one moved). Notes become note messages with gate times, lanes and voice changes control
//    messages, the channels' starting state messages at time 0 (or, while a channel is as imported, at the times
//    the source file set it), the markers the start and stop points. Notes that start together keep the order of
//    the source file, which decides which of them sound when the chip runs out of voices.
//  - The setup data holds the song's voices; an MA-2 file also needs a definition of every preset a channel plays,
//    which the defaultVoice callback supplies (core/presets.h will be the real one).
//  - Contents information is written in the chosen code type; text that the code type cannot hold is an Error and
//    is left out, never written as garbage.
//  - A song imported from a SMAF (Song::source) is written part by part: a part whose encoding equals what the
//    imported song would give is written from the original bytes. Opening a file and saving it unchanged gives the
//    identical file; changing the title changes only the contents information, the sizes and the CRC.
//
// Finding codes:
//   convert.smaf.ma1_not_written   Error    MA-1 files can only be saved unchanged
//   convert.smaf.no_voice          Error    an MA-2 channel plays a preset and no definition of it was supplied
//   convert.smaf.text_code         Error    a text of the contents information cannot be written in the code type
//   convert.smaf.too_many_voices   Warning  more voices than the setup data of the target holds (MA-2: 16)
//   convert.smaf.dropped           Warning  what the target cannot express was left out (one finding per kind, a count;
//                                           also voices of another chip that cannot be fitted, phrases whose events
//                                           are gone)
//   convert.smaf.timebase          Warning  the song's timebase is not one the loaders accept; 4 ms was used
//   convert.smaf.time_moved        Note     events were moved to the timebase grid (the largest move is said)
//   convert.smaf.gate_clamped      Warning  notes longer than the format's longest gate were shortened
//   convert.smaf.part_dropped      Warning  parts of the source file that the target cannot hold (another chip)
//   convert.smaf.copy_status       Note     copy and save rules other than "allowed" cannot be written for this chip
//   convert.smaf.not_compressed    Note     Target::compress on a chip other than the MA-3: written uncompressed
#pragma once
#include <cstdint>
#include <functional>
#include <vector>

#include "core/findings.h"
#include "core/model/song.h"
#include "core/model/voice.h"

namespace edifon::core {

struct SmafExportOptions {
    // The character code of the contents information: a SMAF code type (0x00 Shift-JIS, 0x01 Latin-1, 0x23 UTF-8,
    // ... see core/smaf/text.h), or -1: the source file's, else the first of Latin-1, Shift-JIS and UTF-8 that holds
    // every text.
    int codeType = -1;
    // Encode every part the song models from the song, also where it is not edited. Parts the song has no model for
    // still come from the source. For tests: it proves the decode and encode chain against the engine.
    bool reencode = false;
    // A voice definition for a preset an MA-2 channel plays (the chip keeps none in ROM). Returns false when there is
    // none. The voice's place is set to the preset's bank and program by the exporter.
    std::function<bool(Chip chip, int channel, const VoiceRef& preset, Voice* out)> defaultVoice;
};

struct SmafExportReport {
    std::size_t fileBytes = 0;
    std::size_t sequenceBytes = 0;  // the Mtsq chunks' data
    std::size_t voiceBytes = 0;     // voice definitions in the setup data
    std::size_t waveBytes = 0;      // wave messages, stream waves (Mtsp) and audio tracks
    std::size_t keptParts = 0;      // parts written from the source file's bytes
    std::size_t encodedParts = 0;   // parts encoded from the song
    bool identical = false;         // the whole file is the source file
    std::int64_t largestMoveMicros = 0;  // the largest move of an event to the timebase grid
};

std::vector<std::uint8_t> exportSmaf(const Song& song, const SmafExportOptions& options = SmafExportOptions(), Findings* findings = nullptr,
                                     SmafExportReport* report = nullptr);

}  // namespace edifon::core
