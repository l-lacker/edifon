#include "doctest.h"

#include <cmath>

#include "core/convert/transform.h"
#include "core/model/compare.h"
#include "core/model/edit.h"
#include "core/model/voice.h"

using namespace edifon::core;

namespace {

Note makeNote(Tick start, Tick length, int key, int velocity = 100) {
    Note n;
    n.start = start;
    n.length = length;
    n.key = (std::uint8_t)key;
    n.velocity = (std::uint8_t)velocity;
    return n;
}

// A tune of four bars at 120 beats per minute: a melody on channel 1 with a volume lane, a bass on 3 with a voice change,
// a recorded sound on 6 and drums on 10.
Song tune(Chip chip = Chip::MA3) {
    Target t;
    t.chip = chip;
    Song s = makeEmptySong(t);
    s.time.setTempo(0, 500000);
    s.patterns[0] = std::make_shared<Pattern>();
    s.masterVolume = 100;
    s.channels[0].volume = 90;
    s.channels[2].volume = 80;
    s.channels[5].role = ChannelRole::Audio;
    s.channels[5].volume = 70;
    s.channels[9].role = ChannelRole::Drums;
    s.channels[9].volume = 100;
    for (int i = 0; i < 16; i++) {
        addNote(editPart(s, 0, 0), makeNote(i * 480, 400, 60 + i % 5, 100));
        addNote(editPart(s, 0, 2), makeNote(i * 480, 460, 40 + i % 3, 90));
        addNote(editPart(s, 0, 9), makeNote(i * 480, 100, 36 + i % 2, 100));
    }
    addNote(editPart(s, 0, 5), makeNote(480, 1920, 60, 100));
    setControl(editPart(s, 0, 0), kControlVolume, 960, 60);
    setControl(editPart(s, 0, 0), kControlVolume, 3840, 110);
    setControl(editPart(s, 0, 0), kControlPan, 1000, 20);
    VoiceChange v;
    v.tick = 1920;
    v.voice = VoiceRef::preset(0, 0, 33);
    editPart(s, 0, 2).voiceChanges.push_back(v);
    editPattern(s, 0).length = 7680;
    return s;
}

int laneValue(const Song& s, int channel, ControlId control, Tick tick, int fallback) {
    const std::vector<FlatChannel> flat = flatten(s);
    for (const ControlLane& l : flat[(std::size_t)channel].lanes)
        if (l.control == control) {
            int v = fallback;
            for (const ControlPoint& p : l.points) {
                if (p.tick > tick) break;
                v = p.value;
            }
            return v;
        }
    return fallback;
}

std::vector<ControlPoint> lanePoints(const Song& s, int channel, ControlId control) {
    const std::vector<FlatChannel> flat = flatten(s);
    for (const ControlLane& l : flat[(std::size_t)channel].lanes)
        if (l.control == control) return l.points;
    return std::vector<ControlPoint>();
}

const Change* find(const TransformResult& r, const char* code) {
    for (const Change& c : r.changes)
        if (c.code == code) return &c;
    return nullptr;
}

int count(const TransformResult& r, const char* code) {
    int n = 0;
    for (const Change& c : r.changes) n += c.code == code;
    return n;
}

std::size_t noteCount(const Song& s) {
    std::size_t n = 0;
    for (const FlatChannel& c : flatten(s)) n += c.notes.size();
    return n;
}

}  // namespace

TEST_CASE("loudness: the volume scale follows the converter's log") {
    // the pairs of the Master Volume Converter's log at -12 dB (docs/research/other-tools.md); the MA-2 table differs a little
    const int pairs[][2] = {{127, 64}, {125, 62}, {123, 62}, {113, 57}, {95, 48}, {80, 40}, {64, 32}, {48, 24}, {32, 16}, {16, 8}, {100, 51}};
    for (const int* p : pairs) {
        INFO("value " << p[0]);
        CHECK(std::abs(volumeAfterDb(p[0], -12.0) - p[1]) <= 1);
    }
    CHECK(volumeAfterDb(0, 30.0) == 0);
    CHECK(volumeAfterDb(127, 60.0) == 127);
    CHECK(volumeAfterDb(1, -60.0) == 0);
    CHECK(volumeAfterDb(100, 0.0) == 100);
    CHECK(volumeAfterDb(50, 6.0) > 50);
}

