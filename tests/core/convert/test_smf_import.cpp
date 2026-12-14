#include "doctest.h"

#include "convert_test_util.h"
#include "core/convert/text.h"
#include "core/model/edit.h"

using namespace edifon::core;
using namespace converttest;

static const ControlLane* laneOf(const std::vector<FlatChannel>& f, int channel, ControlId control) {
    for (const ControlLane& l : f[(std::size_t)channel].lanes)
        if (l.control == control) return &l;
    return nullptr;
}

TEST_CASE("import: time, title, copyright and the shape of the song") {
    smf::File f = oneTrack(96, {smf::trackName(0, "My tune"), smf::textEvent(0, smf::meta::kCopyright, "(c) me"), smf::tempo(0, 600000),
                                smf::timeSignature(0, 3, 2), smf::tempo(96 * 4, 400000), smf::timeSignature(96 * 6, 6, 3),
                                smf::noteOn(0, 0, 60, 100), smf::noteOff(96, 0, 60, 0), smf::endOfTrack(96 * 7)});
    Findings fin;
    const Song s = importSmf(f, SmfImportOptions(), &fin);
    CHECK(fin.count(Severity::Error) == 0);
    CHECK(s.info.title == "My tune");
    CHECK(s.info.copyright == "(c) me");
    REQUIRE(s.time.tempos().size() == 2);
    CHECK(s.time.tempos()[0].microsPerQuarter == 600000);
    CHECK(s.time.tempos()[1].tick == 4 * 480);
    CHECK(s.time.tempos()[1].microsPerQuarter == 400000);
    REQUIRE(s.time.meters().size() == 2);
    CHECK((s.time.meters()[0].numerator == 3 && s.time.meters()[0].denominator == 4));
    CHECK((s.time.meters()[1].tick == 6 * 480 && s.time.meters()[1].numerator == 6 && s.time.meters()[1].denominator == 8));
    REQUIRE(s.patterns.size() == 1);
    REQUIRE(s.playlist.size() == 1);
    CHECK(s.patterns[0]->name == "My tune");
    CHECK(s.playlist[0].start == 0);
    // the only note ends at tick 480; the first bar is 3/4 = 1440 ticks
    CHECK(s.patterns[0]->length == 1440);
    CHECK(songLength(s) == 1440);
    CHECK(s.channels.size() == 16);
    const std::vector<FlatChannel> fl = flatten(s);
    REQUIRE(fl[0].notes.size() == 1);
    CHECK(fl[0].notes[0].length == 480);
    CHECK(importSmf(oneTrack(480, {}), SmfImportOptions(), nullptr).patterns[0]->name == "Tune");
}

TEST_CASE("import: a division that does not divide 480 is rounded and reported") {
    // 100 ticks per quarter: tick 1 is 4.8 ticks, tick 3 is 14.4
    Findings fin;
    const Song s = importSmf(oneTrack(100, {smf::noteOn(1, 0, 60, 90), smf::noteOff(3, 0, 60, 0)}), SmfImportOptions(), &fin);
    CHECK(fin.has("convert.smf.division_rescaled"));
    const std::vector<FlatChannel> fl = flatten(s);
    REQUIRE(fl[0].notes.size() == 1);
    CHECK(fl[0].notes[0].start == 5);
    CHECK(fl[0].notes[0].length == 14 - 5);

    Findings fin2;
    const Song s2 = importSmf(oneTrack(96, {smf::noteOn(1, 0, 60, 90), smf::noteOff(2, 0, 60, 0)}), SmfImportOptions(), &fin2);
    CHECK(!fin2.has("convert.smf.division_rescaled"));  // 480 / 96 is whole
    CHECK(flatten(s2)[0].notes[0].start == 5);
    // a note that collapses to nothing gets one tick
    const Song s3 = importSmf(oneTrack(3840, {smf::noteOn(1, 0, 60, 90), smf::noteOff(2, 0, 60, 0)}), SmfImportOptions(), nullptr);
    CHECK(flatten(s3)[0].notes[0].length == 1);
}

TEST_CASE("import: SMPTE division goes through real time at 120 beats per minute") {
    smf::File f;
    f.division = smf::Division::perFrame(25, 40);  // 1 ms per tick
    smf::Track t;
    t.events = {smf::tempo(0, 1000000), smf::noteOn(500, 0, 60, 90), smf::noteOff(1000, 0, 60, 0)};
    f.tracks.push_back(t);
    Findings fin;
    const Song s = importSmf(f, SmfImportOptions(), &fin);
    CHECK(fin.has("convert.smf.smpte"));
    CHECK(s.time.tempos().size() == 1);
    CHECK(s.time.tempos()[0].microsPerQuarter == 500000);
    const Note n = flatten(s)[0].notes[0];
    CHECK(n.start == 480);  // 500 ms at 120 bpm is one quarter note
    CHECK(n.length == 480);
}

