// SMAF files to songs and back, on files built by hand.
#include "doctest.h"

#include <memory>

#include "core/convert/smaf_export.h"
#include "core/convert/smaf_import.h"
#include "core/convert/smaf_source.h"
#include "core/model/compare.h"
#include "core/model/edit.h"
#include "core/model/voice.h"
#include "core/project/project.h"
#include "core/smaf/container.h"
#include "core/smaf/huffman.h"
#include "core/smaf/sequence.h"
#include "core/smaf/views.h"
#include "core/smaf/voice_msg.h"
#include "core/smaf/smaf_test_util.h"

using namespace edifon::core;
using namespace smaftest;

namespace {

Bytes proChunk(std::uint32_t start, std::uint32_t stop) {
    Bytes b;
    be32(b, 0);
    be32(b, start);
    be32(b, stop);
    return chunk(smaf::chunkId3("Pro", 5), b);
}

// MA-3: channel 0 program 5 volume 90, two notes, an expression change, a pitch bend, master volume
const Bytes kMa3Seq = bytes({
    0x00, 0xF0, 0x07, 0x43, 0x79, 0x06, 0x7F, 0x00, 0x7F, 0xF7,
    0x00, 0xC0, 0x05,
    0x00, 0xB0, 0x07, 0x5A,
    0x00, 0x90, 0x3C, 0x64, 0x19,        // tick 0, gate 25
    0x32, 0xB0, 0x0B, 0x40,              // tick 50: expression 64
    0x00, 0xE0, 0x00, 0x50,              // tick 50: bend
    0x00, 0x80, 0x40, 0x19,              // tick 50: key 64, velocity kept (100)
    0x32, 0xFF, 0x2F, 0x00});            // tick 100

Bytes ma3File(const char* title = "Song") {
    const Bytes text = str("ST") + bytes({0, (int)std::char_traits<char>::length(title)}) + str(title);
    return file(cnti(0x32) + chunk("OPDA", chunk(smaf::chunkId3("Dch", 1), text)) + mtr(5, 2, mtsq(kMa3Seq)));
}

const Song importBytes(const Bytes& b, Findings* f = nullptr) { return importSmaf(ByteSpan(b), SmafImportOptions(), f); }

const Part& part0(const Song& s, int ch) {
    static const Part none;
    const Part* p = s.patterns[0]->part(ch);
    return p != nullptr ? *p : none;
}

}  // namespace

TEST_CASE("an MA-3 file becomes a song: target, channel state, notes, lanes, raw events, info") {
    Findings f;
    const Song s = importBytes(ma3File("Morning"), &f);
    CHECK(!f.hasErrors());
    CHECK(s.target.chip == Chip::MA3);
    CHECK(s.target.timebaseMs == 4);
    CHECK(!s.target.compress);
    CHECK(s.info.title == "Morning");
    REQUIRE(s.channels.size() == 16);
    CHECK(s.channels[0].voice == VoiceRef::preset(0, 0, 5));
    CHECK(s.channels[0].volume == 90);
    const Part& p = part0(s, 0);
    REQUIRE(p.notes.size() == 2);
    CHECK(p.notes[0].start == 0);
    CHECK(p.notes[0].length == 100);
    CHECK(p.notes[0].key == 60);
    CHECK(p.notes[0].velocity == 100);
    CHECK(p.notes[1].start == 200);
    CHECK(p.notes[1].key == 64);
    CHECK(p.notes[1].velocity == 100);
    REQUIRE(p.lane(kControlExpression) != nullptr);
    CHECK(p.lane(kControlExpression)->points[0].tick == 200);
    CHECK(p.lane(kControlExpression)->points[0].value == 64);
    REQUIRE(p.lane(kControlPitchBend) != nullptr);
    CHECK(p.lane(kControlPitchBend)->points[0].value == (0x50 << 7) - 8192);
    REQUIRE(p.raw.size() == 1);
    CHECK(p.raw[0].bytes == bytes({0xF0, 0x43, 0x79, 0x06, 0x7F, 0x00, 0x7F, 0xF7}));
    CHECK(s.patterns[0]->length == 400);
    CHECK(s.markers.start == 0);
    CHECK(s.markers.stop == -1);
    REQUIRE(s.source.get() != nullptr);
    CHECK(s.source->tracks.size() == 1);
}

