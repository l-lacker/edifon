// What the Pictures window works out without drawing: the graphics track's events as rows of a timeline in words,
// the row at a time, time on the track against time in the tune, the zoom of the phone screen, the colours offered.
// Tested in tests/app/test_pictures_model.cpp.
#pragma once
#include <cstdint>
#include <string>
#include <vector>

#include "core/gfx/gtr.h"
#include "core/model/song.h"

namespace edifon::app::pictures {

enum class RowKind : std::uint8_t {
    Picture,     // shows a picture (Gig) or a two-colour bitmap (Gbm)
    Text,        // one line of words
    TextBlock,   // words in a box, broken into lines
    Rectangle,   // a filled rectangle
    Tile,        // a picture repeated over the screen
    Backdrop,    // the colour behind everything changes
    Window,      // the plane's drawing area changes
    WholeScreen, // the plane's drawing area is the whole screen again
    Other,       // a display event whose object is not known
};

struct Row {
    int sequence = 0, event = 0;     // where it is in the track
    int plane = 0;                   // 0 the backdrop, 1 and 2 the planes (the sequence number / 16), more for others
    std::uint32_t tick = 0;          // the track's ticks
    std::int32_t ms = 0;             // from the start of the tune
    std::int32_t endMs = 0;          // when the object is gone (ms for events that show nothing)
    RowKind kind = RowKind::Other;
    std::string text;                // the words, as UTF-8
    int picture = -1;                // the number of the picture or bitmap
    int colour = -1;                 // backdrop and rectangle colours (RGB 3:3:2)
    bool karaoke = false, moves = false, blinks = false, banner = false, fades = false;
};

// Every event that does something, in time order (by plane where the time is the same).
std::vector<Row> buildRows(const core::gfx::GtrTrack& track);
// The last row that starts at or before the time, -1 when none does.
int rowAt(const std::vector<Row>& rows, std::int32_t ms);
// Whether the row's object is on the screen at the time.
bool rowShowing(const Row& row, std::int32_t ms);

// Time: the graphics start with the tune; the play position is in ticks of the song.
std::int32_t msOfPosition(const core::Song& song, core::Tick position);
core::Tick positionOfMs(const core::Song& song, std::int32_t ms);
std::uint32_t trackTickOfMs(const core::gfx::GtrTrack& track, std::int32_t ms);  // rounded down to a tick
std::string clockText(std::int32_t ms);  // "0:03.2"
std::string barBeatText(const core::Song& song, std::int32_t ms);  // "2.3"

// The largest whole-number zoom at which a screen of w x h fits in the room (at least 1).
int zoomToFit(int w, int h, float roomW, float roomH);

// A side of the phone's screen as the window draws it: 1 to gfx::kMaxScreenSide. A scene the emulator refuses keeps
// the size its header asked for, up to 65535 a side; drawn at that size the screen asked for gigabytes.
int screenSide(int side);

// The colours offered for words: RGB 3:3:2 values with an English name each, the first ones black and white.
struct Swatch {
    int colour;
    const char* name;
};
const std::vector<Swatch>& swatches();

// The size of a new track's screen: SCAS's assumed display (smaf-graphics.md 2.1).
const int kNewScreenWidth = 120;
const int kNewScreenHeight = 130;

}  // namespace edifon::app::pictures