TEST_CASE("import: no tempo event means 120 beats per minute") {
    Findings fin;
    const Song s = importSmf(oneTrack(480, {smf::noteOn(0, 0, 60, 90), smf::noteOff(480, 0, 60, 0)}), SmfImportOptions(), &fin);
    CHECK(fin.has("convert.smf.no_tempo"));
    CHECK(s.time.tempos().size() == 1);
    CHECK(s.time.microsPerQuarterAt(0) == 500000);
    CHECK(s.time.ticksToMicros(480) == 500000);
}

TEST_CASE("import: channels, drums and names") {
    smf::File f;
    f.format = 1;
    f.division = smf::Division::perQuarter(480);
    smf::Track a, b, c;
    a.events = {smf::trackName(0, "Title"), smf::endOfTrack(0)};
    b.events = {smf::trackName(0, "Lead"), smf::noteOn(0, 2, 60, 90), smf::noteOff(100, 2, 60, 0), smf::endOfTrack(100)};
    c.events = {smf::trackName(0, "Mixed"), smf::noteOn(0, 9, 36, 90), smf::noteOff(100, 9, 36, 0), smf::noteOn(0, 4, 40, 90), smf::noteOff(100, 4, 40, 0), smf::endOfTrack(100)};
    f.tracks = {a, b, c};
    const Song s = importSmf(f);
    CHECK(s.info.title == "Title");
    CHECK(s.channels[2].name == "Lead");
    CHECK(s.channels[9].name.empty());  // its track holds two channels
    CHECK(s.channels[4].name.empty());
    CHECK(s.channels[9].role == ChannelRole::Drums);
    CHECK(!s.channels[9].followsKey);
    CHECK(s.channels[2].role == ChannelRole::Melody);
    CHECK(s.channels[2].followsKey);
    CHECK(s.target.chip == Chip::MA3);
}

TEST_CASE("import: channels the target does not have are dropped with one finding each") {
    std::vector<smf::Event> ev;
    for (int ch = 0; ch < 8; ch++) {
        ev.push_back(smf::noteOn(0, ch, 60, 90));
        ev.push_back(smf::noteOn(0, ch, 62, 90));
        ev.push_back(smf::noteOff(10, ch, 60, 0));
        ev.push_back(smf::noteOff(10, ch, 62, 0));
    }
    SmfImportOptions o;
    o.target.chip = Chip::MA1;
    Findings fin;
    const Song s = importSmf(oneTrack(480, ev), o, &fin);
    CHECK(s.channels.size() == 4);
    int dropped = 0;
    for (const Finding& x : fin.all())
        if (x.code == "convert.smf.channel_dropped") dropped++;
    CHECK(dropped == 4);
    const std::vector<FlatChannel> fl = flatten(s);
    CHECK(fl.size() == 4);
    CHECK(fl[3].notes.size() == 2);
}

TEST_CASE("import: ports give channels above 15") {
    smf::File f;
    f.format = 1;
    f.division = smf::Division::perQuarter(480);
    smf::Track a, b;
    a.events = {smf::noteOn(0, 0, 60, 90), smf::noteOff(10, 0, 60, 0), smf::endOfTrack(10)};
    b.events = {smf::trackName(0, "Port two"), smf::metaEvent(0, smf::meta::kPort, {1}), smf::noteOn(0, 0, 61, 90), smf::noteOff(10, 0, 61, 0),
                smf::noteOn(5, 9, 40, 80), smf::noteOff(15, 9, 40, 0), smf::endOfTrack(15)};
    f.tracks = {a, b};
    SmfImportOptions o;
    o.target.chip = Chip::MA7;
    Findings fin;
    const Song s = importSmf(f, o, &fin);
    CHECK(s.channels.size() == 32);
    const std::vector<FlatChannel> fl = flatten(s);
    CHECK(fl[0].notes.size() == 1);
    REQUIRE(fl[16].notes.size() == 1);
    CHECK(fl[16].notes[0].key == 61);
    CHECK(fl[25].notes.size() == 1);
    CHECK(s.channels[25].role == ChannelRole::Drums);
    CHECK(s.channels[16].role == ChannelRole::Melody);
    CHECK(fin.count(Severity::Warning) == 0);
    // the same file for a 16 channel target loses the second port
    Findings fin2;
    importSmf(f, SmfImportOptions(), &fin2);
    CHECK(fin2.has("convert.smf.channel_dropped"));
}

