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

    core::Song song = core::makeEmptySong(core::Target());
    core::Voice v = core::makeVoice(core::Chip::MA3, core::VoiceKind::Fm, 2);
    v.name = "Bell";
    CHECK(core::addVoice(song, v) == 0);
    const std::vector<CatalogGroup> melody = buildCatalog(song, false);
    REQUIRE(melody.size() == 17);
    CHECK(melody[0].entries.size() == 8);
    CHECK(melody[0].entries[0].name == "Acoustic Grand Piano");
    CHECK(melody.back().entries.size() == 1);
    CHECK(melody.back().entries[0].name == "Bell");
    CHECK(melody.back().entries[0].ref == core::VoiceRef::song(0));
    const std::vector<CatalogGroup> drums = buildCatalog(song, true);
    REQUIRE(drums.size() == 2);
    CHECK(drums[0].name == "Drum kits");
    CHECK(nameMatches("Fretless Bass", "BASS"));
    CHECK(nameMatches("Fretless Bass", ""));
    CHECK_FALSE(nameMatches("Fretless Bass", "piano"));
    CHECK(presetName(core::VoiceRef::preset(0, 0, 35), false) == "Fretless Bass");
    CHECK(presetName(core::VoiceRef::preset(0, 0, 25), true) == "Analog Kit");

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
