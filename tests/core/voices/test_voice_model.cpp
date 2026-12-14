// The voice model: new voices, clamping, comparing, and the parameter table.
#include "doctest.h"

#include <cstring>
#include <string>

#include "core/model/voice.h"

using namespace edifon::core;

namespace {

const Chip kChips[] = {Chip::MA1, Chip::MA2, Chip::MA3, Chip::MA5, Chip::MA7};
const VoiceKind kKinds[] = {VoiceKind::Fm, VoiceKind::Wave, VoiceKind::AlFm, VoiceKind::AlWave, VoiceKind::Raw};

bool plainText(const char* s) {
    // the interface text rules: no em dash, no exclamation mark
    return std::strstr(s, "\xE2\x80\x94") == nullptr && std::strchr(s, '!') == nullptr;
}

}  // namespace

TEST_CASE("voice params: every table is consistent and readable") {
    for (Chip chip : kChips)
        for (VoiceKind kind : kKinds) {
            const std::vector<VoiceParamInfo> params = voiceParams(chip, kind);
            for (std::size_t i = 0; i < params.size(); i++) {
                const VoiceParamInfo& p = params[i];
                CAPTURE(chipName(chip));
                CAPTURE(voiceKindName(kind));
                CAPTURE(p.key);
                CHECK(p.id != VoiceParam::Count);
                CHECK(p.minimum <= p.defaultValue);
                CHECK(p.defaultValue <= p.maximum);
                CHECK(std::strlen(p.name) > 0);
                CHECK(std::strlen(p.meaning) > 0);
                CHECK(plainText(p.name));
                CHECK(plainText(p.meaning));
                for (std::size_t j = 0; j < i; j++) CHECK(params[j].id != p.id);  // no parameter twice
                VoiceParamInfo found;
                CHECK(findVoiceParam(chip, kind, p.id, &found));
                CHECK(found.maximum == p.maximum);
            }
        }
    CHECK(voiceParams(Chip::MA2, VoiceKind::Wave).empty());
    CHECK(voiceParams(Chip::MA3, VoiceKind::AlFm).empty());
    CHECK(!voiceParams(Chip::MA5, VoiceKind::AlFm).empty());
    CHECK(!voiceParams(Chip::MA7, VoiceKind::Raw).empty());
}

TEST_CASE("voice params: chip differences") {
    VoiceParamInfo p;
    REQUIRE(findVoiceParam(Chip::MA1, VoiceKind::Fm, VoiceParam::Multi, &p));
    CHECK(p.maximum == 7);
    REQUIRE(findVoiceParam(Chip::MA1, VoiceKind::Fm, VoiceParam::Ws, &p));
    CHECK(p.maximum == 1);
    REQUIRE(findVoiceParam(Chip::MA2, VoiceKind::Fm, VoiceParam::Ws, &p));
    CHECK(p.maximum == 7);
    REQUIRE(findVoiceParam(Chip::MA2, VoiceKind::Fm, VoiceParam::Fb, &p));
    CHECK(p.group == ParamGroup::Common);
    REQUIRE(findVoiceParam(Chip::MA5, VoiceKind::Fm, VoiceParam::Ws, &p));
    CHECK(p.maximum == 31);
    CHECK(p.group == ParamGroup::Operator);
    CHECK(!findVoiceParam(Chip::MA2, VoiceKind::Fm, VoiceParam::Dt, nullptr));
    CHECK(!findVoiceParam(Chip::MA3, VoiceKind::Fm, VoiceParam::Egt, nullptr));
    REQUIRE(findVoiceParam(Chip::MA5, VoiceKind::AlFm, VoiceParam::FilterResonance, &p));
    CHECK(p.established);
    CHECK(p.group == ParamGroup::Al);
    REQUIRE(findVoiceParam(Chip::MA5, VoiceKind::AlFm, VoiceParam::FilterLfoMode, &p));
    CHECK(!p.established);
    REQUIRE(findVoiceParam(Chip::MA7, VoiceKind::Fm, VoiceParam::FilterResonance, &p));
    CHECK(p.group == ParamGroup::Filter);
    REQUIRE(findVoiceParam(Chip::MA7, VoiceKind::Fm, VoiceParam::Ar, &p));
    CHECK(p.maximum == 31);
    REQUIRE(findVoiceParam(Chip::MA7, VoiceKind::Fm, VoiceParam::Dt, &p));
    CHECK(p.maximum == 15);
    REQUIRE(findVoiceParam(Chip::MA7, VoiceKind::Wave, VoiceParam::PitchAr, &p));
    CHECK(p.group == ParamGroup::PitchEg);
    CHECK(!findVoiceParam(Chip::MA7, VoiceKind::Fm, VoiceParam::PitchAr, nullptr));
    CHECK(!findVoiceParam(Chip::MA5, VoiceKind::Fm, VoiceParam::FixOn, nullptr));
    CHECK(!findVoiceParam(Chip::MA5, VoiceKind::AlWave, VoiceParam::FixOn, nullptr));
    REQUIRE(findVoiceParam(Chip::MA5, VoiceKind::AlFm, VoiceParam::FixOn, &p));
    CHECK(p.group == ParamGroup::Operator);
}