TEST_CASE("import: notes are paired first in, first out, and every note gets a length") {
    const Song s = importSmf(oneTrack(480, {smf::noteOn(0, 0, 60, 90), smf::noteOn(10, 0, 60, 80), smf::noteOff(20, 0, 60, 0), smf::noteOn(25, 0, 60, 0),
                                            smf::noteOn(30, 0, 62, 70), smf::noteOff(30, 0, 62, 0), smf::noteOff(500, 0, 61, 0),
                                            smf::noteOn(40, 0, 64, 60), smf::endOfTrack(100)}));
    // not sorted by tick on purpose: the reader gives file order, the importer sorts by time
    const Part* p = s.patterns[0]->part(0);
    REQUIRE(p != nullptr);
    REQUIRE(p->notes.size() == 4);
    CHECK((p->notes[0].start == 0 && p->notes[0].length == 20 && p->notes[0].velocity == 90));
    CHECK((p->notes[1].start == 10 && p->notes[1].length == 15 && p->notes[1].velocity == 80));  // ended at 25 by velocity 0
    CHECK((p->notes[2].start == 30 && p->notes[2].key == 62 && p->notes[2].length == 1));        // zero length
    CHECK((p->notes[3].start == 40 && p->notes[3].key == 64));
}

TEST_CASE("import: a note that never ends lasts to the end of the file") {
    Findings fin;
    const Song s = importSmf(oneTrack(480, {smf::noteOn(100, 0, 60, 90), smf::noteOn(120, 1, 61, 90), smf::noteOff(300, 1, 61, 0), smf::noteOff(300, 0, 99, 0), smf::endOfTrack(900)}), SmfImportOptions(), &fin);
    CHECK(fin.has("convert.smf.unterminated_note"));
    CHECK(fin.has("convert.smf.stray_note_off"));
    const Part* p = s.patterns[0]->part(0);
    REQUIRE(p != nullptr);
    CHECK(p->notes[0].length == 800);
}

TEST_CASE("import: voice, volume and pan before the first note are the channel's, later ones are not") {
    const Song s = importSmf(oneTrack(480, {smf::controller(0, 3, 0, 5), smf::controller(0, 3, 32, 2), smf::programChange(0, 3, 40), smf::controller(0, 3, 7, 80),
                                            smf::controller(0, 3, 10, 20), smf::controller(0, 3, 11, 90), smf::controller(0, 3, 101, 0), smf::controller(0, 3, 100, 0),
                                            smf::controller(0, 3, 6, 12), smf::noteOn(100, 3, 60, 90),
                                            smf::controller(100, 3, 7, 70),             // at the first note: still the starting state
                                            smf::controller(200, 3, 7, 60), smf::controller(300, 3, 10, 100), smf::controller(300, 3, 11, 50),
                                            smf::programChange(400, 3, 41), smf::controller(500, 3, 0, 6), smf::programChange(500, 3, 42),
                                            smf::noteOff(600, 3, 60, 0)}));
    const Channel& c = s.channels[3];
    CHECK(c.voice == VoiceRef::preset(5, 2, 40));
    CHECK(c.volume == 70);
    CHECK(c.pan == 20);
    CHECK(c.expression == 90);
    CHECK(c.bendRange == 12);
    const std::vector<FlatChannel> fl = flatten(s);
    const ControlLane* vol = laneOf(fl, 3, kControlVolume);
    REQUIRE(vol != nullptr);
    REQUIRE(vol->points.size() == 1);
    CHECK((vol->points[0].tick == 200 && vol->points[0].value == 60));
    REQUIRE(laneOf(fl, 3, kControlPan) != nullptr);
    CHECK(laneOf(fl, 3, kControlPan)->points[0].value == 100);
    CHECK(laneOf(fl, 3, kControlExpression)->points[0].value == 50);
    CHECK(laneOf(fl, 3, kControlBankMsb) == nullptr);
    REQUIRE(fl[3].voiceChanges.size() == 2);
    CHECK((fl[3].voiceChanges[0].tick == 400 && fl[3].voiceChanges[0].voice == VoiceRef::preset(5, 2, 41)));
    CHECK((fl[3].voiceChanges[1].tick == 500 && fl[3].voiceChanges[1].voice == VoiceRef::preset(6, 2, 42)));
}

