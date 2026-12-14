// Sequence data of every score format: hand-built events, the Huffman code, score tracks and pass lengths.
#include "doctest.h"

#include "core/smaf/container.h"
#include "core/smaf/huffman.h"
#include "core/smaf/sequence.h"
#include "smaf_test_util.h"

using namespace edifon::core;
using namespace edifon::core::smaf;
using namespace smaftest;

namespace {

Sequence roundTrip(const Bytes& data, std::uint8_t format, Findings* f = nullptr) {
    const Sequence s = decodeSequence(ByteSpan(data), format, f);
    CHECK(encodeSequence(s) == data);
    return s;
}

}  // namespace

TEST_CASE("format 0: numbers of one and two bytes") {
    // dur 0 note ch0 block 2 key 1 gate 0x81 0x40 (= 128 + 192 = 320), dur 0x80 0xFF (= 255, high bit set), NOP, end
    const Bytes d = bytes({0x00, 0x21, 0x81, 0x40, 0x80, 0xFF, 0xFF, 0x00, 0x00, 0x00, 0x00, 0x00});
    const Sequence s = roundTrip(d, 0);
    REQUIRE(s.events.size() == 3);
    CHECK(s.events[0].kind == EventKind::Note);
    CHECK(s.events[0].gate == 320);
    CHECK(s.events[1].kind == EventKind::Nop);
    CHECK(s.events[1].duration == 255);
    CHECK(s.events[1].quirks == 1);
    CHECK(s.events[1].tick == 255);
    CHECK(s.events[2].kind == EventKind::EndOfSequence);
    CHECK(s.ended);
    CHECK(s.rest.empty());
}

TEST_CASE("format 0: notes, octave shift and the MIDI key") {
    const Bytes d = bytes({
        0x00, 0x21, 10,         // ch0 block 2 key 1: (2 + 3) * 12 + 1 = 61
        0x00, 0x00, 0x72, 0x02, // ch1 octave shift +2
        0x00, 0x7B, 10,         // ch1 block 3 key 11 shifted: (3 + 2 + 3) * 12 + 11 = 107
        0x00, 0x00, 0xB2, 0x81, // ch2 octave shift -1
        0x00, 0x89, 10,         // ch2 block 0 key 9: (0 - 1 + 3) * 12 + 9 = 33
        0x00, 0x00, 0x32, 0x85, // ch0: 0x85 leaves the shift alone
        0x00, 0x20, 10,         // ch0 block 2 key 0 = 60, the same as block 1 key 12
        0x00, 0x1C, 10,
        0x00, 0x00, 0x32, 0x84, 0x00, 0x01, 10,  // ch0 -4, block 0 key 1: (0 - 4 + 4) * 12 + 1 is below 12, so 0
        0x00, 0x00, 0x00, 0x00});
    const Sequence s = roundTrip(d, 0);
    std::vector<int> keys;
    for (const Event& e : s.events)
        if (e.kind == EventKind::Note) keys.push_back(e.key);
    CHECK(keys == std::vector<int>{61, 107, 33, 60, 60, 0});
    CHECK(s.events[1].kind == EventKind::OctaveShift);
    CHECK(s.events[1].channel == 1);
    CHECK(s.events[1].value == 2);
}

