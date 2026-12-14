// Tests of the Voice window's arithmetic (src/app/windows/voice/voice_model.h) and of the voice helpers of
// core/model/edit.h.
#include "doctest.h"

#include <cmath>
#include <set>

#include "app/windows/voice/voice_model.h"
#include "core/model/edit.h"
#include "core/model/voice.h"

using namespace edifon;
using namespace edifon::app::voiceui;

TEST_CASE("voice: the envelope picture follows the parameters") {
    EnvParams e;
    e.ar = 15; e.dr = 0; e.tl = 0;
    EnvShape s = envelopeShape(e);
    CHECK(s.p[1].x == doctest::Approx(0.0f));  // fastest attack: no time
    CHECK(s.p[1].y == doctest::Approx(1.0f));
    CHECK(s.p[2].y == doctest::Approx(1.0f));  // no decay: held at the peak
    e.ar = 0;
    CHECK(envelopeShape(e).silent);
    CHECK(envelopeShape(e).p[1].x == doctest::Approx(kAttackSpan));
    e = EnvParams();
    e.ar = 10; e.dr = 5; e.sl = 5; e.sr = 0; e.rr = 7; e.tl = 21;
    s = envelopeShape(e);
    const float peak = (63.0f - 21.0f) / 63.0f;
    CHECK(s.p[1].y == doctest::Approx(peak));
    CHECK(s.p[2].y == doctest::Approx(peak * (1.0f - 5.0f / 15.0f)));
    CHECK(s.p[3].y == doctest::Approx(s.p[2].y));  // SR 0 holds
    CHECK(s.p[3].x == doctest::Approx(kKeyOff));
    CHECK(s.p[4].y == doctest::Approx(0.0f));
    for (int i = 0; i < 4; i++) CHECK(s.p[i].x <= s.p[i + 1].x);
    e.sr = 15;
    CHECK(envelopeShape(e).p[3].y == doctest::Approx(0.0f));  // the fastest SR reaches silence while held
    e.rr = 0;
    CHECK(envelopeShape(e).p[4].x == doctest::Approx(1.0f));  // RR 0: never released
    // MA-1 and MA-2: no SR; a decaying tone (EGT clear) falls on while held, a sustained one holds
    EnvParams m;
    m.hasSr = false; m.dr = 4; m.sl = 3; m.rr = 6; m.egt = true;
    CHECK(envelopeShape(m).p[3].y == doctest::Approx(envelopeShape(m).p[2].y));
    m.egt = false;
    CHECK(envelopeShape(m).p[3].y < envelopeShape(m).p[2].y);
    CHECK_FALSE(handleDraggable(m, EnvSustainEnd));
}

TEST_CASE("voice: dragging a point to where it is changes nothing, for every value") {
    for (int ar = 0; ar <= 15; ar++)
        for (int tl = 0; tl <= 63; tl += 3) {
            EnvParams e;
            e.ar = ar; e.tl = tl; e.dr = 6; e.sl = 4; e.sr = 3; e.rr = 9;
            const EnvShape s = envelopeShape(e);
            const EnvParams r = dragEnvelope(e, EnvPeak, s.p[1].x, s.p[1].y);
            CHECK(r.ar == ar);
            CHECK(r.tl == tl);
        }
    for (int dr = 0; dr <= 15; dr++)
        for (int sl = 0; sl <= 15; sl++) {
            EnvParams e;
            e.ar = 12; e.tl = 0; e.dr = dr; e.sl = sl; e.sr = 2; e.rr = 9;
            const EnvShape s = envelopeShape(e);
            const EnvParams r = dragEnvelope(e, EnvDecayEnd, s.p[2].x, s.p[2].y);
            CHECK(r.dr == dr);
            if (dr > 0) CHECK(r.sl == sl);
        }
    for (int sr = 0; sr <= 15; sr++) {
        EnvParams e;
        e.ar = 12; e.dr = 6; e.sl = 2; e.sr = sr; e.tl = 0;
        const EnvShape s = envelopeShape(e);
        CHECK(dragEnvelope(e, EnvSustainEnd, s.p[3].x, s.p[3].y).sr == sr);
    }
    for (int rr = 0; rr <= 15; rr++) {
        EnvParams e;
        e.rr = rr;
        const EnvShape s = envelopeShape(e);
        CHECK(dragEnvelope(e, EnvReleaseEnd, s.p[4].x, s.p[4].y).rr == rr);
    }
}

