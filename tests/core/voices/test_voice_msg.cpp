// The voice-defining exclusive messages: hand-made messages for every documented field, the 7-bit packing, the
// setup walker, and the two round trips (voice to bytes to voice, bytes to voice to bytes).
#include "doctest.h"

#include "core/smaf/voice_msg.h"
#include "voice_test_util.h"

using namespace edifon::core;
using namespace edifon::core::smaf;
using voicetest::Bytes;
using voicetest::bytes;

namespace {

// F0 <length> <inner> F7, the length as a variable-length number.
Bytes mobile(const Bytes& inner) {
    Bytes out = {0xF0};
    const std::size_t len = inner.size() + 1;
    if (len >= 0x80) out.push_back((std::uint8_t)(0x80 | (len >> 7)));
    out.push_back((std::uint8_t)(len & 0x7F));
    out.insert(out.end(), inner.begin(), inner.end());
    out.push_back(0xF7);
    return out;
}

Bytes voiceMessage(int device, const Bytes& header, const Bytes& data) {
    Bytes inner = {0x43, 0x79, (std::uint8_t)device, 0x7F, 0x01};
    inner.insert(inner.end(), header.begin(), header.end());
    inner.insert(inner.end(), data.begin(), data.end());
    return mobile(inner);
}

Voice decodeOk(const Bytes& message) {
    Voice v;
    Findings f;
    const bool ok = decodeVoiceMessage(ByteSpan(message), &v, &f);
    CHECK(ok);
    CHECK(!f.hasErrors());
    return v;
}

// An MA-5 FM voice with 31 data bytes, all zero except one byte.
Voice ma5FmWith(std::size_t index, std::uint8_t value) {
    Bytes data(31, 0);
    data[index] = value;
    const Bytes m = voiceMessage(0x07, bytes({0x7C, 0x01, 0x05, 0x00, 0x00}), data);
    const Voice v = decodeOk(m);
    CHECK(encodeVoiceMessage(v) == m);
    return v;
}

Voice ma5WaveWith(std::size_t index, std::uint8_t value) {
    Bytes data(16, 0);
    data[index] = value;
    const Bytes m = voiceMessage(0x07, bytes({0x7C, 0x01, 0x05, 0x00, 0x01}), data);
    const Voice v = decodeOk(m);
    CHECK(v.kind == VoiceKind::Wave);
    CHECK(encodeVoiceMessage(v) == m);
    return v;
}

}  // namespace

TEST_CASE("7-bit packing: groups of seven with a prefix of their high bits") {
    // the example of voice-files.md 7: library record "GrandPno" and its MA-3 message
    const Bytes data = bytes({0x00, 0x79, 0x43, 0x02, 0x67, 0xFF, 0x9D, 0x00, 0x10, 0x40, 0x23, 0x33, 0xE2, 0x73, 0x00, 0x50,
                              0x00, 0x12, 0x41, 0xD3, 0x58, 0x01, 0x10, 0x00, 0x23, 0x63, 0xD4, 0x02, 0x01, 0x10, 0x00});
    const Bytes packed = bytes({0x03, 0x00, 0x79, 0x43, 0x02, 0x67, 0x7F, 0x1D, 0x02, 0x00, 0x10, 0x40, 0x23, 0x33, 0x62, 0x73,
                                0x02, 0x00, 0x50, 0x00, 0x12, 0x41, 0x53, 0x58, 0x02, 0x01, 0x10, 0x00, 0x23, 0x63, 0x54, 0x02,
                                0x00, 0x01, 0x10, 0x00});
    CHECK(pack7(ByteSpan(data)) == packed);
    Bytes back;
    CHECK(unpack7(ByteSpan(packed), &back));
    CHECK(back == data);
    CHECK(pack7(ByteSpan()).empty());
    CHECK(unpack7(ByteSpan(), &back));
    CHECK(back.empty());
    // not what pack7 writes
    CHECK(!unpack7(ByteSpan(bytes({0x00, 0x80})), &back));        // a data byte above 7F
    CHECK(!unpack7(ByteSpan(bytes({0x00, 1, 2, 3, 4, 5, 6, 7, 0x00})), &back));  // a prefix with nothing after it
    CHECK(!unpack7(ByteSpan(bytes({0x20, 0x01})), &back));        // a prefix bit for a missing byte
    voicetest::Rng rng{12345};
    for (int i = 0; i < 200; i++) {
        Bytes d(rng.below(100));
        for (std::uint8_t& b : d) b = (std::uint8_t)rng.next();
        Bytes u;
        CHECK(unpack7(ByteSpan(pack7(ByteSpan(d))), &u));
        CHECK(u == d);
    }
}