TEST_CASE("format 0: control messages, long and short") {
    const Bytes d = bytes({
        0x00, 0x00, 0x30, 0x2A,  // ch0 program 42
        0x00, 0x00, 0x71, 0x80,  // ch1 bank 0x80
        0x00, 0x00, 0xB3, 0x60,  // ch2 modulation
        0x00, 0x00, 0xF4, 0x40,  // ch3 pitch bend (long, ignored by the library)
        0x00, 0x00, 0x37, 0x64,  // volume
        0x00, 0x00, 0x3A, 0x40,  // pan
        0x00, 0x00, 0x3B, 0x7F,  // expression
        0x00, 0x00, 0x35, 0x10,  // code 5: no such control, kept raw
        0x00, 0x00, 0x4A,        // ch1 short expression step 10
        0x00, 0x00, 0x4F,        // ch1 short expression step 15: no change
        0x00, 0x00, 0x2E,        // ch0 short modulation step 14
        0x00, 0x00, 0x11,        // ch0 short pitch bend step 1
        0x05, 0x00, 0x40,        // ch1 short expression step 0, after a duration (no end mark: duration 5)
        0x00, 0x00, 0x00, 0x00});
    const Sequence s = roundTrip(d, 0);
    REQUIRE(s.events.size() == 14);
    CHECK(s.events[0].kind == EventKind::ProgramChange);
    CHECK(s.events[0].value == 42);
    CHECK(s.events[1].kind == EventKind::BankSelect);
    CHECK(s.events[1].value == 0x80);
    CHECK(s.events[2].kind == EventKind::Controller);
    CHECK(s.events[2].number == 1);
    CHECK(s.events[3].kind == EventKind::PitchBend);
    CHECK(s.events[4].number == 7);
    CHECK(s.events[5].number == 10);
    CHECK(s.events[6].number == 11);
    CHECK(s.events[7].kind == EventKind::Raw);
    CHECK(s.events[8].shortForm);
    CHECK(s.events[8].number == 11);
    CHECK(s.events[8].value == 0x5F);
    CHECK(s.events[9].value == 0xFF);
    CHECK(s.events[10].number == 1);
    CHECK(s.events[10].value == 0x7F);
    CHECK(s.events[11].kind == EventKind::PitchBend);
    CHECK(s.events[11].shortForm);
    CHECK(s.events[12].value == 0xFF);
    CHECK(s.events[12].duration == 5);
}

TEST_CASE("format 0: exclusive, NOP, the end mark anywhere and what follows it") {
    const Bytes d = bytes({0x00, 0xFF, 0xF0, 0x06, 0x43, 0x03, 0x90, 0xB0, 0x12, 0xF7, 0x10, 0xFF, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x21, 5});
    Findings f;
    const Sequence s = roundTrip(d, 0, &f);
    REQUIRE(s.events.size() == 3);
    CHECK(s.events[0].kind == EventKind::Exclusive);
    CHECK(s.events[0].bytes == bytes({0x43, 0x03, 0x90, 0xB0, 0x12, 0xF7}));
    CHECK(s.events[2].kind == EventKind::EndOfSequence);
    CHECK(s.events[2].tick == 16);
    CHECK(s.rest == bytes({0x00, 0x21, 5}));
    CHECK(f.has("smaf.seq.data_after_end"));
}

TEST_CASE("format 0: an end mark with a duration of its own is written so that the reader finds it") {
    Sequence s;
    s.format = kFormatHandyPhone;
    Event note;
    note.kind = EventKind::Note;
    note.keyInBlock = 3;
    note.gate = 10;
    s.events.push_back(note);
    Event end;
    end.kind = EventKind::EndOfSequence;
    end.duration = 30;  // an edit made the end later than the last event
    s.events.push_back(end);
    Findings f;
    const Sequence back = decodeSequence(ByteSpan(encodeSequence(s)), kFormatHandyPhone, &f);
    CHECK(back.ended);
    CHECK(back.rest.empty());
    CHECK(back.lastTick() == 30);
    CHECK(!f.has("smaf.seq.no_end"));
}

TEST_CASE("format 0: bad and cut events are kept as bytes") {
    Findings f;
    const Sequence s = roundTrip(bytes({0x00, 0x21, 5, 0x00, 0xFF, 0x01, 0x00, 0x21, 5}), 0, &f);
    CHECK(f.has("smaf.seq.bad_event"));
    CHECK(s.events.size() == 1);
    CHECK(s.restOffset == 3);
    Findings g;
    roundTrip(bytes({0x00, 0x21, 0x81}), 0, &g);
    CHECK(g.has("smaf.seq.truncated"));
    Findings h;
    const Sequence n = roundTrip(bytes({0x00, 0x21, 5}), 0, &h);
    CHECK(h.has("smaf.seq.no_end"));
    CHECK(!n.ended);
}