TEST_CASE("voice params: set and get go through the table's ranges") {
    Voice v = makeVoice(Chip::MA5, VoiceKind::Fm, 4);
    CHECK(setVoiceParam(&v, VoiceParam::Tl, 40, 2));
    CHECK(voiceParam(v, VoiceParam::Tl, 2) == 40);
    CHECK(v.fm.op[2].tl == 40);
    CHECK(setVoiceParam(&v, VoiceParam::Tl, 99, 1));
    CHECK(v.fm.op[1].tl == 63);
    CHECK(setVoiceParam(&v, VoiceParam::Panpot, -5));
    CHECK(v.fm.panpot == 0);
    CHECK(!setVoiceParam(&v, VoiceParam::WaveFs, 8000));   // not a wave voice
    CHECK(!setVoiceParam(&v, VoiceParam::Egt, 1, 0));      // MA-5 has no EGT
    CHECK(!setVoiceParam(&v, VoiceParam::Tl, 10, 4));      // no fifth operator

    Voice m2 = makeVoice(Chip::MA2, VoiceKind::Fm, 2);
    CHECK(setVoiceParam(&m2, VoiceParam::Fb, 5, 3));  // the voice's FB, whatever operator is named
    CHECK(m2.fm.op[0].fb == 5);
    CHECK(voiceParam(m2, VoiceParam::Fb, 2) == 5);
    CHECK(setVoiceParam(&m2, VoiceParam::Ws, 20, 1));
    CHECK(m2.fm.op[1].ws == 7);

    // the AL block: its filter and the operators' fixed frequencies
    Voice al = makeVoice(Chip::MA5, VoiceKind::AlFm, 2);
    CHECK(voiceParam(al, VoiceParam::AlSource) == 2);
    CHECK(voiceParam(al, VoiceParam::FilterResonance) == 20);
    CHECK(voiceParam(al, VoiceParam::FilterFc1) == 8184);
    CHECK(voiceParam(al, VoiceParam::FixFnum, 3) == 714);
    CHECK(setVoiceParam(&al, VoiceParam::FixFnum, 2000, 1));
    CHECK(al.al.fix[1].fnum == 1023);
    CHECK(al.fm.op[1].fix.fnum == 714);  // the AL block holds an AL voice's fixed frequencies
    CHECK(setVoiceParam(&al, VoiceParam::FilterFc0, 100));
    CHECK(al.al.filter.fc[0] == 100);
    CHECK(!al.hasFilter);
    CHECK(setVoiceParam(&al, VoiceParam::FilterLfoReset, 1));
    CHECK(al.al.filter.lfoReset);
    CHECK(voiceParam(makeVoice(Chip::MA5, VoiceKind::AlWave), VoiceParam::AlSource) == 3);

    // MA-7: 5-bit rates, the filter switch goes with the block
    Voice m7 = makeVoice(Chip::MA7, VoiceKind::Fm, 4);
    CHECK(setVoiceParam(&m7, VoiceParam::Ar, 40, 0));
    CHECK(m7.fm.op[0].ar == 31);
    CHECK(setVoiceParam(&m7, VoiceParam::FmFilterOn, 1));
    CHECK(m7.hasFilter);
    CHECK(m7.fm.filterOn);
    CHECK(setVoiceParam(&m7, VoiceParam::FilterFc2, 9000));
    CHECK(m7.filter.fc[2] == 8191);
    Voice w7 = makeVoice(Chip::MA7, VoiceKind::Wave);
    CHECK(setVoiceParam(&w7, VoiceParam::WavePitchEgOn, 1));
    CHECK(w7.hasPitchEg);
    CHECK(w7.wave.pitchEgOn);
    CHECK(setVoiceParam(&w7, VoiceParam::PitchLevel3, 200));
    CHECK(w7.pitchEg.level[3] == 200);
}