TEST_CASE("saving an unchanged song gives the file back; a new title changes only the contents information") {
    const Bytes in = ma3File("Morning");
    const Song s = importBytes(in);
    SmafExportReport r;
    CHECK(exportSmaf(s, SmafExportOptions(), nullptr, &r) == in);
    CHECK(r.identical);

    Song t = s;
    t.info.title = "Evening";
    Findings f;
    const Bytes out = exportSmaf(t, SmafExportOptions(), &f, &r);
    CHECK(!f.hasErrors());
    CHECK(!r.identical);
    const smaf::File a = smaf::read(ByteSpan(in)), b = smaf::read(ByteSpan(out));
    CHECK(b.crcOk());
    REQUIRE(a.chunks.size() == b.chunks.size());
    CHECK(a.chunks[0] == b.chunks[0]);
    CHECK(!(a.chunks[1] == b.chunks[1]));
    CHECK(a.chunks[2] == b.chunks[2]);
    CHECK(importBytes(out).info.title == "Evening");
}

TEST_CASE("a re-encoded MA-3 file imports to the same song") {
    const Song s = importBytes(ma3File());
    SmafExportOptions o;
    o.reencode = true;
    SmafExportReport r;
    const Bytes out = exportSmaf(s, o, nullptr, &r);
    CHECK(!r.identical);
    CHECK(r.encodedParts > 0);
    const Song t = importBytes(out);
    for (int c = 0; c < 16; c++) {
        CHECK(s.channels[(std::size_t)c] == t.channels[(std::size_t)c]);
        CHECK(part0(s, c) == part0(t, c));
    }
    CHECK(s.patterns[0]->length == t.patterns[0]->length);
    // an edited note is written and read back
    Song e = s;
    Part& p = editPart(e, 0, 0);
    p.notes[0].key = 67;
    const Song back = importBytes(exportSmaf(e));
    CHECK(part0(back, 0).notes[0].key == 67);
    CHECK(part0(back, 0).notes[1].key == 64);
}

TEST_CASE("compressed MA-3 sequences are read and written") {
    const Bytes in = file(cnti(0x32) + mtr(5, 1, mtsq(smaf::huffmanEncode(ByteSpan(kMa3Seq)))));
    const Song s = importBytes(in);
    CHECK(s.target.compress);
    CHECK(part0(s, 0).notes.size() == 2);
    CHECK(exportSmaf(s) == in);
    SmafExportOptions o;
    o.reencode = true;
    const Bytes out = exportSmaf(s, o);
    const smaf::File f = smaf::read(ByteSpan(out));
    REQUIRE(f.findPrefix(smaf::id::kScoreTrack) != nullptr);
    CHECK(f.findPrefix(smaf::id::kScoreTrack)->data[0] == 1);
    CHECK(part0(importBytes(out), 0).notes == part0(s, 0).notes);
}