TEST_CASE("format 2: notes keep the channel's last velocity") {
    const Bytes d = bytes({
        0x00, 0x80, 0x3C, 0x19,        // no velocity yet: 64
        0x00, 0x90, 0x3C, 0x7F, 0x19,  // 127
        0x00, 0x80, 0x3C, 0x19,        // keeps 127
        0x00, 0x81, 0x3C, 0x19,        // channel 1 still has 64
        0x00, 0xB0, 0x79, 0x00,        // reset all controllers: 64 again
        0x00, 0x80, 0x3C, 0x19,
        0x00, 0xFF, 0x2F, 0x00});
    const Sequence s = roundTrip(d, 2);
    std::vector<int> v;
    for (const Event& e : s.events)
        if (e.kind == EventKind::Note) v.push_back(e.velocity);
    CHECK(v == std::vector<int>{64, 127, 127, 64, 64});
    CHECK(s.ended);
}

TEST_CASE("format 2: every event kind and numbers written longer than needed") {
    const Bytes d = bytes({
        0x81, 0x80, 0x00, 0xB0, 0x07, 0x64,  // duration 16384 in 3 bytes
        0x80, 0x05, 0xC1, 0x10,              // duration 5 in 2 bytes
        0x00, 0xD2, 0x40,
        0x00, 0xA3, 0x3C, 0x20,
        0x00, 0xE4, 0x00, 0x60,
        0x00, 0x95, 0xBC, 0x40, 0x80, 0x19,  // key with its high bit set, gate 25 in two bytes
        0x00, 0xF0, 0x80, 0x07, 0x43, 0x79, 0x06, 0x7F, 0x00, 0x7F, 0xF7,  // exclusive with a 2-byte length
        0x00, 0xFF, 0x00,
        0x00, 0xFF, 0x2F, 0x00, 0x12, 0x34});
    Findings f;
    const Sequence s = roundTrip(d, 2, &f);
    REQUIRE(s.events.size() == 9);
    CHECK(s.events[0].duration == 16384);
    CHECK(s.events[0].durationBytes == 0);  // three bytes are the shortest form of 16384
    CHECK(s.events[1].durationBytes == 2);
    CHECK(s.events[1].kind == EventKind::ProgramChange);
    CHECK(s.events[1].channel == 1);
    CHECK(s.events[2].kind == EventKind::ChannelPressure);
    CHECK(s.events[3].kind == EventKind::KeyPressure);
    CHECK(s.events[4].kind == EventKind::PitchBend);
    CHECK(s.events[4].bend14() == 0x60 << 7);
    CHECK(s.events[5].key == 0xBC);
    CHECK(s.events[5].gateBytes == 2);
    CHECK(s.events[6].kind == EventKind::Exclusive);
    CHECK(s.events[6].lengthBytes == 2);
    CHECK(s.events[6].bytes.size() == 7);
    CHECK(s.events[8].kind == EventKind::EndOfSequence);
    CHECK(s.rest == bytes({0x12, 0x34}));
    CHECK(f.has("smaf.seq.data_after_end"));
}

TEST_CASE("format 2: what the loaders refuse is kept as bytes") {
    for (const Bytes& d : {bytes({0x00, 0x90, 0x3C, 0x7F, 0x19, 0x05, 0x3E, 0x7F, 0x19}),   // running status
                           bytes({0x80, 0x80, 0x80, 0x81, 0x00, 0xFF, 0x00}),               // a 5-byte number
                           bytes({0x00, 0xF1, 0x00}),
                           bytes({0x00, 0xFF, 0x01, 0x00}),
                           bytes({0x00, 0xF0, 0x09, 0x43})}) {
        Findings f;
        const Sequence s = roundTrip(d, 2, &f);
        CHECK(!s.rest.empty());
        CHECK((f.has("smaf.seq.bad_event") || f.has("smaf.seq.truncated")));
    }
}

