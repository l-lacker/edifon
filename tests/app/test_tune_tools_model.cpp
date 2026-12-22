// Tests of the tune tools' previews: what each transform would do to a copy of the tune, and the numbers the dialog
// shows from it.
#include "doctest.h"

#include <cmath>

#include "app/windows/fit/optimize_job.h"
#include "app/windows/tune_tools/tools_model.h"
#include "core/check/check.h"
#include "core/model/edit.h"
#include "platform/time.h"

using namespace edifon;
using namespace edifon::app::tunetools;
using namespace edifon::core;
namespace fit = edifon::app::fit;

namespace {

// Eight bars of 4/4 at 120 beats a minute (two seconds a bar). Channel 1: a note on the first beat of each bar, and a
// long one from the middle of bar 1 over two and a half bars. Channel 10: drums on every beat of bar 1.
Song tune() {
    Song s = makeEmptySong(Target());
    s.time.setTempoBpm(0, 120.0);
    const Tick bar = 4 * kTicksPerQuarter;
    for (int i = 0; i < 8; i++) {
        Note n;
        n.start = i * bar;
        n.length = kTicksPerQuarter;
        n.key = 60;
        n.velocity = 100;
        addNote(editPart(s, 0, 0), n);
    }
    Note held;
    held.start = kTicksPerQuarter * 2;
    held.length = bar * 5 / 2;
    held.key = 64;
    held.velocity = 90;
    addNote(editPart(s, 0, 0), held);
    s.channels[9].role = ChannelRole::Drums;
    for (int i = 0; i < 4; i++) {
        Note n;
        n.start = i * kTicksPerQuarter;
        n.length = 100;
        n.key = 36;
        n.velocity = 100;
        addNote(editPart(s, 0, 9), n);
    }
    s.channels[0].volume = 100;
    s.masterVolume = 100;
    return s;
}

}  // namespace

TEST_CASE("tune tools: facts about a tune") {
    const Song s = tune();
    CHECK(barCount(s) == 8);
    CHECK(tuneHasNotes(s));
    CHECK(lengthMs(s) == doctest::Approx(16000.0));
    CHECK(nearestBarLine(s, 0) == 1);
    CHECK(nearestBarLine(s, 1919) == 2);
    CHECK(nearestBarLine(s, 900) == 1);
    CHECK(nearestBarLine(s, 1000) == 2);
    CHECK(nearestBarLine(s, 1000000) > 9);  // past the end is not cut back: clampBars does that
    int from = 5, to = 2;
    clampBars(s, &from, &to);
    CHECK(from == 5);
    CHECK(to == 5);
    from = -3;
    to = 99;
    clampBars(s, &from, &to);
    CHECK(from == 1);
    CHECK(to == 8);
    const Song empty = makeEmptySong(Target());
    CHECK(barCount(empty) == 1);  // an empty pattern is one bar
    CHECK_FALSE(tuneHasNotes(empty));
    const Settings d = defaultsFor(s);
    CHECK(d.fromBar == 1);
    CHECK(d.toBar == 8);
    CHECK(d.level == 100);
    CHECK(sameSettings(d, defaultsFor(s)));
    Settings e = d;
    e.semitones = 1;
    CHECK_FALSE(sameSettings(d, e));
}

TEST_CASE("tune tools: the strip holds the notes of every channel, and fewer when there are very many") {
    const Song s = tune();
    CHECK(stripNotes(s, 1000).size() == 13);
    const std::vector<StripNote> few = stripNotes(s, 4);
    CHECK(few.size() <= 5);
    CHECK_FALSE(few.empty());
    CHECK(stripLength(s) == 8 * 1920);
    CHECK(stripLength(makeEmptySong(Target())) == 1920);
}

TEST_CASE("tune tools: loudness by decibels lists every volume it changes") {
    const Song s = tune();
    Settings set;
    set.db = 3.0;
    Preview p = preview(Tool::Loudness, s, set);
    CHECK(p.changes);
    REQUIRE(p.volumes.size() == 1);
    CHECK(p.volumes[0].channel == -1);
    CHECK(p.volumes[0].before == 100);
    CHECK(p.volumes[0].after > 100);
    CHECK(p.result.song.masterVolume == p.volumes[0].after);
    set.db = 0.0;
    p = preview(Tool::Loudness, s, set);
    CHECK_FALSE(p.changes);
    CHECK(p.volumes.empty());
    // to a level
    set.absolute = true;
    set.level = 60;
    p = preview(Tool::Loudness, s, set);
    REQUIRE(p.volumes.size() == 1);
    CHECK(p.volumes[0].after == 60);
    // at the top there is nothing to do, and the limit is not called a change
    Song loud = tune();
    loud.masterVolume = 127;
    set.absolute = false;
    set.db = 6.0;
    p = preview(Tool::Loudness, loud, set);
    CHECK_FALSE(p.changes);
    // an MA-2 keeps its loudness in the channel volumes
    Song ma2 = tune();
    ma2.target.chip = Chip::MA2;
    set.absolute = true;
    set.level = 50;
    p = preview(Tool::Loudness, ma2, set);
    CHECK(p.changes);
    bool channelRow = false;
    for (const VolumeRow& r : p.volumes) channelRow = channelRow || (r.channel == 0 && r.after == 50);
    CHECK(channelRow);
    CHECK(p.result.song.masterVolume == ma2.masterVolume);
}

