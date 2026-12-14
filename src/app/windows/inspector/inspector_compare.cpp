#include "app/windows/inspector/inspector_compare.h"

#include <algorithm>
#include <cstdio>
#include <map>
#include <utility>
#include <vector>

#include "app/tr.h"

namespace edifon::app::inspector {

using namespace edifon::core;
using namespace edifon::core::smaf;

namespace {

enum Part { kNotes, kEvents, kVoices, kWaves, kText, kPictures, kOther, kPartCount };

struct Builder {
    const Inspected& a;
    const Inspected& b;
    Comparison out;
    bool partSeen[kPartCount] = {};
    bool partDiffers[kPartCount] = {};

    Builder(const Inspected& x, const Inspected& y) : a(x), b(y) {}

    const Node& na(int i) const { return a.nodes[(std::size_t)i]; }
    const Node& nb(int i) const { return b.nodes[(std::size_t)i]; }

    void lightRange(std::vector<bool>* v, std::size_t from, std::size_t to) {
        for (std::size_t i = from; i < to && i < v->size(); i++) (*v)[i] = true;
    }

    // which part of the tune a chunk belongs to, for the sentence
    static Part partOf(const Node& n, const std::vector<Node>& nodes) {
        for (int i = (int)(&n - nodes.data()); i >= 0; i = nodes[(std::size_t)i].parent) {
            const ChunkId id = nodes[(std::size_t)i].id;
            if (nodes[(std::size_t)i].chunk == nullptr) {
                if (nodes[(std::size_t)i].parent < 0 && nodes[(std::size_t)i].kind != NodeKind::File) return kOther;
                continue;
            }
            if (id == id::kSequence) return kEvents;
            if (id == id::kSetup) return kVoices;
            if (id == id::kStreamPcm || chunkPrefix(id) == id::kStreamWave || chunkPrefix(id) == id::kAudioWave || chunkPrefix(id) == id::kAudioTrack) return kWaves;
            if (id == id::kContents || id == id::kOptional || chunkPrefix(id) == id::kDataChannel) return kText;
            if (chunkPrefix(id) == id::kGraphicsTrack) return kPictures;
        }
        return kOther;
    }

    bool sameData(const Node& x, const Node& y) const {
        if (x.kind != y.kind) return false;
        if (x.chunk != nullptr && y.chunk != nullptr) {
            return x.chunk->data == y.chunk->data && x.chunk->size() == y.chunk->size() && x.chunk->tail == y.chunk->tail;
        }
        if (x.kind == NodeKind::Crc) return a.file.storedCrc == b.file.storedCrc;
        if (x.kind == NodeKind::File) return a.file.declaredSize == b.file.declaredSize;
        if (x.kind == NodeKind::Tail || x.kind == NodeKind::Trailing) {
            return x.size() == y.size() && std::equal(a.bytes.begin() + (long)x.begin, a.bytes.begin() + (long)x.end, b.bytes.begin() + (long)y.begin);
        }
        return true;
    }

    // marks the bytes of an aligned pair that differ: the size field, the header or the data
    void diffBytes(const Node& x, const Node& y) {
        if (x.chunk != nullptr && y.chunk != nullptr) {
            if (x.chunk->size() != y.chunk->size() || x.chunk->declaredSize != y.chunk->declaredSize) {
                lightRange(&out.diffA, x.begin + 4, x.begin + 8);
                lightRange(&out.diffB, y.begin + 4, y.begin + 8);
            }
            const std::vector<std::uint8_t>& p = x.chunk->data;
            const std::vector<std::uint8_t>& q = y.chunk->data;
            const std::size_t common = std::min(p.size(), q.size());
            for (std::size_t i = 0; i < common; i++)
                if (p[i] != q[i]) {
                    if (x.dataBegin + i < out.diffA.size()) out.diffA[x.dataBegin + i] = true;
                    if (y.dataBegin + i < out.diffB.size()) out.diffB[y.dataBegin + i] = true;
                }
            if (p.size() > common && x.chunk->children.empty()) lightRange(&out.diffA, x.dataBegin + common, x.dataBegin + p.size());
            if (q.size() > common && y.chunk->children.empty()) lightRange(&out.diffB, y.dataBegin + common, y.dataBegin + q.size());
        } else if (x.kind == NodeKind::Crc || x.kind == NodeKind::File || x.kind == NodeKind::Tail || x.kind == NodeKind::Trailing) {
            if (!sameData(x, y)) {
                lightRange(&out.diffA, x.kind == NodeKind::File ? 4 : x.begin, x.kind == NodeKind::File ? 8 : x.end);
                lightRange(&out.diffB, y.kind == NodeKind::File ? 4 : y.begin, y.kind == NodeKind::File ? 8 : y.end);
            }
        }
    }