TEST_CASE("MA-5 FM voice: every field at its bits") {
    // header
    const Bytes m = voiceMessage(0x07, bytes({0x7D, 0x00, 0x02, 0x24, 0x00}), Bytes(17, 0));
    const Voice h = decodeOk(m);
    CHECK(h.chip == Chip::MA5);
    CHECK(h.kind == VoiceKind::Fm);
    CHECK(h.place.bankMsb == 0x7D);
    CHECK(h.place.program == 2);
    CHECK(h.place.key == 0x24);
    CHECK(h.isDrum());
    CHECK(h.fm.storedOperators == 2);
    CHECK(encodeVoiceMessage(h) == m);

    CHECK(ma5FmWith(0, 0x3C).fm.drumKey == 0x3C);
    Voice v = ma5FmWith(1, 0xF9);
    CHECK(v.fm.panpot == 31);
    CHECK(v.fm.bo == 1);
    CHECK(v.fm.reserved[1] == 0);
    CHECK(ma5FmWith(1, 0x04).fm.reserved[1] == 0x04);
    v = ma5FmWith(2, 0xC5);
    CHECK(v.fm.lfo == 3);
    CHECK(v.fm.alg == 5);
    CHECK(!v.fm.pe);
    CHECK(ma5FmWith(2, 0x20).fm.pe);
    CHECK(ma5FmWith(2, 0x10).fm.panLaw);
    CHECK(ma5FmWith(2, 0x08).fm.reserved[2] == 0x08);

    // operator 3 (index 2) starts at 3 + 14
    const std::size_t o = 3 + 14;
    v = ma5FmWith(o + 0, 0xA0);
    CHECK(v.fm.op[2].sr == 10);
    CHECK(ma5FmWith(o + 0, 0x08).fm.op[2].xof);
    CHECK(ma5FmWith(o + 0, 0x04).fm.op[2].reserved[0] == 0x04);
    CHECK(ma5FmWith(o + 0, 0x02).fm.op[2].sus);
    CHECK(ma5FmWith(o + 0, 0x01).fm.op[2].ksr);
    v = ma5FmWith(o + 1, 0x9C);
    CHECK(v.fm.op[2].rr == 9);
    CHECK(v.fm.op[2].dr == 12);
    v = ma5FmWith(o + 2, 0x7E);
    CHECK(v.fm.op[2].ar == 7);
    CHECK(v.fm.op[2].sl == 14);
    v = ma5FmWith(o + 3, 0xFE);
    CHECK(v.fm.op[2].tl == 63);
    CHECK(v.fm.op[2].ksl == 2);
    v = ma5FmWith(o + 4, 0x40);
    CHECK(v.fm.op[2].dam == 2);
    CHECK(ma5FmWith(o + 4, 0x10).fm.op[2].eam);
    CHECK(ma5FmWith(o + 4, 0x04).fm.op[2].dvb == 2);
    CHECK(ma5FmWith(o + 4, 0x01).fm.op[2].evb);
    CHECK(ma5FmWith(o + 4, 0x88).fm.op[2].reserved[4] == 0x88);
    v = ma5FmWith(o + 5, 0xD6);
    CHECK(v.fm.op[2].multi == 13);
    CHECK(v.fm.op[2].dt == 6);
    CHECK(ma5FmWith(o + 5, 0x08).fm.op[2].reserved[5] == 0x08);
    v = ma5FmWith(o + 6, 0xBD);
    CHECK(v.fm.op[2].ws == 23);
    CHECK(v.fm.op[2].fb == 5);
    // the other operators stay at zero
    CHECK(v.fm.op[0].ws == 0);
    CHECK(v.fm.op[3].ws == 0);
}

TEST_CASE("MA-5 wave voice: every field at its bits") {
    Voice v = ma5WaveWith(0, 0xBB);
    CHECK(v.wave.fs == 0xBB00);
    CHECK(ma5WaveWith(1, 0x80).wave.fs == 0x80);
    v = ma5WaveWith(2, 0xF9);
    CHECK(v.wave.panpot == 31);
    CHECK(v.wave.pe);
    CHECK(ma5WaveWith(2, 0x06).wave.reserved[2] == 0x06);
    v = ma5WaveWith(3, 0x83);
    CHECK(v.wave.lfo == 2);
    CHECK(v.wave.mode == 3);
    CHECK(ma5WaveWith(3, 0x04).wave.panLaw);
    CHECK(ma5WaveWith(3, 0x38).wave.reserved[3] == 0x38);
    v = ma5WaveWith(4, 0x5A);
    CHECK(v.wave.sr == 5);
    CHECK(v.wave.xof);
    CHECK(v.wave.sus);
    CHECK(ma5WaveWith(4, 0x05).wave.reserved[4] == 0x05);  // bit 2 ignored, bit 0 assumed KSR
    v = ma5WaveWith(5, 0x3E);
    CHECK(v.wave.rr == 3);
    CHECK(v.wave.dr == 14);
    v = ma5WaveWith(6, 0xF1);
    CHECK(v.wave.ar == 15);
    CHECK(v.wave.sl == 1);
    v = ma5WaveWith(7, 0x07);
    CHECK(v.wave.tl == 1);
    CHECK(v.wave.reserved[7] == 3);
    v = ma5WaveWith(8, 0x77);
    CHECK(v.wave.dam == 3);
    CHECK(v.wave.eam);
    CHECK(v.wave.dvb == 3);
    CHECK(v.wave.evb);
    CHECK(ma5WaveWith(8, 0x88).wave.reserved[8] == 0x88);
    CHECK(ma5WaveWith(9, 0x12).wave.address == 0x1200);
    CHECK(ma5WaveWith(10, 0x34).wave.address == 0x34);
    CHECK(ma5WaveWith(11, 0x01).wave.loop == 0x100);
    CHECK(ma5WaveWith(12, 0x02).wave.loop == 2);
    CHECK(ma5WaveWith(13, 0x03).wave.end == 0x300);
    CHECK(ma5WaveWith(14, 0x04).wave.end == 4);
    v = ma5WaveWith(15, 0x86);
    CHECK(v.wave.rom);
    CHECK(v.wave.waveId == 6);
    v = ma5WaveWith(15, 0x45);
    CHECK(!v.wave.rom);
    CHECK(v.wave.waveId == 0x45);
}

TEST_CASE("MA-5 AL voices keep the AL block and decode the voice after it") {
    Bytes al(27);
    for (std::size_t i = 0; i < al.size(); i++) al[i] = (std::uint8_t)(i * 3 + 1);
    Bytes fm(17, 0);
    fm[2] = 0x01;  // ALG 1
    fm[3 + 3] = 0x40;  // operator 1 TL 16
    Bytes data = al;
    data.insert(data.end(), fm.begin(), fm.end());
    const Bytes m = voiceMessage(0x07, bytes({0x7C, 0x02, 0x10, 0x00, 0x02}), data);
    Voice v = decodeOk(m);
    CHECK(v.kind == VoiceKind::AlFm);
    const Bytes encoded = encodeVoiceData(v);
    CHECK(Bytes(encoded.begin(), encoded.begin() + 27) == al);
    CHECK(v.fm.alg == 1);
    CHECK(v.fm.op[0].tl == 16);
    CHECK(encodeVoiceMessage(v) == m);
    CHECK(voiceParam(v, VoiceParam::FilterResonance) == (al[1] & 0x1F));

    Bytes wave(16, 0);
    wave[0] = 0x0F;
    wave[1] = 0xA0;
    data = al;
    data.insert(data.end(), wave.begin(), wave.end());
    const Bytes m2 = voiceMessage(0x07, bytes({0x7C, 0x02, 0x11, 0x00, 0x03}), data);
    v = decodeOk(m2);
    CHECK(v.kind == VoiceKind::AlWave);
    CHECK(v.wave.fs == 4000);
    CHECK(encodeVoiceMessage(v) == m2);
}

