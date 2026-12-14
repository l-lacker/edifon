// The SMAF container and its typed views, on files built by hand.
#include "doctest.h"

#include "core/smaf/container.h"
#include "core/smaf/text.h"
#include "core/smaf/views.h"
#include "smaf_test_util.h"

using namespace edifon::core;
using namespace edifon::core::smaf;
using namespace smaftest;

namespace {

const Bytes kMobileSeq = bytes({0x00, 0x90, 0x3C, 0x7F, 0x19, 0x32, 0xFF, 0x2F, 0x00});

Bytes ma3File() { return file(cnti(0x32) + mtr(5, 2, mtsq(kMobileSeq))); }

}  // namespace

TEST_CASE("crc16 is CRC-16/GENIBUS") {
    const Bytes s = str("123456789");
    CHECK(crc16(ByteSpan(s)) == 0xD64E);
}

TEST_CASE("a well-formed file reads into a tree and writes back the same bytes") {
    const Bytes in = ma3File();
    Findings f;
    const File file = read(ByteSpan(in), &f);
    CHECK(f.empty());
    CHECK(file.valid);
    CHECK(file.crcOk());
    REQUIRE(file.chunks.size() == 2);
    CHECK(file.chunks[0].id == id::kContents);
    const Chunk& mtr = file.chunks[1];
    CHECK(mtr.id == chunkId3("MTR", 5));
    CHECK(mtr.container);
    CHECK(mtr.data.size() == 20);
    REQUIRE(mtr.children.size() == 1);
    CHECK(mtr.children[0].id == id::kSequence);
    CHECK(mtr.children[0].data == kMobileSeq);
    CHECK(mtr.children[0].offset == 8 + 13 + 8 + 20);
    CHECK(!changed(file));
    CHECK(write(file) == in);
    CHECK(writeFresh(file) == in);
    CHECK(chunkIdText(mtr.id) == "MTR\\x05");
}

TEST_CASE("a changed tree is written with new sizes and CRC") {
    File file = read(ByteSpan(ma3File()));
    Chunk* seq = file.chunks[1].child(id::kSequence);
    REQUIRE(seq != nullptr);
    seq->data.insert(seq->data.begin(), {0x00, 0xFF, 0x00});
    CHECK(changed(file));
    const Bytes out = write(file);
    Findings f;
    const File back = read(ByteSpan(out), &f);
    CHECK(f.empty());
    CHECK(back.crcOk());
    CHECK(back.chunks == file.chunks);
    CHECK(back.chunks[1].declaredSize == 20 + 8 + kMobileSeq.size() + 3);
}

TEST_CASE("a wrong CRC is a finding and survives an unchanged write") {
    Bytes in = ma3File();
    in.back() ^= 0x55;
    Findings f;
    const File file = read(ByteSpan(in), &f);
    CHECK(f.has("smaf.crc_mismatch"));
    CHECK(file.hasCrc);
    CHECK(!file.crcOk());
    CHECK(write(file) == in);
    CHECK(writeFresh(file) == ma3File());
    Bytes fixed;
    REQUIRE(fixCrc(ByteSpan(in), &fixed));
    CHECK(fixed == ma3File());
}

TEST_CASE("a file cut short has no CRC and reads what is there") {
    Bytes in = ma3File();
    in.resize(in.size() - 5);
    Findings f;
    const File file = read(ByteSpan(in), &f);
    CHECK(f.has("smaf.file_truncated"));
    CHECK(f.has("smaf.chunk_overrun"));
    CHECK(!file.hasCrc);
    REQUIRE(file.chunks.size() == 2);
    CHECK(file.chunks[1].children.size() == 1);
    CHECK(write(file) == in);
    Bytes fixed;
    CHECK(!fixCrc(ByteSpan(in), &fixed));
}