TEST_CASE("import: modulation, hold, pitch bend, pressure and tuning become lanes") {
    Findings fin;
    const Song s = importSmf(oneTrack(480, {smf::noteOn(0, 0, 60, 90),
                                            smf::controller(10, 0, 1, 33), smf::controller(10, 0, 64, 127), smf::pitchBend(20, 0, 0), smf::pitchBend(30, 0, 16383),
                                            smf::pitchBend(40, 0, 8192), smf::channelPressure(50, 0, 77),
                                            smf::controller(60, 0, 101, 0), smf::controller(60, 0, 100, 0), smf::controller(60, 0, 6, 7),
                                            smf::controller(70, 0, 100, 1), smf::controller(70, 0, 6, 64), smf::controller(70, 0, 38, 5),
                                            smf::controller(80, 0, 100, 2), smf::controller(80, 0, 6, 70), smf::controller(80, 0, 38, 99),
                                            smf::controller(90, 0, 101, 127), smf::controller(90, 0, 100, 127),
                                            smf::controller(91, 0, 6, 1),                // no parameter selected: dropped
                                            smf::controller(92, 0, 91, 40), smf::controller(93, 0, 121, 0), smf::keyPressure(94, 0, 60, 10),
                                            smf::noteOff(100, 0, 60, 0)}),
                                  SmfImportOptions(), &fin);
    const std::vector<FlatChannel> fl = flatten(s);
    CHECK(laneOf(fl, 0, kControlModulation)->points[0].value == 33);
    CHECK(laneOf(fl, 0, kControlHold)->points[0].value == 127);
    const ControlLane* bend = laneOf(fl, 0, kControlPitchBend);
    REQUIRE(bend != nullptr);
    REQUIRE(bend->points.size() == 3);
    CHECK(bend->points[0].value == -8192);
    CHECK(bend->points[1].value == 8191);
    CHECK(bend->points[2].value == 0);
    CHECK(laneOf(fl, 0, kControlChannelPressure)->points[0].value == 77);
    CHECK((laneOf(fl, 0, kControlBendRange)->points[0].tick == 60 && laneOf(fl, 0, kControlBendRange)->points[0].value == 7));
    CHECK(laneOf(fl, 0, kControlFineTune)->points[0].value == (64 << 7 | 5) - 8192);
    REQUIRE(laneOf(fl, 0, kControlFineTune)->points.size() == 1);  // the two data bytes at one tick are one point
    CHECK(laneOf(fl, 0, kControlCoarseTune)->points[0].value == 6);
    CHECK(s.channels[0].bendRange == 2);
    int found = 0;
    for (const Finding& x : fin.all())
        if (x.code == "convert.smf.controllers_dropped") {
            found++;
            CHECK(x.detail.find("4 ") == 0);  // data entry with nothing selected, controller 91, controller 121, key pressure
        }
    CHECK(found == 1);
}

TEST_CASE("import: system exclusive") {
    const std::vector<std::uint8_t> gm = {0x7E, 0x7F, 0x09, 0x01, 0xF7};
    const std::vector<std::uint8_t> gs = {0x41, 0x10, 0x42, 0x12, 0x40, 0x00, 0x7F, 0x00, 0x41, 0xF7};
    const std::vector<std::uint8_t> xg = {0x43, 0x10, 0x4C, 0x00, 0x00, 0x7E, 0x00, 0xF7};
    const std::vector<std::uint8_t> master = {0x7F, 0x7F, 0x04, 0x01, 0x00, 0x55, 0xF7};
    const std::vector<std::uint8_t> other = {0x43, 0x10, 0x4C, 0x08, 0x00, 0x07, 0x40, 0xF7};
    Findings fin;
    const Song s = importSmf(oneTrack(480, {smf::sysEx(0, 0xF0, gm), smf::sysEx(0, 0xF0, gs), smf::sysEx(0, 0xF0, xg), smf::sysEx(0, 0xF0, master),
                                            smf::sysEx(480, 0xF0, other), smf::sysEx(480, 0xF7, {0x01, 0xF7})}), SmfImportOptions(), &fin);
    CHECK(s.masterVolume == 0x55);
    CHECK(fin.has("convert.smf.reset_dropped"));
    CHECK(fin.has("convert.smf.sysex_kept"));
    const Part* p = s.patterns[0]->part(0);
    REQUIRE(p != nullptr);
    REQUIRE(p->raw.size() == 2);
    CHECK(p->raw[0].tick == 480);
    CHECK(p->raw[0].bytes[0] == 0xF0);
    CHECK(p->raw[0].bytes.size() == other.size() + 1);
    CHECK(p->raw[1].bytes[0] == 0xF7);
}

