#include "core/voicefile/m7p.h"

#include <map>
#include <memory>
#include <string>
#include <utility>

#include "core/smaf/voice_msg.h"
#include "core/voicewave.h"

namespace edifon::core::voicefile {

namespace {

const int kMaxDepth = 32;
const std::size_t kMaxNodes = 1000000;  // default.m7p has about 70,000

std::uint32_t be32(ByteSpan d, std::size_t at) {
    return ((std::uint32_t)d[at] << 24) | ((std::uint32_t)d[at + 1] << 16) | ((std::uint32_t)d[at + 2] << 8) | d[at + 3];
}

struct Parser {
    std::size_t nodes = 0;

    M7pNode record(std::uint32_t tag, ByteSpan payload, int depth) {
        M7pNode node;
        node.tag = tag;
        nodes++;
        if (depth < kMaxDepth && nodes < kMaxNodes) {
            std::vector<M7pNode> children;
            if (tag == 0 && list(payload, depth, &children)) {
                node.form = M7pNode::Form::List;
                node.children.swap(children);
                return node;
            }
            if (tag != 0 && payload.size >= 12 && be32(payload, 0) == 0 && be32(payload, 4) == payload.size - 8 &&
                list(payload.sub(8, payload.size - 8), depth + 1, &children)) {
                node.form = M7pNode::Form::Container;
                node.children.swap(children);
                return node;
            }
        }
        node.form = M7pNode::Form::Leaf;
        node.data = payload.copy();
        return node;
    }