TEST_CASE("trailing bytes, unknown and misplaced chunks are findings and are kept") {
    Bytes in = file(cnti(0x32) + chunk("XYZW", str("ab")) + chunk("Mtsq", str("x")) + mtr(5, 2, mtsq(kMobileSeq))) + str("JUNK");
    Findings f;
    const File file = read(ByteSpan(in), &f);
    CHECK(f.has("smaf.trailing_bytes"));
    CHECK(f.has("smaf.chunk_unknown"));
    CHECK(f.has("smaf.chunk_misplaced"));
    CHECK(file.crcOk());
    CHECK(file.trailing == str("JUNK"));
    CHECK(file.chunks.size() == 4);
    CHECK(write(file) == in);
}

TEST_CASE("bytes that form no chunk are kept, at the top and inside a track") {
    Bytes inner = bytes({2, 0, 2, 2});
    inner.resize(20, 0);
    inner = inner + mtsq(kMobileSeq) + str("abc");
    const Bytes in = file(cnti(0x32) + chunk(chunkId3("MTR", 5), inner) + str("12345"));
    Findings f;
    const File file = read(ByteSpan(in), &f);
    CHECK(f.has("smaf.chunk_tail"));
    CHECK(file.tail == str("12345"));
    CHECK(file.chunks[1].tail == str("abc"));
    CHECK(writeFresh(file) == in);
}

TEST_CASE("input that is not SMAF") {
    Findings f;
    const File file = read(ByteSpan(str("RIFF....WAVE")), &f);
    CHECK(f.has("smaf.not_smaf"));
    CHECK(!file.valid);
    CHECK(write(file) == str("RIFF....WAVE"));
    Findings g;
    read(ByteSpan(), &g);
    CHECK(g.has("smaf.not_smaf"));
}

TEST_CASE("CNTI must come first") {
    Findings f;
    read(ByteSpan(file(mtr(5, 2, mtsq(kMobileSeq)) + cnti(0x32))), &f);
    CHECK(f.has("smaf.cnti_missing"));
    Findings g;
    read(ByteSpan(file(chunk("CNTI", bytes({0, 0x32})) + mtr(5, 2, mtsq(kMobileSeq)))), &g);
    CHECK(g.has("smaf.cnti_short"));
}

TEST_CASE("the LZSS-packed firmware form is unpacked") {
    const Bytes plain = ma3File();
    // pack with literals only: the 8 header bytes as they are, then flag bytes of 0xFF before every 8 bytes
    Bytes packed(plain.begin(), plain.begin() + 8);
    for (std::size_t i = 8; i < plain.size(); i += 8) {
        packed.push_back(0xFF);
        for (std::size_t k = i; k < i + 8 && k < plain.size(); k++) packed.push_back(plain[k]);
    }
    CHECK(looksPacked(ByteSpan(packed)));
    CHECK(!looksPacked(ByteSpan(plain)));
    Findings f;
    const File file = read(ByteSpan(packed), &f);
    CHECK(f.has("smaf.packed"));
    CHECK(file.packed);
    CHECK(file.crcOk());
    CHECK(file.chunks == read(ByteSpan(plain)).chunks);
    CHECK(write(file) == packed);
    CHECK(writeFresh(file) == plain);
    Bytes fixed;
    REQUIRE(fixCrc(ByteSpan(packed), &fixed));
    CHECK(fixed == plain);

    // a match: "ABCABCABC" after the header is a literal ABC and a match of 6 from ring position 1006
    Bytes m = bytes({'M', 'M', 'M', 'D', 0, 0, 0, 9, 0x07, 'A', 'B', 'C', 0xEE, 0x33});
    std::vector<std::uint8_t> out;
    std::size_t missing = 0;
    // not a SMAF (no CNTI), so it is not taken for packed
    CHECK(!unpackLzss(ByteSpan(m), &out, &missing));
}

