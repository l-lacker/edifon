#include "doctest.h"

#include "core/smf/smf.h"
#include "smf_test_util.h"

using namespace edifon::core;
using namespace edifon::core::smf;
using namespace smftest;

TEST_CASE("smf: a minimal format 0 file") {
    Bytes body = bytes({0x00, 0x90, 0x3C, 0x64, 0x60, 0x80, 0x3C, 0x40});
    append(body, endOfTrackBytes());
    Findings f;
    const File file = readBytes(file0(body), &f);
    CHECK(f.empty());
    CHECK(file.format == 0);
    CHECK(file.division == Division::perQuarter(480));
    REQUIRE(file.tracks.size() == 1);
    const std::vector<Event>& ev = file.tracks[0].events;
    REQUIRE(ev.size() == 3);
    CHECK(ev[0].isNoteOn());
    CHECK(ev[0].channel() == 0);
    CHECK(ev[0].key() == 0x3C);
    CHECK(ev[0].velocity() == 0x64);
    CHECK(ev[0].tick == 0);
    CHECK(ev[1].isNoteOff());
    CHECK(ev[1].tick == 0x60);
    CHECK(ev[2].isEndOfTrack());
    CHECK(ev[2].tick == 0x60);
}

TEST_CASE("smf: running status and note-on with velocity 0") {
    Bytes body = bytes({0x00, 0x91, 0x3C, 0x40, 0x10, 0x3E, 0x40, 0x10, 0x3C, 0x00, 0x00, 0x3E, 0x00});
    append(body, endOfTrackBytes());
    Findings f;
    const File file = readBytes(file0(body), &f);
    CHECK(f.empty());
    const std::vector<Event>& ev = file.tracks[0].events;
    REQUIRE(ev.size() == 5);
    CHECK(ev[1].isNoteOn());
    CHECK(ev[1].channel() == 1);
    CHECK(ev[1].tick == 0x10);
    CHECK(ev[2].isNoteOff());  // velocity 0
    CHECK(!ev[2].isNoteOn());
    CHECK(ev[2].status == 0x91);
    CHECK(ev[2].tick == 0x20);
    CHECK(ev[3].isNoteOff());
    CHECK(ev[3].key() == 0x3E);
}

TEST_CASE("smf: every event kind survives a round trip") {
    File file;
    file.format = 1;
    file.division = Division::perQuarter(96);
    Track t;
    t.events.push_back(trackName(0, "Lead"));
    t.events.push_back(tempo(0, 428571));
    t.events.push_back(timeSignature(0, 6, 3));
    t.events.push_back(keySignature(0, -3, true));
    t.events.push_back(textEvent(0, meta::kText, "hello"));
    t.events.push_back(textEvent(0, meta::kCopyright, "(c)"));
    t.events.push_back(textEvent(0, meta::kLyric, "la"));
    t.events.push_back(marker(10, "verse"));
    t.events.push_back(cuePoint(10, "go"));
    t.events.push_back(programChange(10, 3, 40));
    t.events.push_back(controller(10, 3, 7, 100));
    t.events.push_back(noteOn(20, 3, 60, 90));
    t.events.push_back(keyPressure(25, 3, 60, 33));
    t.events.push_back(channelPressure(26, 3, 44));
    t.events.push_back(pitchBend(27, 3, 12345));
    t.events.push_back(sysEx(30, 0xF0, bytes({0x43, 0x10, 0x4C, 0x00, 0xF7})));
    t.events.push_back(sysEx(30, 0xF7, bytes({0x01, 0x02})));
    t.events.push_back(sequencerSpecific(30, bytes({0x43, 1, 2, 3})));
    t.events.push_back(metaEvent(30, 0x20, bytes({2})));
    t.events.push_back(noteOff(40, 3, 60, 0));
    t.events.push_back(endOfTrack(40));
    file.tracks.push_back(t);

    for (int running = 0; running < 2; running++) {
        WriteOptions o;
        o.runningStatus = running != 0;
        Findings f;
        const Bytes out = write(file, o, &f);
        CHECK(f.empty());
        Findings rf;
        const File back = readBytes(out, &rf);
        CHECK(rf.empty());
        CHECK(back == file);
    }

    // The accessors say the same thing as the constructors.
    const std::vector<Event>& ev = t.events;
    std::uint32_t us = 0;
    CHECK(ev[1].tempoMicrosPerQuarter(&us));
    CHECK(us == 428571);
    std::uint8_t n = 0, d = 0, c = 0, q = 0;
    CHECK(ev[2].timeSignature(&n, &d, &c, &q));
    CHECK((n == 6 && d == 3 && c == 24 && q == 8));
    int sf = 0;
    bool minor = false;
    CHECK(ev[3].keySignature(&sf, &minor));
    CHECK(sf == -3);
    CHECK(minor);
    CHECK(ev[0].isTrackName());
    CHECK(ev[0].text() == "Lead");
    CHECK(t.name() == "Lead");
    CHECK(ev[4].isText());
    CHECK(ev[7].isMarker());
    CHECK(ev[8].isCuePoint());
    CHECK(ev[9].isProgramChange());
    CHECK(ev[9].program() == 40);
    CHECK(ev[10].isController());
    CHECK(ev[10].controller() == 7);
    CHECK(ev[10].controllerValue() == 100);
    CHECK(ev[12].isKeyPressure());
    CHECK(ev[12].pressure() == 33);
    CHECK(ev[13].isChannelPressure());
    CHECK(ev[13].pressure() == 44);
    CHECK(ev[14].isPitchBend());
    CHECK(ev[14].pitchBendValue() == 12345);
    CHECK(ev[15].isSysEx());
    CHECK(ev[17].isSequencerSpecific());
}