TEST_CASE("MA-3 voices are 7-bit packed; 2-operator algorithms may carry four operators") {
    // the BusinessBounce.mmf message of voice-files.md 7
    const Bytes m = bytes({0xF0, 0x2F, 0x43, 0x79, 0x06, 0x7F, 0x01, 0x7C, 0x02, 0x65, 0x00, 0x00, 0x03, 0x00, 0x79, 0x43, 0x02, 0x67,
                           0x7F, 0x1D, 0x02, 0x00, 0x10, 0x40, 0x23, 0x33, 0x62, 0x73, 0x02, 0x00, 0x50, 0x00, 0x12, 0x41, 0x53, 0x58,
                           0x02, 0x01, 0x10, 0x00, 0x23, 0x63, 0x54, 0x02, 0x00, 0x01, 0x10, 0x00, 0xF7});
    const Voice v = decodeOk(m);
    CHECK(v.chip == Chip::MA3);
    CHECK(v.place.bankLsb == 2);
    CHECK(v.place.program == 0x65);
    CHECK(v.fm.storedOperators == 4);
    CHECK(v.fm.alg == 3);  // 0x43 & 7
    CHECK(v.fm.panpot == 15);
    CHECK(v.fm.bo == 1);
    CHECK(v.fm.op[0].tl == 0x9D >> 2);  // operator 1: 02 67 FF 9D 00 10 40
    CHECK(v.fm.op[0].ksl == 1);
    CHECK(v.fm.op[0].ar == 15);
    CHECK(v.fm.op[0].ws == 8);
    CHECK(v.fm.op[0].fb == 0);
    CHECK(encodeVoiceMessage(v) == m);

    // a 2-op voice with four operators stored keeps them
    Bytes data(31, 0x11);
    data[2] = 0x40;  // ALG 0
    Bytes inner = {0x43, 0x79, 0x06, 0x7F, 0x01, 0x7C, 0x01, 0x00, 0x00, 0x00};
    const Bytes packed = pack7(ByteSpan(data));
    inner.insert(inner.end(), packed.begin(), packed.end());
    const Bytes m2 = mobile(inner);
    const Voice two = decodeOk(m2);
    CHECK(operatorCount(two) == 2);
    CHECK(two.fm.storedOperators == 4);
    CHECK(encodeVoiceMessage(two) == m2);
}

TEST_CASE("MA-2 voice: every field at its bits") {
    // BodyandBody.mmf, a drum voice
    const Bytes m = bytes({0xFF, 0xF0, 0x12, 0x43, 0x03, 0x00, 0x82, 0x1E, 0x38, 0x01, 0xE0, 0x16, 0xF0, 0x00, 0xA7, 0xF1, 0x2F, 0x90,
                           0x00, 0x06, 0xF7});
    const Voice v = decodeOk(m);
    CHECK(v.chip == Chip::MA2);
    CHECK(v.slot == 0);
    CHECK(v.place.bankMsb == 0x82);
    CHECK(v.place.program == 0x1E);
    CHECK(v.isDrum());
    CHECK(v.fm.lfo == 0);
    CHECK(v.fm.op[0].fb == 7);
    CHECK(v.fm.alg == 0);
    CHECK(v.fm.bo == 1);
    CHECK(v.fm.storedOperators == 2);
    const FmOperator& a = v.fm.op[0];
    CHECK(a.multi == 14);
    CHECK(!a.evb);
    CHECK(!a.egt);
    CHECK(!a.sus);
    CHECK(!a.ksr);
    CHECK(a.rr == 1);
    CHECK(a.dr == 6);
    CHECK(a.ar == 15);
    CHECK(a.sl == 0);
    CHECK(a.tl == 0);
    CHECK(a.ksl == 0);
    CHECK(a.dvb == 2);
    CHECK(a.dam == 2);
    CHECK(!a.eam);
    CHECK(a.ws == 7);
    const FmOperator& b = v.fm.op[1];  // F1 2F 90 00 06
    CHECK(b.multi == 15);
    CHECK(b.ksr);
    CHECK(b.rr == 2);
    CHECK(b.dr == 15);
    CHECK(b.ar == 9);
    CHECK(b.ws == 6);
    CHECK(encodeVoiceMessage(v) == m);

    // each bit of operator byte 0 and 4 alone
    for (int bit = 0; bit < 8; bit++) {
        Bytes x = m;
        x[10] = (std::uint8_t)(1 << bit);
        x[14] = (std::uint8_t)(1 << bit);
        const Voice y = decodeOk(x);
        CHECK(encodeVoiceMessage(y) == x);
    }
    Voice e = decodeOk(m);
    e.fm.op[0].egt = true;
    e.fm.op[0].evb = true;
    e.fm.op[0].eam = true;
    const Bytes em = encodeVoiceMessage(e);
    CHECK(em[10] == (0xE0 | 0x08 | 0x04));
    CHECK(em[14] == (0xA7 | 0x08));

    // a 4-operator voice (length 1C)
    Bytes m4 = {0xFF, 0xF0, 0x1C, 0x43, 0x03, 0x05, 0x01, 0x02, 0x45, 0x01};
    for (int i = 0; i < 20; i++) m4.push_back((std::uint8_t)(0x10 + i));
    m4.push_back(0xF7);
    const Voice f = decodeOk(m4);
    CHECK(f.slot == 5);
    CHECK(f.fm.alg == 5);
    CHECK(f.fm.storedOperators == 4);
    CHECK(f.fm.op[3].multi == 1);  // operator 4 starts with 1F
    CHECK(encodeVoiceMessage(f) == m4);
}