    void onlyOne(int index, bool inA, int depth) {
        const std::vector<Node>& nodes = inA ? a.nodes : b.nodes;
        const Node& n = nodes[(std::size_t)index];
        CompareRow r;
        (inA ? r.a : r.b) = index;
        r.depth = depth;
        r.status = inA ? Same::OnlyA : Same::OnlyB;
        r.idText = n.idText;
        r.name = n.name;
        out.rows.push_back(r);
        lightRange(inA ? &out.diffA : &out.diffB, n.begin, n.end);
        const Part p = partOf(n, nodes);
        partSeen[p] = partDiffers[p] = true;
        for (int k : n.children) onlyOne(k, inA, depth + 1);
    }

    // returns whether the pair, with everything inside it, is the same
    bool pair(int ia, int ib, int depth) {
        const Node& x = na(ia);
        const Node& y = nb(ib);
        const std::size_t at = out.rows.size();
        CompareRow r;
        r.a = ia;
        r.b = ib;
        r.depth = depth;
        r.idText = x.idText;
        r.name = x.name;
        out.rows.push_back(r);
        bool same = sameData(x, y);
        if (!same) diffBytes(x, y);
        const Part p = partOf(x, a.nodes);
        partSeen[p] = true;
        if (!same) partDiffers[p] = true;
        // children in order: each of the first file's meets the next of the second with the same ID
        // (the second file's children are indexed by (id, kind) into queues, so that matching is linear)
        std::vector<char> used(y.children.size(), 0);
        std::map<std::pair<decltype(Node::id), int>, std::pair<std::vector<std::size_t>, std::size_t>> queues;
        for (std::size_t k = 0; k < y.children.size(); k++) {
            const Node& c = nb(y.children[k]);
            queues[std::make_pair(c.id, (int)c.kind)].first.push_back(k);
        }
        for (int ca : x.children) {
            int found = -1;
            const auto q = queues.find(std::make_pair(na(ca).id, (int)na(ca).kind));
            if (q != queues.end() && q->second.second < q->second.first.size()) found = (int)q->second.first[q->second.second++];
            if (found < 0) {
                onlyOne(ca, true, depth + 1);
                same = false;
            } else {
                used[(std::size_t)found] = 1;
                if (!pair(ca, y.children[(std::size_t)found], depth + 1)) same = false;
            }
        }
        for (std::size_t k = 0; k < y.children.size(); k++)
            if (!used[k]) {
                onlyOne(y.children[k], false, depth + 1);
                same = false;
            }
        out.rows[at].status = same ? Same::Equal : Same::Different;
        return same;
    }