TEST_CASE("an MA-2 file: keys with octave shift, voices, the start point, mono channels, lamp") {
    // MTR1: channel 0 bank 0 program 0, octave shift +1, notes; channel 1 a note overlapping the next
    const Bytes seq = bytes({
        0x00, 0x00, 0x31, 0x00,           // bank 0
        0x00, 0x00, 0x30, 0x00,           // program 0
        0x0A, 0x00, 0x37, 0x50,           // tick 10: volume 80 (before the start: state)
        0x0A, 0x00, 0x32, 0x01,           // tick 20: octave +1
        0x00, 0x21, 0x0A,                 // note block 2 key 1 -> (2 + 1 + 3) * 12 + 1 = 73, gate 10
        0x00, 0x61, 0x32,                 // channel 1 note, gate 50
        0x0A, 0x62, 0x0A,                 // tick 30: channel 1 next note: the first is cut to 10
        0x46, 0xFF, 0x00,                 // tick 100: NOP
        0x00, 0x00, 0x00, 0x00});
    const Bytes seek = str("st:") + bytes({0, 0, 0, 12}) + str(",");  // the event after the volume: the start is tick 10
    Voice v = makeVoice(Chip::MA2, VoiceKind::Fm, 2);
    v.place.bankMsb = 0;
    v.place.program = 0;
    const Bytes setup = smaf::encodeVoiceMessage(v);
    Bytes track = bytes({0, 0, 2, 2, 0xC0, 0x00}) + chunk("MspI", seek) + chunk("Mtsu", setup) + mtsq(seq);
    const Bytes in = file(cnti(0x01, 0, 1, str("L2:") + bytes({1}) + str(",")) + chunk(smaf::chunkId3("MTR", 1), track));
    Findings f;
    const Song s = importBytes(in, &f);
    CHECK(!f.hasErrors());
    CHECK(s.target.chip == Chip::MA2);
    REQUIRE(s.voices.size() == 1);
    CHECK(s.channels[0].voice == VoiceRef::song(0));
    CHECK(s.channels[0].volume == 80);
    CHECK(s.channels[0].motor);
    CHECK(s.channels[0].followsKey);
    CHECK(s.channels[1].lamp);
    CHECK(s.markers.start == 40);
    const Part& p0 = part0(s, 0);
    REQUIRE(p0.notes.size() == 1);
    CHECK(p0.notes[0].key == 73);
    CHECK(p0.notes[0].velocity == 127);
    const Part& p1 = part0(s, 1);
    REQUIRE(p1.notes.size() == 2);
    CHECK(p1.notes[0].length == 200);  // the gate as written; the chip plays it until the next note
    CHECK(f.has("convert.smaf.mono_overlap"));
    CHECK(exportSmaf(s) == in);

    SmafExportOptions o;
    o.reencode = true;
    Findings g;
    const Bytes out = exportSmaf(s, o, &g);
    CHECK(!g.hasErrors());
    const Song t = importBytes(out);
    CHECK(part0(t, 0).notes == p0.notes);
    CHECK(part0(t, 1).notes == p1.notes);
    CHECK(t.markers.start == 40);
    CHECK(t.channels[0] == s.channels[0]);
    CHECK(t.channels[1] == s.channels[1]);
}

TEST_CASE("songs made in the program are written for every target") {
    for (Chip chip : {Chip::MA2, Chip::MA3, Chip::MA5, Chip::MA7}) {
        Target t;
        t.chip = chip;
        Song s = makeEmptySong(t);
        s.info.title = "Test";
        s.channels[2].voice = VoiceRef::preset(0, 0, 10);
        s.channels[2].volume = 90;
        s.channels[2].lamp = true;
        Part& p = editPart(s, 0, 2);
        for (int i = 0; i < 8; i++) {
            Note n;
            n.start = i * 256;
            n.length = 200;
            n.key = (std::uint8_t)(30 + i * 12);
            n.velocity = 100;
            addNote(p, n);
        }
        setControl(p, kControlExpression, 500, 70);
        Findings f;
        SmafExportOptions o;
        o.defaultVoice = [](Chip c, int, const VoiceRef&, Voice* out) {
            *out = makeVoice(c, VoiceKind::Fm, 2);
            return true;
        };
        const Bytes out = exportSmaf(s, o, &f);
        INFO(chipName(chip));
        CHECK(!f.hasErrors());
        const smaf::File file = smaf::read(ByteSpan(out));
        CHECK(file.crcOk());
        CHECK(smaf::generation(file).trackPresent);
        Findings g;
        const Song back = importBytes(out, &g);
        CHECK(!g.hasErrors());
        CHECK(back.target.chip == chip);
        CHECK(back.info.title == "Test");
        CHECK(back.channels[2].volume == 90);
        CHECK(back.channels[2].lamp);
        const Part& q = part0(back, 2);
        REQUIRE(q.notes.size() == 8);
        for (int i = 0; i < 8; i++) {
            CHECK(q.notes[(std::size_t)i].start == i * 256);
            CHECK(q.notes[(std::size_t)i].length == 200);
            CHECK(q.notes[(std::size_t)i].key == 30 + i * 12);
        }
        REQUIRE(q.lane(kControlExpression) != nullptr);
        CHECK(q.lane(kControlExpression)->points[0].value == (chip == Chip::MA2 ? 55 : 70));  // MA-2: with the velocity in it, 70 * 100 / 127
    }
}

