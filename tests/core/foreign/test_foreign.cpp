#include "doctest.h"

#include <random>

#include "core/foreign/foreign.h"
#include "core/convert/midi_file.h"

using namespace edifon::core;

namespace {

typedef std::vector<std::uint8_t> Bytes;

void put(Bytes& b, std::initializer_list<int> v) {
    for (int x : v) b.push_back((std::uint8_t)x);
}
void put(Bytes& b, const Bytes& v) { b.insert(b.end(), v.begin(), v.end()); }
void text(Bytes& b, const char* s) { while (*s) b.push_back((std::uint8_t)*s++); }
void be32(Bytes& b, std::size_t v) { put(b, {(int)(v >> 24), (int)(v >> 16) & 255, (int)(v >> 8) & 255, (int)v & 255}); }

Bytes info(const char* id, const Bytes& data) {
    Bytes b;
    text(b, id);
    put(b, {(int)(data.size() >> 8), (int)data.size() & 255});
    put(b, data);
    return b;
}

// A file of either compact format from its tracks.
Bytes compact(bool mfi, const std::vector<Bytes>& tracks, bool velocity = true) {
    Bytes head;
    put(head, info("vers", {'0', (std::uint8_t)(mfi ? '3' : '4'), '0', '0'}));
    put(head, info("titl", {0x83, 0x65, 0x83, 0x58, 0x83, 0x67}));  // "テスト" in Shift-JIS
    if (velocity) put(head, info("note", {0, 1}));
    Bytes body;
    put(body, {(int)((head.size() + 3) >> 8), (int)((head.size() + 3) & 255), 1, 1, (int)tracks.size()});
    put(body, head);
    for (const Bytes& t : tracks) {
        text(body, "trac");
        be32(body, t.size());
        put(body, t);
    }
    Bytes file;
    text(file, mfi ? "melo" : "cmid");
    be32(file, body.size());
    put(file, body);
    return file;
}

std::vector<Note> notesOf(const Song& s, int channel) { return flatten(s)[(std::size_t)channel].notes; }

Bytes bytesOf(const char* s) {
    Bytes b;
    text(b, s);
    return b;
}

}  // namespace

TEST_CASE("foreign: kinds are told by their first bytes") {
    CHECK(foreignKind(ByteSpan(bytesOf("melo0000"))) == ForeignKind::Mfi);
    CHECK(foreignKind(ByteSpan(bytesOf("cmid0000"))) == ForeignKind::Cmf);
    CHECK(foreignKind(ByteSpan(bytesOf("begin:imelody\r\n"))) == ForeignKind::IMelody);
    CHECK(foreignKind(ByteSpan(bytesOf("Abba:d=4,o=5,b=100:c,d,e"))) == ForeignKind::Rtttl);
    CHECK(foreignKind(ByteSpan(bytesOf("http://a: b: c"))) == ForeignKind::None);
    CHECK(foreignKind(ByteSpan(bytesOf("MThd"))) == ForeignKind::None);
    CHECK(foreignKind(ByteSpan()) == ForeignKind::None);
    CHECK(foreignKindOfExtension(".mld") == ForeignKind::Mfi);
    CHECK(foreignKindOfExtension(".mid") == ForeignKind::None);
}