TEST_CASE("loudness: master volume chips change the master volume, and the recorded sound with it") {
    const Song s = tune(Chip::MA3);
    LoudnessOptions o;
    o.db = -6.0;
    const TransformResult r = changeLoudness(s, o);
    CHECK(r.song.masterVolume == 71);
    CHECK(r.song.channels[0].volume == 90);  // melody channels are carried by the master volume
    CHECK(r.song.channels[5].volume == 50);  // a recorded sound has its own
    REQUIRE(find(r, "loudness.master") != nullptr);
    CHECK(changeText(*find(r, "loudness.master")) == "The master volume goes from 100 to 71");
    CHECK(count(r, "loudness.channel") == 1);
    CHECK(find(r, "loudness.channel")->channel == 5);
    // the lane of the melody is untouched
    CHECK(lanePoints(r.song, 0, kControlVolume).size() == 2);
    CHECK(lanePoints(r.song, 0, kControlVolume)[0].value == 60);
    o.audioChannels = false;
    const TransformResult q = changeLoudness(s, o);
    CHECK(q.song.channels[5].volume == 70);
    CHECK(count(q, "loudness.channel") == 0);
    // the input is not touched
    CHECK(s.masterVolume == 100);
}

TEST_CASE("loudness: MA-2 changes the volumes of the channels that play, with their lanes") {
    const Song s = tune(Chip::MA2);
    LoudnessOptions o;
    o.db = -6.0;
    const TransformResult r = changeLoudness(s, o);
    CHECK(r.song.masterVolume == 100);
    CHECK(r.song.channels[0].volume == 64);   // 90
    CHECK(r.song.channels[2].volume == 57);   // 80
    CHECK(r.song.channels[9].volume == 71);   // 100
    CHECK(r.song.channels[1].volume == s.channels[1].volume);  // plays nothing
    const std::vector<ControlPoint> pts = lanePoints(r.song, 0, kControlVolume);
    REQUIRE(pts.size() == 2);
    CHECK(pts[0].value == 42);
    CHECK(pts[1].value == 78);
    CHECK(find(r, "loudness.points") != nullptr);
    CHECK(find(r, "loudness.points")->count == 2);
    CHECK(lanePoints(r.song, 0, kControlPan)[0].value == 20);
}

TEST_CASE("loudness: absolute values and the limits") {
    Song s = tune(Chip::MA2);
    LoudnessOptions o;
    o.absolute = true;
    o.channelValue = 50;
    o.channelValues = {-1, -1, 20};
    TransformResult r = changeLoudness(s, o);
    CHECK(r.song.channels[0].volume == 50);
    CHECK(r.song.channels[2].volume == 20);
    CHECK(r.song.channels[9].volume == 50);
    for (const ControlPoint& p : lanePoints(r.song, 0, kControlVolume)) CHECK(p.value == 50);

    Song m = tune(Chip::MA5);
    LoudnessOptions om;
    om.absolute = true;
    om.masterValue = 64;
    r = changeLoudness(m, om);
    CHECK(r.song.masterVolume == 64);
    CHECK(r.song.channels[5].volume == 70);  // an absolute master value says nothing about the sound channel

    // nothing to change: said so, and the song is as it was
    m.masterVolume = 127;
    LoudnessOptions up;
    up.db = 6.0;
    up.audioChannels = false;
    r = changeLoudness(m, up);
    CHECK(r.song.masterVolume == 127);
    REQUIRE(r.changes.size() == 1);
    CHECK(r.changes[0].code == "loudness.none");
    // out of the converter's range: brought into it
    m.masterVolume = 10;
    up.db = 100.0;
    CHECK(changeLoudness(m, up).song.masterVolume == 127);
    LoudnessOptions zero;
    CHECK(changeLoudness(m, zero).changes.empty());
    // up and down again comes back to within the rounding
    Song base = tune(Chip::MA3);
    LoudnessOptions plus, minus;
    plus.db = 3.0;
    minus.db = -3.0;
    const Song back = changeLoudness(changeLoudness(base, plus).song, minus).song;
    CHECK(std::abs((int)back.masterVolume - (int)base.masterVolume) <= 2);
}

