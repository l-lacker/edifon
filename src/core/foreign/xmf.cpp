// XMF 1.00, 1.01 and 2.00 and Mobile XMF: a tree of folders and files that holds a Standard MIDI File and a bank of
// instruments (DLS), each plain or packed with zlib. The rules are those of the MMA's recommended practices RP-030, 039,
// 040, 042 and 043 as polyfon's reader (midi/Xmf.kt) has them, which was tried on the XMF files of real phones.
//
// Header: "XMF_", version, [2.00: file type and revision, 4 bytes each], file length, metadata types table (length and
// entries), start and end of the tree; numbers are variable-length. Node: length, contained items (0 for a file), header
// length, metadata (length and items), unpackers (length and entries), then a reference: 1 the content follows, 2 it lies
// at an offset of the file, 3 another node stands for this one, 4 and up it is outside.
#include <algorithm>
#include <cstring>
#include <map>

#include "core/convert/text.h"
#include "core/foreign/foreign.h"

namespace edifon::core::foreign {

namespace {

const std::size_t kMaxUnpacked = 64u * 1024 * 1024;

struct Item {  // a file of the tree
    std::size_t start = 0, end = 0;
    bool open = false;      // its end is where the next one begins
    int format = -1;        // the standard resource format it names: 0, 1 MIDI, 2..5 DLS
    int packed = 0;         // 0 plain, 1 zlib, 2 a maker's own way
    std::map<int, std::string> texts;  // by standard field, from the root down
};

struct Parser {
    ByteSpan d;
    std::vector<Item> items;
    int nodes = 0;
    bool damaged = false;

    bool number(std::size_t* at, std::size_t end, std::size_t* out) {
        std::uint64_t v = 0;
        for (int i = 0; i < 5; i++) {
            if (*at >= end) return false;
            const std::uint8_t b = d[(*at)++];
            v = (v << 7) | (b & 0x7F);
            if (b < 0x80) {
                *out = (std::size_t)v;
                return v < 0x7FFFFFFF;
            }
        }
        return false;
    }

    static std::string words(ByteSpan b, std::size_t format) {
        if (format == 2 || format == 3) {  // UTF-16, high byte first
            std::string s;
            for (std::size_t i = 0; i + 1 < b.size; i += 2) {
                const unsigned c = ((unsigned)b[i] << 8) | b[i + 1];
                if (c == 0 || c == 0xFEFF) continue;
                if (c < 0x80) s += (char)c;
                else if (c < 0x800) s += (char)(0xC0 | (c >> 6)), s += (char)(0x80 | (c & 63));
                else s += (char)(0xE0 | (c >> 12)), s += (char)(0x80 | ((c >> 6) & 63)), s += (char)(0x80 | (c & 63));
            }
            return s;
        }
        std::vector<std::uint8_t> bytes = b.copy();
        while (!bytes.empty() && bytes.back() == 0) bytes.pop_back();
        return midiTextToUtf8(bytes);
    }

    void metadata(std::size_t at, std::size_t end, Item* item) {
        while (at < end) {
            int standard = -1;
            std::size_t n = 0;
            if (d[at] == 0) {
                at++;
                if (!number(&at, end, &n)) return;
                standard = (int)n;
            } else {
                if (!number(&at, end, &n) || n > end - at) return;
                at += n;
            }
            std::size_t versions = 0, length = 0;
            if (!number(&at, end, &versions) || !number(&at, end, &length) || length > end - at) return;
            const std::size_t next = at + length;
            if (length > 0) {
                std::size_t format = 0, from = at, to = next;
                if (number(&from, next, &format)) {
                    if (versions > 0) {  // one text for each language: the first is taken
                        std::size_t size = 0;
                        format = 0;
                        if (!number(&from, next, &size)) size = 0;
                        to = from + std::min(size, next - from);
                    }
                    if (standard == 3) {
                        std::size_t a = 0, b = 0;
                        if (number(&from, to, &a) && a == 0 && number(&from, to, &b)) item->format = (int)std::min<std::size_t>(b, 99);
                    } else if (standard == 8 || standard == 9) {
                        const std::string t = words(d.sub(from, to - from), format);
                        if (!t.empty()) item->texts[standard] = t;
                    }
                }
            }
            at = next;
        }
    }

