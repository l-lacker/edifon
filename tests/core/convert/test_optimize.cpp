// The optimiser (core/convert/optimize.h, docs/spec/fit.md 7) and the polyphony policy KeepMelody.
#include "doctest.h"

#include <set>
#include <string>
#include <vector>

#include "core/check/check.h"
#include "core/convert/optimize.h"
#include "core/convert/smaf_export.h"
#include "core/model/compare.h"
#include "core/model/edit.h"

using namespace edifon::core;

namespace {

Target targetOf(Chip chip) {
    Target t;
    t.chip = chip;
    return t;
}

// 125 beats per minute, where one tick is one millisecond; a bar of 4/4 is 1920 ticks of it
Song emptySong(Chip chip) {
    Song s = makeEmptySong(targetOf(chip));
    s.time.setTempoBpm(0, 125.0);
    return s;
}

void put(Song& s, int channel, Tick start, Tick length, int key, int velocity = 100) {
    Note n;
    n.start = start;
    n.length = length;
    n.key = (std::uint8_t)key;
    n.velocity = (std::uint8_t)velocity;
    addNote(editPart(s, 0, channel), n);
}

const Change* find(const std::vector<Change>& changes, const std::string& code) {
    for (const Change& c : changes)
        if (c.code == code) return &c;
    return nullptr;
}

long long sizeOf(const Song& s) { return (long long)exportSmaf(s).size(); }

// A tune far over an MA-3: chords on six channels, a doubled lead, drums, curves on every channel.
Song heavySong(int bars) {
    Song s = emptySong(Chip::MA7);
    const Tick bar = s.time.tickOfBar(2) - s.time.tickOfBar(1);
    for (int c = 0; c < 6; c++) s.channels[(std::size_t)c].voice = VoiceRef::preset(0, 0, c < 2 ? 80 : 40 + c);
    s.channels[9].role = ChannelRole::Drums;
    for (int b = 0; b < bars; b++) {
        const Tick t = b * bar;
        for (int e = 0; e < 8; e++)
            for (int c = 0; c < 2; c++) put(s, c, t + e * bar / 8, bar / 8, 72 + (b * 5 + e * 7) % 12, c == 0 ? 120 : 90);
        for (int c = 2; c < 6; c++)
            for (int k : {48, 52, 55, 60, 64, 67}) put(s, c, t, bar, k + b % 4, 60);
        for (int e = 0; e < 4; e++) put(s, 9, t + e * bar / 4, 100, e % 2 == 0 ? 36 : 38, 110);
        for (int c = 0; c < 6; c++) {
            Part& p = editPart(s, 0, c);
            for (Tick x = 0; x < bar; x += 10) {
                setControl(p, kControlPitchBend, t + x, (int)((x * 37) % 4000) - 2000);
                setControl(p, kControlExpression, t + x, 60 + (int)(x / 10) % 60);
            }
        }
    }
    return s;
}

}  // namespace

TEST_CASE("fit: keep the melody drops the inner notes of a chord first") {
    Song s = emptySong(Chip::MA7);
    // 20 notes on an MA-3 of 16: a melody above chords, a bass below, all as loud
    put(s, 0, 0, 1000, 84);
    put(s, 1, 0, 1000, 36);
    for (int i = 0; i < 18; i++) put(s, 2 + i / 6, 0, 1000, 48 + i);
    FitOptions o;
    o.polyphonyPolicy = PolyphonyPolicy::KeepMelody;
    const FitResult r = fitSong(s, targetOf(Chip::MA3), o);
    const std::vector<FlatChannel> f = flatten(r.song);
    REQUIRE(f[0].notes.size() == 1);
    REQUIRE(f[1].notes.size() == 1);
    CHECK(f[0].notes[0].length == 1000);
    CHECK(f[1].notes[0].length == 1000);
    CHECK(polyphonyOf(r.song).total <= limitsOf(targetOf(Chip::MA3)).fmVoices);
    o.maxNotes = 5;
    CHECK(polyphonyOf(fitSong(s, targetOf(Chip::MA3), o).song).total <= 5);
}