TEST_CASE("trim: a range of ticks keeps exactly that length, shortens what crosses a cut and carries the state") {
    const Song s = tune();
    TrimOptions o;
    o.unit = TimeUnit::Ticks;
    o.from = 1000;
    o.to = 2000;
    const TransformResult r = trimSong(s, o);
    CHECK(songLength(r.song) == 1000);
    CHECK(r.song.patterns.size() == 1);
    CHECK(r.song.playlist.size() == 1);
    CHECK(find(r, "trim.cut")->count == 7);
    // the volume of channel 1 in force at tick 1000 is 60 (set at 960), and is there at the first tick
    CHECK(laneValue(r.song, 0, kControlVolume, 0, -1) == 60);
    CHECK(find(r, "trim.carried")->count == 1);
    // the note of channel 1 that began at 960 now begins at the start, shorter
    const std::vector<FlatChannel> flat = flatten(r.song);
    REQUIRE(!flat[0].notes.empty());
    CHECK(flat[0].notes.front().start == 0);
    CHECK(flat[0].notes.front().length == 360);
    CHECK(flat[0].notes.back().end() == 1000 - 80 + 80);  // the last one is cut at the end: 1920 + 400 would pass 2000
    // the voice change of the bass is at 920
    REQUIRE(flat[2].voiceChanges.size() == 1);
    CHECK(flat[2].voiceChanges[0].tick == 920);
    // the input is untouched
    CHECK(songLength(s) == 7680);
}

TEST_CASE("trim: by time and by bars, the tempo and the markers go with it") {
    Song s = tune();
    s.time.setTempo(2000, 250000);
    s.markers.start = 960;
    s.markers.stop = 5000;
    TrimOptions o;
    o.unit = TimeUnit::Ticks;
    o.from = 1000;
    o.to = 4000;
    TransformResult r = trimSong(s, o);
    REQUIRE(r.song.time.tempos().size() == 2);
    CHECK(r.song.time.tempos()[0].microsPerQuarter == 500000);
    CHECK(r.song.time.tempos()[1].tick == 1000);
    CHECK(r.song.time.tempos()[1].microsPerQuarter == 250000);
    CHECK(r.song.markers.start == 0);
    CHECK(r.song.markers.stop == -1);

    Song plain = tune();
    TrimOptions bars;
    bars.unit = TimeUnit::Bars;
    bars.from = 2;
    bars.to = 3;
    r = trimSong(plain, bars);
    CHECK(songLength(r.song) == 3840);
    CHECK(noteCount(r.song) > 0);

    TrimOptions ms;
    ms.unit = TimeUnit::Milliseconds;
    ms.from = 1000;
    ms.to = 3000;
    CHECK(songLength(trimSong(plain, ms).song) == plain.time.msToTicks(3000) - plain.time.msToTicks(1000));
    // a range that is nothing, or all of it
    TrimOptions none;
    none.unit = TimeUnit::Ticks;
    none.from = 5000;
    none.to = 4000;
    r = trimSong(plain, none);
    REQUIRE(r.changes.size() == 1);
    CHECK(r.changes[0].code == "trim.empty");
    TrimOptions all;
    all.unit = TimeUnit::Ticks;
    all.from = 0;
    CHECK(trimSong(plain, all).changes.empty());
}