TEST_CASE("foreign: MFi notes, time base, volume, bends, drums and the lamp's silent notes") {
    Bytes t1;
    put(t1, {0, 0xFF, 0xC3, 120});         // 48 ticks a quarter note, 120 a minute
    put(t1, {0, 0xFF, 0xB0, 100});
    put(t1, {0, 0xFF, 0xE1, 0x02});        // voice 0: the first General MIDI bank
    put(t1, {0, 0xFF, 0xE0, 0x18});        // program 24
    put(t1, {0, 0xFF, 0xE2, 0x20});        // volume 32 of 63
    put(t1, {0, 0xFF, 0xE3, 0x20});        // the middle
    put(t1, {0, 0x0F, 48, 0xFC});          // key 15: middle C, a quarter note, velocity 63
    put(t1, {48, 0x0F, 24, 0xFD});         // an octave up, an eighth
    put(t1, {24, 0xFF, 0xE4, 0x20});       // bend: rest
    put(t1, {0, 0x10, 24, 0x00});          // velocity 0: only lit the lamp
    put(t1, {24, 0xFF, 0xDF, 0});
    Bytes t3;                              // track 3, voice 1 is channel 9, the drums
    put(t3, {0, 0x43, 12, 0xFC});          // key 3: 38, a snare
    put(t3, {96, 0xFF, 0xDF, 0});
    Findings f;
    const Song s = readForeign(ByteSpan(compact(true, {t1, {0, 0xFF, 0xDF, 0}, t3})), &f);
    REQUIRE_FALSE(f.hasErrors());
    CHECK_FALSE(f.has("foreign.damaged"));
    CHECK(s.info.title == "テスト");
    CHECK(s.target.isMidi());
    CHECK(s.time.microsPerQuarterAt(0) == 500000);
    CHECK(s.masterVolume == 127);  // a file at 100 is at the format's own level
    const std::vector<Note> n = notesOf(s, 0);
    REQUIRE(n.size() == 2);
    CHECK((int)n[0].key == 60);
    CHECK(n[0].start == 0);
    CHECK(n[0].length == 480);
    CHECK((int)n[0].velocity == 127);
    CHECK((int)n[1].key == 72);
    CHECK(n[1].start == 480);
    CHECK(n[1].length == 240);
    CHECK(s.channels[0].voice == VoiceRef::preset(0, 0, 24));
    CHECK((int)s.channels[0].volume == 65);
    CHECK((int)s.channels[0].pan == 64);
    const std::vector<Note> d = notesOf(s, 9);
    REQUIRE(d.size() == 1);
    CHECK((int)d[0].key == 38);
    CHECK(s.channels[9].role == ChannelRole::Drums);
}

TEST_CASE("foreign: MFi loops, ties, long waits, channel modes and a file without velocities") {
    Bytes t;
    put(t, {0, 0xFF, 0xBA, 0x48});           // channel 9 plays an instrument
    put(t, {0, 0xFF, 0xBA, 0x09});           // and channel 1 drums
    put(t, {0, 0xFF, 0xDD, 0x00});           // loop 0 begins
    put(t, {0, 0x00, 24});
    put(t, {12, 0x00, 24});                  // the key still sounds: held on, to 36
    put(t, {36, 0xFF, 0xDD, (1 << 2) | 1});  // once more
    put(t, {0, 0xFF, 0xDC, 1});              // the next wait is 256 ticks longer
    put(t, {8, 0x41, 24});
    put(t, {24, 0xFF, 0xDF, 0});
    Findings f;
    const Song s = readForeign(ByteSpan(compact(true, {t}, false)), &f);
    REQUIRE_FALSE(f.hasErrors());
    const std::vector<Note> n = notesOf(s, 0);
    REQUIRE(n.size() == 2);
    CHECK(n[0].length == 360);
    CHECK(n[1].start == 480);
    CHECK(s.channels[1].role == ChannelRole::Drums);
    CHECK(s.channels[9].role == ChannelRole::Drums);  // unused: as in any MIDI tune
    REQUIRE(notesOf(s, 1).size() == 1);
    CHECK(notesOf(s, 1)[0].start == 960 + 264 * 10);

    Bytes endless;
    put(endless, {0, 0x00, 24, 0xFC});
    put(endless, {48, 0xFF, 0xDD, 0x00});
    put(endless, {0, 0x02, 24, 0xFC});
    put(endless, {48, 0xFF, 0xDD, 0x01});    // count 0: without end
    put(endless, {0, 0xFF, 0xDF, 0});
    const Song loop = readForeign(ByteSpan(compact(true, {endless})), &f);
    CHECK(notesOf(loop, 0).size() == 2);
    CHECK(loop.markers.loopStart == 480);
    CHECK(loop.markers.loopEnd == 960);
}

TEST_CASE("foreign: CMF by Qualcomm's draft: banks, the drum bank, jumps, fine bends") {
    Bytes t;
    put(t, {0, 0xFF, 0xC3, 125});
    put(t, {0, 0xFF, 0xE1, 0x03});            // the second 64 programs
    put(t, {0, 0xFF, 0xE0, 0x08});
    put(t, {0, 0xFF, 0xE1, 0x7F});            // voice 1: the drum bank
    put(t, {0, 0xFF, 0x10, 0x00});            // voice 0: fine bend, the middle
    put(t, {0, 0xFF, 0xD1, 0x10});            // jump 1: here
    put(t, {0, 0x0F, 48, 0xFC});
    put(t, {0, 0x43, 12, 0xFF});              // key 3 an octave down: 36, a kick
    put(t, {48, 0xFF, 0xD1, 0x52});           // to jump 1, twice
    put(t, {0, 0xFF, 0xDF, 0});
    Findings f;
    const Song s = readForeign(ByteSpan(compact(false, {t})), &f);
    REQUIRE_FALSE(f.hasErrors());
    CHECK(s.channels[0].voice == VoiceRef::preset(0, 0, 72));
    CHECK((int)s.channels[0].volume == 101);  // 50 of 63, the format's default
    const std::vector<Note> n = notesOf(s, 0), d = notesOf(s, 1);
    REQUIRE(n.size() == 3);
    CHECK(n[2].start == 960);
    CHECK((int)n[0].key == 60);
    REQUIRE(d.size() == 3);
    CHECK((int)d[0].key == 36);
    CHECK(s.channels[1].role == ChannelRole::Drums);
    const ControlLane* bend = nullptr;
    const std::vector<FlatChannel> flat = flatten(s);
    for (const ControlLane& l : flat[0].lanes)
        if (l.control == kControlPitchBend) bend = &l;
    REQUIRE(bend != nullptr);
    CHECK(bend->points[0].value == 0);
}