TEST_CASE("optimise: empty bars at the start and the end go, a pause inside stays") {
    Song s = emptySong(Chip::MA3);
    const Tick bar = s.time.tickOfBar(2) - s.time.tickOfBar(1);
    put(s, 0, 2 * bar + 100, 200, 60);
    put(s, 0, 6 * bar, 200, 60);
    editPattern(s, 0).length = 12 * bar;
    const OptimizeResult r = optimizeSong(s, targetOf(Chip::MA3));
    CHECK(find(r.changes, "optimize.rests.start") != nullptr);
    CHECK(find(r.changes, "optimize.rests.end") != nullptr);
    const std::vector<Note> n = flatten(r.song)[0].notes;
    REQUIRE(n.size() == 2);
    CHECK(n[0].start == 100);
    CHECK(n[1].start == 4 * bar);
    CHECK(songLength(r.song) == 5 * bar);
    OptimizeOptions keep;
    keep.rests = false;
    CHECK(flatten(optimizeSong(s, targetOf(Chip::MA3), keep).song)[0].notes[0].start == 2 * bar + 100);
}

TEST_CASE("optimise: a note ends the one before it on its key") {
    Song s = emptySong(Chip::MA5);
    put(s, 0, 0, 700, 60);
    put(s, 0, 500, 500, 60);
    put(s, 0, 500, 500, 64);
    const OptimizeResult r = optimizeSong(s, targetOf(Chip::MA5));
    CHECK(find(r.changes, "optimize.overlaps.ended") != nullptr);
    CHECK(flatten(r.song)[0].notes[0].length == 500);
    CHECK(flatten(r.song)[0].notes.size() == 3);
}

TEST_CASE("optimise: an MA-2 tune has no more voices than its file") {
    Song s = emptySong(Chip::MA5);
    for (int c = 0; c < 15; c++) {
        const int ch = c < 9 ? c : c + 1;
        s.channels[(std::size_t)ch].voice = VoiceRef::preset(0, 0, c * 8);
        put(s, ch, c * 200, 200, 60);
    }
    s.channels[9].role = ChannelRole::Drums;
    for (int k = 0; k < 6; k++) put(s, 9, 4000 + k * 200, 100, 36 + k);
    const OptimizeResult r = optimizeSong(s, targetOf(Chip::MA2));
    CHECK(find(r.changes, "optimize.voices.merged") != nullptr);
    std::set<int> voices;
    const std::vector<FlatChannel> f = flatten(r.song);
    std::size_t notes = 0;
    for (std::size_t c = 0; c < f.size(); c++) {
        notes += f[c].notes.size();
        for (const Note& n : f[c].notes) voices.insert(r.song.channels[c].role == ChannelRole::Drums ? 1000 + n.key : r.song.channels[c].voice.program);
    }
    CHECK(voices.size() <= 16);
    CHECK(notes == 21);  // every note still plays
    for (const Issue& i : checkSong(r.song)) CHECK(i.code != "check.voices.count");
}

TEST_CASE("optimise: a heavy tune goes under every limit of the chip, and once is enough") {
    const Song s = heavySong(8);
    for (Chip chip : {Chip::MA2, Chip::MA3, Chip::MA5, Chip::MA7}) {
        CAPTURE((int)chip);
        const OptimizeResult r = optimizeSong(s, targetOf(chip));
        const TargetLimits l = limitsOf(targetOf(chip));
        CHECK(r.after.controls < r.before.controls * 2 / 3);
        if (l.densityAverageMax != kUnknown) CHECK(r.after.averageDensity <= l.densityAverageMax);
        if (l.densityPeakMax != kUnknown) CHECK(r.after.peakDensity <= l.densityPeakMax);
        for (const Issue& i : checkSong(r.song)) {
            CAPTURE(i.code);
            CHECK(i.severity != CheckSeverity::Error);
        }
        // the lead is whole: the melody is what stays
        std::set<Tick> starts;
        for (const FlatChannel& f : flatten(r.song))
            for (const Note& n : f.notes)
                if (n.key >= 72) starts.insert(n.start);
        CHECK(starts.size() == 64);
        const OptimizeResult again = optimizeSong(r.song, targetOf(chip));
        CHECK(again.after.notes == r.after.notes);
        CHECK(again.after.controls == r.after.controls);
    }
}

TEST_CASE("optimise: a size asked for is met, by a cut only when it is allowed") {
    const Song s = heavySong(16);
    OptimizeOptions o;
    o.fileBytes = sizeOf;
    const OptimizeResult free = optimizeSong(s, targetOf(Chip::MA3), o);
    REQUIRE(free.after.fileBytes > 2000);
    CHECK(!free.tooBig);
    o.maxBytes = free.after.fileBytes * 3 / 4;
    const OptimizeResult tight = optimizeSong(s, targetOf(Chip::MA3), o);
    CHECK(tight.after.fileBytes < free.after.fileBytes);
    CHECK(tight.level > 1);
    o.maxBytes = 1500;
    CHECK(optimizeSong(s, targetOf(Chip::MA3), o).tooBig);
    o.cutToSize = true;
    const OptimizeResult cut = optimizeSong(s, targetOf(Chip::MA3), o);
    CHECK(!cut.tooBig);
    CHECK(cut.after.fileBytes <= 1500);
    CHECK(sizeOf(cut.song) == cut.after.fileBytes);
    CHECK(find(cut.changes, "optimize.size.cut") != nullptr);
}