TEST_CASE("MA-1 voice: bit-packed operators") {
    // MA-3 middleware test audio etc/keycon/01.mmf
    const Bytes m = bytes({0xFF, 0xF0, 0x13, 0x43, 0x02, 0x00, 0x00, 0x00, 0xF1, 0x49, 0xBF, 0xC5, 0x5C, 0x5A, 0x26, 0x88, 0x00, 0x00,
                           0x22, 0x22, 0x44, 0xF7});
    const Voice v = decodeOk(m);
    CHECK(v.chip == Chip::MA1);
    CHECK(v.fm.bo == 1);
    CHECK(v.fm.reserved[0] == 0xF0);
    const FmOperator& a = v.fm.op[0];  // 49 BF C5 5C
    CHECK(a.multi == 2);
    CHECK(!a.evb);
    CHECK(a.egt);
    CHECK(!a.sus);
    CHECK(a.rr == 6);
    CHECK(a.dr == 15);
    CHECK(a.ar == 15);
    CHECK(a.sl == 1);
    CHECK(a.tl == 21);
    CHECK(a.ws == 1);
    CHECK(a.fb == 4);
    CHECK(v.extra == bytes({0x00, 0x22, 0x22, 0x44}));
    CHECK(encodeVoiceMessage(v) == m);
    // the 8-byte 43 02 80 xx message is not a voice
    Voice no;
    Findings f;
    CHECK(!decodeVoiceMessage(ByteSpan(bytes({0xFF, 0xF0, 0x05, 0x43, 0x02, 0x80, 0x2E, 0xF7})), &no, &f));
    CHECK(f.has("voice.msg.not_voice"));
}

namespace {

Bytes ma7Message(const Bytes& header6, const Bytes& data) {
    Bytes inner = {0x43, 0x79, 0x08, 0x7F, 0x21};
    inner.insert(inner.end(), header6.begin(), header6.end());
    inner.insert(inner.end(), data.begin(), data.end());
    return mobile(inner);
}

// An MA-7 voice message whose data is all zero except one byte; decoded, checked to encode back the same.
Voice ma7With(int type, std::size_t size, std::size_t index, std::uint8_t value) {
    Bytes data(size, 0);
    data[index] = value;
    const Bytes m = ma7Message(bytes({0x7C, 0x01, 0x05, 0x00, 0x7F, type}), data);
    const Voice v = decodeOk(m);
    CHECK(v.chip == Chip::MA7);
    CHECK(v.kind != VoiceKind::Raw);
    CHECK(encodeVoiceMessage(v) == m);
    return v;
}

}  // namespace

TEST_CASE("MA-7 voices: header, zones and types") {
    Bytes data(33, 0);
    const Bytes m = ma7Message(bytes({0x7C, 0x00, 0x05, 0xB5, 0x39, 0x03}), data);
    const Voice v = decodeOk(m);
    CHECK(v.chip == Chip::MA7);
    CHECK(v.kind == VoiceKind::Wave);
    CHECK(v.hasFilter);
    CHECK(!v.hasPitchEg);
    CHECK(v.place.key == 0xB5);  // bit 7: a zone of a multi-bank voice, starting at key 0x35
    CHECK(v.zoneHigh == 0x39);
    CHECK(encodeVoiceMessage(v) == m);
    // types and sizes no file has stay as bytes
    for (int type : {4, 5, 6, 8}) {
        Findings f;
        Voice r;
        const Bytes odd = ma7Message(bytes({0x7C, 0x00, 0x05, 0x00, 0x7F, type}), Bytes(26, 0x11));
        REQUIRE(decodeVoiceMessage(ByteSpan(odd), &r, &f));
        CHECK(r.kind == VoiceKind::Raw);
        CHECK(r.rawType == type);
        CHECK(f.has("voice.msg.layout_unknown"));
        CHECK(encodeVoiceMessage(r) == odd);
    }
    Voice r;
    REQUIRE(decodeVoiceMessage(ByteSpan(ma7Message(bytes({0x7C, 0x00, 0x05, 0x00, 0x7F, 0x00}), Bytes(30, 0))), &r));
    CHECK(r.kind == VoiceKind::Raw);  // FM of 30 bytes: no operator count fits
}