TEST_CASE("foreign: a file of sounds only says so") {
    Bytes t;
    put(t, {0, 0xFF, 0xF1, 0, 3, 0, 4, 0});
    put(t, {10, 0xFF, 0xDF, 0});
    Findings f;
    readForeign(ByteSpan(compact(false, {t})), &f);
    CHECK(f.has("foreign.no_notes"));
}

TEST_CASE("foreign: iMelody") {
    const Bytes b = bytesOf("BEGIN:IMELODY\r\nVERSION:1.2\r\nFORMAT:CLASS1.0\r\nNAME:Test\r\nBEAT:120\r\nSTYLE:S1\r\nVOLUME:V7\r\n"
                            "MELODY:c2ledonr3&d3V+*5#c3.ledoff(e2@2)backon\r\nvibeonf4;\r\nEND:IMELODY\r\n");
    Findings f;
    const Song s = readForeign(ByteSpan(b), &f);
    REQUIRE_FALSE(f.hasErrors());
    CHECK(s.info.title == "Test");
    const std::vector<Note> n = notesOf(s, 0);
    REQUIRE(n.size() == 7);
    CHECK((int)n[0].key == 60);
    CHECK(n[0].length == 480);
    CHECK((int)n[0].velocity == 95);
    CHECK(n[1].start == 720);
    CHECK((int)n[1].key == 61);
    CHECK((int)n[2].key == 73);
    CHECK((int)n[2].velocity == 99);
    CHECK(n[2].length == 360);
    CHECK((int)n[3].key == 76);        // the section plays once and twice more
    CHECK((int)n[5].key == 76);
    CHECK((int)n[6].key == 77);
    CHECK(n[6].length == 80);
    CHECK(s.channels[0].voice.program == 80);
    const Song loop = readForeign(ByteSpan(bytesOf("BEGIN:IMELODY\nMELODY:a2(c2d2@0)\nEND:IMELODY\n")), &f);
    CHECK(notesOf(loop, 0).size() == 3);
    CHECK(loop.markers.loopStart == 480);
}

TEST_CASE("foreign: RTTTL") {
    Findings f;
    const Song s = readForeign(ByteSpan(bytesOf("Fifth:d=4,o=5,b=125:8p,8g,8g.,2d#,a4,c#6.,h")), &f);
    REQUIRE_FALSE(f.hasErrors());
    CHECK(s.info.title == "Fifth");
    CHECK(s.time.microsPerQuarterAt(0) == 480000);
    const std::vector<Note> n = notesOf(s, 0);
    REQUIRE(n.size() == 6);
    CHECK(n[0].start == 240);
    CHECK((int)n[0].key == 79);
    CHECK(n[1].length == 360);
    CHECK((int)n[2].key == 75);
    CHECK(n[2].length == 960);
    CHECK((int)n[3].key == 69);  // A in octave 4 is 440 Hz
    CHECK(n[4].length == 720);
    CHECK((int)n[5].key == 83);
}

TEST_CASE("foreign: zlib data unpacks, damaged data does no harm") {
    // zlib.compress(b"edifon edifon edifon edifon!", 9)
    const Bytes packed = {0x78, 0xDA, 0x4B, 0x4D, 0xC9, 0x4C, 0xCB, 0xCF, 0x53, 0x48, 0xC5, 0x42, 0x29, 0x02, 0x00, 0x98, 0xB3, 0x0A, 0x56};
    Bytes out;
    CHECK(foreign::inflate(ByteSpan(packed), 1000, &out));
    CHECK(std::string(out.begin(), out.end()) == "edifon edifon edifon edifon!");
    std::mt19937 rng(7);
    for (int i = 0; i < 3000; i++) {
        Bytes bad(1 + rng() % 200);
        for (std::uint8_t& b : bad) b = (std::uint8_t)rng();
        foreign::inflate(ByteSpan(bad), 5000, &out);
        CHECK(out.size() <= 5000 + 258);
    }
}