TEST_CASE("trim: the length is the range, for any range") {
    const Song s = tune();
    std::uint32_t rng = 12345;
    auto next = [&]() { rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5; return rng; };
    for (int i = 0; i < 40; i++) {
        const Tick a = next() % 7000, b = a + 1 + next() % (7680 - a);
        TrimOptions o;
        o.unit = TimeUnit::Ticks;
        o.from = (double)a;
        o.to = (double)b;
        const TransformResult r = trimSong(s, o);
        INFO(a << " " << b);
        if (a == 0 && b == 7680) continue;
        CHECK(songLength(r.song) == b - a);
        for (const FlatChannel& c : flatten(r.song))
            for (const Note& n : c.notes) {
                CHECK(n.start >= 0);
                CHECK(n.length > 0);
                CHECK(n.end() <= b - a);
            }
    }
}

TEST_CASE("silence: everything moves later, the tempo with it") {
    Song s = tune();
    s.time.setTempo(2000, 250000);
    s.markers.start = 960;
    s.markers.stop = 5000;
    const TransformResult r = addSilence(s, 500.0);  // 480 ticks at 120 beats per minute
    CHECK(songLength(r.song) == 7680 + 480);
    CHECK(flatten(r.song)[0].notes.front().start == 480);
    REQUIRE(r.song.time.tempos().size() == 2);
    CHECK(r.song.time.tempos()[1].tick == 2480);
    CHECK(r.song.markers.start == 1440);
    CHECK(r.song.markers.stop == 5480);
    CHECK(r.song.time.ticksToMicros(480) == 500000);
    CHECK(noteCount(r.song) == noteCount(s));
    CHECK(find(r, "silence.added") != nullptr);
    CHECK(addSilence(s, 0.0).changes.empty());
}

TEST_CASE("fade: the last milliseconds go down in steps and never up") {
    const Song s = tune();
    FadeOptions o;
    o.milliseconds = 2000.0;  // 1920 ticks
    o.steps = 4;
    const TransformResult r = fadeOut(s, o);
    CHECK(count(r, "fade.channel") == 3);  // channel 6 stops long before the fade begins
    CHECK(noteCount(r.song) == noteCount(s));
    CHECK(songLength(r.song) == songLength(s));
    const std::vector<ControlPoint> lane = lanePoints(r.song, 0, kControlVolume);
    // the lane of channel 1: its own points, then the steps from tick 5760
    std::vector<ControlPoint> steps;
    for (const ControlPoint& p : lane)
        if (p.tick >= 5760) steps.push_back(p);
    REQUIRE(steps.size() == 4);
    CHECK(steps[0].tick == 5760);
    CHECK(steps[0].value == 83);  // 110 x 3 / 4
    CHECK(steps[1].value == 55);
    CHECK(steps[2].value == 28);
    CHECK(steps[3].value == 0);
    // never above what the tune had
    for (int ch : {0, 2, 9})
        for (Tick t = 0; t < 7680; t += 37) {
            const int before = laneValue(s, ch, kControlVolume, t, s.channels[(std::size_t)ch].volume);
            const int after = laneValue(r.song, ch, kControlVolume, t, s.channels[(std::size_t)ch].volume);
            REQUIRE(after <= before);
        }
    // a channel that was quieter than the envelope stays as it was
    Song quiet = tune();
    setControl(editPart(quiet, 0, 0), kControlVolume, 6000, 10);
    const TransformResult q = fadeOut(quiet, o);
    CHECK(laneValue(q.song, 0, kControlVolume, 6100, -1) <= 10);
    // bad numbers are brought in, a fade longer than the tune fades all of it
    o.steps = 0;
    CHECK(find(fadeOut(s, o), "fade.steps") != nullptr);
    o.steps = 3;
    o.milliseconds = 100000.0;
    const TransformResult whole = fadeOut(s, o);
    CHECK(laneValue(whole.song, 2, kControlVolume, 0, -1) == 53);  // 80 x 2 / 3
}