TEST_CASE("MA-7 FM voice: every field at its bits") {
    // common bytes
    CHECK(ma7With(0, 23, 0, 0x30).fm.drumKey == 0x30);
    Voice v = ma7With(0, 23, 1, 0x7A);
    CHECK(v.fm.panpot == 15);
    CHECK(v.fm.bo == 2);
    v = ma7With(2, 39, 2, 0xBD);
    CHECK(v.fm.lfo == 2);
    CHECK(v.fm.pe);
    CHECK(v.fm.panLaw);
    CHECK(v.fm.filterOn);
    CHECK(v.fm.alg == 5);
    // operator 2 (index 1) starts at 3 + 10
    const std::size_t o = 13;
    v = ma7With(0, 23, o + 0, 0xAF);
    CHECK(v.fm.op[1].sr == 20);  // high four bits 1010, low bit 0
    CHECK(v.fm.op[1].xof);
    CHECK(v.fm.op[1].fix.on);
    CHECK(v.fm.op[1].sus);
    CHECK(v.fm.op[1].ksr);
    v = ma7With(0, 23, o + 1, 0x5C);
    CHECK(v.fm.op[1].rr == 10);
    CHECK(v.fm.op[1].dr == 24);
    v = ma7With(0, 23, o + 2, 0xE3);
    CHECK(v.fm.op[1].ar == 28);
    CHECK(v.fm.op[1].sl == 3);
    v = ma7With(0, 23, o + 3, 0xF6);
    CHECK(v.fm.op[1].tl == 61);
    CHECK(v.fm.op[1].ksl == 2);
    v = ma7With(0, 23, o + 4, 0xFF);
    CHECK(v.fm.op[1].dam == 3);
    CHECK(v.fm.op[1].eam);
    CHECK(v.fm.op[1].dvb == 3);
    CHECK(v.fm.op[1].evb);
    CHECK(v.fm.op[1].reserved[4] == 0x88);
    // byte 5: the lowest bit of each rate
    v = ma7With(0, 23, o + 5, 0x08);
    CHECK(v.fm.op[1].ar == 1);
    v = ma7With(0, 23, o + 5, 0x04);
    CHECK(v.fm.op[1].dr == 1);
    v = ma7With(0, 23, o + 5, 0x02);
    CHECK(v.fm.op[1].sr == 1);
    v = ma7With(0, 23, o + 5, 0x01);
    CHECK(v.fm.op[1].rr == 1);
    CHECK(ma7With(0, 23, o + 5, 0xF0).fm.op[1].reserved[5] == 0xF0);
    v = ma7With(0, 23, o + 6, 0x9B);
    CHECK(v.fm.op[1].ws == 19);
    CHECK(v.fm.op[1].fb == 3);
    // the fixed frequency: block in byte 7 bits 4-2, a 10-bit number over bytes 7 and 8
    v = ma7With(0, 23, o + 7, 0x0E);
    CHECK(v.fm.op[1].fix.block == 3);
    CHECK(v.fm.op[1].fix.fnum == 0x200);
    CHECK(ma7With(0, 23, o + 8, 0xCA).fm.op[1].fix.fnum == 0xCA);
    CHECK(ma7With(0, 23, o + 7, 0xE0).fm.op[1].reserved[7] == 0xE0);
    v = ma7With(0, 23, o + 9, 0x7D);
    CHECK(v.fm.op[1].multi == 7);
    CHECK(v.fm.op[1].dt == 13);
    // four operators and the filter block after them
    v = ma7With(2, 59, 43, 0x1F);
    CHECK(v.fm.storedOperators == 4);
    CHECK(v.hasFilter);
    CHECK(v.filter.resonance == 31);
}

TEST_CASE("MA-7 filter block and pitch envelope: every field at its bits") {
    // the filter block of a wave voice starts at data byte 16
    Voice v = ma7With(3, 33, 16, 0xEA);
    CHECK(v.filter.resonance == 10);
    CHECK(v.filter.reserved[0] == 0xE0);
    v = ma7With(3, 33, 17, 0xBD);
    CHECK(v.filter.lfoDepth == 5);
    CHECK(v.filter.lfoMode);
    CHECK(v.filter.lfoReset);
    CHECK(v.filter.lfoFreq == 5);
    v = ma7With(3, 33, 18, 0x1F);
    CHECK(v.filter.fc[0] == 0x1F00);
    CHECK(ma7With(3, 33, 19, 0xF8).filter.fc[0] == 0xF8);
    CHECK(ma7With(3, 33, 26, 0x12).filter.fc[4] == 0x1200);
    CHECK(ma7With(3, 33, 26, 0xE0).filter.reserved[10] == 0xE0);
    v = ma7With(3, 33, 28, 0x9E);
    CHECK(v.filter.xof);
    CHECK(v.filter.attackRate == 30);
    v = ma7With(3, 33, 29, 0x81);
    CHECK(v.filter.sus);
    CHECK(v.filter.decayRate == 1);
    v = ma7With(3, 33, 30, 0x85);
    CHECK(v.filter.keyFollow);
    CHECK(v.filter.sustainRate == 5);
    v = ma7With(3, 33, 31, 0xE7);
    CHECK(v.filter.keyFollow2);
    CHECK(v.filter.releaseRate == 7);
    CHECK(v.filter.reserved[15] == 0x60);
    // the pitch envelope of type 07 at byte 32, the wave byte last
    v = ma7With(7, 42, 32, 0x8C);
    CHECK(v.hasPitchEg);
    CHECK(v.pitchEg.xof);
    CHECK(v.pitchEg.par == 12);
    v = ma7With(7, 42, 33, 0x92);
    CHECK(v.pitchEg.sus);
    CHECK(v.pitchEg.pdr == 18);
    CHECK(ma7With(7, 42, 34, 0x14).pitchEg.psr == 20);
    CHECK(ma7With(7, 42, 35, 0x0C).pitchEg.prr == 12);
    CHECK(ma7With(7, 42, 36, 0xC4).pitchEg.level[0] == 0xC4);
    CHECK(ma7With(7, 42, 40, 0x88).pitchEg.level[4] == 0x88);
    v = ma7With(7, 42, 41, 0x95);
    CHECK(v.wave.rom);
    CHECK(v.wave.waveId == 0x15);
}

TEST_CASE("MA-7 wave voice: every field at its bits") {
    Voice v = ma7With(1, 17, 0, 0x5D);
    CHECK(v.wave.fs == 0x5D00);
    v = ma7With(1, 17, 2, 0xF5);
    CHECK(v.wave.panpot == 30);
    CHECK(v.wave.reserved[2] == 0x05);
    v = ma7With(1, 17, 3, 0x7F);
    CHECK(v.wave.lfo == 1);
    CHECK(v.wave.filterOn);
    CHECK(v.wave.mode == 3);
    CHECK(v.wave.reserved[3] == 0x34);
    v = ma7With(1, 17, 4, 0x9F);
    CHECK(v.wave.sr == 18);
    CHECK(v.wave.xof);
    CHECK(v.wave.pitchEgOn);
    CHECK(v.wave.sus);
    CHECK(v.wave.ksr);
    CHECK(ma7With(1, 17, 7, 0x0E).wave.ksl == 2);
    CHECK(ma7With(1, 17, 7, 0x0E).wave.tl == 3);
    v = ma7With(1, 17, 9, 0xFF);
    CHECK(v.wave.ar == 1);
    CHECK(v.wave.dr == 1);
    CHECK(v.wave.sr == 1);
    CHECK(v.wave.rr == 1);
    CHECK(v.wave.reserved[9] == 0xF0);
    CHECK(ma7With(1, 17, 12, 0x0F).wave.loop == 0x0F00);
    CHECK(ma7With(1, 17, 15, 0x33).wave.end == 0x33);
    v = ma7With(1, 17, 16, 0x1C);
    CHECK(!v.wave.rom);
    CHECK(v.wave.waveId == 0x1C);
}

