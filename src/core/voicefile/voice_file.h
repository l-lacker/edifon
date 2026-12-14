// Yamaha's voice library files: which kind a file is, and the 16-byte name fields they share.
//
// Each kind has its own reader and writer (vma.h, voice_list.h, stream_list.h, m7p.h). Readers follow the rules
// for untrusted input: they never read outside the data, never trust a length, and return what they could read
// with findings. Writers reproduce an unchanged file byte for byte. docs/spec/voice-files.md gives the layouts.
//
// Finding codes shared by the readers:
//   voicefile.signature     Error    the data does not start with the signature of the format
//   voicefile.size          Warning  a size field disagrees with the data; the smaller was used
//   voicefile.bad_record    Error    a record whose length does not fit; it and the rest were kept as bytes
//   voicefile.trailing      Note     bytes after the last record or chunk; kept as they are
//   voicefile.too_large     Error    the writer met an entry too large for its size field; the entry was left out
//   voicefile.wrong_voice   Error    the writer met a voice the format cannot hold (another chip or kind); left out
#pragma once
#include <cstdint>
#include <string>

#include "core/bytes.h"
#include "core/findings.h"

namespace edifon::core::voicefile {

enum class FileType : std::uint8_t {
    Unknown,
    VmaFm,     // .vma "FM  ": MA-2 FM voice bank
    VmaAdpcm,  // .vma "ADP ": MA-2 ADPCM stream voice set
    Vm3,       // .vm3 "FMM3": MA-3 voice list
    Vm5,       // .vm5 "VOM5": MA-5 voice list
    Sm3,       // .sm3 "SPM3": MA-3 stream PCM wave list
    Sm5,       // .sm5 "SPM5": MA-5 stream PCM wave list
    M7p,       // .m7p: ATS-MA7 project and voice set (no signature: a tree whose root has tag 0)
};

// The type by the first bytes. An .m7p is recognised by a zero tag and a root length that matches the data.
FileType detectFileType(ByteSpan data);
const char* fileTypeName(FileType type);  // "MA-2 FM voice bank (.vma)"

// A 16-byte name field as text: the bytes up to the first NUL, with anything outside printable ASCII shown as '?'
// (every name in Yamaha's libraries is ASCII).
std::string nameFromField(ByteSpan field);
// Writes a 16-byte name field. When original (16 bytes, may be null) reads as the same name, it is written as it
// is, so that an unchanged file stays the same byte for byte; otherwise the name, cut to 16 bytes, NUL padded.
// Writes a name into its 16 byte field. A name that is longer, or has characters other than printable ASCII, is cut or gets "?" for them, and
// that is reported (voicefile.write.name_cut) when findings is given.
void writeNameField(ByteWriter& out, const std::string& name, const std::uint8_t* original, Findings* findings = nullptr);

}  // namespace edifon::core::voicefile