TEST_CASE("an MA-2 song needs voice definitions") {
    Target t;
    t.chip = Chip::MA2;
    Song s = makeEmptySong(t);
    Note n;
    n.start = 0;
    n.length = 100;
    addNote(editPart(s, 0, 0), n);
    Findings f;
    exportSmaf(s, SmafExportOptions(), &f);
    CHECK(f.has("convert.smaf.no_voice"));
}

TEST_CASE("text that the code type cannot hold is an error, not garbage") {
    Target t;
    t.chip = Chip::MA5;
    Song s = makeEmptySong(t);
    s.info.title = "\xE3\x81\x82";  // a Japanese letter
    SmafExportOptions o;
    o.codeType = smaf::code::kLatin1;
    Findings f;
    exportSmaf(s, o, &f);
    CHECK(f.has("convert.smaf.text_code"));
    // the automatic choice takes a code type that holds it
    smaf::setCodePageConverter(windowsCodePages());
    Findings g;
    const Bytes out = exportSmaf(s, SmafExportOptions(), &g);
    CHECK(!g.hasErrors());
    CHECK(importBytes(out).info.title == "\xE3\x81\x82");
    smaf::setCodePageConverter(nullptr);
}

TEST_CASE("MA-5: the play range goes into the Pro chunk") {
    const Bytes seq = bytes({0x00, 0xB0, 0x07, 0x50, 0x0A, 0x90, 0x3C, 0x64, 0x19, 0x64, 0xFF, 0x2F, 0x00});
    const Bytes in = file(cnti(0x34) + chunk("OPDA", proChunk(10, 60)) + mtr(6, 2, mtsq(seq)));
    const Song s = importBytes(in);
    CHECK(s.target.chip == Chip::MA5);
    CHECK(s.markers.start == 40);
    CHECK(s.markers.stop == 240);
    CHECK(s.channels[0].volume == 80);
    CHECK(exportSmaf(s) == in);
    SmafExportOptions o;
    o.reencode = true;
    const Bytes out = exportSmaf(s, o);
    const smaf::File f = smaf::read(ByteSpan(out));
    const smaf::Chunk* opda = f.find(smaf::id::kOptional);
    REQUIRE(opda != nullptr);
    const smaf::Profile p = smaf::decodeProfile(ByteSpan(opda->child(smaf::chunkId3("Pro", 5))->data));
    CHECK(p.start == 10);
    CHECK(p.stop == 60);
}

TEST_CASE("MA-1 is written only unchanged") {
    Voice v = makeVoice(Chip::MA1, VoiceKind::Fm, 2);
    const Bytes in = file(cnti(0x00) + mtr(0, 0, chunk("Mtsu", smaf::encodeVoiceMessage(v)) + mtsq(bytes({0x00, 0x21, 0x32, 0x40, 0xFF, 0x00, 0x00, 0x00, 0x00, 0x00}))));
    const Song s = importBytes(in);
    CHECK(s.target.chip == Chip::MA1);
    CHECK(exportSmaf(s) == in);
    Song lines = s;  // drum lines added in the rack are not part of the file
    REQUIRE_FALSE(lines.channels.empty());
    lines.channels[0].drumLines = {56};
    CHECK(exportSmaf(lines) == in);
    Song t = s;
    t.info.title = "x";
    Findings f;
    CHECK(exportSmaf(t, SmafExportOptions(), &f).empty());
    CHECK(f.has("convert.smaf.ma1_not_written"));
}