TEST_CASE("MA-5 AL block: every field at its bits") {
    auto alWith = [](std::size_t index, std::uint8_t value) {
        Bytes data(27 + 17, 0);
        data[index] = value;
        const Bytes m = voiceMessage(0x07, bytes({0x7C, 0x01, 0x05, 0x00, 0x02}), data);
        const Voice v = decodeOk(m);
        CHECK(v.kind == VoiceKind::AlFm);
        CHECK(encodeVoiceMessage(v) == m);
        return v;
    };
    Voice v = alWith(0, 0x1A);
    CHECK(v.al.source == 3);
    CHECK(v.al.noise);
    CHECK(alWith(0, 0xE5).al.reserved[0] == 0xE5);
    CHECK(alWith(1, 0xF4).al.filter.resonance == 20);
    CHECK(alWith(2, 0x7F).al.filter.fc[0] == 0x3F << 7);  // 6 high bits, then 7 low ones
    CHECK(alWith(3, 0xFF).al.filter.fc[0] == 0x7F);
    CHECK(alWith(10, 0x02).al.filter.fc[4] == 0x100);
    CHECK(alWith(12, 0xFF).al.filter.attackRate == 31);
    CHECK(alWith(15, 0x0C).al.filter.releaseRate == 12);
    v = alWith(16, 0x5D);
    CHECK(v.al.filter.lfoDepth == 5);
    CHECK(v.al.filter.lfoMode);
    CHECK(v.al.filter.lfoFreq == 5);
    v = alWith(19, 0x5D);  // operator 2's fixed frequency
    CHECK(v.al.fix[1].on);
    CHECK(v.al.fix[1].block == 3);
    CHECK(v.al.fix[1].fnum == 5 << 7);
    CHECK(alWith(20, 0x4A).al.fix[1].fnum == 0x4A);
    CHECK(alWith(25, 0x40).al.filter.lfoReset);
    CHECK(alWith(25, 0xBF).al.reserved[25] == 0xBF);
    CHECK(alWith(26, 0x01).al.filter.keyFollow);
    // the library's most frequent block
    const Bytes lib = bytes({0x10, 0x14, 0x28, 0x5C, 0x3F, 0x78, 0x30, 0x6F, 0x39, 0x6A, 0x02, 0x38, 0x1F, 0x1D,
                             0x1B, 0x1C, 0x50, 0x1D, 0x4A, 0x1D, 0x4A, 0x1D, 0x4A, 0x1D, 0x4A, 0x00, 0x00});
    Bytes data = lib;
    data.resize(27 + 17, 0);
    const Voice l = decodeOk(voiceMessage(0x07, bytes({0x7C, 0x01, 0x05, 0x00, 0x02}), data));
    const Voice fresh = makeVoice(Chip::MA5, VoiceKind::AlFm);
    const Bytes encoded = encodeVoiceData(fresh);
    CHECK(Bytes(encoded.begin(), encoded.begin() + 27) == lib);  // makeVoice's AL block is that block
    CHECK(l.al.fix[0].fnum == 714);
    CHECK(l.al.filter.fc[0] == 5212);
}

TEST_CASE("voices of unknown layout are kept as bytes") {
    Findings f;
    Voice v;
    const Bytes m = voiceMessage(0x07, bytes({0x7C, 0x01, 0x00, 0x00, 0x00}), Bytes(20, 0x33));  // FM with 20 bytes
    CHECK(decodeVoiceMessage(ByteSpan(m), &v, &f));
    CHECK(f.has("voice.msg.layout_unknown"));
    CHECK(v.kind == VoiceKind::Raw);
    CHECK(encodeVoiceMessage(v) == m);
    // a raw voice from a library file (unpacked) is packed for an MA-3 message, and unpacked again for a library
    Bytes libData(20, 0x11);
    libData[5] = 0x9D;
    Voice lib;
    lib.place.bankMsb = 0x7C;
    decodeVoiceData(Chip::MA3, 0, ByteSpan(libData), &lib);
    CHECK(lib.kind == VoiceKind::Raw);
    CHECK(!lib.rawPacked);
    const Bytes lm = encodeVoiceMessage(lib);
    for (std::size_t i = 10; i + 1 < lm.size(); i++) CHECK(lm[i] < 0x80);
    Voice fromMsg;
    CHECK(decodeVoiceMessage(ByteSpan(lm), &fromMsg));
    CHECK(fromMsg.kind == VoiceKind::Raw);
    CHECK(fromMsg.rawPacked);
    CHECK(encodeVoiceData(fromMsg) == libData);
    // MA-3 data that is not valid packing
    Bytes inner = {0x43, 0x79, 0x06, 0x7F, 0x01, 0x7C, 0x01, 0x00, 0x00, 0x00, 0x01, 0x02, 0x03};
    const Bytes m3 = mobile(inner);
    Findings f3;
    CHECK(decodeVoiceMessage(ByteSpan(m3), &v, &f3));
    CHECK(f3.has("voice.msg.bad_packing"));
    CHECK(encodeVoiceMessage(v) == m3);
}