TEST_CASE("smf: a bad length makes an accessor say no") {
    Event e = metaEvent(0, meta::kTempo, bytes({1, 2}));
    CHECK(!e.isTempo());
    std::uint32_t us = 7;
    CHECK(!e.tempoMicrosPerQuarter(&us));
    CHECK(us == 7);
}

TEST_CASE("smf: system exclusive in several packets") {
    Bytes body = bytes({0x00, 0xF0, 0x03, 0x43, 0x10, 0x01,  // first packet, no F7 at the end
                        0x05, 0xF7, 0x02, 0x02, 0xF7,        // continuation, ends the message
                        0x00, 0xF7, 0x00});                  // an empty escape packet
    append(body, endOfTrackBytes());
    Findings f;
    const File file = readBytes(file0(body), &f);
    CHECK(!f.hasErrors());
    const std::vector<Event>& ev = file.tracks[0].events;
    REQUIRE(ev.size() == 4);
    CHECK(ev[0].status == 0xF0);
    CHECK(ev[0].bytes == bytes({0x43, 0x10, 0x01}));
    CHECK(ev[1].status == 0xF7);
    CHECK(ev[1].tick == 5);
    CHECK(ev[1].bytes == bytes({0x02, 0xF7}));
    CHECK(ev[2].bytes.empty());
    CHECK(readBytes(write(file)) == file);
}

TEST_CASE("smf: unknown meta events and unknown chunks are kept or skipped with a note") {
    Bytes b = header(1, 2, 480);
    append(b, chunk("ABCD", bytes({1, 2, 3})));  // XFIH and XFKM are read since the words (core/smf/words.h)
    Bytes body = bytes({0x00, 0xFF, 0x55, 0x02, 0xAA, 0xBB, 0x00, 0xFF, 0x56, 0x00});
    append(body, endOfTrackBytes());
    append(b, track(body));
    append(b, chunk("junk", bytes({})));
    append(b, track(endOfTrackBytes()));
    Findings f;
    const File file = readBytes(b, &f);
    CHECK(!f.hasErrors());
    CHECK(f.has("smf.unknown_chunk"));
    CHECK(f.has("smf.unknown_meta"));
    CHECK(f.count(Severity::Warning) == 0);
    REQUIRE(file.tracks.size() == 2);
    CHECK(file.tracks[0].events[0].metaType == 0x55);
    CHECK(file.tracks[0].events[0].bytes == bytes({0xAA, 0xBB}));
    CHECK(readBytes(write(file)) == file);
}

