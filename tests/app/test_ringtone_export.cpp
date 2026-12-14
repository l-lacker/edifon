// Tests of the ringtone page's plan: the file is made on a copy, what stops it is said first, and what a ringtone
// cannot keep of a tune is found.
#include "doctest.h"

#include "app/windows/export/ringtone_export.h"
#include "core/model/edit.h"
#include "core/presets.h"
#include "core/model/sample.h"

using namespace edifon;
using namespace edifon::app::exporting;
using namespace edifon::core;

namespace {

Song tune(Chip chip = Chip::MA3) {
    Target t;
    t.chip = chip;
    Song s = makeEmptySong(t);
    s.time.setTempoBpm(0, 125.0);
    for (int i = 0; i < 16; i++) {
        Note n;
        n.start = i * kTicksPerQuarter;
        n.length = kTicksPerQuarter / 2;
        n.key = (std::uint8_t)(60 + i % 7);
        n.velocity = 100;
        addNote(editPart(s, 0, 0), n);
    }
    s.info.title = "Demo";
    return s;
}

}  // namespace

TEST_CASE("ringtone export: the plan is the file that would be written") {
    const Song s = tune();
    const RingtonePlan p = planRingtone(s, RingtoneOptions());
    REQUIRE(p.ok);
    CHECK_FALSE(p.phrase);
    REQUIRE(p.bytes.size() > 40);
    CHECK(p.bytes[0] == 'M');
    CHECK(p.bytes[1] == 'M');
    CHECK(p.bytes[2] == 'M');
    CHECK(p.bytes[3] == 'D');
    CHECK(p.report.fileBytes == p.bytes.size());
    CHECK(p.seconds == doctest::Approx(7.68).epsilon(0.02));  // sixteen beats at 125 a minute
    CHECK(p.sizeLimit == 256000);  // the MA-3's largest file
    CHECK_FALSE(p.tooBig());
    CHECK(p.fill() > 0.0);
    CHECK(p.fill() < 0.1);
    CHECK(p.errors.empty());
    // the song itself is not touched
    CHECK_FALSE(s.target.compress);
}

TEST_CASE("ringtone export: a chip with no known limit has no bar to fill") {
    const RingtonePlan p = planRingtone(tune(Chip::MA2), RingtoneOptions());
    CHECK(p.sizeLimit == -1);
    CHECK(p.fill() == 0.0);
}

TEST_CASE("ringtone export: a text that the chosen code cannot hold is an error said before the button") {
    Song s = tune();
    s.info.title = "\xD0\x9C\xD0\xB5\xD0\xBB\xD0\xBE\xD0\xB4\xD0\xB8\xD1\x8F";  // Russian: Latin-1 cannot write it
    RingtoneOptions o;
    o.textCode = TextCode::Latin1;
    const RingtonePlan p = planRingtone(s, o);
    CHECK_FALSE(p.ok);
    REQUIRE_FALSE(p.errors.empty());
    CHECK(p.errors[0].find("character code") != std::string::npos);
    // UTF-8 holds it
    o.textCode = TextCode::Utf8;
    CHECK(planRingtone(s, o).ok);
    o.textCode = TextCode::Automatic;
    CHECK(planRingtone(s, o).ok);
}

TEST_CASE("ringtone export: silenced channels are written only when asked") {
    Song s = tune();
    for (int i = 0; i < 16; i++) {
        Note n;
        n.start = i * kTicksPerQuarter;
        n.length = kTicksPerQuarter / 2;
        n.key = (std::uint8_t)(48 + i % 5);
        n.velocity = 100;
        addNote(editPart(s, 0, 1), n);
    }
    s.channels[1].muted = true;
    RingtoneOptions without;
    RingtoneOptions with;
    with.silencedChannels = true;
    const RingtonePlan a = planRingtone(s, without), b = planRingtone(s, with);
    REQUIRE(a.ok);
    REQUIRE(b.ok);
    CHECK(a.bytes.size() < b.bytes.size());
    // the song keeps its muted channel's notes
    CHECK(s.patterns[0]->part(1) != nullptr);
    const Song copy = songForRingtone(s, without);
    CHECK(copy.patterns[0]->part(1) == nullptr);
    CHECK(songForRingtone(s, with).patterns[0]->part(1) != nullptr);
}

TEST_CASE("ringtone export: compression is for the MA-3 and is said where it does nothing") {
    RingtoneOptions o;
    o.compress = true;
    const RingtonePlan ma3 = planRingtone(tune(), o);
    REQUIRE(ma3.ok);
    CHECK(ma3.bytes.size() != planRingtone(tune(), RingtoneOptions()).bytes.size());
    const RingtonePlan ma5 = planRingtone(tune(Chip::MA5), o);
    CHECK(ma5.ok);
    bool said = false;
    for (const std::string& n : ma5.notes) said = said || n.find("Compression is only for the MA-3") != std::string::npos;
    CHECK(said);
}