TEST_CASE("wave and user waveform messages") {
    Bytes samples(300);
    for (std::size_t i = 0; i < samples.size(); i++) samples[i] = (std::uint8_t)(i * 37);
    WaveMessage w;
    w.chip = Chip::MA3;
    w.id = 4;
    w.flags = 3;
    w.samples = samples;
    const Bytes m = encodeWaveMessage(w);
    CHECK(m[0] == 0xF0);  // then a two-byte length
    CHECK(m[3] == 0x43);
    CHECK(m[4] == 0x79);
    CHECK(m[5] == 0x06);
    CHECK(m[7] == 0x03);
    CHECK(m[8] == 4);
    CHECK(m[9] == 3);
    for (std::size_t i = 10; i + 1 < m.size(); i++) CHECK(m[i] < 0x80);  // packed
    WaveMessage back;
    CHECK(decodeWaveMessage(ByteSpan(m), &back));
    CHECK(back == w);
    w.chip = Chip::MA5;
    const Bytes m5 = encodeWaveMessage(w);
    CHECK(m5.size() == 3 + 7 + samples.size() + 1);
    CHECK(decodeWaveMessage(ByteSpan(m5), &back));
    CHECK(back == w);
    w.chip = Chip::MA7;
    CHECK(decodeWaveMessage(ByteSpan(encodeWaveMessage(w)), &back));
    CHECK(back == w);

    UserWaveformMessage u;
    u.ws = 23;
    u.data.assign(2048, 0x81);
    const Bytes um = encodeUserWaveformMessage(u);
    CHECK(um.size() == 1 + 2 + 5 + 1 + 2341 + 1);  // data length 2342 as in the corpus
    UserWaveformMessage ub;
    CHECK(decodeUserWaveformMessage(ByteSpan(um), &ub));
    CHECK(ub == u);
}

TEST_CASE("setup walker: kinds and byte ranges") {
    Voice fm = makeVoice(Chip::MA5, VoiceKind::Fm, 4);
    WaveMessage w;
    w.chip = Chip::MA5;
    w.samples.assign(200, 1);
    Bytes block;
    const Bytes parts[] = {
        encodeVoiceMessage(fm),
        encodeWaveMessage(w),
        mobile(bytes({0x43, 0x79, 0x07, 0x7F, 0x07, 0x02})),
        mobile(bytes({0x43, 0x79, 0x07, 0x7F, 0x0D, 0x03})),
        mobile(bytes({0x43, 0x79, 0x06, 0x7F, 0x7F})),
        mobile(bytes({0x41, 0x10, 0x42})),
    };
    for (const Bytes& p : parts) block.insert(block.end(), p.begin(), p.end());
    block.push_back(0x00);  // trailing garbage
    block.push_back(0x12);
    Findings f;
    const std::vector<SetupMessage> msgs = splitSetup(ByteSpan(block), SetupFormat::MobileStandard, &f);
    REQUIRE(msgs.size() == 7);
    CHECK(msgs[0].kind == SetupKind::Voice);
    CHECK(msgs[0].chip == Chip::MA5);
    CHECK(msgs[1].kind == SetupKind::Wave);
    CHECK(msgs[2].kind == SetupKind::StreamReserve);
    CHECK(msgs[3].kind == SetupKind::AlChannel);
    CHECK(msgs[4].kind == SetupKind::Unknown);
    CHECK(msgs[4].yamaha);
    CHECK(msgs[4].number == 0x7F);
    CHECK(msgs[5].kind == SetupKind::Unknown);
    CHECK(!msgs[5].yamaha);
    CHECK(msgs[6].kind == SetupKind::Unframed);
    CHECK(msgs[6].size == 2);
    CHECK(f.has("setup.unframed"));
    std::size_t at = 0;
    for (std::size_t i = 0; i < msgs.size(); i++) {
        CHECK(msgs[i].offset == at);
        if (i < 6) CHECK(msgs[i].size == parts[i].size());
        at += msgs[i].size;
    }
    CHECK(at == block.size());

    // a voice message without F7, or with a padded length, is framed but not classified
    Bytes odd = encodeVoiceMessage(fm);
    odd.back() = 0x00;
    const Bytes padded = bytes({0xF0, 0x80, 0x06, 0x43, 0x79, 0x07, 0x7F, 0x07, 0xF7});
    odd.insert(odd.end(), padded.begin(), padded.end());
    const std::vector<SetupMessage> om = splitSetup(ByteSpan(odd), SetupFormat::MobileStandard);
    REQUIRE(om.size() == 2);
    CHECK(om[0].kind == SetupKind::Unknown);
    CHECK(om[0].yamaha);
    CHECK(om[1].kind == SetupKind::Unknown);
    CHECK(om[1].size == padded.size());

    // HandyPhone
    Voice m2 = makeVoice(Chip::MA2, VoiceKind::Fm, 4);
    Bytes hb = encodeVoiceMessage(m2);
    const Bytes other = bytes({0xFF, 0xF0, 0x05, 0x43, 0x02, 0x80, 0x2E, 0xF7});
    hb.insert(hb.end(), other.begin(), other.end());
    hb.insert(hb.end(), {0xFF, 0xF0, 0x40, 0x43});  // runs past the end
    Findings hf;
    const std::vector<SetupMessage> hm = splitSetup(ByteSpan(hb), SetupFormat::HandyPhone, &hf);
    REQUIRE(hm.size() == 3);
    CHECK(hm[0].kind == SetupKind::Voice);
    CHECK(hm[0].chip == Chip::MA2);
    CHECK(hm[1].kind == SetupKind::Unknown);
    CHECK(hm[1].chip == Chip::MA1);
    CHECK(hm[2].kind == SetupKind::Unframed);
    CHECK(hf.has("setup.truncated"));
}

TEST_CASE("round trip: every legal voice encodes and decodes to itself") {
    voicetest::Rng rng{0xBEEF};
    struct Case {
        Chip chip;
        VoiceKind kind;
    };
    const Case cases[] = {{Chip::MA1, VoiceKind::Fm},   {Chip::MA2, VoiceKind::Fm},     {Chip::MA3, VoiceKind::Fm},
                          {Chip::MA3, VoiceKind::Wave}, {Chip::MA5, VoiceKind::Fm},     {Chip::MA5, VoiceKind::Wave},
                          {Chip::MA5, VoiceKind::AlFm}, {Chip::MA5, VoiceKind::AlWave}, {Chip::MA7, VoiceKind::Raw},
                          {Chip::MA7, VoiceKind::Fm},   {Chip::MA7, VoiceKind::Wave}};
    for (const Case& c : cases) {
        for (int i = 0; i < 300; i++) {
            Voice v = makeVoice(c.chip, c.kind, (i & 1) ? 4 : 2);
            for (const VoiceParamInfo& p : voiceParams(c.chip, c.kind))
                for (int k = 0; k < (p.group == ParamGroup::Operator ? 4 : 1); k++) setVoiceParam(&v, p.id, rng.range(p.minimum, p.maximum), k);
            if (c.kind == VoiceKind::Raw) {
                v.extra.resize(1 + rng.below(60));
                for (std::uint8_t& b : v.extra) b = (std::uint8_t)rng.next();
                v.rawType = (std::uint8_t)(0x10 | rng.below(0xF0));  // a type with no known layout
            }
            REQUIRE(clampVoice(&v, c.chip));
            const Bytes m = encodeVoiceMessage(v);
            REQUIRE(!m.empty());
            Voice back;
            Findings f;
            REQUIRE(decodeVoiceMessage(ByteSpan(m), &back, &f));
            back.name = v.name;
            if (c.chip == Chip::MA2) back.fm.drumKey = v.fm.drumKey;  // the notes of a file play it, no message holds it
            const int chipNumber = (int)c.chip, kindNumber = (int)c.kind;
            CAPTURE(chipNumber);
            CAPTURE(kindNumber);
            CHECK(back == v);
            CHECK(encodeVoiceMessage(back) == m);
        }
    }
}

