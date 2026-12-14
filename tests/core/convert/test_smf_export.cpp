#include "doctest.h"

#include "convert_test_util.h"
#include "core/model/edit.h"
#include "core/smf/smf_test_util.h"

using namespace edifon::core;
using namespace converttest;

static Note makeNote(Tick start, Tick length, int key, int vel = 100) {
    Note n;
    n.start = start;
    n.length = length;
    n.key = (std::uint8_t)key;
    n.velocity = (std::uint8_t)vel;
    return n;
}

// A song that uses every rule the converters have.
static Song richSong() {
    Target t;
    t.chip = Chip::MA7;
    Song s = makeEmptySong(t);
    s.info.title = "Rich";
    s.info.copyright = "(c) nobody";
    s.masterVolume = 90;
    s.time.setTempo(0, 450000);
    s.time.setTempo(1920, 300000);
    s.time.setMeter(0, 3, 4);
    s.time.setMeter(2880, 6, 8);
    s.markers.start = 960;
    s.markers.stop = 5000;
    s.patterns[0] = std::make_shared<Pattern>();
    for (int ch : {0, 3, 9, 20}) {
        Part& p = editPart(s, 0, ch);
        addNote(p, makeNote(0 + ch, 240, 60 + ch % 12, 90));
        addNote(p, makeNote(480, 480, 64, 70));
        addNote(p, makeNote(500, 600, 64, 71));  // overlaps the one before on the same key, ends later (as pairing first in, first out gives)
        setControl(p, kControlModulation, 100, 20);
        setControl(p, kControlHold, 200, 127);
        setControl(p, kControlHold, 400, 0);
        setControl(p, kControlPitchBend, 300, -4096);
        setControl(p, kControlPitchBend, 310, 0);
        setControl(p, kControlChannelPressure, 320, 50);
        setControl(p, kControlVolume, 600, 60);
        setControl(p, kControlPan, 700, 10);
        setControl(p, kControlExpression, 800, 30);
        setControl(p, kControlBendRange, 900, 12);
        setControl(p, kControlFineTune, 910, -100);
        setControl(p, kControlCoarseTune, 920, -5);
        VoiceChange v;
        v.tick = 1000;
        v.voice = VoiceRef::preset(1, 2, 3 + ch);
        p.voiceChanges.push_back(v);
        v.tick = 1100;
        v.voice = VoiceRef::preset(1, 4, 7);
        p.voiceChanges.push_back(v);
        normalize(p);
    }
    RawEvent r;
    r.tick = 1200;
    r.bytes = {0xF0, 0x43, 0x10, 0x4C, 0x08, 0x00, 0x07, 0x40, 0xF7};
    editPart(s, 0, 0).raw.push_back(r);
    s.channels[0].name = "Lead";
    s.channels[0].voice = VoiceRef::preset(0, 0, 40);
    s.channels[0].volume = 80;
    s.channels[0].pan = 30;
    s.channels[0].expression = 100;
    s.channels[0].bendRange = 7;
    s.channels[3].voice = VoiceRef::preset(8, 1, 5);
    s.channels[20].name = "Port two";
    s.channels[25].volume = 12;  // state only, no events
    auto pat = std::make_shared<Pattern>(*s.patterns[0]);
    pat->name = "Rich";
    pat->length = 1440;  // what an import makes of the content
    s.patterns[0] = pat;
    return withDrums(s);
}