TEST_CASE("voice: new voices of each kind are legal for their chip") {
    struct Case {
        Chip chip;
        VoiceKind kind;
        int ops;
    };
    const Case cases[] = {
        {Chip::MA1, VoiceKind::Fm, 2},     {Chip::MA2, VoiceKind::Fm, 2},     {Chip::MA2, VoiceKind::Fm, 4},
        {Chip::MA3, VoiceKind::Fm, 2},     {Chip::MA3, VoiceKind::Fm, 4},     {Chip::MA3, VoiceKind::Wave, 0},
        {Chip::MA5, VoiceKind::Fm, 2},     {Chip::MA5, VoiceKind::Fm, 4},     {Chip::MA5, VoiceKind::Wave, 0},
        {Chip::MA5, VoiceKind::AlFm, 2},   {Chip::MA5, VoiceKind::AlFm, 4},   {Chip::MA5, VoiceKind::AlWave, 0},
        {Chip::MA7, VoiceKind::Raw, 0},
    };
    for (const Case& c : cases) {
        CAPTURE(chipName(c.chip));
        CAPTURE(voiceKindName(c.kind));
        const Voice v = makeVoice(c.chip, c.kind, c.ops);
        CHECK(v.chip == c.chip);
        CHECK(v.kind == c.kind);
        if (c.ops != 0) CHECK(operatorCount(v) == c.ops);
        Voice clamped = v;
        CHECK(clampVoice(&clamped, c.chip));
        CHECK(clamped == v);  // nothing out of range
        CHECK(!v.isDrum());
        const Voice d = makeDrumVoice(c.chip, c.kind, 38, c.ops);
        if (c.chip != Chip::MA1) CHECK(d.isDrum());
        Voice dc = d;
        CHECK(clampVoice(&dc, c.chip));
        CHECK(dc == d);
    }
    const Voice d = makeDrumVoice(Chip::MA5, VoiceKind::Fm, 36);
    CHECK(d.place.bankMsb == 0x7D);
    CHECK(d.place.key == 36);
    CHECK(d.fm.drumKey == 36);
    const Voice d2 = makeDrumVoice(Chip::MA2, VoiceKind::Fm, 42);
    CHECK(d2.place.bankMsb == 0x80);
    CHECK(d2.place.program == 42);
}