TEST_CASE("import: START and STOP markers") {
    const Song s = importSmf(oneTrack(480, {smf::textEvent(960, smf::meta::kCuePoint, "START"), smf::textEvent(3840, smf::meta::kMarker, "STOP"),
                                            smf::textEvent(10, smf::meta::kCuePoint, "start"), smf::noteOn(960, 0, 60, 90), smf::noteOff(3000, 0, 60, 0)}));
    CHECK(s.markers.start == 960);
    CHECK(s.markers.stop == 3840);
    const Song none = importSmf(oneTrack(480, {smf::noteOn(0, 0, 60, 90), smf::noteOff(10, 0, 60, 0)}));
    CHECK(none.markers.start == 0);
    CHECK(none.markers.stop == -1);
}

TEST_CASE("import: meta events without a place in the song are counted") {
    Findings fin;
    importSmf(oneTrack(480, {smf::textEvent(0, smf::meta::kLyric, "la"), smf::keySignature(0, 2, false), smf::sequencerSpecific(0, {1, 2}), smf::endOfTrack(0)}), SmfImportOptions(), &fin);
    bool found = false;
    for (const Finding& x : fin.all())
        if (x.code == "convert.smf.meta_dropped") {
            found = true;
            CHECK(x.detail.find("3 ") == 0);
        }
    CHECK(found);
}

TEST_CASE("import: the XF header gives the title when no track is named") {
    const Song s = importSmf(oneTrack(480, {smf::textEvent(0, smf::meta::kText, "XFln:L1:Song Name:Composer:::::")}));
    CHECK(s.info.title == "Song Name");
}

TEST_CASE("import: format 2 takes the first track, a conductor-only file gives an empty song") {
    smf::File f;
    f.format = 2;
    f.division = smf::Division::perQuarter(480);
    smf::Track a, b;
    a.events = {smf::noteOn(0, 0, 60, 90), smf::noteOff(10, 0, 60, 0)};
    b.events = {smf::noteOn(0, 1, 61, 90), smf::noteOff(10, 1, 61, 0)};
    f.tracks = {a, b};
    Findings fin;
    const Song s = importSmf(f, SmfImportOptions(), &fin);
    CHECK(fin.has("convert.smf.format2"));
    CHECK(flatten(s)[0].notes.size() == 1);
    CHECK(flatten(s)[1].notes.empty());

    smf::File c = oneTrack(480, {smf::tempo(0, 400000), smf::timeSignature(0, 2, 2), smf::endOfTrack(0)}, 1);
    const Song e = importSmf(c);
    CHECK(e.patterns[0]->length == 960);  // one bar of 2/4
    CHECK(e.time.microsPerQuarterAt(0) == 400000);
    for (const FlatChannel& ch : flatten(e)) CHECK(ch.notes.empty());

    const Song nothing = importSmf(smf::File());
    CHECK(nothing.channels.size() == 16);
    CHECK(nothing.patterns.size() == 1);
}

TEST_CASE("import: text is kept byte for byte") {
    std::vector<std::uint8_t> sjis = {0x83, 0x65, 0x83, 0x58, 0x83, 0x67};
    const std::string utf8 = latin1ToUtf8(sjis);
    bool lossy = false;
    CHECK(utf8ToLatin1(utf8, &lossy) == sjis);
    CHECK(!lossy);
    utf8ToLatin1(std::string("\xE3\x81\x82"), &lossy);  // a character above U+00FF
    CHECK(lossy);
}

TEST_CASE("import: running status in a real file") {
    std::vector<std::uint8_t> body = {0x00, 0x90, 0x3C, 0x64, 0x10, 0x3E, 0x64, 0x10, 0x3C, 0x00, 0x00, 0x3E, 0x00, 0x00, 0xFF, 0x2F, 0x00};
    std::vector<std::uint8_t> b = {'M', 'T', 'h', 'd', 0, 0, 0, 6, 0, 0, 0, 1, 0x01, 0xE0, 'M', 'T', 'r', 'k', 0, 0, 0, (std::uint8_t)body.size()};
    b.insert(b.end(), body.begin(), body.end());
    const Song s = importSmf(smf::read(edifon::core::ByteSpan(b)));
    const Part* p = s.patterns[0]->part(0);
    REQUIRE(p != nullptr);
    REQUIRE(p->notes.size() == 2);
    CHECK((p->notes[0].start == 0 && p->notes[0].length == 32));
    CHECK((p->notes[1].start == 16 && p->notes[1].length == 16));
}