TEST_CASE("damaged files that import keeps as they are: no sequence, no contents information") {
    // an MA-5 score track without Mtsq: the song is empty, the file is written back as it was
    const Bytes noSeq = file(cnti(0x34) + chunk("OPDA", proChunk(0, 10)) + mtr(6, 2, Bytes()));
    Findings f;
    const Song s = importBytes(noSeq, &f);
    CHECK(exportSmaf(s) == noSeq);
    Song t = s;
    t.info.title = "x";
    const Bytes out = exportSmaf(t);
    CHECK(!out.empty());
    CHECK(importBytes(out).info.title == "x");
    // a file whose first chunk is not CNTI (the loaders refuse it) stays so until edited
    const Bytes noCnti = file(mtr(5, 2, mtsq(kMa3Seq)));
    const Song u = importBytes(noCnti);
    CHECK(exportSmaf(u) == noCnti);
}

TEST_CASE("a song from a SMAF file keeps its source file through the project file") {
    const Bytes in = ma3File("Morning");
    const Song s = importBytes(in);
    Findings f;
    const Song back = loadProject(ByteSpan(saveProject(s, nullptr, &f)), &f);
    CHECK(!f.hasErrors());
    REQUIRE(back.source.get() != nullptr);
    CHECK(exportSmaf(back) == in);
}

TEST_CASE("export options: silenced channels, compression, the report") {
    Target t;
    t.chip = Chip::MA3;
    Song s = makeEmptySong(t);
    for (int c : {0, 1}) {
        Note n;
        n.start = 0;
        n.length = 200;
        n.key = (std::uint8_t)(60 + c);
        addNote(editPart(s, 0, c), n);
    }
    s.channels[1].muted = true;
    // by default every channel is written: muting is for listening
    SmafExportReport r;
    const Song all = importBytes(exportSmaf(s, SmafExportOptions(), nullptr, &r));
    CHECK(part0(all, 1).notes.size() == 1);
    CHECK(r.leftOut.empty());
    CHECK(r.channels == 2);
    CHECK(r.limitBytes == 256000);
    CHECK(!r.parts.empty());
    // left out on request
    SmafExportOptions o;
    o.silenced = SmafExportOptions::Silenced::LeaveOut;
    const Song some = importBytes(exportSmaf(s, o, nullptr, &r));
    CHECK(part0(some, 1).notes.empty());
    CHECK(part0(some, 0).notes.size() == 1);
    REQUIRE(r.leftOut.size() == 1);
    CHECK(r.leftOut[0] == 1);
    // compression asked for by the dialog
    SmafExportOptions c;
    c.compress = 1;
    const Bytes packed = exportSmaf(s, c, nullptr, &r);
    CHECK(r.compressed);
    CHECK(importBytes(packed).target.compress);
    // a new song starts with the master volume, as Yamaha's tools write
    const smaf::File f = smaf::read(ByteSpan(exportSmaf(s)));
    const std::vector<smaf::ScoreTrack> tracks = smaf::readScoreTracks(f);
    REQUIRE(!tracks.empty());
    REQUIRE(!tracks[0].sequence.events.empty());
    CHECK(tracks[0].sequence.events[0].kind == smaf::EventKind::Exclusive);
}

TEST_CASE("what is not SMAF") {
    Findings f;
    importBytes(str("RIFF"), &f);
    CHECK(f.has("convert.smaf.not_smaf"));
}