TEST_CASE("voice: a drag outside the picture clamps and only touches its own parameters") {
    EnvParams e;
    e.ar = 8; e.dr = 6; e.sl = 4; e.sr = 3; e.rr = 9; e.tl = 10;
    EnvParams r = dragEnvelope(e, EnvPeak, -5.0f, 7.0f);
    CHECK(r.ar == 15);
    CHECK(r.tl == 0);
    CHECK(r.dr == e.dr);
    CHECK(r.sl == e.sl);
    r = dragEnvelope(e, EnvPeak, 5.0f, -3.0f);
    CHECK(r.ar == 0);
    CHECK(r.tl == 63);
    r = dragEnvelope(e, EnvDecayEnd, 0.9f, 0.5f);  // past the decay span: no decay
    CHECK(r.dr == 0);
    r = dragEnvelope(e, EnvReleaseEnd, 0.3f, 0.0f);  // before the key-off: fastest release
    CHECK(r.rr == 15);
    CHECK(r.ar == e.ar);
    e.tl = 63;  // a silent operator: the sustain level cannot be read from a height of 0
    r = dragEnvelope(e, EnvDecayEnd, 0.3f, 0.0f);
    CHECK(r.sl == e.sl);
}

TEST_CASE("voice: the algorithm pictures follow the spec") {
    for (int alg = 0; alg < 8; alg++) {
        const AlgLayout l = algorithmLayout(alg);
        CHECK(l.ops == core::algorithmOperators(alg));
        std::set<std::pair<float, float>> places;
        int outputs = 0, carriers = 0;
        for (int k = 0; k < l.ops; k++) {
            CHECK(l.box[k].op == k + 1);
            CHECK(l.box[k].col >= 0.0f);
            CHECK(l.box[k].col < l.cols);
            CHECK(l.box[k].row < l.rows);
            places.insert({l.box[k].col, l.box[k].row});
            if (l.box[k].carrier) carriers++;
        }
        CHECK((int)places.size() == l.ops);  // no two boxes on one place
        CHECK(l.box[0].feedback);
        CHECK(l.box[2].feedback == (alg == 2 || alg == 5));
        for (int i = 0; i < l.links; i++) {
            CHECK(l.link[i].from >= 1);
            CHECK(l.link[i].from <= l.ops);
            CHECK(l.link[i].to <= l.ops);
            if (l.link[i].to == 0) {
                outputs++;
                CHECK(l.box[l.link[i].from - 1].carrier);
            } else {
                // the sound flows left to right
                CHECK(l.box[l.link[i].from - 1].col < l.box[l.link[i].to - 1].col);
            }
        }
        CHECK(outputs == carriers);
    }
    CHECK(algorithmLayout(4).box[3].carrier);
    CHECK_FALSE(algorithmLayout(4).box[2].carrier);
    CHECK(algorithmsOf(core::Chip::MA2).size() == 6);
    CHECK(algorithmsOf(core::Chip::MA5).size() == 8);
}

TEST_CASE("voice: operator wave shapes") {
    bool user = false;
    CHECK(waveShape(0, 0.25f) == doctest::Approx(1.0f));
    CHECK(waveShape(0, 0.75f) == doctest::Approx(-1.0f));
    CHECK(waveShape(1, 0.75f) == doctest::Approx(0.0f));   // half sine: silent second half
    CHECK(waveShape(2, 0.75f) == doctest::Approx(1.0f));   // rectified
    CHECK(waveShape(6, 0.1f) == doctest::Approx(1.0f));    // square
    CHECK(waveShape(6, 0.6f) == doctest::Approx(-1.0f));
    CHECK(waveShape(16, 0.25f) == doctest::Approx(1.0f));  // triangle
    CHECK(waveShape(24, 0.49f) > 0.9f);                    // sawtooth
    for (int ws = 0; ws < 32; ws++)
        for (int i = 0; i < 64; i++) {
            const float v = waveShape(ws, (float)i / 64.0f, &user);
            CHECK(v >= -1.0f);
            CHECK(v <= 1.0f);
        }
    waveShape(15, 0.3f, &user);
    CHECK(user);
    waveShape(23, 0.3f, &user);
    CHECK(user);
    waveShape(7, 0.3f, &user);
    CHECK_FALSE(user);  // 7 is the derived square, not a user wave
}

TEST_CASE("voice: keys and the catalogue") {
    CHECK(trackerOffset('z') == 0);
    CHECK(trackerOffset('S') == 1);
    CHECK(trackerOffset('M') == 11);
    CHECK(trackerOffset('Q') == 12);
    CHECK(trackerOffset('7') == 22);
    CHECK(trackerOffset('U') == 23);
    CHECK(trackerOffset('A') == -1);
    CHECK(isBlackKey(61));
    CHECK_FALSE(isBlackKey(60));
    CHECK_FALSE(isBlackKey(64));

    CHECK(nameMatches("Fretless Bass", "BASS"));
    CHECK(nameMatches("Fretless Bass", ""));
    CHECK_FALSE(nameMatches("Fretless Bass", "piano"));

    core::Song song = core::makeEmptySong(core::Target());
    core::Voice v = core::makeVoice(core::Chip::MA3, core::VoiceKind::Fm, 2);
    v.name = "Bell";
    CHECK(core::addVoice(song, v) == 0);
    song.channels[1].voice = core::VoiceRef::song(0);
    song.channels[4].voice = core::VoiceRef::song(0);
    song.channels[6].voice = core::VoiceRef::song(0);  // not in use: not counted
    song.channels[1].name = "Bass";
    song.channels[4].name = "Lead";
    const std::vector<int> sharing = channelsSharingVoice(song, 1);
    REQUIRE(sharing.size() == 1);
    CHECK(sharing[0] == 4);
}

