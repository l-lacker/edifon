// Ringtones and tunes in other makers' formats, read as MIDI tunes (Target::midi).
//
//   MFi (.mld)        i-mode ringtones of NTT DoCoMo's phones, versions 1 to 5
//   CMF / CMX (.pmd)  Qualcomm's Compact Media Format, the ringtones of au, tu-ka, Sprint and many others
//   iMelody (.imy)    the one-voice melodies of EMS messages, versions 1.0 and 1.2
//   RTTTL (.rtttl)    Nokia's text melodies
//   XMF, Mobile XMF (.xmf, .mxmf)  a MIDI file with its own instruments (DLS), which the tune keeps
//
// Reading a file: each reader makes a Standard MIDI File in memory and importSmf makes the song of it, so that a tune
// from any of them is a MIDI tune like all others: General MIDI instruments, beats and bars where the file has them. What
// has no place in one (recorded sounds, pictures, a phone maker's own voices) is left out with a finding. Where each rule
// comes from is in docs/spec/foreign-formats.md.
//
// Files are untrusted: the readers are bounded in time and memory, never read outside the file and never throw.
//
// Finding codes: foreign.unreadable (Error), foreign.no_notes (Error), foreign.damaged (Warning), foreign.sounds (Warning:
// recorded sounds left out), foreign.voices (Note: the maker's own voices replaced), foreign.loop (Note: a loop without
// end is played once and marked), foreign.too_long (Warning).
#pragma once
#include <cstdint>
#include <string>
#include <vector>

#include "core/bytes.h"
#include "core/findings.h"
#include "core/model/song.h"
#include "core/smf/smf.h"

namespace edifon::core {

enum class ForeignKind : std::uint8_t { None, Mfi, Cmf, IMelody, Rtttl, Xmf };

// By the first bytes; RTTTL, which has no mark, by its shape.
ForeignKind foreignKind(ByteSpan file);
const char* foreignKindName(ForeignKind kind);  // "MFi (i-mode)", for messages; "" for None
// By an extension with its dot, in lower case; None for others.
ForeignKind foreignKindOfExtension(const std::string& extension);

// The file as a MIDI tune. An error in the findings when it cannot be one; the song is then empty.
Song readForeign(ByteSpan file, Findings* findings = nullptr);

namespace foreign {

// What a reader makes of a file, before it becomes a song.
struct Tune {
    smf::File midi;
    std::string title, composer, copyright;  // UTF-8
    std::vector<std::uint8_t> bank;           // DLS
    std::uint64_t loopStart = 0, loopEnd = 0;  // in the ticks of midi; the same: no loop
};

bool readCompact(ByteSpan file, bool mfi, Tune* out, Findings* findings);  // MFi and CMF, which are built alike
bool readIMelody(ByteSpan file, Tune* out, Findings* findings);
bool readRtttl(ByteSpan file, Tune* out, Findings* findings);
bool readXmf(ByteSpan file, Tune* out, Findings* findings);

// zlib or raw deflate data, up to limit bytes. False when it is neither; what a damaged stream gave until it broke is kept.
bool inflate(ByteSpan packed, std::size_t limit, std::vector<std::uint8_t>* out);

}  // namespace foreign

}  // namespace edifon::core
