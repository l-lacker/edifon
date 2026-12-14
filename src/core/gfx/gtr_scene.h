// What a graphics track shows and when: every display event worked out into an object with its place, size, colours
// and effects, on a timeline in ticks of the track (gtr.h). This is what the interface lists and gtr_render.h draws.
// Ported from polyfon's gtr/GtrParser.kt and GraphicsTrack.kt, which follow Yamaha's SMAFMMS5EMU.dll; the rules are in
// docs/spec/smaf-graphics.md.
//
// Pictures are PNG or JPEG files inside the track. Core decodes no image format, so the caller passes a decoder; a
// picture it cannot decode is left out, as one whose file declares more pixels than kMaxImagePixels.
//
// Finding codes of buildScene:
//   gtr.scene.refused    Warning  a header the emulator refuses (format, time base, screen size): nothing is shown
//   gtr.scene.picture    Note     a picture that was not decoded (no decoder, an unknown format, too large)
//   gtr.scene.limit      Note     the track has more than the limits below; the rest was left out
#pragma once
#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <vector>

#include "core/bytes.h"
#include "core/findings.h"
#include "core/gfx/gtr.h"

namespace edifon::core::gfx {

// A decoded picture: width x height pixels row by row, 0xAARRGGBB.
struct GtrImage {
    std::int32_t width = 0, height = 0;
    std::vector<std::uint32_t> argb;
};
// Decodes one picture file (PNG or JPEG bytes); false when it cannot.
typedef std::function<bool(ByteSpan file, GtrImage* out)> GtrImageDecoder;

constexpr std::int32_t kMaxImagePixels = 1 << 20;      // a picture declaring more is not decoded
constexpr std::int64_t kMaxTotalPixels = 8 << 20;      // all pictures and bitmaps of a track together
constexpr std::int64_t kMaxTextPixels = 4 << 20;       // all text of a track laid out
constexpr std::int32_t kMaxLive = 256;                 // things shown at once on one plane
constexpr std::int32_t kMaxScreenSide = 1024;
constexpr std::int32_t kMaxTrackMs = 24 * 60 * 60 * 1000;

enum class GtrKind : std::uint8_t { Text = 1, Bitmap = 2, Image = 3, Rect = 4, TextBlock = 5, ImageTile = 6, BitmapTile = 7 };

// One display event, with everything worked out that does not depend on the time.
struct GtrShow {
    std::int32_t startTick = 0, endTick = 0;
    GtrKind kind = GtrKind::Rect;
    std::uint8_t command = 0x40;       // the display parameter set
    std::int32_t sequence = 0;         // index into GtrTrack::sequences
    std::int32_t event = 0;            // index into that sequence's events
    std::string text;                  // Text and TextBlock: the words as UTF-8
    std::int32_t picture = -1;         // Image, Bitmap: the number of the Gig or Gbm it shows
    std::int32_t natW = 0, natH = 0;   // the object's own size
    std::int32_t w = 0, h = 0;         // the size on the screen: a banner's window replaces one side
    std::int32_t x = 0, y = 0;

    std::int32_t image = -1;           // index into GtrScene::images
    // text and bitmaps: coverage of the foreground, natW to a row (shared: every event of a bitmap shows the same)
    std::shared_ptr<const std::vector<std::uint8_t>> mask;
    std::vector<std::int32_t> cells;   // their character cells (x, y, w, h); a bitmap is one cell
    // colours are the track's bytes (RGB 3:3:2); -1 none
    std::int32_t rectColor = 0, boxColor = -1, fgA = 0, bgA = 0xFF, fgB = 0xE0, bgB = 0xFF;
    bool keyOn = false;
    std::int32_t key = 0;

    std::vector<std::int32_t> move;    // travel: x, y, ticks of every leg
    std::int32_t moveStep = 0;
    bool scroll = false;
    std::int32_t scrollFlags = 0, scrollBg = 0, scrollPeriod = 1, scrollStart = 0, scrollDist = 0, scrollDur = 1;
    std::int32_t blinkOn = 0, blinkOff = 0, blinkCount = 0;
    std::int32_t flashOn = 0, flashOff = 0, flashCount = 0;
    bool wipe = false;
    std::int32_t wipeIn = 0, wipeOut = 0, wipeInTicks = 0, wipeHoldTicks = 0, wipeOutTicks = 0;
    std::vector<std::int32_t> karaoke; // the tick, from the start, at which each character changes colour
    bool hasKaraoke = false;
    std::int32_t switchTick = -1;      // the tick at which all of it does; -1 never
};

struct GtrScene {
    bool valid = false;                // false: the emulator would show nothing
    std::int32_t width = 120, height = 120;
    std::int32_t tickMs = 100;
    std::int32_t durationMs = 0;       // the longest sequence
    std::vector<std::vector<GtrShow>> planes;  // bottom to top: the sequences after the backdrop's, in file order
    std::int32_t backdrop = 0xFF;      // the backdrop colour before any change
    std::vector<std::int32_t> backdropTicks, backdropColors;  // changes by sequence 0
    std::vector<GtrImage> images;
    std::vector<std::string> texts;    // the words of the text events in file order
    std::size_t eventCount() const;
};

GtrScene buildScene(const GtrTrack& track, const GtrImageDecoder& decoder, Findings* findings);

// Width times height of a PNG, JPEG, GIF or BMP picture as its header declares them, before anything is decoded; 0 for a file that is
// none of them. A BMP with a negative height (rows stored top-down) counts by the size of its height. A BMP whose width is not above 0, or
// whose sides pass 65535, gives INT64_MAX: too large to decode.
std::int64_t gtrDeclaredPixels(ByteSpan picture);

// The colour bytes of the format as 0xAARRGGBB, every field stretched to 8 bits.
std::uint32_t gtrColour(std::int32_t rgb332);

}  // namespace edifon::core::gfx
