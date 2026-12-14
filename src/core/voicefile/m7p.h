// ATS-MA7 project and voice set files (.m7p).
//
// No signature: the file is one record, and every record is tag (4) + length (4) + payload. A record with tag 0 is
// a list: its payload is a count (4) and that many records. A container is a record whose payload is exactly one
// such list. Every other record is a leaf of bytes (measured on all 13 .m7p files of the reference set; see
// docs/spec/voice-files.md 10). The tree is read and written without loss; what the tags mean is mostly assumed,
// so the voices are only listed (m7pVoices), not decoded.
#pragma once
#include <cstdint>
#include <string>
#include <vector>

#include "core/bytes.h"
#include "core/findings.h"
#include "core/model/voice.h"

namespace edifon::core::voicefile {

struct M7pNode {
    enum class Form : std::uint8_t { Leaf, List, Container };
    std::uint32_t tag = 0;
    Form form = Form::Leaf;
    std::vector<M7pNode> children;   // List, Container
    std::vector<std::uint8_t> data;  // Leaf
};

struct M7pFile {
    bool hasRoot = false;
    M7pNode root;
    std::vector<std::uint8_t> trailing;  // bytes after the root record (or the whole data when there is no root)
};

M7pFile readM7p(ByteSpan data, Findings* findings = nullptr);
std::vector<std::uint8_t> writeM7p(const M7pFile& file);

// A voice of the set or of the song: every record with tag 898 (a library voice) or A8C (a voice of the song) and
// what its children hold.
struct M7pVoice {
    // The voice as message 21 would carry it (chip MA-7): an FM voice, or the first zone of a wave voice. A voice
    // whose records do not have the expected sizes stays a Raw voice of chip MA-7 with no data. Name from record C8,
    // place from record 4B0 (bytes 3, 4, 5, 6: bank MSB, bank LSB, program, drum key).
    Voice voice;
    // Every message-21 voice the project voice becomes: one for FM, one per used zone of a wave voice (a multi-bank
    // voice has up to five, with the zone's keys in place.key and zoneHigh).
    std::vector<Voice> zones;
    bool song = false;      // a voice of the song (258/2BC) rather than of the library
    std::string category;   // the bytes after the name in record C8 ("Tune", "FEG"): stale editor text, not a field
    std::vector<std::uint8_t> header;     // record 4B0, 24 bytes
    std::vector<std::uint8_t> fmBlock;    // record 578, 59 bytes: the FM data with the filter block at 43
    std::vector<std::uint8_t> pcmBlock;   // record 640, 174 bytes: zone keys and five zone blocks
};
// At most kMaxM7pVoices voices are listed (ATS-MA7's own default.m7p has 2,560; a damaged or hostile file with tens
// of thousands, each of up to five zones, would fill the memory of a 32-bit process).
const std::size_t kMaxM7pVoices = 4096;
std::vector<M7pVoice> m7pVoices(const M7pFile& file);

}  // namespace edifon::core::voicefile
