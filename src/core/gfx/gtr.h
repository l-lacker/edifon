// The graphics track of a SMAF file (the "GTR\0" chunk): pictures, rectangles and text shown in step with the sound,
// as Yamaha's SCAS tool compiles them (docs/spec/smaf-graphics.md). This is the track as stored, for reading and
// writing back byte for byte; gtr_scene.h works out what it shows and gtr_render.h draws it.
//
//   6-byte header + options
//   Gtsu { Gdpd }              display parameters (kept as bytes; gtr_scene reads them)
//   Gsq<n>                     sequences: n = 0x00 backdrop, 0x10 plane 1, 0x20 plane 2
//   Gimd { Gig<n>, Gbm<n> }    pictures (PNG, JPEG) and two-colour bitmaps
//
// decodeGtr takes the chunk's data (without its 8-byte header); encodeGtr gives it back. Every event keeps the bytes it
// was read from and is written from them, so encodeGtr(decodeGtr(x)) == x for any input; an event made or changed in
// the program (raw empty) is written from its fields.
//
// Finding codes:
//   gtr.header      Error    shorter than its header, or options running past the chunk
//   gtr.format      Warning  format, player or colour type not 0, a text code other than 0x00, 0x80, 0x23, or a time
//                            base the emulator does not know: the emulator shows nothing
//   gtr.truncated   Warning  a chunk says more than there is; what is there is kept
//   gtr.sequence    Warning  a sequence ends inside an event, or without its four zero bytes
//   gtr.unknown     Note     a chunk this reader does not know; kept
#pragma once
#include <cstdint>
#include <string>
#include <vector>

#include "core/bytes.h"
#include "core/findings.h"

namespace edifon::core::gfx {

struct GtrChunk {
    std::string tag;                 // 4 bytes
    std::vector<std::uint8_t> data;
    std::uint32_t declaredSize = 0;  // as in the header; more than data.size() only for a truncated one
    bool rebuilt = false;            // written from the decoded fields (a sequence, Gimd's children)
};

// One event of a sequence: the delta time before it, its command and, for commands from 0x20, the body after the
// length.
struct GtrCommand {
    std::uint32_t delta = 0;
    std::uint32_t tick = 0;          // the sum of the deltas up to it
    std::uint8_t command = 0;
    std::vector<std::uint8_t> body;
    std::vector<std::uint8_t> raw;   // as stored, delta included; empty for an event made in the program
};

struct GtrSequence {
    std::uint8_t number = 0;         // the fourth byte of the tag
    std::vector<GtrCommand> events;
    // What follows the last event: its trailing delta and the four zero bytes in a well-formed sequence, and anything
    // after them. Written as it is.
    std::vector<std::uint8_t> tail;
    std::uint32_t lengthTicks = 0;   // all deltas, the trailing one included
};

struct GtrTrack {
    bool headerOk = true;               // false: shorter than its header; all its bytes are in trailing
    std::uint8_t formatType = 0, playerType = 0, textCode = 0, colourType = 0, timebaseCode = 0x18;
    std::vector<std::uint8_t> options;  // the option records as stored
    std::int32_t width = 120, height = 120;  // from the RS option (smaf-graphics.md 2.1: 120 x 120 without it)
    bool utf8 = false;
    std::int32_t tickMs = 100;          // 0 when the time base code is unknown

    std::vector<GtrChunk> chunks;       // in order; Gsq and Gimd are rebuilt from the fields below
    std::vector<GtrSequence> sequences; // the Gsq chunks in file order
    std::vector<GtrChunk> images;       // the children of the first Gimd: Gig<n> and Gbm<n> (and others, kept)
    std::vector<std::uint8_t> trailing; // bytes after the last whole chunk

    // The picture or bitmap with this number, nullptr if there is none.
    const GtrChunk* picture(std::uint8_t number) const;  // Gig<n>
    const GtrChunk* bitmap(std::uint8_t number) const;   // Gbm<n>
};

GtrTrack decodeGtr(ByteSpan data, Findings* findings);
// What the format cannot hold (more than 255 option bytes, a delay or body over 16639) is cut and reported (gtr.write.value_cut).
std::vector<std::uint8_t> encodeGtr(const GtrTrack& track, Findings* findings = nullptr);

// ms per tick of a time base code (smaf-graphics.md 2.1), 0 for an unknown code.
std::int32_t gtrTickMs(std::uint8_t code);

// The numbers of the format: lengths ((b0 & 0x7F) + 1) * 128 + b1 from 0x80, coordinates 12-bit from 0xE0.
bool readGtrLength(ByteReader& r, std::uint32_t* value);
bool readGtrCoord(ByteReader& r, std::int32_t* value);
void writeGtrLength(ByteWriter& w, std::uint32_t value);   // at most 16,639
void writeGtrCoord(ByteWriter& w, std::int32_t value);     // -2048..2047

}  // namespace edifon::core::gfx
