// What a tune is made of: the numbers of core/stats.
#include "core/model/edit.h"
#include "core/stats.h"
#include "doctest.h"

using namespace edifon::core;

namespace {

void put(Song& s, int channel, Tick start, Tick length, int key, int velocity = 100) {
    Note n;
    n.start = start;
    n.length = length;
    n.key = (std::uint8_t)key;
    n.velocity = (std::uint8_t)velocity;
    addNote(editPart(s, 0, channel), n);
}

const ChannelStats* channelOf(const SongStats& st, int channel) {
    for (const ChannelStats& c : st.channels)
        if (c.channel == channel) return &c;
    return nullptr;
}

}  // namespace

TEST_CASE("stats: an empty tune has nothing in it and the tune's tempo") {
    const Song s = makeEmptySong(Target());
    const SongStats st = statsOf(s);
    CHECK(st.notes == 0);
    CHECK(st.channels.empty());
    CHECK(st.channelsPlaying == 0);
    CHECK(st.tempos.size() >= 1);
    CHECK(st.total.found == 0);
    CHECK(!st.size.known);
    CHECK(!st.usesFm2Op);
    CHECK(!st.usesPictures);
}

TEST_CASE("stats: a channel's notes, keys, velocities, places and controls") {
    Song s = makeEmptySong(Target());
    s.channels[2].lamp = true;
    put(s, 2, 480, 240, 64, 90);
    put(s, 2, 0, 480, 60, 40);
    put(s, 2, 960, 100, 72, 127);
    put(s, 2, 1000, 100, 70, 80);  // two at once with the one before
    setControl(editPart(s, 0, 2), kControlVolume, 0, 100);
    setControl(editPart(s, 0, 2), kControlPan, 480, 20);
    put(s, 5, 0, 120, 36);
    const SongStats st = statsOf(s);
    REQUIRE(st.channels.size() == 2);
    const ChannelStats* c = channelOf(st, 2);
    REQUIRE(c != nullptr);
    CHECK(c->notes == 4);
    CHECK(c->lowKey == 60);
    CHECK(c->highKey == 72);
    CHECK(c->softest == 40);
    CHECK(c->loudest == 127);
    CHECK(c->mostAtOnce == 2);
    CHECK(c->firstStart == 0);
    CHECK(c->lastStart == 1000);
    CHECK(c->lastEnd == 1100);
    CHECK(c->lamp);
    CHECK(!c->motor);
    REQUIRE(c->controls.size() == 2);
    CHECK(c->controls[0] == kControlVolume);
    CHECK(c->controls[1] == kControlPan);
    CHECK(st.notes == 5);
    CHECK(st.channelsPlaying == 2);
    CHECK(st.lengthTicks == songLength(s));
    CHECK(st.lengthMicros == s.time.ticksToMicros(st.lengthTicks));
}

TEST_CASE("stats: a note that ends where another starts does not sound with it") {
    Song s = makeEmptySong(Target());
    put(s, 0, 0, 100, 60);
    put(s, 0, 100, 100, 62);
    CHECK(statsOf(s).channels[0].mostAtOnce == 1);
}

TEST_CASE("stats: the most notes at once against the chip's limit, from the same sweep as the checks") {
    Target t;
    t.chip = Chip::MA3;
    t.fmMode = 0;
    Song s = makeEmptySong(t);
    const TargetLimits limits = limitsOf(t);
    REQUIRE(limits.fmVoices > 0);
    for (int i = 0; i < limits.fmVoices + 3; i++) put(s, i % 4, 0, 480, 40 + i);
    const SongStats st = statsOf(s);
    const Polyphony p = polyphonyOf(s);
    CHECK(st.total.found == p.total);
    CHECK(st.fm.found == p.fm);
    CHECK(st.fm.allowed == limits.fmVoices);
    CHECK(st.fm.over());
    CHECK(st.mostAt == p.totalAt);
    CHECK(st.usesFm2Op);
    // one note less than the limit is not over it
    Song ok = makeEmptySong(t);
    for (int i = 0; i < limits.fmVoices; i++) put(ok, i % 4, 0, 480, 40 + i);
    CHECK(!statsOf(ok).fm.over());
}

TEST_CASE("stats: keys the chip does not play are flagged on the channel") {
    Target t;
    t.chip = Chip::MA3;
    Song s = makeEmptySong(t);
    const TargetLimits limits = limitsOf(t);
    put(s, 0, 0, 100, 60);
    put(s, 1, 0, 100, 60);
    CHECK(!statsOf(s).channels[0].keyOver);
    if (limits.melodyKeyMax >= 0 && limits.melodyKeyMax < 127) {
        put(s, 0, 200, 100, limits.melodyKeyMax + 1);
        const SongStats st = statsOf(s);
        CHECK(channelOf(st, 0)->keyOver);
        CHECK(channelOf(st, 0)->keyAllowedHigh == limits.melodyKeyMax);
        CHECK(!channelOf(st, 1)->keyOver);
    }
}

TEST_CASE("stats: the file's sizes by part are taken from the exporter's report") {
    SmafExportReport r;
    r.fileBytes = 1000;
    r.sequenceBytes = 600;
    r.voiceBytes = 300;
    r.waveBytes = 50;
    const SongStats st = statsOf(makeEmptySong(Target()), &r);
    CHECK(st.size.known);
    CHECK(st.size.file == 1000);
    CHECK(st.size.sequence == 600);
    CHECK(st.size.voices == 300);
    CHECK(st.size.waves == 50);
    CHECK(st.size.allowedFile == limitsOf(Target()).fileSizeMax);
    SmafExportReport big;
    big.fileBytes = (std::size_t)2000000000;
    CHECK(statsOf(makeEmptySong(Target()), &big).size.over() == (limitsOf(Target()).fileSizeMax >= 0));
}

TEST_CASE("stats: tempos are listed with their places") {
    Song s = makeEmptySong(Target());
    s.time.setTempoBpm(0, 100.0);
    s.time.setTempoBpm(1920, 140.0);
    const SongStats st = statsOf(s);
    REQUIRE(st.tempos.size() == 2);
    CHECK(st.tempos[0].tick == 0);
    CHECK(st.tempos[0].bpm == doctest::Approx(100.0).epsilon(0.01));
    CHECK(st.tempos[1].tick == 1920);
    CHECK(st.tempos[1].bpm == doctest::Approx(140.0).epsilon(0.01));
}

TEST_CASE("stats: the features of the chip a tune uses") {
    Target t;
    t.chip = Chip::MA7;
    Song s = makeEmptySong(t);
    put(s, 0, 0, 100, 60);
    SongStats st = statsOf(s);
    CHECK(!st.usesRecordedSound);
    CHECK(!st.usesSpeech);
    s.channels[3].role = ChannelRole::Audio;
    put(s, 3, 0, 100, 10);
    st = statsOf(s);
    CHECK(st.usesRecordedSound);
    s.channels[4].role = ChannelRole::Speech;
    put(s, 4, 0, 100, 1);
    st = statsOf(s);
    CHECK(st.usesSpeech);
}