TEST_CASE("voice: editVoice clones, addVoice appends") {
    core::Song a = core::makeEmptySong(core::Target());
    core::addVoice(a, core::makeVoice(core::Chip::MA3, core::VoiceKind::Fm, 4));
    core::Song b = a;
    core::editVoice(b, 0).name = "Changed";
    CHECK(a.voices[0]->name.empty());
    CHECK(b.voices[0]->name == "Changed");
    CHECK(core::operatorCount(*b.voices[0]) == 4);
}

TEST_CASE("voice: MA-7's 5-bit rates draw and drag back the same") {
    for (int rate = 0; rate <= 31; rate++) {
        EnvParams e;
        e.rateMax = 31;
        e.ar = rate; e.dr = rate == 0 ? 1 : rate; e.sl = 5; e.sr = rate; e.rr = rate; e.tl = 4;
        const EnvShape s = envelopeShape(e);
        CHECK(dragEnvelope(e, EnvPeak, s.p[1].x, s.p[1].y).ar == rate);
        CHECK(dragEnvelope(e, EnvDecayEnd, s.p[2].x, s.p[2].y).dr == e.dr);
        CHECK(dragEnvelope(e, EnvSustainEnd, s.p[3].x, s.p[3].y).sr == rate);
        CHECK(dragEnvelope(e, EnvReleaseEnd, s.p[4].x, s.p[4].y).rr == rate);
    }
    EnvParams e;
    e.rateMax = 31;
    e.ar = 31;
    CHECK(envelopeShape(e).p[1].x == doctest::Approx(0.0f));
    e.ar = 15;  // half way, where 15 was the fastest on the older chips
    CHECK(envelopeShape(e).p[1].x > 0.08f);
}

TEST_CASE("voice: the five-level envelope of the filter and the pitch") {
    Eg5 e;
    e.levelMin = 0; e.levelMax = 8191;
    e.level[0] = 8191; e.level[1] = 4000; e.level[2] = 2000; e.level[3] = 1000; e.level[4] = 0;
    e.rate[0] = 20; e.rate[1] = 10; e.rate[2] = 5; e.rate[3] = 12;
    Eg5Shape s = eg5Shape(e);
    for (int i = 1; i < 5; i++) CHECK(s.p[i].x > s.p[i - 1].x);
    CHECK(s.p[3].x < kKeyOff);
    CHECK(s.p[4].x > kKeyOff);
    CHECK(s.p[0].y == doctest::Approx(1.0f));
    CHECK(s.p[4].y == doctest::Approx(0.0f));
    for (bool r : s.reached) CHECK(r);
    CHECK(s.curveCount == 6);

    // every point dragged to where it is gives the same envelope, for every rate
    for (int rate = 0; rate <= 31; rate++)
        for (int h = 0; h < 5; h++) {
            Eg5 x = e;
            if (h > 0) x.rate[h - 1] = rate;
            const Eg5Shape xs = eg5Shape(x);
            const Eg5 back = dragEg5(x, h, xs.p[h].x, xs.p[h].y);
            CAPTURE(rate);
            CAPTURE(h);
            CHECK(sameEg5(back, x));
        }

    // a rate of 0 holds the level: the points after it are not reached
    Eg5 hold = e;
    hold.rate[1] = 0;
    s = eg5Shape(hold);
    CHECK(s.reached[1]);
    CHECK_FALSE(s.reached[2]);
    CHECK_FALSE(s.reached[3]);
    CHECK(s.reached[4]);
    CHECK(s.curve[s.curveCount - 2].y == doctest::Approx(s.p[1].y));  // at key-off still level 1

    // dragged past its span a rate becomes 0; outside the picture the level clamps
    Eg5 r = dragEg5(e, 2, s.p[1].x + kEgSpan[1] + 0.05f, 2.0f);
    CHECK(r.rate[1] == 0);
    CHECK(r.level[2] == 8191);
    r = dragEg5(e, 4, 1.2f, -1.0f);
    CHECK(r.rate[3] == 0);
    CHECK(r.level[4] == 0);
    r = dragEg5(e, 1, -1.0f, 0.5f);
    CHECK(r.rate[0] == 31);
    CHECK(r.rate[1] == e.rate[1]);
}