TEST_CASE("voice: clamping brings values into range and moves voices between chips") {
    Voice v = makeVoice(Chip::MA5, VoiceKind::Fm, 4);
    v.fm.op[0].ws = 40;
    v.fm.op[1].multi = 200;
    v.fm.panpot = 99;
    v.place.bankMsb = 0x10;
    CHECK(clampVoice(&v, Chip::MA5));
    CHECK(v.fm.op[0].ws == 31);
    CHECK(v.fm.op[1].multi == 15);
    CHECK(v.fm.panpot == 31);
    CHECK(v.place.bankMsb == 0x7C);

    // MA-5 to MA-2: waveforms above 7 and the bank LSB go, the feedback of operators 2 to 4 too
    Voice m = makeVoice(Chip::MA5, VoiceKind::Fm, 4);
    m.fm.op[1].ws = 20;
    m.fm.op[2].fb = 3;
    m.fm.reserved[2] = 0x08;
    m.place.bankLsb = 3;
    CHECK(clampVoice(&m, Chip::MA2));
    CHECK(m.chip == Chip::MA2);
    CHECK(m.fm.op[1].ws == 7);
    CHECK(m.fm.op[2].fb == 0);
    CHECK(m.fm.reserved[2] == 0);
    CHECK(m.place.bankLsb == 0);

    // to MA-1: two operators, algorithm 0
    Voice one = makeVoice(Chip::MA3, VoiceKind::Fm, 4);
    CHECK(clampVoice(&one, Chip::MA1));
    CHECK(one.fm.alg == 0);
    CHECK(operatorCount(one) == 2);
    CHECK(one.extra.size() == 4);

    // AL needs MA-5; a wave voice cannot go to MA-2; raw voices stay on their chip
    Voice al = makeVoice(Chip::MA5, VoiceKind::AlWave);
    CHECK(clampVoice(&al, Chip::MA3));
    CHECK(al.kind == VoiceKind::Wave);
    CHECK(!al.hasFilter);
    Voice w = makeVoice(Chip::MA3, VoiceKind::Wave);
    CHECK(!clampVoice(&w, Chip::MA2));
    CHECK(w.chip == Chip::MA3);
    // MA-5 AL to MA-7: the AL filter becomes the voice's filter block, the fixed frequencies the operators', and
    // rates gain their fifth bit
    Voice al5 = makeVoice(Chip::MA5, VoiceKind::AlFm, 2);
    al5.al.fix[1].on = true;
    al5.al.fix[1].fnum = 300;
    al5.al.filter.keyFollow = true;
    al5.fm.op[1].ar = 12;
    CHECK(clampVoice(&al5, Chip::MA7));
    CHECK(al5.kind == VoiceKind::Fm);
    CHECK(al5.hasFilter);
    CHECK(al5.fm.filterOn);
    CHECK(al5.filter.resonance == 20);
    CHECK(al5.filter.keyFollow2);
    CHECK(al5.fm.op[1].fix.on);
    CHECK(al5.fm.op[1].fix.fnum == 300);
    CHECK(al5.fm.op[1].ar == 24);
    // and back: the blocks MA-5 has no place for are dropped, rates lose the bit
    CHECK(clampVoice(&al5, Chip::MA5));
    CHECK(!al5.hasFilter);
    CHECK(al5.fm.op[1].ar == 12);
    CHECK(!al5.fm.op[1].fix.on);
    Voice raw = makeVoice(Chip::MA7, VoiceKind::Raw);
    CHECK(!clampVoice(&raw, Chip::MA5));
    CHECK(clampVoice(&raw, Chip::MA7));

    // MA-3 and MA-5 share their layout: reserved bits stay
    Voice r = makeVoice(Chip::MA3, VoiceKind::Fm, 4);
    r.fm.op[1].reserved[4] = 0x80;
    CHECK(clampVoice(&r, Chip::MA5));
    CHECK(r.chip == Chip::MA5);
    CHECK(r.fm.op[1].reserved[4] == 0x80);

    // the data holds two or four operators, never three
    Voice three = makeVoice(Chip::MA5, VoiceKind::Fm, 2);
    CHECK(setVoiceParam(&three, VoiceParam::StoredOperators, 3));
    CHECK(three.fm.storedOperators == 4);

    // AL over a wave starts with the source every library voice of that kind has
    CHECK(voiceParam(makeVoice(Chip::MA5, VoiceKind::AlWave), VoiceParam::AlSource) == 3);
    CHECK(voiceParam(makeVoice(Chip::MA5, VoiceKind::AlFm), VoiceParam::AlSource) == 2);

    // a 4-operator algorithm needs four operators stored
    Voice two = makeVoice(Chip::MA3, VoiceKind::Fm, 2);
    two.fm.alg = 4;
    CHECK(clampVoice(&two, Chip::MA3));
    CHECK(two.fm.storedOperators == 4);
}

TEST_CASE("voice: comparing looks at what the chip stores") {
    Voice a = makeVoice(Chip::MA3, VoiceKind::Fm, 2);
    Voice b = a;
    CHECK(a == b);
    b.fm.op[3].tl = 50;  // not stored
    CHECK(a == b);
    b.fm.op[1].tl = 50;
    CHECK(a != b);
    b = a;
    b.fm.op[0].egt = !b.fm.op[0].egt;  // MA-3 has no EGT
    CHECK(a == b);
    b.fm.op[0].reserved[4] = 0x80;
    CHECK(a != b);
    b = a;
    b.name = "Other";
    CHECK(a != b);
    CHECK(sameParameters(a, b));
    b = a;
    b.wave.fs = 1234;  // an FM voice has no wave part
    CHECK(a == b);

    Voice m2a = makeVoice(Chip::MA2, VoiceKind::Fm, 2);
    Voice m2b = m2a;
    m2b.fm.op[0].egt = !m2b.fm.op[0].egt;
    CHECK(m2a != m2b);
    m2b = m2a;
    m2b.fm.op[0].dt = 5;  // MA-2 has no DT
    CHECK(m2a == m2b);
}