TEST_CASE("optimise: a light tune is left as it is") {
    Song s = emptySong(Chip::MA3);
    for (int i = 0; i < 8; i++) put(s, 0, i * 250, 250, 60 + i);
    const OptimizeResult r = optimizeSong(s, targetOf(Chip::MA3));
    CHECK(r.changes.empty());
    CHECK(songsEqual(r.song, s));
    const Song empty = emptySong(Chip::MA3);
    CHECK(optimizeSong(empty, targetOf(Chip::MA2)).after.notes == 0);
}

TEST_CASE("optimise: MA-3 takes the mode of 32 notes when the mode of 16 loses much, and only then") {
    const Song heavy = heavySong(4);
    const OptimizeResult r = optimizeSong(heavy, targetOf(Chip::MA3));
    CHECK(r.song.target.fmMode == 1);
    CHECK(find(r.changes, "optimize.target.two_operators") != nullptr);
    OptimizeOptions off;
    off.twoOperators = false;
    const OptimizeResult one = optimizeSong(heavy, targetOf(Chip::MA3), off);
    CHECK(one.song.target.fmMode == 0);
    CHECK(one.after.notes < r.after.notes);

    Song light = emptySong(Chip::MA3);
    for (int i = 0; i < 32; i++) put(light, 0, i * 240, 200, 60 + i % 12);
    CHECK(optimizeSong(light, targetOf(Chip::MA3)).song.target.fmMode == 0);

    // a phone that plays no more than 8 notes gains nothing by it
    OptimizeOptions few;
    few.fit.maxNotes = 8;
    CHECK(optimizeSong(heavy, targetOf(Chip::MA3), few).song.target.fmMode == 0);
}

TEST_CASE("fit: a long note that gives way at once goes, a short one is cut") {
    Song s = emptySong(Chip::MA3);
    FitOptions o;
    o.polyphonyPolicy = PolyphonyPolicy::KeepMelody;
    o.maxNotes = 4;
    for (int k : {60, 64, 67, 72}) put(s, 0, 0, 1920, k, k == 64 ? 40 : 100);
    put(s, 1, 100, 480, 36, 110);
    for (int k : {60, 64, 67, 72}) put(s, 0, 3840, 200, k, k == 64 ? 40 : 100);
    put(s, 1, 3940, 480, 36, 110);
    const std::vector<FlatChannel> f = flatten(fitSong(s, targetOf(Chip::MA3), o).song);
    int first = 0, second = 0;
    for (const Note& n : f[0].notes) {
        if (n.start == 0) first++;
        else second++;
        if (n.start == 0) CHECK(n.length == 1920);
    }
    CHECK(first == 3);
    CHECK(second == 4);
}

TEST_CASE("fit: on a chip without a pedal the notes last until it goes up") {
    Song s = emptySong(Chip::MA3);
    put(s, 0, 0, 240, 60);      // the pedal is down when its key goes up
    put(s, 0, 480, 240, 64);
    put(s, 0, 720, 240, 60);    // the same key again: ends the first
    put(s, 0, 1200, 240, 67);   // the pedal is up
    Part& p = editPart(s, 0, 0);
    setControl(p, kControlHold, 120, 127);
    setControl(p, kControlHold, 1100, 0);
    setControl(p, kControlHold, 1440, 127);
    const FitResult r = fitSong(s, targetOf(Chip::MA2));
    std::vector<Tick> ends;
    const std::vector<FlatChannel> flat = flatten(r.song);
    for (const Note& n : flat[0].notes) ends.push_back(n.end());
    CHECK(ends == std::vector<Tick>{720, 1100, 1100, 1440});
    REQUIRE(find(r.changes, "fit.pedal.longer") != nullptr);
    CHECK(find(r.changes, "fit.pedal.longer")->count == 3);
    // MA-3 has the pedal
    CHECK(find(fitSong(s, targetOf(Chip::MA3)).changes, "fit.pedal.longer") == nullptr);
}