TEST_CASE("tune tools: a cut keeps the bars asked for and says how many held notes it shortened") {
    const Song s = tune();
    Settings set = defaultsFor(s);
    Preview p = preview(Tool::CutFade, s, set);
    CHECK_FALSE(p.changes);  // nothing asked for
    CHECK(p.msAfter == doctest::Approx(p.msBefore));
    set.cut = true;
    set.fromBar = 2;
    set.toBar = 3;
    p = preview(Tool::CutFade, s, set);
    CHECK(p.changes);
    CHECK(p.msAfter == doctest::Approx(4000.0));
    CHECK(p.shortenedNotes >= 1);  // the long note crosses the start of the kept part
    CHECK(p.droppedNotes >= 1);
    // silence in front lengthens it, a fade out does not
    set.silenceMs = 1000.0;
    p = preview(Tool::CutFade, s, set);
    CHECK(p.msAfter == doctest::Approx(5000.0));
    set.fade = true;
    set.fadeMs = 1500.0;
    set.fadeSteps = 6;
    p = preview(Tool::CutFade, s, set);
    CHECK(p.msAfter == doctest::Approx(5000.0));
    bool fadeSaid = false;
    for (const Change& c : p.result.changes) fadeSaid = fadeSaid || c.code == "fade.range";
    CHECK(fadeSaid);
    // a fade alone
    Settings fadeOnly = defaultsFor(s);
    fadeOnly.fade = true;
    p = preview(Tool::CutFade, s, fadeOnly);
    CHECK(p.changes);
    CHECK(p.msAfter == doctest::Approx(p.msBefore).epsilon(0.01));
    // a range outside the tune changes nothing and says so
    Settings out = defaultsFor(s);
    out.cut = true;
    out.fromBar = 20;
    out.toBar = 30;
    p = preview(Tool::CutFade, s, out);
    CHECK_FALSE(p.changes);
}

TEST_CASE("tune tools: speed shows the new tempo and length") {
    const Song s = tune();
    Settings set;
    set.percent = 200.0;
    Preview p = preview(Tool::Speed, s, set);
    CHECK(p.changes);
    CHECK(p.bpmBefore == doctest::Approx(120.0));
    CHECK(p.bpmAfter == doctest::Approx(240.0));
    CHECK(p.msAfter == doctest::Approx(p.msBefore / 2.0).epsilon(0.01));
    set.percent = 50.0;
    p = preview(Tool::Speed, s, set);
    CHECK(p.bpmAfter == doctest::Approx(60.0));
    CHECK(p.msAfter == doctest::Approx(p.msBefore * 2.0).epsilon(0.01));
}

TEST_CASE("tune tools: transposing leaves the drums and counts notes the chip cannot play") {
    const Song s = tune();
    Settings set;
    set.semitones = 5;
    Preview p = preview(Tool::Transpose, s, set);
    CHECK(p.changes);
    bool drums = false;
    for (const Change& c : p.result.changes) drums = drums || c.channel == 9;
    CHECK_FALSE(drums);
    CHECK(p.result.song.patterns[0]->part(0)->notes[0].key == 65);
    CHECK(p.result.song.patterns[0]->part(9)->notes[0].key == 36);
    CHECK(p.outsideChip == 0);
    set.semitones = 100;  // keys above 127
    p = preview(Tool::Transpose, s, set);
    CHECK(p.outsideChip > 0);
    bool folded = false;
    for (const Change& c : p.result.changes) folded = folded || c.code == "transpose.folded";
    CHECK(folded);
    set.semitones = 0;
    CHECK_FALSE(preview(Tool::Transpose, s, set).changes);
}