TEST_CASE("round trip: any bytes of a known layout decode and encode back the same") {
    voicetest::Rng rng{0x5EED};
    auto random = [&](std::size_t n) {
        Bytes b(n);
        for (std::uint8_t& x : b) x = (std::uint8_t)rng.next();
        return b;
    };
    for (int i = 0; i < 500; i++) {
        // MA-5: FM 17/31, wave 16, AL 44/58/43
        const struct {
            std::uint8_t type;
            std::size_t size;
        } layouts[] = {{0, 17}, {0, 31}, {1, 16}, {2, 44}, {2, 58}, {3, 43}};
        for (const auto& l : layouts) {
            Bytes header = random(4);
            header.push_back(l.type);
            const Bytes m = voiceMessage(0x07, header, random(l.size));
            Voice v;
            REQUIRE(decodeVoiceMessage(ByteSpan(m), &v));
            CHECK(v.kind != VoiceKind::Raw);
            CHECK(encodeVoiceMessage(v) == m);
        }
        // MA-3: packed FM and wave data
        for (const auto& l : layouts) {
            if (l.type > 1) continue;
            Bytes inner = {0x43, 0x79, 0x06, 0x7F, 0x01};
            for (int k = 0; k < 4; k++) inner.push_back((std::uint8_t)(rng.next() & 0x7F));
            inner.push_back(l.type);
            const Bytes packed = pack7(ByteSpan(random(l.size)));
            inner.insert(inner.end(), packed.begin(), packed.end());
            const Bytes m = mobile(inner);
            Voice v;
            REQUIRE(decodeVoiceMessage(ByteSpan(m), &v));
            CHECK(v.kind != VoiceKind::Raw);
            CHECK(encodeVoiceMessage(v) == m);
        }
        // MA-7: FM of 2 and 4 operators with and without the filter, waves of types 01, 03, 07
        const struct {
            std::uint8_t type;
            std::size_t size;
        } layouts7[] = {{0, 23}, {0, 43}, {2, 39}, {2, 59}, {1, 17}, {3, 33}, {7, 42}};
        for (const auto& l : layouts7) {
            Bytes header = random(5);
            header.push_back(l.type);
            const Bytes m = ma7Message(header, random(l.size));
            Voice v;
            REQUIRE(decodeVoiceMessage(ByteSpan(m), &v));
            CHECK(v.kind != VoiceKind::Raw);
            CHECK(encodeVoiceMessage(v) == m);
        }
        // MA-2 with 2 and 4 operators, MA-1
        for (int ops : {2, 4}) {
            Bytes m = {0xFF, 0xF0, (std::uint8_t)(ops == 2 ? 0x12 : 0x1C), 0x43, 0x03, (std::uint8_t)rng.below(16)};
            const Bytes body = random(2 + 2 + 5 * (std::size_t)ops);
            m.insert(m.end(), body.begin(), body.end());
            m.push_back(0xF7);
            Voice v;
            REQUIRE(decodeVoiceMessage(ByteSpan(m), &v));
            CHECK(encodeVoiceMessage(v) == m);
        }
        Bytes m1 = {0xFF, 0xF0, 0x13, 0x43, 0x02, (std::uint8_t)rng.below(8)};
        const Bytes body = random(2 + 1 + 8 + 4);
        m1.insert(m1.end(), body.begin(), body.end());
        m1.push_back(0xF7);
        Voice v1;
        REQUIRE(decodeVoiceMessage(ByteSpan(m1), &v1));
        CHECK(encodeVoiceMessage(v1) == m1);
    }
}

TEST_CASE("damaged messages never crash") {
    voicetest::Rng rng{77};
    std::vector<Bytes> bases;
    bases.push_back(encodeVoiceMessage(makeVoice(Chip::MA5, VoiceKind::AlFm, 4)));
    bases.push_back(encodeVoiceMessage(makeVoice(Chip::MA3, VoiceKind::Wave)));
    bases.push_back(encodeVoiceMessage(makeVoice(Chip::MA2, VoiceKind::Fm, 4)));
    bases.push_back(encodeVoiceMessage(makeVoice(Chip::MA1, VoiceKind::Fm)));
    for (int i = 0; i < 5000; i++) {
        Bytes d = bases[rng.below(bases.size())];
        voicetest::damage(d, rng);
        Voice v;
        Findings f;
        if (decodeVoiceMessage(ByteSpan(d), &v, &f)) CHECK(encodeVoiceMessage(v) == d);
        WaveMessage w;
        decodeWaveMessage(ByteSpan(d), &w);
        for (SetupFormat sf : {SetupFormat::HandyPhone, SetupFormat::MobileStandard}) {
            const std::vector<SetupMessage> msgs = splitSetup(ByteSpan(d), sf);
            std::size_t at = 0;
            for (const SetupMessage& m : msgs) {
                CHECK(m.offset == at);
                at += m.size;
            }
            CHECK(at == d.size());
        }
    }
}
