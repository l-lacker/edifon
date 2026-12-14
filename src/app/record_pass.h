// One pass of a recording written into the tune: what the keys played during a pass over the pattern becomes one undo
// step, shown in the pattern as it grows through a gesture of the document. Other things happen meanwhile, and none
// of them may lose or misplace notes:
//   - another gesture is opened (the tempo or the master volume dragged while the pass runs): the notes wait and are
//     written when it ends, also when the pass ends in the meantime;
//   - another change ended the pass's gesture, or wrote into it: the notes are written again, and the ones the part
//     has already are not added twice;
//   - another tune was opened (Document::generation changed): the pass and its waiting notes are dropped, and the
//     new tune is not touched.
// No Dear ImGui here; the tests are in tests/app/test_record_pass.cpp.
#pragma once
#include <cstdint>
#include <vector>

#include "app/document.h"
#include "core/model/song.h"

namespace edifon::app {

class RecordPass {
public:
    bool active() const { return pattern_ >= 0; }
    int pattern() const { return pattern_; }
    int channel() const { return channel_; }
    core::Tick clipStart() const { return clipStart_; }

    // A pass begins writing into a pattern and a channel of the document's tune as it is now.
    void start(const Document& doc, int pattern, int channel, core::Tick clipStart);
    // Shows every note of the pass so far (already pulled to the grid).
    void show(Document& doc, const std::vector<core::Note>& notes);
    // Ends the pass with its last notes: one undo step, or notes that wait for another gesture to end.
    void end(Document& doc, const std::vector<core::Note>& notes);
    // Writes notes that waited for another gesture, once it has ended. Call once a frame.
    void flush(Document& doc);
    // Forgets the pass and anything waiting, without touching the tune.
    void drop();
    bool waiting() const { return pending_.pattern >= 0; }

private:
    struct Pending {
        int pattern = -1;
        int channel = -1;
        std::uint64_t generation = 0;
        std::vector<core::Note> notes;
    };
    int pattern_ = -1;
    int channel_ = -1;
    core::Tick clipStart_ = 0;
    std::uint64_t generation_ = 0;
    bool open_ = false;           // a gesture of ours is open
    std::uint64_t revision_ = 0;  // the document's revision after our last change, to see a change by someone else
    Pending pending_;
};

// The part's notes with those of "played" added that it does not have already (same start, key, length and
// velocity), in the part's order. A note the part has with the same start, key and velocity but shorter is a held
// note shown earlier: it takes the new length instead of being added again.
std::vector<core::Note> addPlayed(const std::vector<core::Note>& part, const std::vector<core::Note>& played);

}  // namespace edifon::app