TEST_CASE("ringtone export: a phrase tune is written as a sound effect") {
    Song s = tune();
    s.target.phrase = 1;
    const RingtonePlan p = planRingtone(s, RingtoneOptions());
    CHECK(p.phrase);
    CHECK(p.bytes.size() > 20);
}

TEST_CASE("ringtone export: the writer's findings are sentences") {
    core::Finding f;
    f.code = "convert.smaf.text_code";
    CHECK(findingSentence(f).find("character code") != std::string::npos);
    f.code = "some.new.code";
    f.detail = "details";
    CHECK(findingSentence(f) == "some.new.code: details");
    for (const char* code : {"convert.smaf.ma1_not_written", "convert.smaf.no_voice", "convert.smaf.too_many_voices", "convert.smaf.dropped", "convert.smaf.timebase",
                             "convert.smaf.time_moved", "convert.smaf.gate_clamped", "convert.smaf.part_dropped", "convert.smaf.copy_status",
                             "convert.phrase.channel_dropped", "convert.phrase.text_lossy"}) {
        core::Finding g;
        g.code = code;
        CHECK(findingSentence(g).find("convert.") == std::string::npos);
    }
}

TEST_CASE("ringtone export: what a ringtone cannot keep of a tune") {
    Song s = tune();
    CHECK(projectOnlyThings(s).empty());
    s.channels[0].name = "Lead";
    std::vector<const char*> t = projectOnlyThings(s);
    REQUIRE(t.size() == 1);
    CHECK(std::string(t[0]) == "channel names and colours");
    addPattern(s, "Second");
    Clip c;
    c.pattern = 1;
    c.start = 1920;
    s.playlist.push_back(c);
    t = projectOnlyThings(s);
    CHECK(t.size() == 2);
    s.channels[9].drumLines = {40};
    t = projectOnlyThings(s);
    CHECK(t.size() == 3);
}

TEST_CASE("ringtone export: the text codes") {
    CHECK(codeTypeOf(TextCode::Automatic) == -1);
    CHECK(codeTypeOf(TextCode::Latin1) == 1);
    CHECK(codeTypeOf(TextCode::ShiftJis) == 0);
    CHECK(codeTypeOf(TextCode::Utf8) == 0x23);
    for (int i = 0; i < kTextCodeCount; i++) CHECK(std::string(textCodeName((TextCode)i)).size() > 3);
}

TEST_CASE("ringtone export: the same sentence is said once") {
    Song s = tune(Chip::MA2);
    // three channels on a voice that MA-2 cannot write without a definition give the same error three times
    for (int ch = 1; ch < 4; ch++) {
        Note n;
        n.start = 0;
        n.length = kTicksPerQuarter;
        n.key = 60;
        n.velocity = 100;
        addNote(editPart(s, 0, ch), n);
        s.channels[(std::size_t)ch].voice = VoiceRef::preset(124, 0, 59);
    }
    const RingtonePlan p = planRingtone(s, RingtoneOptions());
    for (std::size_t i = 0; i < p.errors.size(); i++)
        for (std::size_t j = i + 1; j < p.errors.size(); j++) CHECK(p.errors[i] != p.errors[j]);
    for (std::size_t i = 0; i < p.notes.size(); i++)
        for (std::size_t j = i + 1; j < p.notes.size(); j++) CHECK(p.notes[i] != p.notes[j]);
}

TEST_CASE("ringtone export: a recorded sound that did not reach the file is said, not silently dropped") {
    Song s = tune();
    Sample smp;
    smp.name = "Kick";
    smp.sound.rate = 8000;
    smp.sound.channels = 1;
    smp.sound.samples.assign(4000, 1000);
    addSample(s, smp);
    const RingtonePlan p = planRingtone(s, RingtoneOptions());
    REQUIRE(p.ok);
    CHECK(p.sounds == 1);
    if (p.soundBytes == 0) {
        bool said = false;
        for (const std::string& n : p.notes) said = said || n.find("recorded sound") != std::string::npos;
        CHECK(said);
    }
}

TEST_CASE("ringtone export: names the program gave by itself are not something a ringtone loses") {
    Song s = tune();
    s.channels[0].name = "Sound";
    CHECK(projectOnlyThings(s).empty());
    s.channels[0].name = "Sounds";
    CHECK(projectOnlyThings(s).empty());
    s.channels[0].name = core::voiceLabel(s, s.channels[0].voice);
    CHECK(projectOnlyThings(s).empty());
    s.channels[0].name = "My lead";
    CHECK(projectOnlyThings(s).size() == 1);
}