TEST_CASE("a packed file that claims 4 GB unpacks to no more than the limit") {
    // A real header, then matches of 18 bytes, eight to a flag byte: 17 bytes of input give 144 of output. With a
    // size field of 4 GB the unpacker used to grow and pad its output to 18 times the input.
    const Bytes plain = ma3File();
    Bytes packed(plain.begin(), plain.begin() + 8);
    for (std::size_t i = 8; i < plain.size(); i += 8) {
        packed.push_back(0xFF);
        for (std::size_t k = i; k < i + 8 && k < plain.size(); k++) packed.push_back(plain[k]);
    }
    packed[4] = packed[5] = packed[6] = 0xFF;
    packed[7] = 0xF0;
    while (packed.size() < 2500000) {
        packed.push_back(0x00);
        for (int k = 0; k < 8; k++) {
            packed.push_back(0x00);
            packed.push_back(0x0F);
        }
    }
    std::vector<std::uint8_t> out;
    std::size_t missing = 0;
    REQUIRE(unpackLzss(ByteSpan(packed), &out, &missing));
    CHECK(out.size() == kMaxUnpackedBytes);
    CHECK(missing > 0);
    Findings f;
    const File file = read(ByteSpan(packed), &f);
    CHECK(file.packed);
    CHECK(f.has("smaf.file_truncated"));
}

TEST_CASE("the contents class can be changed") {
    const Bytes in = ma3File();
    Bytes out;
    REQUIRE(withContentsClass(ByteSpan(in), 0x02, &out));
    const File f = read(ByteSpan(out));
    CHECK(f.crcOk());
    CHECK(f.chunks[0].data[0] == 0x02);
    File g = read(ByteSpan(in));
    REQUIRE(setContentsClass(&g, 0x20));
    const File h = read(ByteSpan(write(g)));
    CHECK(h.crcOk());
    CHECK(h.chunks[0].data[0] == 0x20);
}

TEST_CASE("the generation follows the contents type as Yamaha's loaders decide it") {
    const Bytes hps = mtsq(bytes({0, 0x21, 50, 60, 0xFF, 0, 0, 0, 0, 0}));
    struct Case { Bytes file; Generation expected; bool track; };
    const Case cases[] = {
        {file(cnti(0x00) + mtr(0, 0, hps)), Generation::MA1, true},
        {file(cnti(0x00) + mtr(1, 0, hps)), Generation::MA2, true},
        {file(cnti(0x01) + mtr(1, 0, hps)), Generation::MA2, true},
        {file(cnti(0x31) + mtr(2, 0, hps)), Generation::MA2, true},
        {file(cnti(0x23) + mtr(1, 0, hps)), Generation::MA2, true},
        {file(cnti(0x32) + mtr(5, 2, mtsq(kMobileSeq))), Generation::MA3, true},
        {file(cnti(0x43) + mtr(5, 1, mtsq(kMobileSeq))), Generation::MA3, true},
        {file(cnti(0x34) + mtr(6, 2, mtsq(kMobileSeq))), Generation::MA5, true},
        {file(cnti(0x58) + mtr(6, 2, mtsq(kMobileSeq))), Generation::MA5, true},
        {file(cnti(0x39) + mtr(7, 3, mtsq(kMobileSeq))), Generation::MA7, true},
        {file(cnti(0x34) + mtr(5, 2, mtsq(kMobileSeq))), Generation::MA5, false},
        {file(cnti(0xF0) + chunk("MMMG", bytes({1, 0}))), Generation::Phrase, true},
    };
    for (const Case& c : cases) {
        const GenerationInfo g = generation(read(ByteSpan(c.file)));
        CHECK_MESSAGE(g.generation == c.expected, g.why);
        CHECK(g.trackPresent == c.track);
        CHECK(!g.why.empty());
    }
    // a type that names nothing: the tracks give a guess, the why says the loaders refuse it
    const GenerationInfo g = generation(read(ByteSpan(file(cnti(0x60) + mtr(5, 2, mtsq(kMobileSeq))))));
    CHECK(g.byContentsType == Generation::Unknown);
    CHECK(g.generation == Generation::MA3);
    CHECK(g.why.find("refuse") != std::string::npos);
    const GenerationInfo g7 = generation(read(ByteSpan(file(cnti(0x3B) + mtr(7, 3, mtsq(kMobileSeq))))));
    CHECK(g7.byContentsType == Generation::Unknown);
    CHECK(g7.generation == Generation::MA7);
}

