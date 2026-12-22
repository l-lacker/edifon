// Inflate (RFC 1951) and the zlib wrapper around it (RFC 1950), for the packed resources of XMF files.
#include "core/foreign/foreign.h"

namespace edifon::core::foreign {

namespace {

struct Bits {
    ByteSpan d;
    std::size_t at = 0;
    std::uint32_t held = 0;
    int count = 0;
    bool failed = false;

    int get(int n) {
        while (count < n) {
            if (at >= d.size) {
                failed = true;
                return 0;
            }
            held |= (std::uint32_t)d[at++] << count;
            count += 8;
        }
        const int v = (int)(held & ((1u << n) - 1));
        held >>= n;
        count -= n;
        return v;
    }
};

struct Huffman {
    std::uint16_t count[16] = {}, symbol[288] = {};

    // False for lengths that make no code.
    bool build(const std::uint8_t* lengths, int n) {
        for (std::uint16_t& c : count) c = 0;
        for (int i = 0; i < n; i++) count[lengths[i]]++;
        int left = 1;
        for (int l = 1; l < 16; l++) {
            left = left * 2 - count[l];
            if (left < 0) return false;
        }
        std::uint16_t offset[16] = {};
        for (int l = 1; l < 15; l++) offset[l + 1] = (std::uint16_t)(offset[l] + count[l]);
        for (int i = 0; i < n; i++)
            if (lengths[i] != 0) symbol[offset[lengths[i]]++] = (std::uint16_t)i;
        return true;
    }
    int decode(Bits& b) const {
        int code = 0, first = 0, index = 0;
        for (int l = 1; l < 16; l++) {
            code |= b.get(1);
            if (b.failed) return -1;
            const int c = count[l];
            if (code - c < first) return symbol[index + (code - first)];
            index += c;
            first = (first + c) << 1;
            code <<= 1;
        }
        return -1;
    }
};

const std::uint16_t kLengthBase[29] = {3, 4, 5, 6, 7, 8, 9, 10, 11, 13, 15, 17, 19, 23, 27, 31, 35, 43, 51, 59, 67, 83, 99, 115, 131, 163, 195, 227, 258};
const std::uint8_t kLengthBits[29] = {0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2, 2, 3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5, 5, 0};
const std::uint16_t kDistBase[30] = {1, 2, 3, 4, 5, 7, 9, 13, 17, 25, 33, 49, 65, 97, 129, 193, 257, 385, 513, 769, 1025, 1537, 2049, 3073, 4097, 6145, 8193, 12289, 16385, 24577};
const std::uint8_t kDistBits[30] = {0, 0, 0, 0, 1, 1, 2, 2, 3, 3, 4, 4, 5, 5, 6, 6, 7, 7, 8, 8, 9, 9, 10, 10, 11, 11, 12, 12, 13, 13};

bool block(Bits& b, const Huffman& literals, const Huffman& distances, std::size_t limit, std::vector<std::uint8_t>* out) {
    for (;;) {
        const int s = literals.decode(b);
        if (s < 0 || out->size() >= limit) return false;
        if (s < 256) {
            out->push_back((std::uint8_t)s);
        } else if (s == 256) {
            return true;
        } else {
            if (s > 285) return false;
            const std::size_t length = kLengthBase[s - 257] + (std::size_t)b.get(kLengthBits[s - 257]);
            const int ds = distances.decode(b);
            if (ds < 0 || ds > 29) return false;
            const std::size_t distance = kDistBase[ds] + (std::size_t)b.get(kDistBits[ds]);
            if (b.failed || distance > out->size()) return false;
            for (std::size_t i = 0; i < length && out->size() < limit; i++) out->push_back((*out)[out->size() - distance]);
        }
    }
}

bool deflated(ByteSpan d, std::size_t limit, std::vector<std::uint8_t>* out) {
    Bits b;
    b.d = d;
    for (bool last = false; !last;) {
        last = b.get(1) != 0;
        const int type = b.get(2);
        if (b.failed) return false;
        if (type == 0) {
            b.held = 0;
            b.count = 0;
            if (b.at + 4 > d.size) return false;
            const std::size_t n = d[b.at] | ((std::size_t)d[b.at + 1] << 8), check = d[b.at + 2] | ((std::size_t)d[b.at + 3] << 8);
            if ((n ^ 0xFFFF) != check) return false;
            b.at += 4;
            if (n > d.size - b.at || n > limit - out->size()) return false;
            out->insert(out->end(), d.data + b.at, d.data + b.at + n);
            b.at += n;
        } else if (type == 1 || type == 2) {
            std::uint8_t lengths[320] = {};
            Huffman literals, distances;
            if (type == 1) {
                for (int i = 0; i < 288; i++) lengths[i] = (std::uint8_t)(i < 144 ? 8 : (i < 256 ? 9 : (i < 280 ? 7 : 8)));
                literals.build(lengths, 288);
                for (int i = 0; i < 30; i++) lengths[i] = 5;
                distances.build(lengths, 30);
            } else {
                const int nl = b.get(5) + 257, nd = b.get(5) + 1, nc = b.get(4) + 4;
                if (b.failed || nl > 286 || nd > 30) return false;
                static const std::uint8_t order[19] = {16, 17, 18, 0, 8, 7, 9, 6, 10, 5, 11, 4, 12, 3, 13, 2, 14, 1, 15};
                for (int i = 0; i < nc; i++) lengths[order[i]] = (std::uint8_t)b.get(3);
                Huffman codes;
                if (b.failed || !codes.build(lengths, 19)) return false;
                std::uint8_t both[320] = {};
                for (int i = 0; i < nl + nd;) {
                    const int s = codes.decode(b);
                    if (s < 0) return false;
                    if (s < 16) {
                        both[i++] = (std::uint8_t)s;
                        continue;
                    }
                    std::uint8_t what = 0;
                    if (s == 16) {
                        if (i == 0) return false;
                        what = both[i - 1];
                    }
                    int n = s == 16 ? 3 + b.get(2) : (s == 17 ? 3 + b.get(3) : 11 + b.get(7));
                    if (b.failed || i + n > nl + nd) return false;
                    while (n-- > 0) both[i++] = what;
                }
                if (!literals.build(both, nl) || !distances.build(both + nl, nd)) return false;
            }
            if (!block(b, literals, distances, limit, out)) return false;
        } else {
            return false;
        }
    }
    return true;
}

}  // namespace

bool inflate(ByteSpan d, std::size_t limit, std::vector<std::uint8_t>* out) {
    out->clear();
    // zlib: deflate, a window of at most 32 KB, the check bits right, no preset dictionary
    if (d.size > 2 && (d[0] & 0x0F) == 8 && (d[0] >> 4) <= 7 && ((unsigned)d[0] * 256 + d[1]) % 31 == 0 && (d[1] & 0x20) == 0) {
        if (deflated(d.sub(2, d.size), limit, out) || !out->empty()) return true;
        out->clear();
    }
    return deflated(d, limit, out) || !out->empty();
}

}  // namespace edifon::core::foreign