TEST_CASE("tune tools: tidying counts what each kind would remove") {
    Song s = tune();
    // a controller point that repeats the one before it, a note with no length, a channel with only a lane
    setControl(editPart(s, 0, 0), kControlVolume, 0, 100);
    setControl(editPart(s, 0, 0), kControlVolume, 480, 100);
    setControl(editPart(s, 0, 5), kControlPan, 0, 64);
    Note none;
    none.start = 960;
    none.length = 0;
    none.key = 70;
    editPart(s, 0, 1).notes.push_back(none);
    const Settings set;
    const Preview p = preview(Tool::Tidy, s, set);
    CHECK(p.changes);
    REQUIRE(p.tidy.size() == 4);
    long long total = 0;
    for (const TidyCount& c : p.tidy) total += c.count;
    CHECK(total >= 3);
    CHECK(p.tidy[3].count == 1);  // the note with no length
    CHECK(p.tidy[1].count >= 1);  // the repeated point
    // with every kind off there is nothing to do
    Settings off;
    off.tidy.emptyChannels = off.tidy.redundantControls = off.tidy.duplicateVoices = off.tidy.zeroLengthNotes = false;
    CHECK_FALSE(preview(Tool::Tidy, s, off).changes);
    // a tidy tune has nothing to remove
    CHECK_FALSE(preview(Tool::Tidy, tune(), set).changes);
}

TEST_CASE("tune tools: the tools have names and the preview is a MIDI file") {
    for (int i = 0; i < kToolCount; i++) {
        CHECK(std::string(toolName((Tool)i)).size() > 2);
        CHECK(std::string(toolSentence((Tool)i)).size() > 10);
        CHECK(std::string(toolUndoLabel((Tool)i)).size() > 2);
    }
    const std::vector<std::uint8_t> midi = midiBytes(tune());
    REQUIRE(midi.size() > 14);
    CHECK(midi[0] == 'M');
    CHECK(midi[1] == 'T');
    CHECK(midi[2] == 'h');
    CHECK(midi[3] == 'd');
}

TEST_CASE("tune tools: the demo tune has something for every tool") {
    const Song s = makeUntidyDemo();
    CHECK(barCount(s) == 8);
    CHECK(tuneHasNotes(s));
    CHECK(preview(Tool::Tidy, s, Settings()).changes);
    Settings cut = defaultsFor(s);
    cut.cut = true;
    cut.fromBar = 3;
    cut.toBar = 5;
    const Preview p = preview(Tool::CutFade, s, cut);
    CHECK(p.changes);
    CHECK(p.shortenedNotes >= 1);
    Settings loud;
    loud.db = -6.0;
    CHECK(preview(Tool::Loudness, s, loud).volumes.size() == 1);
}

TEST_CASE("tune tools: optimising lists its numbers, takes the settings and writes for the chip chosen") {
    Song s = makeEmptySong(Target());
    for (int bar = 0; bar < 8; bar++)
        for (int ch = 0; ch < 6; ch++)
            for (int k = 0; k < 6; k++) {
                Note n;
                n.start = bar * 1920;
                n.length = 1800;
                n.key = (std::uint8_t)(40 + ch * 6 + k);
                n.velocity = 100;
                addNote(editPart(s, 0, ch), n);
            }
    Settings set = defaultsFor(s);
    CHECK(set.target == s.target);
    set.target.chip = Chip::MA2;
    set.maxNotes = 8;
    set.cutToSize = true;
    CHECK_FALSE(optimizeOptions(set).cutToSize);  // nothing to cut to without a size
    const Preview p = preview(Tool::Optimize, s, set);
    CHECK(p.changes);
    CHECK(p.before.polyphony == 36);
    CHECK(p.after.polyphony == 8);
    CHECK(p.result.song.target.chip == Chip::MA2);
    CHECK(polyphonyOf(p.result.song).total == 8);
    Settings other = set;
    other.maxKilobytes = 20;
    CHECK_FALSE(sameSettings(set, other));
    CHECK(optimizeOptions(other).maxBytes == 20 * 1024);
}

TEST_CASE("optimise job: the last request is the one answered, and none after it is cancelled") {
    fit::OptimizeJob job;
    CHECK_FALSE(job.working());
    CHECK_FALSE((bool)job.take());
    fit::OptimizeRequest q;
    q.song = tune();
    q.sized = false;
    for (Chip chip : {Chip::MA2, Chip::MA7, Chip::MA5}) {
        q.target.chip = chip;
        job.ask(q);
    }
    CHECK(job.working());
    std::shared_ptr<const OptimizeResult> r;
    for (int i = 0; i < 1000 && !r; i++) {
        r = job.take();
        if (!r) platform::sleepMs(5);
    }
    REQUIRE((bool)r);
    CHECK(r->song.target.chip == Chip::MA5);
    CHECK_FALSE(job.working());
    job.ask(q);
    job.cancel();
    CHECK_FALSE(job.working());
    platform::sleepMs(50);
    CHECK_FALSE((bool)job.take());
}
