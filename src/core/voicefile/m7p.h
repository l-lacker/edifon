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

// A voice of the set: every record with tag 898 and what its children hold.
struct M7pVoice {
    Voice voice;            // chip MA-7, kind Raw. name from record C8; the place from record 4B0: bytes 3, 4, 5, 6
                            // are bank MSB, bank LSB, program and drum key (measured on default.m7p: 20 banks 7C/00..09
                            // and 7D/00 kits 0..9 count through them; bytes 0-1 are a number, assumed the voice's index in a table of
                            // the tool); extra = the FM
                            // block of record 578 when there is one, which has the layout of message 21 type 02 data
                            // (rawType is then 2)
    std::string category;   // the text after the name in record C8 ("Tune", "FEG")
    std::vector<std::uint8_t> header;     // record 4B0, 24 bytes
    std::vector<std::uint8_t> fmBlock;    // record 578, 59 bytes
    std::vector<std::uint8_t> pcmBlock;   // record 640, 174 bytes (zones and wave parameters, layout not known)
};
std::vector<M7pVoice> m7pVoices(const M7pFile& file);

}  // namespace edifon::core::voicefile
