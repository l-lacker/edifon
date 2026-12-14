#include "core/voicefile/m7p.h"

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

void collectVoices(const M7pNode& node, std::vector<M7pVoice>* out, int depth) {
    if (depth > kMaxDepth || node.form == M7pNode::Form::Leaf) return;
    if (node.tag == 0x898) {
        M7pVoice v;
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
        if (!v.fmBlock.empty()) {
            v.voice.rawType = 2;
            v.voice.extra = v.fmBlock;
        }
        out->push_back(v);
        return;
    }
    for (const M7pNode& c : node.children) collectVoices(c, out, depth + 1);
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
    if (file.hasRoot) collectVoices(file.root, &out, 0);
    return out;
}

}  // namespace edifon::core::voicefile
