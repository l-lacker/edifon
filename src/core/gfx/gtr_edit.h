// Making and changing a graphics track (gtr.h): a new track, events added, moved and removed with the times of the
// other events kept, text and picture events built from plain settings, and pictures reduced to what a handset shows
// and stored as small indexed PNG files (docs/spec/smaf-graphics.md 5 and 9).
//
// An edit re-encodes only what it changes: an event keeps the bytes it was read from unless its delta time changes,
// and then only its delta is written anew (its body stays byte for byte).
#pragma once
#include <cstdint>
#include <string>
#include <vector>

#include "core/gfx/gtr.h"

namespace edifon::core::gfx {

// A track for a screen of this size as SCAS writes one: 100 ms ticks, Shift-JIS text, the screen size option,
// a parameter set 0 (font size 12, a white backdrop), the backdrop sequence 0x00, planes 0x10 and 0x20, no pictures.
GtrTrack newTrack(int width, int height);

// What a display event (0x40..0x7F) holds, read without drawing anything.
struct DisplayInfo {
    std::uint32_t duration = 0;   // ticks
    int flag = -1;                // the coordinate flag byte, -1 when there is none
    std::int32_t x = 0, y = 0;
    int objectType = 0;           // 1 text, 2 bitmap, 3 picture, 4 rectangle, 5 text block, 6 and 7 tiles; 0 none
    int objectId = -1;            // pictures and bitmaps: the number of the Gig or Gbm
    std::vector<std::uint8_t> text;  // text and text blocks: the characters as stored
    bool karaoke = false;         // has a WipeSeq effect (0x82)
    bool moves = false, blinks = false, banner = false, fades = false;
    int rectColor = -1;           // rectangles
};
bool readDisplay(const GtrCommand& event, DisplayInfo* out);

// The index of the sequence with this number, -1 when the track has none.
int findSequence(const GtrTrack& track, std::uint8_t number);
// The same, made when it is missing.
int sequenceFor(GtrTrack& track, std::uint8_t number);

// Puts an event into a sequence at its tick (after the events already there at that tick) and returns its index.
int addEvent(GtrTrack& track, int sequence, std::uint32_t tick, std::uint8_t command, const std::vector<std::uint8_t>& body);
// Many events at once, each after the events already at its tick and after those before it in the list: the same as
// addEvent for each in turn, in one pass (addEvent lays the sequence out again every time). Returns how many.
std::size_t addEvents(GtrTrack& track, int sequence, const std::vector<GtrCommand>& events);
// Moves an event to another tick; returns its new index in the sequence (-1 when the indices are wrong).
int moveEvent(GtrTrack& track, int sequence, int event, std::uint32_t tick);
bool removeEvent(GtrTrack& track, int sequence, int event);
// Gives an event another body (its command and time stay); false when the indices are wrong.
bool setEventBody(GtrTrack& track, int sequence, int event, const std::vector<std::uint8_t>& body);
// Keeps what the track shows from one time of the tune to another (toMs below 0: to its end) and lets it begin at 0. What
// is on the screen at the cut stays there for the rest of its lifetime, and the origins and colours set before it hold.
// A negative fromMs makes room before the track.
void keepTimes(GtrTrack& track, double fromMs, double toMs);
// Takes out pictures and bitmaps that no event shows any more.
int removeUnusedPictures(GtrTrack& track);

// --- building events ------------------------------------------------------------------------------------------------

// Where something goes: across and down each as SCAS's layout coordinate, 0 the left or top edge, 63 the middle,
// 127 the right or bottom edge (smaf-graphics.md 4.2).
struct Placement {
    int across = 63, down = 63;
};

struct TextSettings {
    std::string utf8;
    Placement place;
    int ink = 0x00, paper = 0xFF;  // RGB 3:3:2
    bool clearPaper = false;       // no paper: the paper colour becomes the key colour
    std::uint32_t duration = 30;   // ticks
};
// Cuts stored characters (UTF-8, else Shift-JIS) to at most max bytes, at a character's start, never inside one.
void cutText(std::vector<std::uint8_t>& chars, std::size_t max, bool utf8);
// The body of a text event in the track's text code. *lossy is set when a character could not be stored.
std::vector<std::uint8_t> textEventBody(const GtrTrack& track, const TextSettings& settings, bool* lossy);

struct PictureSettings {
    int number = 0;                // the Gig it shows
    Placement place;
    std::uint32_t duration = 30;
    int key = -1;                  // a transparent colour (RGB 3:3:2), -1 when the picture has none
};
std::vector<std::uint8_t> pictureEventBody(const PictureSettings& settings);

// Stores a picture file (PNG) as the lowest free Gig number and returns the number, -1 when all 256 are taken.
int addPicture(GtrTrack& track, const std::vector<std::uint8_t>& file);

// --- pictures for a handset -------------------------------------------------------------------------------------------

// A picture in the colours of the format: one RGB 3:3:2 byte a pixel.
struct ReducedPicture {
    int width = 0, height = 0;
    std::vector<std::uint8_t> pixels;
    int key = -1;                  // the colour transparent pixels were given, -1 when none was transparent
    int colours = 0;               // how many different colours it uses
};
// Reduces an RGBA picture (row by row, 4 bytes a pixel) to fit inside maxW x maxH (never enlarged, the shape kept,
// each new pixel the average of the ones it covers) and to RGB 3:3:2 by the top bits of each component. Pixels that
// are mostly transparent get a key colour that the picture does not use otherwise.
ReducedPicture reducePicture(const std::uint8_t* rgba, int width, int height, int maxW, int maxH);
// The picture as RGBA, every colour stretched to 8 bits, the key colour transparent.
std::vector<std::uint8_t> pictureRgba(const ReducedPicture& picture);
// The picture as an indexed PNG file, not interlaced and without alpha, as SCAS recommends.
std::vector<std::uint8_t> encodePng(const ReducedPicture& picture);

// zlib (RFC 1950) around a deflate stream with fixed Huffman codes; for the PNG writer and tested on its own.
std::vector<std::uint8_t> zlibCompress(const std::vector<std::uint8_t>& data);
std::uint32_t crc32(const std::uint8_t* data, std::size_t size, std::uint32_t crc = 0);

}  // namespace edifon::core::gfx