TEST_CASE("tracks are listed in file order") {
    const Bytes atr = chunk(chunkId3("ATR", 0), bytes({0, 0, 0x11, 0x00, 2, 2}) + chunk("Atsq", bytes({0, 0, 0, 0})));
    const File f = read(ByteSpan(file(cnti(0x01) + mtr(1, 0, mtsq(bytes({0, 0, 0, 0}))) + atr + chunk("MSTR", bytes({0, 0, 2, 0})))));
    const std::vector<TrackRef> t = tracks(f);
    REQUIRE(t.size() == 3);
    CHECK(t[0].kind == TrackKind::Score);
    CHECK(t[0].number == 1);
    CHECK(t[1].kind == TrackKind::Audio);
    CHECK(t[2].kind == TrackKind::Master);
    CHECK(f.chunks[2].container);
    CHECK(f.chunks[2].children.size() == 1);
}

// --- views ------------------------------------------------------------------------------------------------------

TEST_CASE("CNTI options: records, escapes, binary tags") {
    const Bytes opt = str("ST:Title\\,with comma,L2:") + bytes({0x2C}) + str(",CR:(c),M2:") + bytes({4}) + str(",XX");
    const Bytes data = bytes({0, 0x01, 0x01, 0x05, 0}) + opt;
    Findings f;
    const ContentsInfo info = decodeContentsInfo(ByteSpan(data), &f);
    CHECK(info.contentsType == 1);
    CHECK(info.copyStatus == 5);
    REQUIRE(info.options.size() == 4);
    std::string t;
    REQUIRE(info.text("ST", &t));
    CHECK(t == "Title,with comma");
    std::uint8_t v = 0;
    REQUIRE(info.binary("L2", &v));
    CHECK(v == 0x2C);
    REQUIRE(info.binary("M2", &v));
    CHECK(v == 4);
    CHECK(info.rest == str("XX"));
    CHECK(f.has("smaf.option_rest"));
    CHECK(encodeContentsInfo(info) == data);

    ContentsInfo edited = info;
    REQUIRE(edited.setText("AN", "A\\B,C"));
    REQUIRE(edited.text("AN", &t));
    CHECK(t == "A\\B,C");
    const ContentsInfo again = decodeContentsInfo(ByteSpan(encodeContentsInfo(edited)));
    REQUIRE(again.text("AN", &t));
    CHECK(t == "A\\B,C");
    REQUIRE(again.text("ST", &t));
    CHECK(t == "Title,with comma");
}

TEST_CASE("CNTI options: a Shift-JIS trail byte that equals the comma does not end the value") {
    // 0x83 0x2C is no valid Shift-JIS character, but the middleware still keeps the two bytes together
    const Bytes data = bytes({0, 0x01, 0x00, 0, 0}) + str("ST:") + bytes({0x83, 0x2C, 0x41}) + str(",CR:x,");
    const ContentsInfo info = decodeContentsInfo(ByteSpan(data));
    REQUIRE(info.options.size() == 2);
    CHECK(info.options[0].value == bytes({0x83, 0x2C, 0x41}));
    CHECK(encodeContentsInfo(info) == data);
}

TEST_CASE("CNTI: short chunks and the last record without a comma round-trip") {
    for (const Bytes& data : {bytes({}), bytes({0}), bytes({0, 0x32, 1}), bytes({0, 1, 1, 0, 0}) + str("ST:abc"), bytes({0, 1, 1, 0, 0}) + str("L2:")}) {
        const ContentsInfo info = decodeContentsInfo(ByteSpan(data));
        CHECK(encodeContentsInfo(info) == data);
    }
}

