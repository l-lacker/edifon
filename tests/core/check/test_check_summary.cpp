#include "doctest.h"

#include "check_test_util.h"

using namespace checktest;

TEST_CASE("polyphony summary: highest numbers and where") {
    Song s = emptySong(Chip::MA5);
    put(s, 0, 400, 800, 60);
    put(s, 1, 600, 800, 62);
    put(s, 2, 700, 100, 64);
    s.channels[9].role = ChannelRole::Drums;
    put(s, 9, 700, 100, 40);
    const Polyphony p = polyphonyOf(s);
    CHECK(p.total == 4);
    CHECK(p.totalAt == 700);
    CHECK(p.fm == 3);
    CHECK(p.pcm == 1);
    CHECK(p.operators == 6);
    const SoundingNotes sounding(s);
    for (Tick t = -10; t < 1600; t += 5) CHECK(sounding.at(t) == polyphonyAt(s, t));
    CHECK(SoundingNotes().at(0) == 0);
    CHECK(polyphonyAt(s, 0) == 0);
    CHECK(polyphonyAt(s, 400) == 1);
    CHECK(polyphonyAt(s, 750) == 4);
    CHECK(polyphonyAt(s, 800) == 2);   // two notes end at 800
    CHECK(polyphonyAt(s, 1400) == 0);  // a note does not sound at its end
}

TEST_CASE("the voice class of a channel is decided in one place") {
    Song s = emptySong(Chip::MA2);
    CHECK(voiceClassOf(s, 0) == VoiceClass::Fm2Op);
    s.channels[0].voice = VoiceRef::preset(122, 1, 0);
    CHECK(voiceClassOf(s, 0) == VoiceClass::Fm4Op);
    s.channels[1].role = ChannelRole::Drums;
    CHECK(voiceClassOf(s, 1) == VoiceClass::Fm2Op);  // an MA-2 has no sampled drums
    s.channels[2].role = ChannelRole::Audio;
    CHECK(voiceClassOf(s, 2) == VoiceClass::Stream);
    s.channels[3].role = ChannelRole::Speech;
    CHECK(voiceClassOf(s, 3) == VoiceClass::Hv);
    Song m = emptySong(Chip::MA3);
    m.channels[1].role = ChannelRole::Drums;
    CHECK(voiceClassOf(m, 1) == VoiceClass::Pcm);
    CHECK(voiceClassOf(m, 99) == VoiceClass::Fm2Op);
}

TEST_CASE("event density summary") {
    Song s = emptySong(Chip::MA3);
    for (int k = 0; k < 10; k++) put(s, 0, k * 100, 50, 60 + k);  // ten notes over about a second
    control(s, 0, kControlVolume, 50, 90);
    const Density d = densityOf(s, 1000);
    // 10 notes of 6 bytes and one controller of 3, over 950 ms (the last note ends at 950)
    CHECK(d.averageBytesPerSecond == doctest::Approx(63.0 * 1000.0 / 950.0));
    CHECK(d.peakBytesPerSecond == doctest::Approx(63.0));
    CHECK(d.peakAt == 0);
    const std::vector<float> curve = densityCurve(s, 500);
    REQUIRE(curve.size() == 2);
    CHECK(curve[0] == doctest::Approx((5 * 6 + 3) * 2.0f));  // notes at 0..400 and the controller
    CHECK(curve[1] == doctest::Approx(5 * 6 * 2.0f));
    CHECK(densityCurve(emptySong(Chip::MA3), 500).empty());
    CHECK(densityOf(emptySong(Chip::MA3), 1000).peakBytesPerSecond == 0);
}
