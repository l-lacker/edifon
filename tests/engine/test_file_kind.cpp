// Telling SMAF from MIDI, finding the SMF inside a RIFF file, and the SP-MIDI check, on bytes built here.
#include "doctest.h"

#include <vector>

#include "engine/file_kind.h"

using namespace edifon;
using namespace edifon::engine;

namespace {

typedef std::vector<std::uint8_t> Bytes;

void be32(Bytes& b, std::uint32_t v) {
    for (int s = 24; s >= 0; s -= 8) b.push_back((std::uint8_t)(v >> s));
}

// A format 0 SMF with one track that holds the given events (delta 0 each) and an end of track.
Bytes smf(const Bytes& events) {
    Bytes b = {'M', 'T', 'h', 'd'};
    be32(b, 6);
    b.insert(b.end(), {0, 0, 0, 1, 0x01, 0xE0});
    b.insert(b.end(), {'M', 'T', 'r', 'k'});
    be32(b, (std::uint32_t)events.size() + 4);
    b.insert(b.end(), events.begin(), events.end());
    b.insert(b.end(), {0x00, 0xFF, 0x2F, 0x00});
    return b;
}

// delta 0, F0, length, MIP data: 7F 7F 0B 01 {channel, voices}... F7
Bytes mip(const std::vector<std::pair<int, int>>& channels) {
    Bytes m = {0x7F, 0x7F, 0x0B, 0x01};
    for (const auto& c : channels) {
        m.push_back((std::uint8_t)c.first);
        m.push_back((std::uint8_t)c.second);
    }
    m.push_back(0xF7);
    Bytes e = {0x00, 0xF0, (std::uint8_t)m.size()};
    e.insert(e.end(), m.begin(), m.end());
    return e;
}

}  // namespace

TEST_CASE("engine file kind: magic numbers") {
    const Bytes smaf = {'M', 'M', 'M', 'D', 0, 0, 0, 0};
    CHECK(detectFileKind(core::ByteSpan(smaf)) == FileKind::Smaf);
    const Bytes mid = smf({});
    CHECK(detectFileKind(core::ByteSpan(mid)) == FileKind::Midi);
    const Bytes junk = {'R', 'I', 'F', 'F'};
    CHECK(detectFileKind(core::ByteSpan(junk)) == FileKind::Unknown);
    CHECK(detectFileKind(core::ByteSpan()) == FileKind::Unknown);
}

TEST_CASE("engine file kind: the SMF inside a RIFF MIDI file, also when the RIFF size is wrong") {
    const Bytes inner = smf({0x00, 0x90, 0x3C, 0x64});
    Bytes riff = {'R', 'I', 'F', 'F', 0xFF, 0xFF, 0xFF, 0x7F, 'R', 'M', 'I', 'D', 'd', 'a', 't', 'a'};
    const std::uint32_t n = (std::uint32_t)inner.size() + 100;  // claims more than there is
    riff.insert(riff.end(), {(std::uint8_t)n, (std::uint8_t)(n >> 8), (std::uint8_t)(n >> 16), (std::uint8_t)(n >> 24)});
    riff.insert(riff.end(), inner.begin(), inner.end());
    std::size_t off = 0, len = 0;
    REQUIRE(midiSpan(core::ByteSpan(riff), &off, &len));
    CHECK(off == 20);
    CHECK(len == inner.size());
    CHECK(detectFileKind(core::ByteSpan(riff)) == FileKind::Midi);
    // a RIFF without a data chunk, and every cut of the good one, never read past the end
    for (std::size_t cut = 0; cut < riff.size(); cut++) {
        const Bytes part(riff.begin(), riff.begin() + (std::ptrdiff_t)cut);
        midiSpan(core::ByteSpan(part), &off, &len);
    }
}

TEST_CASE("engine file kind: SP-MIDI that mutes every channel on the MA-5") {
    CHECK(mipMutesAllChannels(core::ByteSpan(smf(mip({{0, 20}, {1, 24}})))));
    CHECK_FALSE(mipMutesAllChannels(core::ByteSpan(smf(mip({{0, 20}, {1, 12}})))));
    CHECK_FALSE(mipMutesAllChannels(core::ByteSpan(smf({0x00, 0x90, 0x3C, 0x64}))));
    // damaged versions: every cut, and lengths that point past the end
    const Bytes good = smf(mip({{0, 20}, {1, 24}}));
    for (std::size_t cut = 0; cut < good.size(); cut++) {
        const Bytes part(good.begin(), good.begin() + (std::ptrdiff_t)cut);
        mipMutesAllChannels(core::ByteSpan(part));
    }
    Bytes bad = good;
    bad[16] = 0x7F;  // track length near 2 GB
    mipMutesAllChannels(core::ByteSpan(bad));
    Bytes bad2 = good;
    bad2[24] = 0xFF;  // the SysEx claims more than the track holds
    mipMutesAllChannels(core::ByteSpan(bad2));
}
