// What the "About this tune" window shows, decided without Dear ImGui so that it is tested on its own: when the numbers are
// made again (when the document's revision changes), the plain lines about the whole tune, the cells of the channel
// table with the reasons for the red ones, the sort orders, and the table as text for the clipboard.
//
// The numbers are core/stats; the words are translated here (see app/tr.h).
#pragma once
#include <cstdint>
#include <string>
#include <vector>

#include "core/model/song.h"
#include "core/stats.h"

namespace edifon::app::stats {

// The statistics of the document's song, made again only when its revision is not the one they were made for. The
// file's weight needs the exporter, which is the slow part: it is asked for in the same step.
class Cache {
public:
    // True when the numbers were made again.
    bool update(const core::Song& song, std::uint64_t revision, bool busy = false);
    void invalidate() { valid_ = false; }
    bool valid() const { return valid_; }
    const core::SongStats& stats() const { return stats_; }
    int runs() const { return runs_; }

private:
    core::SongStats stats_;
    std::uint64_t revision_ = 0;
    bool valid_ = false;
    int runs_ = 0;
};

// One line about the whole tune. over: it is a number above what the chip allows, and hint says why in one sentence.
struct Line {
    std::string text;
    bool over = false;
    std::string hint;
};

// The few plain lines at the top of the window.
std::vector<Line> summaryLines(const core::SongStats& stats, const core::Song& song);

enum Column { CChannel, CVoice, CNotes, CKeys, CVelocity, CAtOnce, CFirst, CLast, CControls, CLamp, CColumnCount };

const char* columnTitle(Column column);   // translated
const char* columnHint(Column column);    // translated, one sentence

// The text of a cell, and whether it is over the chip's limit (then reason says why, in one sentence).
std::string cellText(const core::SongStats& stats, const core::ChannelStats& channel, const core::Song& song, Column column);
bool cellOver(const core::ChannelStats& channel, Column column, std::string* reason);

// True when a goes before b when the table is sorted by this column (ascending).
bool lessBy(Column column, const core::ChannelStats& a, const core::ChannelStats& b, const core::Song& song);
// The rows' order for a sort: indexes into stats.channels. Ties keep the channel order.
std::vector<int> order(const core::SongStats& stats, const core::Song& song, Column column, bool ascending);

// The table as text for the clipboard: a header line and a line a channel, cells separated by tabs, in the order given.
std::string tableText(const core::SongStats& stats, const core::Song& song, const std::vector<int>& rows);

// "C5 to G6" for the keys of a channel, "" without notes.
std::string keysText(const core::ChannelStats& channel);

}  // namespace edifon::app::stats
