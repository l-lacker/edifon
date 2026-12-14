#include "app/windows/pictures/pictures_model.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

#include "core/gfx/gtr_edit.h"
#include "core/gfx/gtr_scene.h"
#include "core/gfx/gtr_text.h"

namespace edifon::app::pictures {

using core::gfx::GtrCommand;
using core::gfx::GtrTrack;

std::vector<Row> buildRows(const GtrTrack& t) {
    std::vector<Row> rows;
    const std::int32_t tickMs = t.tickMs > 0 ? t.tickMs : 100;
    for (std::size_t s = 0; s < t.sequences.size(); s++) {
        const core::gfx::GtrSequence& q = t.sequences[s];
        for (std::size_t e = 0; e < q.events.size(); e++) {
            const GtrCommand& c = q.events[e];
            Row r;
            r.sequence = (int)s;
            r.event = (int)e;
            r.plane = q.number / 16;
            r.tick = c.tick;
            r.ms = (std::int32_t)std::min<std::int64_t>((std::int64_t)c.tick * tickMs, 0x7FFFFFFF);
            r.endMs = r.ms;
            if (c.command == 0x01) {
                r.kind = RowKind::WholeScreen;
            } else if (c.command == 0x20 && q.number == 0 && !c.body.empty()) {
                r.kind = RowKind::Backdrop;
                r.colour = c.body[0];
            } else if (c.command == 0x21 && q.number != 0) {
                r.kind = RowKind::Window;
            } else if (c.command >= 0x40 && c.command <= 0x7F && q.number != 0) {
                core::gfx::DisplayInfo d;
                if (!core::gfx::readDisplay(c, &d)) continue;
                r.endMs = (std::int32_t)std::min<std::int64_t>((std::int64_t)(c.tick + d.duration) * tickMs, 0x7FFFFFFF);
                r.karaoke = d.karaoke;
                r.moves = d.moves;
                r.blinks = d.blinks;
                r.banner = d.banner;
                r.fades = d.fades;
                switch (d.objectType) {
                    case 1: r.kind = RowKind::Text; break;
                    case 5: r.kind = RowKind::TextBlock; break;
                    case 2: case 3: r.kind = RowKind::Picture; break;
                    case 6: case 7: r.kind = RowKind::Tile; break;
                    case 4: r.kind = RowKind::Rectangle; r.colour = d.rectColor; break;
                    default: r.kind = RowKind::Other; break;
                }
                r.picture = d.objectId;
                if (!d.text.empty()) r.text = core::gfx::text::string(d.text, t.utf8);
            } else {
                continue;  // no operation, or something the emulator skips
            }
            rows.push_back(r);
        }
    }
    std::stable_sort(rows.begin(), rows.end(), [](const Row& a, const Row& b) { return a.ms != b.ms ? a.ms < b.ms : a.plane < b.plane; });
    return rows;
}

int rowAt(const std::vector<Row>& rows, std::int32_t ms) {
    int found = -1;
    for (std::size_t i = 0; i < rows.size() && rows[i].ms <= ms; i++) found = (int)i;
    return found;
}

bool rowShowing(const Row& r, std::int32_t ms) {
    return ms >= r.ms && ms < r.endMs;
}

std::int32_t msOfPosition(const core::Song& song, core::Tick position) {
    const double ms = song.time.ticksToMs(position < 0 ? 0 : position);
    return (std::int32_t)std::min(ms + 0.5, 2.0e9);
}

core::Tick positionOfMs(const core::Song& song, std::int32_t ms) {
    return song.time.msToTicks(ms < 0 ? 0 : ms);
}

std::uint32_t trackTickOfMs(const GtrTrack& t, std::int32_t ms) {
    const std::int32_t tickMs = t.tickMs > 0 ? t.tickMs : 100;
    return ms <= 0 ? 0 : (std::uint32_t)(ms / tickMs);
}

std::string clockText(std::int32_t ms) {
    if (ms < 0) ms = 0;
    char buf[32];
    std::snprintf(buf, sizeof buf, "%d:%02d.%d", ms / 60000, (ms / 1000) % 60, (ms / 100) % 10);
    return buf;
}

std::string barBeatText(const core::Song& song, std::int32_t ms) {
    const core::TimeMap::BarBeat b = song.time.barBeatAt(positionOfMs(song, ms));
    char buf[32];
    std::snprintf(buf, sizeof buf, "%d.%d", b.bar, b.beat);
    return buf;
}

int screenSide(int side) {
    return std::min(std::max(1, side), core::gfx::kMaxScreenSide);
}

int zoomToFit(int w, int h, float roomW, float roomH) {
    if (w <= 0 || h <= 0) return 1;
    const int z = (int)std::floor(std::min(roomW / (float)w, roomH / (float)h));
    return z < 1 ? 1 : (z > 16 ? 16 : z);
}

const std::vector<Swatch>& swatches() {
    static const std::vector<Swatch> list = {
        {0x00, "Black"}, {0xFF, "White"}, {0x92, "Grey"}, {0xE0, "Red"}, {0xF0, "Orange"}, {0xFC, "Yellow"},
        {0x1C, "Green"}, {0x1F, "Cyan"}, {0x03, "Blue"}, {0x02, "Dark blue"}, {0xE3, "Magenta"}, {0x60, "Brown"},
    };
    return list;
}

}  // namespace edifon::app::pictures
