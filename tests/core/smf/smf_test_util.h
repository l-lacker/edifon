// Helpers to build Standard MIDI File bytes by hand in tests.
#pragma once
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

#include "core/smf/smf.h"

namespace smftest {

typedef std::vector<std::uint8_t> Bytes;

inline Bytes bytes(std::initializer_list<int> v) {
    // sized up front: growing by push_back from empty trips a false -Wstringop-overflow in GCC 16 at some -O levels
    Bytes b(v.size());
    std::size_t i = 0;
    for (int x : v) b[i++] = (std::uint8_t)x;
    return b;
}

inline void append(Bytes& to, const Bytes& from) { to.insert(to.end(), from.begin(), from.end()); }

inline void be32(Bytes& b, std::uint32_t v) {
    for (int s = 24; s >= 0; s -= 8) b.push_back((std::uint8_t)(v >> s));
}
inline void be16(Bytes& b, std::uint32_t v) {
    b.push_back((std::uint8_t)(v >> 8));
    b.push_back((std::uint8_t)v);
}

inline Bytes header(int format, int tracks, int division, std::uint32_t length = 6) {
    Bytes b;
    b.insert(b.end(), {'M', 'T', 'h', 'd'});
    be32(b, length);
    be16(b, format);
    be16(b, tracks);
    be16(b, division);
    return b;
}

inline Bytes chunk(const char* id, const Bytes& body) {
    Bytes b;
    b.insert(b.end(), id, id + 4);
    be32(b, (std::uint32_t)body.size());
    append(b, body);
    return b;
}

inline Bytes track(const Bytes& body) { return chunk("MTrk", body); }

inline const Bytes& endOfTrackBytes() {
    static const Bytes e = bytes({0x00, 0xFF, 0x2F, 0x00});
    return e;
}

// A one-track format 0 file at 480 ticks per quarter note.
inline Bytes file0(const Bytes& trackBody) {
    Bytes b = header(0, 1, 480);
    append(b, track(trackBody));
    return b;
}

inline edifon::core::smf::File readBytes(const Bytes& b, edifon::core::Findings* f = nullptr) {
    return edifon::core::smf::read(edifon::core::ByteSpan(b), f);
}

}  // namespace smftest