TEST_CASE("smf: a RIFF RMID wrapper, also with a wrong size") {
    Bytes body = bytes({0x00, 0x90, 0x3C, 0x64});
    append(body, endOfTrackBytes());
    const Bytes smfBytes = file0(body);
    Bytes riff;
    riff.insert(riff.end(), {'R', 'I', 'F', 'F'});
    const std::uint32_t n = (std::uint32_t)smfBytes.size();
    auto le32 = [&](std::uint32_t v) { for (int i = 0; i < 4; i++) riff.push_back((std::uint8_t)(v >> (8 * i))); };
    le32(4 + 12 + 8 + n + (n & 1));
    riff.insert(riff.end(), {'R', 'M', 'I', 'D', 'L', 'I', 'S', 'T'});
    le32(4);
    riff.insert(riff.end(), {'I', 'N', 'F', 'O'});
    riff.insert(riff.end(), {'d', 'a', 't', 'a'});
    le32(n);
    append(riff, smfBytes);
    if (n & 1) riff.push_back(0);

    const File plain = readBytes(smfBytes);
    Findings f;
    CHECK(readBytes(riff, &f) == plain);
    CHECK(f.empty());

    Bytes wrong = riff;
    wrong[4] = 1;
    wrong[5] = 0;
    wrong[6] = 0;
    wrong[7] = 0;
    Findings f2;
    CHECK(readBytes(wrong, &f2) == plain);
    CHECK(!f2.hasErrors());
    CHECK(f2.has("smf.riff_size"));

    // data chunk longer than the file
    Bytes cut = riff;
    cut.resize(cut.size() - 3);
    Findings f3;
    const File c = readBytes(cut, &f3);
    CHECK(!f3.hasErrors());
    CHECK(f3.has("smf.riff_size"));
    CHECK(c.tracks.size() == 1);

    Bytes nodata = riff;
    nodata.resize(24);
    Findings f4;
    CHECK(readBytes(nodata, &f4).tracks.empty());
    CHECK(f4.has("smf.riff_no_data"));
    CHECK(f4.hasErrors());

    // the writer's wrapper reads back
    WriteOptions o;
    o.riff = true;
    CHECK(readBytes(write(plain, o)) == plain);
}

TEST_CASE("smf: a file cut short returns what was read") {
    Bytes body = bytes({0x00, 0x90, 0x3C, 0x64, 0x10, 0x80, 0x3C, 0x40, 0x10, 0x90, 0x3E, 0x64, 0x10, 0x80, 0x3E, 0x40});
    append(body, endOfTrackBytes());
    const Bytes full = file0(body);
    for (std::size_t cut = 0; cut < full.size(); cut++) {
        Bytes part(full.begin(), full.begin() + cut);
        Findings f;
        const File file = readBytes(part, &f);
        if (cut < 14) {
            CHECK(file.tracks.empty());
            CHECK(f.hasErrors());
        } else {
            CHECK(!f.hasErrors());
            if (cut >= 22) {
                REQUIRE(file.tracks.size() == 1);
                CHECK(file.tracks[0].events.back().isEndOfTrack());
            }
        }
    }
    Bytes part(full.begin(), full.begin() + 8 + 14 + 8);  // header, chunk header, two complete events
    Findings f;
    const File file = readBytes(part, &f);
    CHECK(f.has("smf.truncated"));
    REQUIRE(file.tracks.size() == 1);
    CHECK(file.tracks[0].events.size() == 3);  // note on, note off, added end of track
}

TEST_CASE("smf: a track without end-of-track gets one") {
    const Bytes body = bytes({0x00, 0x90, 0x3C, 0x64, 0x30, 0x80, 0x3C, 0x40});
    Findings f;
    const File file = readBytes(file0(body), &f);
    CHECK(f.has("smf.no_end_of_track"));
    CHECK(!f.hasErrors());
    REQUIRE(file.tracks[0].events.size() == 3);
    CHECK(file.tracks[0].events[2].isEndOfTrack());
    CHECK(file.tracks[0].events[2].tick == 0x30);
    CHECK(readBytes(write(file)) == file);
}