TEST_CASE("text conversion") {
    std::string t;
    CHECK(decodeText(code::kLatin1, ByteSpan(bytes({0x41, 0xE9})), &t));
    CHECK(t == "A\xC3\xA9");
    std::vector<std::uint8_t> out;
    CHECK(encodeText(code::kLatin1, t, &out));
    CHECK(out == bytes({0x41, 0xE9}));
    CHECK(!encodeText(code::kLatin1, "\xE3\x81\x82", &out));
    CHECK(decodeText(code::kUcs2, ByteSpan(bytes({0x30, 0x42})), &t));
    CHECK(t == "\xE3\x81\x82");
    CHECK(encodeText(code::kUtf16, "\xF0\x9F\x8E\xB5", &out));
    CHECK(out == bytes({0xD8, 0x3C, 0xDF, 0xB5}));
    CHECK(!decodeText(code::kUtf8, ByteSpan(bytes({0xC0, 0x80})), &t));
    setCodePageConverter(nullptr);
    CHECK(decodeText(code::kShiftJis, ByteSpan(str("plain")), &t));
    CHECK(!decodeText(code::kShiftJis, ByteSpan(bytes({0x82, 0xA0})), &t));
    setCodePageConverter(windowsCodePages());
    CHECK(decodeText(code::kShiftJis, ByteSpan(bytes({0x82, 0xA0})), &t));
    CHECK(t == "\xE3\x81\x82");
    CHECK(decodeText(code::kVendor, ByteSpan(bytes({0x82, 0xA0})), &t));
    CHECK(encodeText(code::kShiftJis, "\xE3\x81\x82", &out));
    CHECK(out == bytes({0x82, 0xA0}));
    setCodePageConverter(nullptr);
}

TEST_CASE("data channels and the Pro chunk") {
    const Bytes dch = str("ST") + bytes({0, 3}) + str("abc") + str("A0") + bytes({0, 6}) + str("Y31115") + str("CR") + bytes({0, 9}) + str("short");
    Findings f;
    const File parsed = read(ByteSpan(file(cnti(0x34) + chunk("OPDA", chunk(chunkId3("Dch", 1), dch) + chunk(chunkId3("Pro", 5), bytes({0x80, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0, 50, 0, 0, 0, 2, 0, 0, 0, 9, 7}))) + mtr(6, 2, mtsq(kMobileSeq)))));
    const Chunk* opda = parsed.find(id::kOptional);
    REQUIRE(opda != nullptr);
    REQUIRE(opda->children.size() == 2);
    const DataChannel ch = decodeDataChannel(opda->children[0], &f);
    CHECK(ch.codeType == 1);
    REQUIRE(ch.records.size() == 2);
    std::string t;
    CHECK(ch.text("ST", &t));
    CHECK(t == "abc");
    CHECK(f.has("smaf.record_overrun"));
    CHECK(ch.rest.size() == 9);
    CHECK(encodeDataChannel(ch) == opda->children[0].data);
    const Profile p = decodeProfile(ByteSpan(opda->children[1].data));
    CHECK(p.complete);
    CHECK(p.start == 1);
    CHECK(p.stop == 50);
    CHECK(p.phrases == std::vector<std::uint32_t>{2, 9});
    CHECK(p.rest == bytes({7}));
    CHECK(encodeProfile(p) == opda->children[1].data);
    Findings g;
    const Profile s = decodeProfile(ByteSpan(bytes({0, 0, 0})), &g);
    CHECK(!s.complete);
    CHECK(g.has("smaf.profile_short"));
    CHECK(encodeProfile(s) == bytes({0, 0, 0}));
}