TEST_CASE("export: the file has a conductor track, one track per channel with something to say, and a starting state") {
    const Song s = richSong();
    const smf::File f = exportSmf(s);
    CHECK(f.format == 1);
    CHECK(f.division == smf::Division::perQuarter(480));
    // conductor, channels 0 3 9 20 25
    REQUIRE(f.tracks.size() == 6);
    const smf::Track& cond = f.tracks[0];
    CHECK(cond.name() == "Rich");
    int tempos = 0, sigs = 0, cues = 0, copyrights = 0;
    for (const smf::Event& e : cond.events) {
        tempos += e.isTempo();
        sigs += e.isMeta(smf::meta::kTimeSignature);
        cues += e.isCuePoint();
        copyrights += e.isMeta(smf::meta::kCopyright);
    }
    CHECK((tempos == 2 && sigs == 2 && cues == 2 && copyrights == 1));
    CHECK(cond.events.back().isEndOfTrack());
    CHECK(cond.events.back().tick == 5000);  // the STOP marker is the last thing in the conductor track
    const smf::Track& lead = f.tracks[1];
    CHECK(lead.name() == "Lead");
    // after the name: bank, program, volume, pan, expression, bend range
    std::vector<smf::Event> head;
    for (const smf::Event& e : lead.events)
        if (e.tick == 0 && e.isController()) head.push_back(e);
    REQUIRE(head.size() >= 5);
    CHECK((head[0].controller() == 0 && head[1].controller() == 32));
    CHECK((head[2].controller() == 7 && head[2].controllerValue() == 80));
    CHECK((head[3].controller() == 10 && head[3].controllerValue() == 30));
    CHECK((head[4].controller() == 11 && head[4].controllerValue() == 100));
    for (const smf::Event& e : f.tracks[4].events) CHECK(!(e.isChannel() && e.channel() != 4));
    bool port = false;
    for (const smf::Event& e : f.tracks[4].events) port = port || (e.isMeta(smf::meta::kPort) && e.bytes[0] == 1);
    CHECK(port);
}

TEST_CASE("export then import gives the same song") {
    const Song s = richSong();
    Findings fin;
    const Song back = throughFile(s, SmfExportOptions(), &fin);
    CHECK(fin.count(Severity::Error) == 0);
    CHECK(songDifference(s, back) == "");
}

TEST_CASE("import then export then import gives the same song") {
    // the song above, but first made by an import so that it is exactly what an import yields
    const Song first = throughFile(richSong());
    const Song second = throughFile(first);
    CHECK(songDifference(first, second) == "");
    const Song third = throughFile(second);
    CHECK(songDifference(second, third) == "");
}

TEST_CASE("export: format 0 and muted channels") {
    Song s = richSong();
    SmfExportOptions o;
    o.format = 0;
    const smf::File f0 = exportSmf(s, o);
    CHECK(f0.format == 0);
    REQUIRE(f0.tracks.size() == 1);
    const Song back = throughFile(s, o);
    // the channel names need tracks of their own
    Song expected = s;
    for (Channel& c : expected.channels) c.name.clear();
    CHECK(songDifference(expected, back) == "");

    s.channels[3].muted = true;
    SmfExportOptions skip;
    skip.skipMuted = true;
    CHECK(exportSmf(s, skip).tracks.size() == 5);
    CHECK(exportSmf(s).tracks.size() == 6);  // muted channels are written unless asked
}

TEST_CASE("export: clips, patterns and muted clips are flattened") {
    Song s = makeEmptySong(Target());
    s.patterns[0] = std::make_shared<Pattern>();
    addNote(editPart(s, 0, 1), makeNote(0, 100, 60));
    editPattern(s, 0).length = 480;
    Clip c;
    c.pattern = 0;
    c.start = 960;
    addClip(s, c);
    c.start = 1920;
    c.muted = true;
    addClip(s, c);
    const smf::File f = exportSmf(s);
    int ons = 0;
    for (const smf::Track& t : f.tracks)
        for (const smf::Event& e : t.events)
            if (e.isNoteOn()) {
                ons++;
                CHECK((e.tick == 0 || e.tick == 960));
            }
    CHECK(ons == 2);
}

TEST_CASE("export: an empty song and a song with only a conductor") {
    const Song empty = withDrums(makeEmptySong(Target()));
    const smf::File f = exportSmf(empty);
    CHECK(f.tracks.size() == 1);
    CHECK(songDifference(empty, throughFile(empty)).empty());

    Song t = withDrums(makeEmptySong(Target()));
    t.time.setTempo(0, 400000);
    t.time.setTempo(960, 600000);
    const Song back = throughFile(t);
    CHECK(songDifference(t, back).empty());
}

