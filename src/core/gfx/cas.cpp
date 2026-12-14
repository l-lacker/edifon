#include "core/gfx/cas.h"

#include <cstring>

#include "core/text/sjis.h"

namespace edifon::core::gfx {

namespace {

constexpr std::uint32_t kMaxFields = 2000;  // more fields in one record means the bytes are not a record
constexpr int kMaxDepth = 24;
// Field indices of real records are small (0..60 seen); a larger one means bytes that only look like a record (assumed).
constexpr std::uint32_t kMaxIndex = 4096;

std::uint32_t le32(const std::uint8_t* p) { return (std::uint32_t)p[0] | (std::uint32_t)p[1] << 8 | (std::uint32_t)p[2] << 16 | (std::uint32_t)p[3] << 24; }

bool isTag(ByteSpan b, std::size_t at) {
    if (at + 8 > b.size || b[at] < 'A' || b[at] > 'Z') return false;
    for (std::size_t i = 1; i < 4; i++) {
        const std::uint8_t c = b[at + i];
        if (!((c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9'))) return false;
    }
    return true;
}

CasValue readValue(ByteSpan b, std::size_t from, std::size_t to, int depth);

// A record at at; false when the bytes are not one. *end gets where it ends.
bool readRecord(ByteSpan b, std::size_t at, std::size_t limit, int depth, CasRecord* out, std::size_t* end) {
    out->tag.assign((const char*)b.data + at, 4);
    const std::uint32_t count = le32(b.data + at + 4);
    if (count > kMaxFields) return false;
    std::size_t p = at + 8;
    for (std::uint32_t i = 0; i < count; i++) {
        if (p + 8 > limit || le32(b.data + p) >= kMaxIndex) return false;
        CasField f;
        f.index = le32(b.data + p);
        const std::uint32_t length = le32(b.data + p + 4);
        p += 8;
        if (length > limit - p) return false;
        f.value = readValue(b, p, p + length, depth + 1);
        out->fields.push_back(std::move(f));
        p += length;
    }
    *end = p;
    return true;
}

// Whether the bytes read as records and u32s exactly to their end, with a record among them. Only this level is looked
// at: a field's value is skipped by its length, as whatever it holds it is kept (read or as bytes). Checking first
// keeps the reading linear: nothing is built that would be thrown away.
bool readsAsItems(ByteSpan b, std::size_t from, std::size_t to) {
    std::size_t p = from;
    bool anyRecord = false;
    while (p < to) {
        if (isTag(b, p)) {
            const std::uint32_t count = le32(b.data + p + 4);
            if (count > kMaxFields || p + 8 > to) return false;
            std::size_t q = p + 8;
            for (std::uint32_t i = 0; i < count; i++) {
                if (q + 8 > to || le32(b.data + q) >= kMaxIndex) return false;
                const std::uint32_t length = le32(b.data + q + 4);
                q += 8;
                if (length > to - q) return false;
                q += length;
            }
            p = q;
            anyRecord = true;
        } else if (p + 4 <= to) {
            p += 4;
        } else {
            return false;
        }
    }
    return anyRecord;
}

CasValue readValue(ByteSpan b, std::size_t from, std::size_t to, int depth) {
    CasValue v;
    if (depth <= kMaxDepth && readsAsItems(b, from, to)) {
        std::vector<CasItem> items;
        std::size_t p = from;
        bool ok = true, anyRecord = false;
        while (p < to) {
            if (isTag(b, p)) {
                auto r = std::make_shared<CasRecord>();
                std::size_t end = 0;
                if (!readRecord(b, p, to, depth, r.get(), &end)) {
                    ok = false;
                    break;
                }
                CasItem item;
                item.isRecord = true;
                item.record = r;
                items.push_back(std::move(item));
                anyRecord = true;
                p = end;
            } else if (p + 4 <= to) {
                CasItem item;
                item.number = le32(b.data + p);
                items.push_back(std::move(item));
                p += 4;
            } else {
                ok = false;
                break;
            }
        }
        if (ok && anyRecord && p == to) {
            v.parsed = true;
            v.items = std::move(items);
            return v;
        }
    }
    v.bytes = b.sub(from, to - from).copy();
    return v;
}

void writeValue(ByteWriter& w, const CasValue& v, bool* cut);

void writeRecord(ByteWriter& w, const CasRecord& r, bool* cut) {
    std::string tag = r.tag;
    if (tag.size() > 4) *cut = true;
    tag.resize(4, ' ');
    w.text(tag);
    w.u32le((std::uint32_t)r.fields.size());
    for (const CasField& f : r.fields) {
        w.u32le(f.index);
        // the length is written once the value is: one pass over the tree, however deep it is
        const std::size_t at = w.size();
        w.u32le(0);
        writeValue(w, f.value, cut);
        const std::uint32_t length = (std::uint32_t)(w.size() - at - 4);
        std::vector<std::uint8_t>& out = w.buffer();
        for (int i = 0; i < 4; i++) out[at + (std::size_t)i] = (std::uint8_t)(length >> (8 * i));
    }
}

void writeValue(ByteWriter& w, const CasValue& v, bool* cut) {
    if (!v.parsed) {
        w.bytes(v.bytes.data(), v.bytes.size());
        return;
    }
    for (const CasItem& i : v.items) {
        if (i.isRecord && i.record) writeRecord(w, *i.record, cut);
        else w.u32le(i.number);
    }
}

void count(const CasRecord& r, CasProject* p) {
    if (r.tag == "TRCK") p->tracks++;
    else if (r.tag == "TXTE") p->textEvents++;
    else if (r.tag == "IMGE") p->imageEvents++;
    else if (r.tag == "RCTE") p->rectEvents++;
    for (const CasField& f : r.fields) {
        if (!f.value.parsed) {
            const std::vector<std::uint8_t>& d = f.value.bytes;
            if ((d.size() >= 8 && std::memcmp(d.data(), "\x89PNG\r\n\x1a\n", 8) == 0) || (d.size() >= 3 && d[0] == 0xFF && d[1] == 0xD8 && d[2] == 0xFF)) p->pictures++;
            continue;
        }
        for (const CasItem& i : f.value.items)
            if (i.isRecord && i.record) count(*i.record, p);
    }
}

}  // namespace

std::uint32_t CasValue::number() const { return isNumber() ? le32(bytes.data()) : 0; }

const CasField* CasRecord::field(std::uint32_t index) const {
    for (const CasField& f : fields)
        if (f.index == index) return &f;
    return nullptr;
}

std::string casText(const CasValue& v) {
    if (v.parsed) return std::string();
    return text::sjisToUtf8(v.bytes);
}

void findCasRecords(const CasRecord& from, const char* tag, std::vector<const CasRecord*>* out) {
    if (from.tag == tag) out->push_back(&from);
    for (const CasField& f : from.fields)
        if (f.value.parsed)
            for (const CasItem& i : f.value.items)
                if (i.isRecord && i.record) findCasRecords(*i.record, tag, out);
}

CasProject readCas(ByteSpan b, Findings* f) {
    CasProject p;
    std::size_t end = 0;
    if (!isTag(b, 0) || !readRecord(b, 0, b.size, 0, &p.root, &end)) {
        f->error("cas.not_cas", "the file does not start with a record");
        p.root = CasRecord();
        p.trailing = b.copy();
        return p;
    }
    p.valid = true;
    p.trailing = b.sub(end, b.size - end).copy();
    if (!p.trailing.empty()) f->note("cas.trailing", std::to_string(p.trailing.size()) + " bytes after the project");
    if (const CasField* v = p.root.field(0)) p.version = v->value.number();
    if (const CasField* c = p.root.field(1)) {
        if (c->value.parsed && !c->value.items.empty() && c->value.items[0].isRecord && c->value.items[0].record->tag == "CTSI") {
            const CasRecord& ctsi = *c->value.items[0].record;
            if (const CasField* t = ctsi.field(8)) p.title = casText(t->value);
            if (const CasField* s = ctsi.field(35)) p.soundFile = casText(s->value);
        }
    }
    count(p.root, &p);
    return p;
}

std::vector<std::uint8_t> writeCas(const CasProject& p, Findings* findings) {
    ByteWriter w;
    bool cut = false;
    if (p.valid) writeRecord(w, p.root, &cut);
    w.bytes(p.trailing.data(), p.trailing.size());
    if (cut && findings != nullptr) findings->warn("cas.write.tag_cut", "a record tag is longer than 4 characters; it was cut");
    return w.buffer();
}

}  // namespace edifon::core::gfx