TEST_CASE("score track headers and channel status") {
    const ScoreTrackHeader h0 = decodeScoreTrackHeader(ByteSpan(bytes({0, 0, 2, 2, 0x4C, 0x83})));
    CHECK(h0.formatType == 0);
    REQUIRE(h0.status.size() == 2);
    const std::vector<ChannelStatus> c0 = channelStatus(h0);
    REQUIRE(c0.size() == 4);
    CHECK(c0[0].vibration);
    CHECK(c0[0].keyControl == 1);
    CHECK(c0[1].keyControl == 2);
    CHECK(c0[1].vibration);
    CHECK(c0[1].type == 0);
    CHECK(c0[2].keyControl == 2);
    CHECK(c0[3].type == 3);
    Bytes m = bytes({2, 0, 3, 3, 0x70, 0x43});
    m.resize(20, 0);
    const ScoreTrackHeader h2 = decodeScoreTrackHeader(ByteSpan(m));
    const std::vector<ChannelStatus> c2 = channelStatus(h2);
    REQUIRE(c2.size() == 16);
    CHECK(c2[0].keyControl == 1);
    CHECK(c2[0].vibration);
    CHECK(c2[0].led);
    CHECK(c2[1].keyControl == 1);
    CHECK(c2[1].type == 3);
    CHECK(encodeScoreTrackHeader(h2) == m);
    CHECK(timebaseMs(h2.timebaseD) == 5);
    CHECK(timebaseAccepted(0x13));
    CHECK(!timebaseAccepted(0x00));
    CHECK(!timebaseAccepted(0x14));
    for (const Bytes& d : {bytes({}), bytes({9, 0, 2}), bytes({9, 0, 2, 2, 1, 2, 3}), bytes({1, 0, 2, 2, 5})}) CHECK(encodeScoreTrackHeader(decodeScoreTrackHeader(ByteSpan(d))) == d);

    const AudioTrackHeader a = decodeAudioTrackHeader(ByteSpan(bytes({0, 0, 0x91, 0x20, 2, 2})));
    CHECK(a.channels() == 2);
    CHECK(a.waveFormat() == 1);
    CHECK(a.rateCode() == 1);
    CHECK(a.baseBitCode() == 2);
    CHECK(encodeAudioTrackHeader(a) == bytes({0, 0, 0x91, 0x20, 2, 2}));
    const GraphicsTrackHeader g = decodeGraphicsTrackHeader(ByteSpan(bytes({0, 0, 0x23, 0, 0x18, 2, 0xAA, 0xBB})));
    CHECK(g.complete);
    CHECK(g.option == bytes({0xAA, 0xBB}));
    CHECK(encodeGraphicsTrackHeader(g) == bytes({0, 0, 0x23, 0, 0x18, 2, 0xAA, 0xBB}));
    CHECK(encodeGraphicsTrackHeader(decodeGraphicsTrackHeader(ByteSpan(bytes({0, 0, 9, 9, 9, 9})))) == bytes({0, 0, 9, 9, 9, 9}));
}

TEST_CASE("seek and phrase information") {
    // a stop point whose last byte is the comma (as in Stupidiss.mmf), a phrase, a short value of another tool
    const Bytes data = str("st:") + bytes({0, 0, 0, 0x14}) + str(",sp:") + bytes({0, 0, 0x41, 0x2C}) + str(",PA:") + bytes({0, 0, 0, 1, 0, 0, 0, 9}) + str(",PZ:x");
    Findings f;
    const SeekInfo s = decodeSeekInfo(ByteSpan(data), &f);
    REQUIRE(s.records.size() == 4);
    std::uint32_t a = 0, b = 0;
    REQUIRE(s.point("st", &a));
    CHECK(a == 0x14);
    REQUIRE(s.point("sp", &a));
    CHECK(a == 0x412C);
    REQUIRE(s.phrase("PA", &a, &b));
    CHECK(a == 1);
    CHECK(b == 9);
    CHECK(!s.records[3].terminated);
    CHECK(encodeSeekInfo(s) == data);
    SeekInfo t = s;
    t.setPoint("sp", 7);
    REQUIRE(decodeSeekInfo(ByteSpan(encodeSeekInfo(t))).point("sp", &a));
    CHECK(a == 7);
    const SeekInfo bad = decodeSeekInfo(ByteSpan(str("st;123")), &f);
    CHECK(f.has("smaf.seek_rest"));
    CHECK(encodeSeekInfo(bad) == str("st;123"));
}
