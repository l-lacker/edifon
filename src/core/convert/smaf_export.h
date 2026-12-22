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
#include <string>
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
    // The default voice set of the target (core/voicelib.h defaultVoices: what Yamaha's authoring tool gave a new
    // tune). MA-2 needs a definition of every built-in voice a channel plays (the chip has none in ROM); MA-3 and
    // MA-5 get the set's voice where a channel plays the file's own banks (melody 7C/00, drum kits 7D/00 programs 0
    // and 1) and the song defines nothing there (conversion.md 7). Only for a song that does not come from a file
    // of the same chip: such a file decides its own voices. Null: none.
    const std::vector<Voice>* defaultVoices = nullptr;
    // The same as a function, asked where the set has nothing: a voice for a preset (drum kits: program = the key on
    // MA-2). Returns false when there is none. The voice's place is set to the preset's by the exporter.
    std::function<bool(Chip chip, int channel, const VoiceRef& preset, Voice* out)> defaultVoice;

    // Channels the user silenced while listening (Channel::muted, and the others when one is soloed). A file has no
    // mute or solo, so by default every channel is written as it is: muting is for listening, and a ringtone that
    // lost a channel because it was muted while editing is a surprise. LeaveOut writes them without their notes
    // (their channel stays, so channel numbers do not move).
    enum class Silenced : std::uint8_t { Write, LeaveOut };
    Silenced silenced = Silenced::Write;

    // MA-3: write the sequence Huffman-compressed (format type 1). -1: as Target::compress says. Ignored for the
    // other chips (convert.smaf.not_compressed when asked).
    int compress = -1;
};

struct SmafExportReport {
    // what the dialog shows after writing
    std::size_t fileBytes = 0;
    std::size_t sequenceBytes = 0;  // the Mtsq chunks' data
    std::size_t voiceBytes = 0;     // voice definitions in the setup data
    std::size_t waveBytes = 0;      // wave messages, stream waves (Mtsp) and audio tracks
    std::size_t keptParts = 0;      // parts written from the source file's bytes
    std::size_t encodedParts = 0;   // parts encoded from the song
    bool identical = false;         // the whole file is the source file
    std::int64_t largestMoveMicros = 0;  // the largest move of an event to the timebase grid
    std::size_t voices = 0;         // voice definitions written
    std::size_t defaultVoices = 0;  // of them, taken from the default set
    std::size_t waves = 0;          // waves written (stream, audio track, wavetable)
    std::size_t channels = 0;       // channels with notes in the file
    std::vector<int> leftOut;       // channels (0-based) left out because they were silenced (Silenced::LeaveOut)
    bool compressed = false;        // the MA-3 sequence is Huffman-coded
    std::uint8_t codeType = 0;      // of the contents information written
    std::uint32_t limitBytes = 0;   // the size the chip's guidelines allow (0: none known); fileBytes above it
                                    // plays on the emulators but may not on a handset (conversion.md 6)
    // One line per part: "MTR\x05: written from the song", "CNTI: as it was", ...
    std::vector<std::string> parts;
};

// Whether writing the song may take voices from the default set (SmafExportOptions::defaultVoices): an MA-2 song
// whose channels play built-in voices, an MA-3 or MA-5 song whose channels play the file's own banks (7C/00, the
// drum kits 7D/00/0 and 1, key by key) without voices of the song there. A caller reads the set only then. It is
// worked out by writing the song once with a default voice callback that only notes the question, so it is the
// exporter's rule exactly, and costs one write.
bool needsDefaultVoices(const Song& song);

// Makes a voice of the song that plays one of its waves carry it (Voice::carriedWave), as a file for the chip would
// hold it: the file's own bytes while they are unedited, else encoded again, with the voice's rate, format and points
// following. The voice can then leave the song (a voice file, the clipboard, another tune). False when it plays no
// wave of the song, or one the song has not; true and nothing changed for a voice that needs none.
bool carryVoiceWave(const Song& song, Voice* voice, Chip chip);

// The messages a file's setup data would carry for one voice of the song on a chip (the song's own, MA-3, MA-5 or
// MA-7), and for the wave it plays when that is a wave of the song: empty when the voice plays none. waveId is the ID
// both are given. False when the chip cannot play the voice or the song has not the wave. The player defines the
// voices of live keys with them.
bool voiceMessages(const Song& song, const Voice& voice, Chip chip, int waveId, std::vector<std::uint8_t>* wave, std::vector<std::uint8_t>* definition);

std::vector<std::uint8_t> exportSmaf(const Song& song, const SmafExportOptions& options = SmafExportOptions(), Findings* findings = nullptr,
                                     SmafExportReport* report = nullptr);

}  // namespace edifon::core