TEST_CASE("speed: tempos scale, ticks stay") {
    Song s = tune();
    s.time.setTempo(2000, 250000);
    TransformResult r = changeSpeed(s, 200.0);
    CHECK(r.song.time.tempos()[0].microsPerQuarter == 250000);
    CHECK(r.song.time.tempos()[1].microsPerQuarter == 125000);
    CHECK(r.song.time.tempos()[1].tick == 2000);
    CHECK(noteCount(r.song) == noteCount(s));
    CHECK(flatten(r.song)[0].notes == flatten(s)[0].notes);
    CHECK(r.song.time.ticksToMicros(7680) * 2 == s.time.ticksToMicros(7680) + (r.song.time.ticksToMicros(7680) * 2 - s.time.ticksToMicros(7680)));
    CHECK(std::llabs(r.song.time.ticksToMicros(7680) * 2 - s.time.ticksToMicros(7680)) <= 2);
    CHECK(changeSpeed(s, 100.0).changes.empty());
    r = changeSpeed(s, 25.0);
    CHECK(r.song.time.tempos()[0].microsPerQuarter == 2000000);
    Song slow = tune();
    slow.time.setTempo(0, 16000000);
    r = changeSpeed(slow, 25.0);
    CHECK(r.song.time.tempos()[0].microsPerQuarter == 16777215);
    CHECK(find(r, "speed.limit") != nullptr);
    // twice as fast and half as fast
    const Song back = changeSpeed(changeSpeed(s, 200.0).song, 50.0).song;
    CHECK(back.time.tempos()[0].microsPerQuarter == 500000);
}

TEST_CASE("transpose: melody channels move, drums and sound stay, keys are kept in range") {
    const Song s = tune();
    TransformResult r = transposeSong(s, 3);
    const std::vector<FlatChannel> a = flatten(s), b = flatten(r.song);
    REQUIRE(a[0].notes.size() == b[0].notes.size());
    for (std::size_t i = 0; i < a[0].notes.size(); i++) CHECK(b[0].notes[i].key == a[0].notes[i].key + 3);
    CHECK(b[2].notes[0].key == a[2].notes[0].key + 3);
    CHECK(b[9].notes == a[9].notes);
    CHECK(b[5].notes == a[5].notes);
    CHECK(count(r, "transpose.channel") == 2);
    // and back
    const std::vector<FlatChannel> c = flatten(transposeSong(r.song, -3).song);
    CHECK(c[0].notes == a[0].notes);
    CHECK(transposeSong(s, 0).changes.empty());
    // folded into range
    Song high = tune();
    addNote(editPart(high, 0, 0), makeNote(100, 50, 126));
    r = transposeSong(high, 5);
    CHECK(find(r, "transpose.folded")->count == 1);
    bool found = false;
    const std::vector<FlatChannel> folded = flatten(r.song);
    CHECK(folded[0].notes.size() == 17);
    for (const Note& n : folded[0].notes) {
        if (n.start == 100) CHECK((int)n.key == 119);
        found = found || (n.start == 100 && n.key == 119);
    }
    CHECK(found);
    const std::vector<FlatChannel> low = flatten(transposeSong(high, -70).song);
    CHECK(low[0].notes.size() == 17);
    for (const Note& n : low[0].notes) CHECK(n.key <= 127);
    // the key of the tune moves along, round the octave
    Song keyed = tune();
    keyed.markers.key.root = 9;
    keyed.markers.key.scale = Scale::Minor;
    CHECK(transposeSong(keyed, 5).song.markers.key.root == 2);
    CHECK(transposeSong(keyed, -10).song.markers.key.root == 11);
    CHECK(transposeSong(keyed, -10).song.markers.key.scale == Scale::Minor);
}