    // Reads the node at an offset with everything below it; *length its length. False when it cannot be one.
    bool node(std::size_t offset, std::size_t limit, int depth, Item parent, std::size_t* length) {
        if (depth > 16 || ++nodes > 4096 || offset >= limit) return false;
        std::size_t at = offset, count = 0, header = 0;
        if (!number(&at, limit, length) || !number(&at, limit, &count) || !number(&at, limit, &header) || *length < at - offset) return false;
        const std::size_t end = std::min(limit, offset + *length);
        if (offset + *length > limit) damaged = true;
        const std::size_t body = offset + header;
        if (body < at || body > end) return false;
        Item item = std::move(parent);
        item.packed = 0;
        item.format = -1;
        std::size_t n = 0;
        if (at < body && number(&at, body, &n)) {
            if (n > body - at) return false;
            metadata(at, at + n, &item);
            at += n;
        }
        if (at < body && number(&at, body, &n)) {
            const std::size_t last = at + std::min(n, body - at);
            while (at < last) {
                std::size_t type = 0, id = 0, size = 0;
                if (!number(&at, last, &type)) return false;
                if (type == 1) {  // a maker's ID, one byte or three, before the number
                    at += d[at < last ? at : last - 1] == 0 ? 3 : 1;
                    if (at > last) return false;
                } else if (type != 0 && type != 2) {
                    return false;
                }
                if (!number(&at, last, &id) || !number(&at, last, &size)) return false;
                if (type == 0 && id == 0) continue;
                item.packed = std::max(item.packed, type == 0 && id == 1 ? 1 : 2);
            }
        }
        at = body;
        std::size_t reference = 0;
        if (!number(&at, end, &reference)) return false;
        if (reference == 3) {
            std::size_t other = 0, ignored = 0;
            return number(&at, end, &other) && node(other, d.size, depth + 4, std::move(item), &ignored);
        }
        if (count == 0) {
            item.start = at;
            item.end = end;
            if (reference == 2) {
                std::size_t place = 0;
                if (!number(&at, end, &place) || place >= d.size) return false;
                item.start = place;
                item.end = d.size;
                item.open = true;
            } else if (reference != 1) {
                return true;  // outside the file
            }
            items.push_back(std::move(item));
            return true;
        }
        std::size_t child = at, bound = end;
        if (reference == 2) {
            if (!number(&at, end, &child)) return false;
            bound = d.size;
        } else if (reference != 1) {
            return true;
        }
        for (std::size_t i = 0; i < count && child < bound; i++) {
            std::size_t step = 0;
            if (!node(child, bound, depth + 1, item, &step)) {
                damaged = true;  // the rest of the folder cannot be found without this node's length
                return i > 0 || depth > 0;
            }
            child += std::max<std::size_t>(1, step);
        }
        return true;
    }

    // 1 a MIDI file, 2 a bank, 0 something else; the content unpacked. *foreign: packed in a way nobody published.
    int content(const Item& i, std::vector<std::uint8_t>* out, bool* foreign) {
        ByteSpan b = d.sub(i.start, i.end - i.start);
        if (i.packed != 0) {
            // makers' own packings are zlib all the same on some phones (the Panasonic X700)
            const bool zlib = b.size > 2 && (b[0] & 0x0F) == 8 && ((unsigned)b[0] * 256 + b[1]) % 31 == 0;
            if ((i.packed == 2 && !zlib) || !inflate(b, kMaxUnpacked, out)) {
                *foreign = *foreign || i.packed == 2;
                return 0;
            }
        } else {
            *out = b.copy();
        }
        const std::vector<std::uint8_t>& v = *out;
        if (v.size() >= 14 && std::memcmp(v.data(), "MThd", 4) == 0) return 1;
        if (v.size() >= 12 && std::memcmp(v.data(), "RIFF", 4) == 0 && std::memcmp(v.data() + 8, "RMID", 4) == 0) return 1;
        if (v.size() >= 12 && std::memcmp(v.data(), "RIFF", 4) == 0 && std::memcmp(v.data() + 8, "DLS ", 4) == 0) {
            const std::size_t size = 8 + ((std::size_t)v[4] | ((std::size_t)v[5] << 8) | ((std::size_t)v[6] << 16) | ((std::size_t)v[7] << 24));
            if (size < v.size()) out->resize(size);
            return 2;
        }
        return 0;
    }
};

}  // namespace

bool readXmf(ByteSpan d, Tune* out, Findings* findings) {
    Parser p;
    p.d = d;
    if (d.size < 16) return false;
    std::size_t at = std::memcmp(d.data + 4, "2.00", 4) == 0 ? 16 : 8;
    std::size_t length = 0, table = 0, tree = 0, treeEnd = 0;
    if (!p.number(&at, d.size, &length) || !p.number(&at, d.size, &table) || table > d.size - at) return false;
    at += table;
    if (!p.number(&at, d.size, &tree) || !p.number(&at, d.size, &treeEnd) || tree < at || tree >= d.size) return false;
    std::size_t rootLength = 0;
    if (!p.node(tree, d.size, 0, Item(), &rootLength) && p.items.empty()) return false;
    // content that lies elsewhere in the file ends where the next one or the tree begins
    for (Item& i : p.items) {
        if (!i.open) continue;
        if (tree > i.start) i.end = std::min(i.end, tree);
        for (const Item& other : p.items)
            if (other.start > i.start) i.end = std::min(i.end, other.start);
    }
    bool haveMidi = false, foreign = false;
    for (const Item& i : p.items) {
        std::vector<std::uint8_t> bytes;
        const int kind = p.content(i, &bytes, &foreign);
        if (kind == 1 && !haveMidi) {
            Findings inner;
            out->midi = smf::read(ByteSpan(bytes), &inner);
            haveMidi = !inner.hasErrors() && !out->midi.tracks.empty();
            if (!haveMidi) continue;
            const auto title = i.texts.find(8), copy = i.texts.find(9);
            if (title != i.texts.end()) out->title = title->second;
            if (copy != i.texts.end()) out->copyright = copy->second;
        } else if (kind == 2 && out->bank.empty()) {
            out->bank = std::move(bytes);
        }
    }
    if (p.damaged) findings->warn("foreign.damaged", "the file is cut short or damaged; what could be read is here");
    if (!haveMidi)
        findings->error("foreign.unreadable", foreign ? "the tune is packed by a method of its maker's own, which has not been published" : "the file holds no MIDI tune");
    return haveMidi;
}

}  // namespace edifon::core::foreign