    // A count and exactly that many records filling the payload.
    bool list(ByteSpan payload, int depth, std::vector<M7pNode>* out) {
        if (payload.size < 4) return false;
        const std::uint32_t count = be32(payload, 0);
        if (count > (payload.size - 4) / 8) return false;
        std::size_t o = 4;
        std::vector<M7pNode> children;  // not reserved by count: the count is not trusted
        for (std::uint32_t i = 0; i < count; i++) {
            if (payload.size - o < 8) return false;
            const std::uint32_t tag = be32(payload, o);
            const std::uint32_t len = be32(payload, o + 4);
            if (len > payload.size - o - 8) return false;
            children.push_back(record(tag, payload.sub(o + 8, len), depth + 1));
            o += 8 + len;
        }
        if (o != payload.size) return false;
        out->swap(children);
        return true;
    }
};

void writeNode(ByteWriter& w, const M7pNode& node) {
    const std::size_t start = w.size();
    w.u32be(node.tag);
    w.u32be(0);
    if (node.form == M7pNode::Form::Leaf) {
        w.bytes(node.data.data(), node.data.size());
    } else {
        std::size_t listStart = w.size();
        if (node.form == M7pNode::Form::Container) {
            w.u32be(0);
            w.u32be(0);
        }
        w.u32be((std::uint32_t)node.children.size());
        for (const M7pNode& c : node.children) writeNode(w, c);
        if (node.form == M7pNode::Form::Container) w.patchU32be(listStart + 4, (std::uint32_t)(w.size() - listStart - 8));
    }
    w.patchU32be(start + 4, (std::uint32_t)(w.size() - start - 8));
}

const M7pNode* findLeaf(const M7pNode& node, std::uint32_t tag, int depth) {
    if (node.form == M7pNode::Form::Leaf) return node.tag == tag ? &node : nullptr;
    if (depth > kMaxDepth) return nullptr;
    for (const M7pNode& c : node.children) {
        const M7pNode* f = findLeaf(c, tag, depth + 1);
        if (f != nullptr) return f;
    }
    return nullptr;
}

std::string text(const std::vector<std::uint8_t>& d, std::size_t from, std::size_t* next) {
    std::string s;
    std::size_t i = from;
    for (; i < d.size() && d[i] != 0; i++) s += (d[i] >= 0x20 && d[i] < 0x7F) ? (char)d[i] : '?';
    *next = i + 1;
    return s;
}

// The message-21 voices a project voice becomes, by the rules ATS-MA7's files follow (measured: every voice message of
// MA7_Sample.mmf comes out of MA7_Sample.m7p this way; docs/spec/voice-files.md 10). The decoding is
// core/smaf/voice_msg.h's.
void convertVoice(M7pVoice* v, const std::vector<const M7pNode*>& zones) {
    const std::vector<std::uint8_t>& h = v->header;
    if (h.size() < 8) return;
    VoicePlace place;
    place.bankMsb = h[3];
    place.bankLsb = h[4];
    place.program = h[5];
    const bool drum = h[3] == 0x7D;
    const std::string name = v->voice.name;
    if (h[7] == 0) {
        // FM: record 578 holds the 3 common bytes, 4 operators of 10 bytes and the filter block at 43
        const std::vector<std::uint8_t>& f = v->fmBlock;
        if (f.size() < 59) return;
        const int ops = (f[2] & 7) < 2 ? 2 : 4;
        const bool filter = (f[2] & 0x08) != 0;
        std::vector<std::uint8_t> data(f.begin(), f.begin() + 3 + 10 * ops);
        if (filter) data.insert(data.end(), f.begin() + 43, f.begin() + 59);
        Voice voice;
        voice.place = place;
        voice.place.key = drum ? h[6] : 0;
        voice.zoneHigh = 0;
        smaf::decodeVoiceData(Chip::MA7, (std::uint8_t)(filter ? 2 : 0), ByteSpan(data), &voice);
        voice.name = name;
        v->zones.push_back(voice);
        return;
    }
    // a wave voice: record 640 is a 9-byte zone header (bytes 1, 3, 5, 7 the high keys of zones 0..3) and five
    // zone blocks of 33 bytes; the zone records 708 (wave number) and 70A (Fs, loop, end, ROM flag) go with them
    const std::vector<std::uint8_t>& p = v->pcmBlock;
    if (p.size() < 9 + 5 * 33) return;
    struct Zone {
        const std::vector<std::uint8_t>* w708;
        const std::vector<std::uint8_t>* w70a;
        std::size_t index;
    };
    std::vector<Zone> used;
    for (std::size_t z = 0; z < zones.size() && z < 5; z++) {
        const M7pNode* a = findLeaf(*zones[z], 0x708, 0);
        const M7pNode* b = findLeaf(*zones[z], 0x70A, 0);
        if (a == nullptr || b == nullptr || a->data.size() < 2 || b->data.size() < 10) break;
        const bool rom = (b->data[9] & 0x80) != 0;
        if (!rom && a->data[0] == 0 && a->data[1] == 0) break;  // zones are used from the first on, without gaps
        used.push_back(Zone{&a->data, &b->data, z});
    }
    int low = 0;
    for (std::size_t i = 0; i < used.size(); i++) {
        const std::vector<std::uint8_t>& w = *used[i].w70a;
        const std::uint8_t* blk = &p[9 + 33 * used[i].index];
        const bool filter = (blk[1] & 0x08) != 0, pitch = (blk[2] & 0x04) != 0;
        std::vector<std::uint8_t> data;
        data.insert(data.end(), w.begin() + 1, w.begin() + 3);   // Fs
        data.insert(data.end(), blk, blk + 8);                   // pan, LFO/mode, envelope
        data.insert(data.end(), w.begin() + 3, w.begin() + 9);   // address, loop, end
        if (filter) data.insert(data.end(), blk + 8, blk + 24);
        if (filter && pitch) data.insert(data.end(), blk + 24, blk + 33);
        data.push_back((std::uint8_t)((w[9] & 0x80) | ((*used[i].w708)[1] & 0x7F)));
        const std::uint8_t type = (std::uint8_t)(1 | (filter ? 2 : 0) | (filter && pitch ? 4 : 0));
        Voice voice;
        voice.place = place;
        if (drum) {
            voice.place.key = h[6];
            voice.zoneHigh = 0;
        } else if (used.size() > 1) {
            int high = i + 1 < used.size() && 1 + 2 * i < p.size() ? p[1 + 2 * i] : 0x7F;
            if (high < low) high = low;  // damaged: zones must rise
            voice.place.key = (std::uint8_t)(0x80 | (low & 0x7F));
            voice.zoneHigh = (std::uint8_t)high;
            low = high + 1;
        } else {
            voice.place.key = 0;
            voice.zoneHigh = 0x7F;
        }
        smaf::decodeVoiceData(Chip::MA7, type, ByteSpan(data), &voice);
        voice.name = name;
        v->zones.push_back(voice);
    }
}

void collectVoices(const M7pNode& node, std::vector<M7pVoice>* out, int depth, bool song) {
    if (depth > kMaxDepth || node.form == M7pNode::Form::Leaf || out->size() >= kMaxM7pVoices) return;
    if (node.tag == 0x898 || node.tag == 0xA8C) {
        M7pVoice v;
        v.song = node.tag == 0xA8C;
        v.voice.chip = Chip::MA7;
        v.voice.kind = VoiceKind::Raw;
        if (const M7pNode* n = findLeaf(node, 0xC8, depth)) {
            std::size_t next = 0;
            v.voice.name = text(n->data, 0, &next);
            v.category = text(n->data, next, &next);
        }
        if (const M7pNode* h = findLeaf(node, 0x4B0, depth)) v.header = h->data;
        if (const M7pNode* f = findLeaf(node, 0x578, depth)) v.fmBlock = f->data;
        if (const M7pNode* p = findLeaf(node, 0x640, depth)) v.pcmBlock = p->data;
        if (v.header.size() > 6) {
            v.voice.place.bankMsb = v.header[3];
            v.voice.place.bankLsb = v.header[4];
            v.voice.place.program = v.header[5];
            v.voice.place.key = v.header[6];
        }
        std::vector<const M7pNode*> zones;
        for (const M7pNode& c : node.children)
            if (c.tag == 0x3EB) zones.push_back(&c);
        convertVoice(&v, zones);
        if (!v.zones.empty()) v.voice = v.zones[0];
        out->push_back(v);
        return;
    }
    (void)song;
    for (const M7pNode& c : node.children) collectVoices(c, out, depth + 1, song);
}

// The waves of a list, by number: the user wave library (records 1068) or the song's (the records under 2C1).
typedef std::map<int, std::shared_ptr<const Sample>> WaveMap;

void collectWaves(const M7pNode& node, int depth, bool inSong, WaveMap* library, WaveMap* song) {
    if (depth > kMaxDepth || node.form == M7pNode::Form::Leaf) return;
    inSong = inSong || node.tag == 0x2C1;
    const M7pNode* number = nullptr;
    const M7pNode* name = nullptr;
    const M7pNode* bytes = nullptr;
    for (const M7pNode& c : node.children) {
        if (c.form != M7pNode::Form::Leaf) continue;
        if (c.tag == 0xFA0) number = &c;
        else if (c.tag == 0xFA1) name = &c;
        else if (c.tag == 0xFA2) bytes = &c;
    }
    if (number != nullptr && bytes != nullptr && number->data.size() >= 2 && !bytes->data.empty()) {
        const int id = number->data[0] << 8 | number->data[1];
        std::size_t next = 0;
        std::string label = name != nullptr ? text(name->data, 0, &next) : std::string();
        const std::size_t dot = label.rfind('.');  // the name is the sound file the wave was made of
        if (dot != std::string::npos && dot > 0) label.resize(dot);
        if (id > 0 && id < 128) (inSong ? song : library)->insert(std::make_pair(id, makeCarriedWave(label, id, 0, bytes->data)));
        return;
    }
    for (const M7pNode& c : node.children) collectWaves(c, depth + 1, inSong, library, song);
}

}  // namespace

M7pFile readM7p(ByteSpan data, Findings* findings) {
    M7pFile file;
    if (data.size < 8) {
        if (findings != nullptr) findings->error("voicefile.signature", "too short for an MA-7 project file");
        file.trailing = data.copy();
        return file;
    }
    const std::uint32_t tag = be32(data, 0);
    const std::uint32_t len = be32(data, 4);
    if (len > data.size - 8) {
        if (findings != nullptr) findings->error("voicefile.size", "the root record is longer than the file");
        file.trailing = data.copy();
        return file;
    }
    Parser p;
    file.root = p.record(tag, data.sub(8, len), 0);
    file.hasRoot = true;
    if (tag != 0 || file.root.form != M7pNode::Form::List) {
        if (findings != nullptr) findings->warn("voicefile.signature", "the root record is not a list; kept as bytes");
    }
    if (8 + (std::size_t)len < data.size) {
        file.trailing = data.sub(8 + len, data.size - 8 - len).copy();
        if (findings != nullptr) findings->addAt(Severity::Note, "voicefile.trailing", "bytes after the root record", 8 + (std::uint64_t)len);
    }
    return file;
}

std::vector<std::uint8_t> writeM7p(const M7pFile& file) {
    ByteWriter w;
    if (file.hasRoot) writeNode(w, file.root);
    w.bytes(file.trailing.data(), file.trailing.size());
    return w.buffer();
}

std::vector<M7pVoice> m7pVoices(const M7pFile& file) {
    std::vector<M7pVoice> out;
    if (!file.hasRoot) return out;
    collectVoices(file.root, &out, 0, false);
    WaveMap library, song;
    collectWaves(file.root, 0, false, &library, &song);
    for (M7pVoice& v : out) {
        auto give = [&](Voice* voice) {
            if (!playsRamWave(*voice)) return;
            const int id = voice->wave.waveId;
            // a voice of the song plays the song's wave of that number, else the library's
            const WaveMap::const_iterator own = v.song ? song.find(id) : song.end();
            const WaveMap::const_iterator lib = library.find(id);
            if (own != song.end()) voice->carriedWave = own->second;
            else if (lib != library.end()) voice->carriedWave = lib->second;
        };
        give(&v.voice);
        for (Voice& z : v.zones) give(&z);
    }
    return out;
}

}  // namespace edifon::core::voicefile