    // notes and other events of the score tracks, compared as decoded
    void decodedEvents() {
        for (const ScoreTrack& s : a.scores) {
            const ScoreTrack* other = nullptr;
            for (const ScoreTrack& t : b.scores)
                if (t.number == s.number) other = &t;
            if (other == nullptr) continue;
            bool notesSame = true, eventsSame = true;
            std::vector<const Event*> na_, nb_, oa, ob;
            for (const Event& e : s.sequence.events) (e.kind == EventKind::Note ? na_ : oa).push_back(&e);
            for (const Event& e : other->sequence.events) (e.kind == EventKind::Note ? nb_ : ob).push_back(&e);
            auto equal = [](const std::vector<const Event*>& p, const std::vector<const Event*>& q, bool keys) {
                if (p.size() != q.size()) return false;
                for (std::size_t i = 0; i < p.size(); i++) {
                    const Event& x = *p[i];
                    const Event& y = *q[i];
                    if (x.tick != y.tick || x.kind != y.kind || x.channel != y.channel) return false;
                    if (keys && (x.key != y.key || x.gate != y.gate || x.velocity != y.velocity)) return false;
                    if (!keys && (x.number != y.number || x.value != y.value || x.bytes != y.bytes)) return false;
                }
                return true;
            };
            notesSame = equal(na_, nb_, true);
            eventsSame = equal(oa, ob, false);
            partSeen[kNotes] = partSeen[kEvents] = true;
            // the events were counted as one part by their chunk; split them here
            if (!notesSame) partDiffers[kNotes] = true;
            if (!eventsSame) partDiffers[kEvents] = true;
        }
        // a sequence whose bytes differ but whose events do not is "stored differently", not different
        bool anyDecoded = !a.scores.empty() && !b.scores.empty();
        if (anyDecoded && !partDiffers[kNotes] && !partDiffers[kEvents]) {
            partDiffers[kEvents] = false;
            storedDifferently = true;
        }
    }
    bool storedDifferently = false;
};

std::string joined(const std::vector<std::string>& items) {
    std::string s;
    for (std::size_t i = 0; i < items.size(); i++) s += (i ? ", " : "") + items[i];
    return s;
}

}  // namespace

Comparison compare(const Inspected& a, const Inspected& b) {
    Builder bd(a, b);
    bd.out.diffA.assign(a.bytes.size(), false);
    bd.out.diffB.assign(b.bytes.size(), false);
    bd.out.identical = a.bytes == b.bytes;
    // the roots: the file chunks meet, then what lies after them
    if (!a.nodes.empty() && !b.nodes.empty()) bd.pair(0, 0, 0);
    int ta = -1, tb = -1;
    for (std::size_t i = 1; i < a.nodes.size(); i++)
        if (a.nodes[i].parent < 0) ta = (int)i;
    for (std::size_t i = 1; i < b.nodes.size(); i++)
        if (b.nodes[i].parent < 0) tb = (int)i;
    if (ta >= 0 && tb >= 0) bd.pair(ta, tb, 0);
    else if (ta >= 0) bd.onlyOne(ta, true, 0);
    else if (tb >= 0) bd.onlyOne(tb, false, 0);
    for (bool d : bd.out.diffA) bd.out.differingA += d ? 1 : 0;
    for (bool d : bd.out.diffB) bd.out.differingB += d ? 1 : 0;

    // the decoded parts: the events of the tracks tell notes from the rest, which the chunk walk counted together
    bd.partDiffers[kNotes] = bd.partSeen[kNotes] = false;
    const bool eventsBytesDiffer = bd.partDiffers[kEvents];
    bd.partDiffers[kEvents] = false;
    bd.partSeen[kEvents] = false;
    bd.decodedEvents();
    if (eventsBytesDiffer && !bd.partSeen[kNotes]) {
        // nothing decoded: the sequences differ as bytes
        bd.partSeen[kEvents] = bd.partDiffers[kEvents] = true;
    }

    if (bd.out.identical) {
        bd.out.summary = TR("The two files are the same, byte for byte.");
        return std::move(bd.out);
    }
    const struct { Part part; const char* name; } names[] = {{kNotes, TR("notes")}, {kEvents, TR("other events")}, {kVoices, TR("voices")},
                                                             {kWaves, TR("recorded sounds")}, {kText, TR("text")}, {kPictures, TR("pictures")}, {kOther, TR("the rest")}};
    std::vector<std::string> same, different;
    for (const auto& n : names) {
        if (!bd.partSeen[n.part]) continue;
        (bd.partDiffers[n.part] ? different : same).push_back(n.name);
    }
    char buf[512];
    if (different.empty()) {
        bd.out.summary = TR("Everything that was compared is the same. The files differ only in how it is stored: sizes, packing or the CRC.");
    } else if (same.empty()) {
        std::snprintf(buf, sizeof buf, TR("Different: %s."), joined(different).c_str());
        bd.out.summary = buf;
    } else {
        std::snprintf(buf, sizeof buf, TR("Same: %s. Different: %s."), joined(same).c_str(), joined(different).c_str());
        bd.out.summary = buf;
    }
    return std::move(bd.out);
}

std::vector<FieldPair> compareFields(const Detail& a, const Detail& b) {
    std::vector<FieldPair> out;
    std::vector<char> used(b.fields.size(), 0);
    for (const Field& f : a.fields) {
        FieldPair p;
        p.name = f.name;
        p.a = f.value;
        p.hasA = true;
        p.offsetA = f.offset;
        p.sizeA = f.size;
        for (std::size_t k = 0; k < b.fields.size(); k++)
            if (!used[k] && b.fields[k].name == f.name) {
                used[k] = 1;
                p.b = b.fields[k].value;
                p.hasB = true;
                p.offsetB = b.fields[k].offset;
                p.sizeB = b.fields[k].size;
                break;
            }
        p.same = p.hasB && p.a == p.b;
        out.push_back(p);
    }
    for (std::size_t k = 0; k < b.fields.size(); k++)
        if (!used[k]) {
            FieldPair p;
            p.name = b.fields[k].name;
            p.b = b.fields[k].value;
            p.hasB = true;
            p.offsetB = b.fields[k].offset;
            p.sizeB = b.fields[k].size;
            p.same = false;
            out.push_back(p);
        }
    return out;
}

}  // namespace edifon::app::inspector