TEST_CASE("format 3: channels 16 to 31 and velocity 100") {
    const Bytes d = bytes({
        0x00, 0x00, 0x3C, 0x19,        // channel 0, no velocity yet: 100
        0x00, 0x11, 0x3C, 0x50, 0x19,  // channel 1 velocity 80
        0x00, 0x8F, 0x3C, 0x19,        // channel 31, 100
        0x00, 0x9F, 0x3C, 0x20, 0x19,  // channel 31, 32
        0x00, 0x30, 0x5B, 0x28,        // channel 0 control 91
        0x00, 0xB2, 0x07, 0x00,        // channel 18 volume
        0x00, 0x43, 0x05,
        0x00, 0xD0, 0x10,
        0x00, 0xE1, 0x00, 0x40,
        0x00, 0xA0, 0x01, 0x02,        // An: accepted by EMU7, kept raw
        0x00, 0xFF, 0x2F, 0x00});
    const Sequence s = roundTrip(d, 3);
    REQUIRE(s.events.size() == 11);
    CHECK(s.events[0].velocity == 100);
    CHECK(!s.events[0].hasVelocity);
    CHECK(s.events[1].velocity == 80);
    CHECK(s.events[2].channel == 31);
    CHECK(s.events[2].velocity == 100);
    CHECK(s.events[3].channel == 31);
    CHECK(s.events[4].number == 91);
    CHECK(s.events[5].channel == 18);
    CHECK(s.events[6].kind == EventKind::ProgramChange);
    CHECK(s.events[7].channel == 16);
    CHECK(s.events[8].kind == EventKind::PitchBend);
    CHECK(s.events[8].channel == 17);
    CHECK(s.events[9].kind == EventKind::Raw);
    Findings f;
    roundTrip(bytes({0x00, 0x20, 0x3C, 0x7F, 0x19}), 3, &f);
    CHECK(f.has("smaf.seq.bad_event"));
}

TEST_CASE("Huffman: round trip, a lone byte value, damage") {
    std::uint32_t r = 12345;
    for (int len : {0, 1, 2, 7, 100, 3000}) {
        Bytes plain;
        for (int i = 0; i < len; i++) {
            r = r * 1103515245u + 12345u;
            plain.push_back((std::uint8_t)((r >> 16) % (len < 50 ? 3 : 40)));
        }
        const Bytes packed = huffmanEncode(ByteSpan(plain));
        Bytes back;
        HuffmanTree tree;
        const HuffmanResult res = huffmanDecode(ByteSpan(packed), &back, &tree);
        CHECK(res.ok);
        CHECK(back == plain);
        CHECK(huffmanEncode(ByteSpan(plain), &tree) == packed);
    }
    const Bytes same(50, 0x41);
    Bytes back;
    CHECK(huffmanDecode(ByteSpan(huffmanEncode(ByteSpan(same))), &back).ok);
    CHECK(back == same);
    // a leaf at the root, and a cut stream
    CHECK(huffmanDecode(ByteSpan(bytes({0, 0, 0, 1, 0x20, 0x80})), &back).treeBad);
    const Bytes packed = huffmanEncode(ByteSpan(str("hello hello hello")));
    const HuffmanResult cut = huffmanDecode(ByteSpan(packed).sub(0, packed.size() - 2), &back);
    CHECK(!cut.ok);
    // a huge declared size is bounded by the bits that are there
    Bytes huge = packed;
    huge[0] = 0x7F;
    const HuffmanResult h = huffmanDecode(ByteSpan(huge), &back);
    CHECK(h.sizeLimited);
    CHECK(back.size() <= packed.size() * 8);
}

TEST_CASE("format 1: decoded, kept exact, re-coded after an edit") {
    const Bytes plain = bytes({0x00, 0xF0, 0x07, 0x43, 0x79, 0x06, 0x7F, 0x00, 0x7F, 0xF7, 0x00, 0x90, 0x3C, 0x7F, 0x19, 0x00, 0x90, 0x40, 0x7F, 0x19, 0x32, 0xFF, 0x2F, 0x00});
    Bytes packed = huffmanEncode(ByteSpan(plain));
    packed.push_back(0xAB);  // a byte after the codes survives an unchanged round trip
    Sequence s = roundTrip(packed, 1);
    CHECK(s.decoded == plain);
    REQUIRE(s.events.size() == 4);
    CHECK(s.events[1].key == 0x3C);
    s.events[1].key = 0x3E;
    const Bytes out = encodeSequence(s);
    CHECK(out != packed);
    const Sequence t = decodeSequence(ByteSpan(out), 1);
    CHECK(t.events[1].key == 0x3E);
    CHECK(t.events.size() == 4);
}

TEST_CASE("an unknown format type is kept as bytes") {
    Findings f;
    const Sequence s = roundTrip(bytes({1, 2, 3}), 9, &f);
    CHECK(s.events.empty());
    CHECK(f.has("smaf.seq.bad_event"));
}