TEST_CASE("smf: data after end-of-track and garbage after the last track") {
    Bytes body = bytes({0x00, 0x90, 0x3C, 0x64});
    append(body, endOfTrackBytes());
    append(body, bytes({0x10, 0x80, 0x3C, 0x00}));  // ignored
    Bytes b = header(0, 1, 480);
    append(b, track(body));
    append(b, bytes({0x00, 0x01, 0x02, 0x03, 0x04}));  // short garbage
    Findings f;
    File file = readBytes(b, &f);
    CHECK(f.has("smf.data_after_end"));
    CHECK(f.has("smf.trailing_garbage"));
    CHECK(!f.hasErrors());
    CHECK(file.tracks[0].events.size() == 2);

    Bytes g = header(0, 1, 480);
    append(g, track(body));
    for (int i = 0; i < 40; i++) g.push_back((std::uint8_t)(0x80 + i));  // long garbage, not a chunk id
    Findings f2;
    file = readBytes(g, &f2);
    CHECK(f2.has("smf.trailing_garbage"));
    CHECK(file.tracks.size() == 1);
}

TEST_CASE("smf: input that is not a MIDI file gives an empty file and an error") {
    Findings f;
    File file = readBytes(Bytes(), &f);
    CHECK(file.tracks.empty());
    CHECK(f.has("smf.not_midi"));
    CHECK(f.hasErrors());

    const std::string text = "This is not a MIDI file at all.";
    Findings f2;
    file = readBytes(Bytes(text.begin(), text.end()), &f2);
    CHECK(file.tracks.empty());
    CHECK(f2.has("smf.not_midi"));

    Bytes shortHeader = header(0, 1, 480, 4);
    shortHeader.resize(12);
    Findings f3;
    file = readBytes(shortHeader, &f3);
    CHECK(f3.has("smf.bad_header"));
    CHECK(f3.hasErrors());

    // a null result needs no findings object
    CHECK(readBytes(Bytes()).tracks.empty());
}

TEST_CASE("smf: odd headers are tolerated") {
    Bytes body = endOfTrackBytes();
    {
        Bytes b = header(7, 1, 480);
        append(b, track(body));
        Findings f;
        const File file = readBytes(b, &f);
        CHECK(f.has("smf.bad_format"));
        CHECK(file.format == 0);
    }
    {
        Bytes b = header(0, 2, 480);
        append(b, track(body));
        append(b, track(body));
        Findings f;
        const File file = readBytes(b, &f);
        CHECK(f.has("smf.format0_tracks"));
        CHECK(file.format == 1);
        CHECK(file.tracks.size() == 2);
    }
    {
        Bytes b = header(1, 5, 480);
        append(b, track(body));
        Findings f;
        readBytes(b, &f);
        CHECK(f.has("smf.track_count"));
    }
    {
        Bytes b = header(1, 1, 0);
        append(b, track(body));
        Findings f;
        const File file = readBytes(b, &f);
        CHECK(f.has("smf.bad_division"));
        CHECK(file.division == Division::perQuarter(480));
    }
    {
        Bytes b = header(1, 1, 480, 8);
        b.push_back(0xAA);
        b.push_back(0xBB);
        append(b, track(body));
        Findings f;
        const File file = readBytes(b, &f);
        CHECK(f.has("smf.header_long"));
        CHECK(file.tracks.size() == 1);
    }
    {
        Bytes b = bytes({'J', 'U', 'N', 'K'});
        append(b, file0(body));
        Findings f;
        const File file = readBytes(b, &f);
        CHECK(f.has("smf.leading_garbage"));
        CHECK(!f.hasErrors());
        CHECK(file.tracks.size() == 1);
    }
    {
        // a header with no tracks at all is a file with no tracks
        Findings f;
        const File file = readBytes(header(1, 0, 480), &f);
        CHECK(!f.hasErrors());
        CHECK(file.tracks.empty());
        CHECK(readBytes(write(file)) == file);
    }
}

TEST_CASE("smf: SMPTE division") {
    Bytes b = header(0, 1, 0xE728);  // -25 frames, 40 ticks per frame
    append(b, track(endOfTrackBytes()));
    Findings f;
    const File file = readBytes(b, &f);
    CHECK(f.empty());
    CHECK(file.division.smpte);
    CHECK(file.division.framesPerSecond == 25);
    CHECK(file.division.ticksPerFrame == 40);
    CHECK(write(file) == b);
    std::uint16_t field = 0;
    CHECK(Division::perFrame(29, 4).toField(&field));
    CHECK(field == 0xE304);
    Division d;
    CHECK(Division::fromField(0xE304, &d));
    CHECK(d == Division::perFrame(29, 4));
    CHECK(!Division::fromField(0xE500, &d));  // 27 frames
    CHECK(!Division::fromField(0xE700, &d));  // no ticks
}