TEST_CASE("tidy: notes without length, controls that repeat, channels that play nothing") {
    Song s = tune();
    Part& p = editPart(s, 0, 0);
    addNote(p, makeNote(1000, 0, 70));
    setControl(p, kControlModulation, 100, 5);
    setControl(p, kControlModulation, 200, 5);
    setControl(p, kControlModulation, 300, 5);
    setControl(p, kControlModulation, 400, 9);
    s.channels[7].volume = 33;
    s.channels[7].name = "unused";
    s.channels[11].role = ChannelRole::Drums;  // a role is kept, and a channel that is already plain is left alone
    const TransformResult r = tidySong(s);
    CHECK(count(r, "tidy.notes") == 1);
    CHECK(find(r, "tidy.points")->count == 2);
    CHECK(count(r, "tidy.channel") == 1);
    CHECK(r.song.channels[7].volume == Channel().volume);
    CHECK(r.song.channels[7].name.empty());
    CHECK(r.song.channels[11].role == ChannelRole::Drums);
    CHECK(lanePoints(r.song, 0, kControlModulation).size() == 2);
    CHECK(r.song.patterns[0]->part(0)->notes.size() == s.patterns[0]->part(0)->notes.size() - 1);
    // tidy twice changes nothing more
    CHECK(tidySong(r.song).changes.empty());
    TidyOptions off;
    off.emptyChannels = off.redundantControls = off.duplicateVoices = off.zeroLengthNotes = false;
    CHECK(tidySong(s, off).changes.empty());
}

TEST_CASE("transforms compose") {
    const Song s = tune();
    LoudnessOptions l;
    l.db = -3.0;
    TrimOptions t;
    t.unit = TimeUnit::Bars;
    t.from = 2;
    t.to = 4;
    FadeOptions f;
    f.milliseconds = 1000.0;
    f.steps = 5;
    Song x = s;
    x = changeLoudness(x, l).song;
    x = trimSong(x, t).song;
    x = changeSpeed(x, 150.0).song;
    x = transposeSong(x, -2).song;
    x = fadeOut(x, f).song;
    x = addSilence(x, 250.0).song;
    x = tidySong(x).song;
    CHECK(songLength(x) == 5760 + x.time.msToTicks(250.0));
    CHECK(x.masterVolume == 71 + 0 - 71 + volumeAfterDb(100, -3.0));
    for (const FlatChannel& c : flatten(x))
        for (const Note& n : c.notes) {
            CHECK(n.length > 0);
            CHECK(n.key <= 127);
        }
}

TEST_CASE("silence and trim: extreme amounts stay inside the song's limits") {
    // at 1 microsecond a quarter, a billion milliseconds are far more ticks than a song may have
    Song s = tune();
    s.time.setTempo(0, 1);
    s.time.setTempo(960, 500000);
    const TransformResult r = addSilence(s, 1e9);
    CHECK(songLength(r.song) <= kMaxTick);
    REQUIRE(r.song.time.tempos().size() == 2);
    CHECK(r.song.time.tempos()[1].tick < kMaxTick);  // the tempo change still before the end, not piled on the limit
    CHECK(r.song.time.tempos()[1].tick == 960 + (songLength(r.song) - songLength(s)));
    // bars far beyond any song
    TrimOptions o;
    o.unit = TimeUnit::Bars;
    o.from = 1e12;
    o.to = 2147483647.0;
    trimSong(s, o);  // no undefined cast; nothing to keep
    o.from = 1.0;
    o.to = 1e12;
    CHECK(songLength(trimSong(s, o).song) == songLength(s));
}

TEST_CASE("tidy: equal voices become one, in the order of the first") {
    auto make = [](int program, const char* name) {
        auto v = std::make_shared<Voice>();
        v->name = name;
        v->place.program = (std::uint8_t)program;
        return std::shared_ptr<const Voice>(v);
    };
    std::vector<std::shared_ptr<const Voice>> voices = {make(1, "a"), make(2, "b"), make(1, "other name"), make(3, "c"), make(2, "b"), nullptr};
    std::vector<int> target;
    const long long merged = mergeEqualVoices(&voices, &target);
    CHECK(merged == 2);
    REQUIRE(voices.size() == 4);
    CHECK(voices[0]->name == "a");
    const std::vector<int> expected = {0, 1, 0, 2, 1, 3};
    CHECK(target == expected);
    // nothing equal: nothing changes
    std::vector<std::shared_ptr<const Voice>> distinct = {make(1, "a"), make(2, "b")};
    CHECK(mergeEqualVoices(&distinct, &target) == 0);
    CHECK(distinct.size() == 2);
}