TEST_CASE("time bases") {
    CHECK(ticksToMs(250, 0x02) == 1000);
    CHECK(ticksToMs(10, 0x13) == 500);
    CHECK(ticksToMs(10, 0x04) == 0);
}

// --- score tracks and the length of a pass -------------------------------------------------------------------------

TEST_CASE("score tracks: channel status, the L2 lamp, seek points") {
    const Bytes seq = bytes({0x05, 0x00, 0x37, 0x64, 0x00, 0x21, 100, 0x0A, 0xFF, 0x00, 0x00, 0x00, 0x00, 0x00});
    const Bytes seek = str("st:") + bytes({0, 0, 0, 4}) + str(",sp:") + bytes({0, 0, 0, 10}) + str(",");
    Bytes track = bytes({0, 0, 2, 2, 0x40, 0x00}) + chunk("MspI", seek) + chunk("Mtsu", ma2Voice()) + mtsq(seq);
    const File f = read(ByteSpan(file(cnti(0x01, 0, 1, str("L2:") + bytes({0x05}) + str(",")) + chunk(chunkId3("MTR", 2), track))));
    Findings fi;
    const std::vector<ScoreTrack> tracks = readScoreTracks(f, &fi);
    REQUIRE(tracks.size() == 1);
    const ScoreTrack& t = tracks[0];
    CHECK(t.number == 2);
    REQUIRE(t.channels.size() == 4);
    CHECK(t.channels[0].vibration);
    CHECK(!t.channels[0].led);
    CHECK(t.channels[1].led);  // L2 = 5: channel (2 - 1) * 4 + 1
    CHECK(t.hasStart);
    CHECK(t.startOnEvent);
    CHECK(t.startTick == 5);
    CHECK(t.hasStop);
    CHECK(t.stopOnEvent);
    CHECK(t.stopTick == 15);
    const PassLength p = passLength(f, tracks, Generation::MA2);
    CHECK(p.startTick == 5);
    CHECK(p.endTick == 15);
    CHECK(p.ms() == 40);
}

TEST_CASE("pass length: MA-1 counts the running gate, MA-2 does not, MA-3 does without its end mark") {
    const Bytes hps = bytes({0x00, 0x21, 100, 0x0A, 0xFF, 0x00, 0x00, 0x00, 0x00, 0x00});
    const File ma1 = read(ByteSpan(file(cnti(0x00) + mtr(0, 0, mtsq(hps)))));
    CHECK(passLength(ma1, readScoreTracks(ma1), Generation::MA1).endTick == 100);
    const File ma2 = read(ByteSpan(file(cnti(0x01) + mtr(1, 0, mtsq(hps)))));
    CHECK(passLength(ma2, readScoreTracks(ma2), Generation::MA2).endTick == 10);
    const File ma3 = read(ByteSpan(file(cnti(0x32) + mtr(5, 2, mtsq(bytes({0x00, 0x90, 0x3C, 0x7F, 0x64, 0x32, 0xFF, 0x2F, 0x00}))))));
    CHECK(passLength(ma3, readScoreTracks(ma3), Generation::MA3).ms() == 200);
    const File ma3b = read(ByteSpan(file(cnti(0x32) + mtr(5, 2, mtsq(bytes({0x00, 0x90, 0x3C, 0x7F, 0x64, 0x32, 0xFF, 0x00}))))));
    CHECK(passLength(ma3b, readScoreTracks(ma3b), Generation::MA3).ms() == 400);
    const Bytes pro = chunk("OPDA", chunk(chunkId3("Pro", 5), bytes({0, 0, 0, 0, 0, 0, 0, 10, 0, 0, 0, 50})));
    const File ma5 = read(ByteSpan(file(cnti(0x34) + pro + mtr(6, 2, mtsq(bytes({0x00, 0x90, 0x3C, 0x7F, 0x64, 0x64, 0xFF, 0x2F, 0x00}))))));
    const PassLength p5 = passLength(ma5, readScoreTracks(ma5), Generation::MA5);
    CHECK(p5.fromProfile);
    CHECK(p5.ms() == 160);
}