TEST_CASE("smf: damaged events never read outside the data") {
    // a meta length of 268435455 with 2 bytes behind it
    {
        const Bytes body = bytes({0x00, 0xFF, 0x01, 0xFF, 0xFF, 0xFF, 0x7F, 0x41, 0x42});
        Findings f;
        const File file = readBytes(file0(body), &f);
        CHECK(f.has("smf.truncated"));
        CHECK(file.tracks[0].events.size() == 1);  // just the added end of track
    }
    // a chunk length of 4 GB
    {
        Bytes b = header(0, 1, 480);
        b.insert(b.end(), {'M', 'T', 'r', 'k', 0xFF, 0xFF, 0xFF, 0xFF});
        append(b, bytes({0x00, 0x90, 0x3C, 0x64}));
        Findings f;
        const File file = readBytes(b, &f);
        CHECK(f.has("smf.truncated"));
        CHECK(file.tracks[0].events.size() == 2);
    }
    // a delta time of five bytes
    {
        const Bytes body = bytes({0x00, 0x90, 0x3C, 0x64, 0x81, 0x81, 0x81, 0x81, 0x01, 0x80, 0x3C, 0x00});
        Findings f;
        const File file = readBytes(file0(body), &f);
        CHECK(f.has("smf.bad_varlen"));
        CHECK(file.tracks[0].events.size() == 2);
    }
    // a system real-time byte as a status
    {
        const Bytes body = bytes({0x00, 0x90, 0x3C, 0x64, 0x00, 0xF8, 0x00, 0x80, 0x3C, 0x00});
        Findings f;
        readBytes(file0(body), &f);
        CHECK(f.has("smf.bad_status"));
    }
    // a data byte with no running status
    {
        const Bytes body = bytes({0x00, 0x3C, 0x64});
        Findings f;
        const File file = readBytes(file0(body), &f);
        CHECK(f.has("smf.no_running_status"));
        CHECK(file.tracks[0].events.size() == 1);
    }
    // a data byte with the high bit set
    {
        const Bytes body = bytes({0x00, 0x90, 0xBC, 0x64, 0x00, 0x80, 0x3C, 0x40});
        Findings f;
        const File file = readBytes(file0(body), &f);
        CHECK(f.has("smf.bad_data_byte"));
        CHECK(file.tracks[0].events[0].key() == 0x3C);
    }
    // a tempo event with the wrong length is kept
    {
        Bytes body = bytes({0x00, 0xFF, 0x51, 0x02, 0x07, 0xA1});
        append(body, endOfTrackBytes());
        Findings f;
        const File file = readBytes(file0(body), &f);
        CHECK(f.has("smf.bad_meta"));
        CHECK(file.tracks[0].events[0].bytes.size() == 2);
        CHECK(readBytes(write(file)) == file);
    }
    // an end-of-track event with data reads back the same after writing
    {
        const Bytes body = bytes({0x00, 0xFF, 0x2F, 0x02, 0x01, 0x02});
        const File file = readBytes(file0(body));
        CHECK(readBytes(write(file)) == file);
    }
}

TEST_CASE("smf: the reader keeps the number of findings small") {
    Bytes body;
    for (int i = 0; i < 5000; i++) append(body, bytes({0x00, 0xFF, 0x51, 0x00}));  // a bad tempo each time
    Findings f;
    readBytes(file0(body), &f);
    CHECK(f.all().size() < 300);
}

TEST_CASE("smf: writer uses running status when asked") {
    File file;
    file.format = 0;
    Track t;
    t.events.push_back(noteOn(0, 0, 60, 64));
    t.events.push_back(noteOn(0, 0, 64, 64));
    t.events.push_back(noteOn(0, 1, 67, 64));
    t.events.push_back(endOfTrack(0));
    file.tracks.push_back(t);
    const Bytes plain = write(file);
    WriteOptions o;
    o.runningStatus = true;
    const Bytes running = write(file, o);
    CHECK(running.size() == plain.size() - 1);
    CHECK(readBytes(running) == file);
    CHECK(readBytes(plain) == file);
}

