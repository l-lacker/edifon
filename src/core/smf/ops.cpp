#include "core/smf/ops.h"

#include <algorithm>
#include <string>

namespace edifon::core::smf {

File mergeTracks(const File& file, Findings* findings) {
    File out;
    out.format = 0;
    out.division = file.division;
    if (file.format == 2 && findings != nullptr)
        findings->warn("smf.merge.format2", "a format 2 file holds independent songs; the tracks were merged anyway");

    struct Item {
        std::uint64_t tick;
        std::size_t track;
        std::size_t index;
    };
    std::vector<Item> items;
    std::uint64_t endTick = 0;
    for (std::size_t t = 0; t < file.tracks.size(); t++) {
        const std::vector<Event>& ev = file.tracks[t].events;
        for (std::size_t i = 0; i < ev.size(); i++) {
            endTick = std::max(endTick, ev[i].tick);
            if (!ev[i].isEndOfTrack()) items.push_back(Item{ev[i].tick, t, i});
        }
    }
    // Order inside a track is kept even if its ticks are not sorted, so sort by (tick, track, index).
    std::sort(items.begin(), items.end(), [](const Item& a, const Item& b) {
        if (a.tick != b.tick) return a.tick < b.tick;
        if (a.track != b.track) return a.track < b.track;
        return a.index < b.index;
    });
    Track merged;
    merged.events.reserve(items.size() + 1);
    for (const Item& it : items) merged.events.push_back(file.tracks[it.track].events[it.index]);
    if (!file.tracks.empty() || !merged.events.empty()) {
        merged.events.push_back(endOfTrack(endTick));
        out.tracks.push_back(std::move(merged));
    }
    return out;
}

std::vector<ChannelTrack> splitByChannel(const Track& track) {
    std::vector<ChannelTrack> parts;
    ChannelTrack none;
    ChannelTrack ch[16];
    for (int i = 0; i < 16; i++) ch[i].channel = i;
    std::uint64_t endTick = 0;
    for (const Event& e : track.events) {
        endTick = std::max(endTick, e.tick);
        if (e.isEndOfTrack()) continue;
        if (e.isChannel()) ch[e.channel()].track.events.push_back(e);
        else none.track.events.push_back(e);
    }
    if (!none.track.events.empty()) parts.push_back(std::move(none));
    for (int i = 0; i < 16; i++)
        if (!ch[i].track.events.empty()) parts.push_back(std::move(ch[i]));
    for (ChannelTrack& p : parts) p.track.events.push_back(endOfTrack(endTick));
    return parts;
}

File splitFileByChannel(const File& file) {
    File out;
    out.format = 1;
    out.division = file.division;
    for (const Track& t : file.tracks)
        for (ChannelTrack& p : splitByChannel(t)) out.tracks.push_back(std::move(p.track));
    return out;
}

std::vector<Note> notesFromTrack(const Track& track, Findings* findings) {
    std::vector<Note> notes;
    // Indices of the open notes per channel and key, oldest first.
    struct Open {
        std::vector<std::size_t> items;
        std::size_t head = 0;  // items before head are closed
    };
    std::vector<Open> open(16 * 128);
    std::size_t stray = 0;
    std::uint64_t endTick = 0;
    for (const Event& e : track.events) {
        endTick = std::max(endTick, e.tick);
        if (e.isNoteOn()) {
            Note n;
            n.start = e.tick;
            n.key = e.key() & 0x7F;
            n.velocity = e.velocity();
            n.channel = e.channel();
            open[n.channel * 128 + n.key].items.push_back(notes.size());
            notes.push_back(n);
        } else if (e.isNoteOff()) {
            Open& q = open[e.channel() * 128 + (e.key() & 0x7F)];
            if (q.head >= q.items.size()) {
                stray++;
                continue;
            }
            Note& n = notes[q.items[q.head++]];
            n.length = e.tick >= n.start ? e.tick - n.start : 0;
            n.releaseVelocity = e.status >> 4 == 0x8 ? e.velocity() : 0;
        }
    }
    std::size_t unterminated = 0;
    for (const Open& q : open)
        for (std::size_t i = q.head; i < q.items.size(); i++) {
            Note& n = notes[q.items[i]];
            n.length = endTick >= n.start ? endTick - n.start : 0;
            n.closedAtEnd = true;
            unterminated++;
        }
    if (findings != nullptr) {
        if (unterminated != 0)
            findings->warn("smf.ops.unterminated_note", std::to_string(unterminated) + " note-on events have no note-off; they end with the track");
        if (stray != 0)
            findings->note("smf.ops.stray_note_off", std::to_string(stray) + " note-off events have no note-on; they were ignored");
    }
    // Notes are in note-on order already, and that order has ascending ticks for a sorted track.
    std::stable_sort(notes.begin(), notes.end(), [](const Note& a, const Note& b) { return a.start < b.start; });
    return notes;
}

namespace {

// Where an event goes among the others at the same tick.
enum Group { kOffAfter = 0, kOther = 1, kOn = 2, kOffZero = 3 };

struct Slot {
    std::uint64_t tick;
    int group;
    std::size_t seq;
    Event event;
};

void addNote(std::vector<Slot>& slots, const Note& n, std::size_t& seq) {
    const std::uint8_t ch = n.channel & 0x0F;
    slots.push_back(Slot{n.start, kOn, seq++, noteOn(n.start, ch, n.key, n.velocity)});
    const std::uint64_t end = n.start + n.length;
    // A note-on with velocity 0 would read as a note-off, so a note that was read as velocity 0 cannot exist;
    // clamp to 1 to keep the pair meaningful.
    slots.back().event.data2 = n.velocity == 0 ? 1 : (n.velocity & 0x7F);
    slots.push_back(Slot{end, n.length == 0 ? kOffZero : kOffAfter, seq++, noteOff(end, ch, n.key, n.releaseVelocity)});
}

Track build(std::vector<Slot>& slots, std::uint64_t endTick) {
    std::stable_sort(slots.begin(), slots.end(), [](const Slot& a, const Slot& b) {
        if (a.tick != b.tick) return a.tick < b.tick;
        if (a.group != b.group) return a.group < b.group;
        return a.seq < b.seq;
    });
    Track t;
    t.events.reserve(slots.size() + 1);
    for (Slot& s : slots) {
        endTick = std::max(endTick, s.tick);
        t.events.push_back(std::move(s.event));
    }
    t.events.push_back(endOfTrack(endTick));
    return t;
}

}  // namespace

Track notesToTrack(const std::vector<Note>& notes, std::uint64_t endTick) {
    std::vector<Slot> slots;
    std::size_t seq = 0;
    for (const Note& n : notes) addNote(slots, n, seq);
    return build(slots, endTick);
}

Track replaceNotes(const Track& track, const std::vector<Note>& notes) {
    std::vector<Slot> slots;
    std::size_t seq = 0;
    std::uint64_t endTick = 0;
    for (const Event& e : track.events) {
        if (e.isEndOfTrack()) {
            endTick = std::max(endTick, e.tick);
            continue;
        }
        if (e.isNoteOn() || e.isNoteOff()) continue;
        slots.push_back(Slot{e.tick, kOther, seq++, e});
    }
    for (const Note& n : notes) addNote(slots, n, seq);
    return build(slots, endTick);
}

}  // namespace edifon::core::smf