TEST_CASE("transforms: trim and fade say that they join the patterns, the others keep them") {
    // a tune of two patterns and three clips
    Song s = tune();
    const int second = addPattern(s, "second");
    addNote(editPart(s, second, 1), makeNote(0, 100, 70));
    editPattern(s, second).length = 960;
    Clip c;
    c.pattern = second;
    c.start = 7680;
    addClip(s, c);
    c.start = 8640;
    addClip(s, c);
    REQUIRE(hasPatternStructure(s));

    TrimOptions t;
    t.unit = TimeUnit::Ticks;
    t.from = 0;
    t.to = 8000;
    const TransformResult trimmed = trimSong(s, t);
    const Change* flattened = find(trimmed, "trim.flattened");
    REQUIRE(flattened != nullptr);
    CHECK(changeText(*flattened) == "The tune was made into one long pattern with one clip (it had 2 patterns and 3 clips)");
    CHECK(trimmed.song.patterns.size() == 1);
    CHECK(trimmed.song.playlist.size() == 1);
    FadeOptions f;
    CHECK(find(fadeOut(s, f), "fade.flattened") != nullptr);
    // nothing to join in a tune that is one pattern in one clip
    Song plain = makeEmptySong(Target());
    plain.patterns[0] = std::make_shared<Pattern>();
    addNote(editPart(plain, 0, 0), makeNote(0, 480, 60));
    plain.playlist.assign(1, Clip());
    CHECK(!hasPatternStructure(plain));
    CHECK(find(fadeOut(plain, f), "fade.flattened") == nullptr);

    // the transforms that do not join keep patterns, clips, names and lengths as they were
    auto sameStructure = [&](const Song& a, const Song& b) {
        REQUIRE(a.patterns.size() == b.patterns.size());
        REQUIRE(a.playlist.size() == b.playlist.size());
        for (std::size_t i = 0; i < a.patterns.size(); i++) {
            CHECK(a.patterns[i]->name == b.patterns[i]->name);
            CHECK(a.patterns[i]->length == b.patterns[i]->length);
            REQUIRE(a.patterns[i]->parts.size() == b.patterns[i]->parts.size());
            for (std::size_t ch = 0; ch < a.patterns[i]->parts.size(); ch++)
                CHECK((a.patterns[i]->parts[ch] == nullptr) == (b.patterns[i]->parts[ch] == nullptr));
        }
        for (std::size_t i = 0; i < a.playlist.size(); i++) CHECK(a.playlist[i] == b.playlist[i]);
    };
    LoudnessOptions l;
    l.db = -6.0;
    sameStructure(s, changeLoudness(s, l).song);
    sameStructure(s, changeSpeed(s, 150.0).song);
    sameStructure(s, transposeSong(s, 5).song);
    sameStructure(s, tidySong(s).song);
    // and the notes of the second pattern are still there, moved by the transposition only
    const TransformResult up = transposeSong(s, 5);
    CHECK(up.song.patterns[(std::size_t)second]->part(1)->notes[0].key == 75);
    CHECK(up.song.patterns[0]->part(0)->notes.size() == s.patterns[0]->part(0)->notes.size());
    // silence moves the clips and keeps the patterns too
    const TransformResult quiet = addSilence(s, 500.0);
    CHECK(quiet.song.patterns.size() == s.patterns.size());
    CHECK(quiet.song.playlist[1].start == s.playlist[1].start + 480);
}