TEST_CASE("smf: writer computes deltas, keeps order and puts end-of-track last") {
    File file;
    file.format = 1;
    Track t;
    t.events.push_back(controller(10, 0, 7, 1));
    t.events.push_back(controller(10, 0, 7, 2));
    t.events.push_back(controller(10, 0, 7, 3));
    t.events.push_back(endOfTrack(5));  // too early and not last: moved to the end
    t.events.push_back(noteOn(300, 0, 60, 64));
    file.tracks.push_back(t);
    const File back = readBytes(write(file));
    REQUIRE(back.tracks.size() == 1);
    const std::vector<Event>& ev = back.tracks[0].events;
    REQUIRE(ev.size() == 5);
    CHECK(ev[0].controllerValue() == 1);
    CHECK(ev[1].controllerValue() == 2);
    CHECK(ev[2].controllerValue() == 3);
    CHECK(ev[3].tick == 300);
    CHECK(ev[4].isEndOfTrack());
    CHECK(ev[4].tick == 300);

    // the end-of-track event can be later than the last event
    file.tracks[0].events.push_back(endOfTrack(1000));
    CHECK(readBytes(write(file)).tracks[0].events.back().tick == 1000);

    // an empty track is just an end-of-track event
    File e;
    e.tracks.emplace_back();
    const File eb = readBytes(write(e));
    REQUIRE(eb.tracks.size() == 1);
    CHECK(eb.tracks[0].events.size() == 1);
}

TEST_CASE("smf: a RIFF chunk of 4 GB minus one ends the search for the data chunk") {
    // 0xFFFFFFFF and its pad byte make 4 GB, which wraps to 0 in 32 bits; the reader must not take that as "skip
    // nothing" and find a data chunk inside the claimed length.
    Bytes body = bytes({0x00, 0x90, 0x3C, 0x64});
    append(body, endOfTrackBytes());
    const Bytes smfBytes = file0(body);
    Bytes riff;
    auto le32 = [&](std::uint32_t v) { for (int i = 0; i < 4; i++) riff.push_back((std::uint8_t)(v >> (8 * i))); };
    riff.insert(riff.end(), {'R', 'I', 'F', 'F'});
    le32(0);
    riff.insert(riff.end(), {'R', 'M', 'I', 'D', 'J', 'U', 'N', 'K'});
    le32(0xFFFFFFFFu);
    riff.insert(riff.end(), {'d', 'a', 't', 'a'});
    le32((std::uint32_t)smfBytes.size());
    append(riff, smfBytes);
    Findings f;
    CHECK(readBytes(riff, &f).tracks.empty());
    CHECK(f.has("smf.riff_no_data"));
}

TEST_CASE("smf: writer reports what it cannot write") {
    File file;
    Track t;
    Event bad;
    bad.kind = EventKind::Channel;
    bad.status = 0x20;
    t.events.push_back(bad);
    t.events.push_back(noteOn(0x20000000, 0, 60, 64));  // further than a delta can say
    file.tracks.push_back(t);
    Findings f;
    const Bytes out = write(file, WriteOptions(), &f);
    CHECK(f.has("smf.write.bad_event"));
    CHECK(f.has("smf.write.delta_too_large"));
    CHECK(!out.empty());
    const File back = readBytes(out);
    CHECK(back.tracks.size() == 1);
}

TEST_CASE("smf: writer can force the format") {
    File file;
    file.format = 1;
    for (int i = 0; i < 3; i++) {
        Track t;
        t.events.push_back(noteOn(i * 10, i, 60, 64));
        t.events.push_back(noteOff(i * 10 + 5, i, 60, 0));
        t.events.push_back(endOfTrack(i * 10 + 5));
        file.tracks.push_back(t);
    }
    WriteOptions o;
    o.format = OutputFormat::Format0;
    const File f0 = readBytes(write(file, o));
    CHECK(f0.format == 0);
    REQUIRE(f0.tracks.size() == 1);
    CHECK(f0.tracks[0].events.size() == 7);
    CHECK(f0.tracks[0].events.back().tick == 25);

    file.format = 0;  // inconsistent: several tracks
    CHECK(readBytes(write(file)).format == 1);
    o.format = OutputFormat::Format1;
    file.tracks.resize(1);
    CHECK(readBytes(write(file, o)).format == 1);

    file.format = 2;
    CHECK(readBytes(write(file)).format == 2);
}