TEST_CASE("foreign: Mobile XMF gives its tune and its instruments") {
    smf::File m;
    m.division = smf::Division::perQuarter(480);
    m.tracks.resize(1);
    m.tracks[0].events = {smf::noteOn(0, 0, 60, 100), smf::noteOff(480, 0, 60), smf::endOfTrack(480)};
    const Bytes midi = smf::write(m), bank = {'R', 'I', 'F', 'F', 4, 0, 0, 0, 'D', 'L', 'S', ' '};
    auto node = [](const Bytes& meta, const Bytes& content) {
        Bytes n;
        const std::size_t header = 3 + 1 + meta.size() + 1, whole = header + 1 + content.size() + 1;
        put(n, {(int)(0x80 | (whole >> 7)), (int)(whole & 127), 0, (int)header + 1, (int)meta.size()});
        put(n, meta);
        put(n, {0, 1});  // no unpackers; the content follows
        put(n, content);
        return n;
    };
    Bytes title = {0, 8, 0, 5, 0, 'S', 'o', 'n', 'g'};
    const Bytes a = node(title, midi), b = node({0, 3, 0, 3, 4, 0, 5}, bank);
    Bytes root;
    const std::size_t whole = 7 + a.size() + b.size();
    put(root, {(int)(0x80 | (whole >> 7)), (int)(whole & 127), 2, 6, 0, 0, 1});
    put(root, a);
    put(root, b);
    Bytes file = bytesOf("XMF_2.00");
    put(file, {0, 0, 0, 2, 0, 0, 0, 1});
    const std::size_t length = file.size() + 2 + 1 + 1 + 2 + root.size();
    put(file, {(int)(0x80 | (length >> 7)), (int)(length & 127), 0, 22, (int)(0x80 | ((length - 1) >> 7)), (int)((length - 1) & 127)});
    put(file, root);
    Findings f;
    const Song s = readForeign(ByteSpan(file), &f);
    for (const Finding& x : f.all()) INFO(x.code << " " << x.detail);
    REQUIRE_FALSE(f.hasErrors());
    CHECK(s.info.title == "Song");
    CHECK(notesOf(s, 0).size() == 1);
    REQUIRE((s.soundBank != nullptr));
    CHECK(*s.soundBank == bank);
    CHECK(s.midiSystem == MidiSystem::Gm2);
}

TEST_CASE("foreign: damaged files of every kind are refused or read, quickly and without harm") {
    Bytes t;
    put(t, {0, 0xFF, 0xC3, 120, 0, 0xFF, 0xDD, 0x00, 0, 0x0F, 48, 0xFC, 48, 0xFF, 0xDD, 0x3D, 0, 0xFF, 0xD1, 0x00, 3, 0x8F, 10, 0x80, 2, 0xFF, 0xD1, 0x4E, 0, 0xFF, 0xE4, 9, 0, 0xFF, 0xDF, 0});
    const std::vector<Bytes> seeds = {compact(true, {t, t}), compact(false, {t, t, t, t}), bytesOf("BEGIN:IMELODY\nMELODY:c2(c2d2(@9e1@2)f1@3)V+V-*9a5\n"),
                                      bytesOf("x:d=4,o=5,b=100:c,d.,16e#7"), bytesOf("XMF_1.00\x30\x01\x00\x0C\x20\x10\x02\x06\x00\x00\x01\x04\x00\x04\x00\x01")};
    std::mt19937 rng(3);
    for (int i = 0; i < 4000; i++) {
        Bytes b = seeds[(std::size_t)i % seeds.size()];
        for (int k = 1 + (int)(rng() % 6); k > 0; k--) {
            const std::size_t at = rng() % b.size();
            switch (rng() % 4) {
                case 0: b[at] = (std::uint8_t)rng(); break;
                case 1: b.insert(b.begin() + (std::ptrdiff_t)at, (std::uint8_t)rng()); break;
                case 2: if (b.size() > 8) b.erase(b.begin() + (std::ptrdiff_t)at); break;
                default: if (rng() % 5 == 0) b.resize(std::max<std::size_t>(4, at)); break;
            }
        }
        Findings f;
        const Song s = readForeign(ByteSpan(b), &f);
        CHECK(!s.patterns.empty());
    }
}