TEST_CASE("export: a no-tempo file survives") {
    const smf::File in = oneTrack(480, {smf::noteOn(0, 0, 60, 90), smf::noteOff(480, 0, 60, 0)});
    const Song first = importSmf(in);
    CHECK(songDifference(first, throughFile(first)).empty());
}

TEST_CASE("export: notes still sounding at the end of the file") {
    const smf::File in = oneTrack(480, {smf::noteOn(0, 0, 60, 90), smf::noteOn(10, 1, 62, 90), smf::endOfTrack(700)});
    const Song first = importSmf(in);
    CHECK(flatten(first)[0].notes[0].length == 700);
    CHECK(songDifference(first, throughFile(first)).empty());
}

TEST_CASE("export: text with characters Latin-1 cannot hold is reported") {
    Song s = makeEmptySong(Target());
    s.info.title = "\xE3\x81\x82";
    Findings fin;
    const smf::File f = exportSmf(s, SmfExportOptions(), &fin);
    CHECK(fin.has("convert.smf.text_lossy"));
    CHECK(f.tracks[0].name() == "?");
}

TEST_CASE("export: a voice the song defines is not written") {
    Song s = makeEmptySong(Target());
    s.channels[2].voice = VoiceRef::song(0);
    Findings fin;
    exportSmf(s, SmfExportOptions(), &fin);
    CHECK(fin.has("convert.smf.song_voice_not_written"));
}

TEST_CASE("export: running status, ports and format 2 files round trip through bytes") {
    // bytes with running status, two tracks on different ports, read as format 1
    smf::File in;
    in.format = 1;
    in.division = smf::Division::perQuarter(240);
    smf::Track a, b;
    a.events = {smf::trackName(0, "Song"), smf::tempo(0, 500000), smf::endOfTrack(0)};
    b.events = {smf::metaEvent(0, smf::meta::kPort, {1}), smf::programChange(0, 1, 9), smf::noteOn(0, 1, 60, 100), smf::noteOn(0, 1, 64, 100),
                smf::noteOff(240, 1, 60, 0), smf::noteOff(240, 1, 64, 0), smf::endOfTrack(240)};
    in.tracks = {a, b};
    smf::WriteOptions w;
    w.runningStatus = true;
    SmfImportOptions o;
    o.target.chip = Chip::MA7;
    const Song s = importSmf(smf::read(edifon::core::ByteSpan(smf::write(in, w))), o);
    REQUIRE(flatten(s)[17].notes.size() == 2);  // port 1, channel 2: 16 + 1
    CHECK(s.channels[17].voice == VoiceRef::preset(0, 0, 9));
    CHECK(songDifference(s, throughFile(s)).empty());
}

TEST_CASE("import and export survive damaged files") {
    const std::vector<std::uint8_t> base = smf::write(exportSmf(richSong()));
    std::uint32_t rng = 0x9E3779B9u;
    auto next = [&]() { rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5; return rng; };
    const int iterations = smftest::longTests() ? 3000 : 300;
    for (int i = 0; i < iterations; i++) {
        std::vector<std::uint8_t> data = base;
        const int edits = 1 + (int)(next() % 4);
        for (int e = 0; e < edits && !data.empty(); e++) {
            switch (next() % 3) {
                case 0: data[next() % data.size()] = (std::uint8_t)next(); break;
                case 1: data[next() % data.size()] ^= (std::uint8_t)(1u << (next() % 8)); break;
                default: data.resize(next() % (data.size() + 1)); break;
            }
        }
        SmfImportOptions o;
        o.target.chip = (i % 2) ? Chip::MA7 : Chip::MA1;
        const Song s = importSmf(smf::read(edifon::core::ByteSpan(data)), o);
        REQUIRE(!s.patterns.empty());
        const smf::File f = exportSmf(s);
        const Song again = importSmf(f, o);
        REQUIRE(again.channels.size() == s.channels.size());
    }
}
