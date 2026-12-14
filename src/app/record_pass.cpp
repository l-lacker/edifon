// One pass of a recording written into the tune. See record_pass.h.
#include "app/record_pass.h"

#include <algorithm>

#include "core/model/edit.h"

namespace edifon::app {

namespace {

bool sameNote(const core::Note& a, const core::Note& b) {
    return a.start == b.start && a.key == b.key && a.length == b.length && a.velocity == b.velocity;
}

bool noteLess(const core::Note& a, const core::Note& b) {
    return a.start != b.start ? a.start < b.start : a.key < b.key;
}

// Writes the notes into the song's pattern and channel; a pattern that is gone takes nothing.
void writeInto(core::Song& song, int pattern, int channel, const std::vector<core::Note>& notes) {
    if (song.pattern(pattern) == nullptr || channel < 0 || channel >= (int)song.channels.size()) return;
    core::Part& part = core::editPart(song, pattern, channel);
    part.notes = addPlayed(part.notes, notes);
}

}  // namespace

std::vector<core::Note> addPlayed(const std::vector<core::Note>& part, const std::vector<core::Note>& played) {
    std::vector<core::Note> out = part;
    for (const core::Note& n : played) {
        bool there = false;
        for (core::Note& p : out) {
            if (sameNote(p, n)) there = true;
            // a held note shown by an earlier step of the pass, shorter then: it has grown since
            else if (!there && p.start == n.start && p.key == n.key && p.velocity == n.velocity && p.length < n.length) {
                p.length = n.length;
                there = true;
            }
        }
        if (!there) out.push_back(n);
    }
    std::stable_sort(out.begin(), out.end(), noteLess);
    return out;
}

void RecordPass::start(const Document& doc, int pattern, int channel, core::Tick clipStart) {
    pattern_ = pattern;
    channel_ = channel;
    clipStart_ = clipStart;
    generation_ = doc.generation();
    open_ = false;
    revision_ = 0;
}

void RecordPass::show(Document& doc, const std::vector<core::Note>& notes) {
    if (!active()) return;
    if (doc.generation() != generation_) {  // another tune: nothing of this pass belongs in it
        drop();
        return;
    }
    const bool ours = open_ && doc.inGesture() && doc.revision() == revision_;
    if (!ours) {
        if (doc.inGesture()) {
            return;  // someone else is dragging (or wrote into our gesture): wait until they are done
        }
        if (notes.empty()) return;  // nothing to show: no undo step for it
        doc.beginGesture("Record notes");
        open_ = true;
    }
    const int pattern = pattern_, channel = channel_;
    // the gesture starts from the tune before it; notes an earlier step of this pass kept are not added twice
    doc.gestureEdit([&](core::Song& song) { writeInto(song, pattern, channel, notes); });
    revision_ = doc.revision();
}

void RecordPass::end(Document& doc, const std::vector<core::Note>& notes) {
    if (!active()) return;
    if (doc.generation() != generation_) {
        drop();
        return;
    }
    show(doc, notes);
    if (open_ && doc.inGesture() && doc.revision() == revision_) {
        doc.endGesture();
    } else if (!notes.empty()) {
        // another gesture is open: the notes wait for it (flush), so that the pass loses none of them
        pending_.pattern = pattern_;
        pending_.channel = channel_;
        pending_.generation = generation_;
        pending_.notes = notes;
    }
    pattern_ = -1;
    channel_ = -1;
    open_ = false;
}

void RecordPass::flush(Document& doc) {
    if (pending_.pattern < 0) return;
    if (doc.generation() != pending_.generation) {
        pending_ = Pending();
        return;
    }
    if (doc.inGesture()) return;
    const Pending p = pending_;
    pending_ = Pending();
    doc.edit("Record notes", [&](core::Song& song) { writeInto(song, p.pattern, p.channel, p.notes); });
}

void RecordPass::drop() {
    pattern_ = -1;
    channel_ = -1;
    open_ = false;
    pending_ = Pending();
}

}  // namespace edifon::app
