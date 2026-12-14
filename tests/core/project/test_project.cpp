#include "doctest.h"

#include <chrono>
#include <cstdio>
#include <string>

#include "core/convert/smf_import.h"
#include "core/model/compare.h"
#include "core/model/edit.h"
#include "core/project/project.h"
#include "core/smf/smf_test_util.h"
#include "platform/win32_util.h"

using namespace edifon::core;

namespace {

typedef std::vector<std::uint8_t> Bytes;

Note makeNote(Tick start, Tick length, int key, int velocity = 100) {
    Note n;
    n.start = start;
    n.length = length;
    n.key = (std::uint8_t)key;
    n.velocity = (std::uint8_t)velocity;
    return n;
}

// A song with every field set to something other than its default, with awkward values.
Song fullSong() {
    Target t;
    t.chip = Chip::MA5;
    t.fmMode = 2;
    t.timebaseMs = 10;
    t.compress = true;
    Song s = makeEmptySong(t);
    s.time.setTempo(0, 333333);
    s.time.setTempo(1920, 16777215);
    s.time.setTempo(INT64_MAX / 2, 1);
    s.time.setMeter(0, 7, 8);
    s.time.setMeter(3840, 64, 32);
    s.info.title = "\xE3\x82\xBF\xE3\x82\xA4\xE3\x83\x88\xE3\x83\xAB \xF0\x9F\x8E\xB5 \"quoted\" \\ back\nline\ttab";
    s.info.artist = "\xD0\x90\xD1\x80\xD1\x82\xD0\xB8\xD1\x81\xD1\x82";
    s.info.composer = "c";
    s.info.lyricist = "l";
    s.info.arranger = "a";
    s.info.copyright = "(c) 2003";
    s.info.genre = "g";
    s.info.vendor = "v";
    s.info.carrier = "k";
    s.info.management = std::string("m\0n", 3);  // a NUL inside the text
    s.info.created = "2003.1.2";
    s.info.revised = "2024.12.31";
    s.info.copyAllowed = false;
    s.info.saveAllowed = false;
    s.info.editAllowed = false;
    s.markers.start = 480;
    s.markers.stop = INT64_MAX;
    s.markers.loopStart = INT64_MIN;
    s.markers.loopEnd = 12345678901234ll;
    s.markers.key.root = 10;
    s.markers.key.scale = Scale::PentatonicMinor;
    s.masterVolume = 77;
    for (std::size_t i = 0; i < s.channels.size(); i++) {
        Channel& c = s.channels[i];
        c.name = i % 2 ? "\xE9\x9F\xB3\xE8\x89\xB2 " + std::to_string(i) : std::string();
        c.color = 0xFF000000u | (std::uint32_t)(i * 0x111111);
        c.role = (ChannelRole)(i % 4);
        c.voice = i % 3 == 0 ? VoiceRef::preset((int)i, 127 - (int)i, (int)i * 7 % 128) : (i % 3 == 1 ? VoiceRef::song((int)i) : VoiceRef());
        c.volume = (std::uint8_t)(i * 8);
        c.pan = (std::uint8_t)(127 - i);
        c.expression = (std::uint8_t)(i * 3);
        c.bendRange = (std::uint8_t)(i % 25);
        c.lamp = i % 2 == 0;
        c.motor = i % 3 == 0;
        c.followsKey = i % 4 != 0;
        c.muted = i % 5 == 0;
        c.solo = i % 7 == 0;
    }
    // pattern 0: parts on a few channels, with every kind of content and extreme ticks
    s.patterns[0] = std::make_shared<Pattern>();
    editPattern(s, 0).name = "Pattern \xC3\xA9";
    editPattern(s, 0).color = 0x80123456u;
    editPattern(s, 0).length = 7680;
    for (int ch : {0, 5, 15}) {
        Part& p = editPart(s, 0, ch);
        addNote(p, makeNote(0, 480, 60, 1));
        addNote(p, makeNote(0, 480, 61, 127));
        addNote(p, makeNote(INT64_MAX - 10, 5, 0, 64));
        addNote(p, makeNote(INT64_MIN, 1, 127, 64));
        addNote(p, makeNote(100, INT64_MAX, 64, 64));
        setControl(p, kControlVolume, 0, 0);
        setControl(p, kControlVolume, INT64_MAX, 127);
        setControl(p, kControlPitchBend, 10, -8192);
        setControl(p, kControlPitchBend, 20, 8191);
        setControl(p, kControlFineTune, INT64_MIN, -8192);
        setControl(p, kControlBendRange, 5, 24);
        VoiceChange v;
        v.tick = 960;
        v.voice = VoiceRef::preset(1, 2, 3);
        p.voiceChanges.push_back(v);
        v.tick = 1920;
        v.voice = VoiceRef::song(7);
        p.voiceChanges.push_back(v);
        RawEvent e;
        e.tick = 5;
        e.bytes = {0xF0, 0x43, 0x10, 0xF7};
        p.raw.push_back(e);
        e.tick = 5;
        e.bytes.clear();  // an empty raw event
        p.raw.push_back(e);
        normalize(p);
    }
    editPart(s, 0, 7);  // a part that exists but is empty, which is not the same as no part
    // pattern 1: nothing at all; pattern 2: a part and no length
    addPattern(s, "");
    const int third = addPattern(s, "third");
    addNote(editPart(s, third, 2), makeNote(10, 20, 30, 40));
    Clip c;
    c.pattern = 0;
    c.start = 100;
    c.offset = 5;
    c.length = 1000;
    c.row = 3;
    c.muted = true;
    addClip(s, c);
    c.pattern = 2;
    c.start = INT64_MAX;
    c.offset = 0;
    c.length = 0;
    c.row = -1;
    c.muted = false;
    addClip(s, c);
    return s;
}

Song roundTrip(const Song& s, Findings* f = nullptr) {
    return loadProject(ByteSpan(saveProject(s)), f);
}

std::uint32_t crcOf(const Bytes& b, std::size_t n) {
    std::uint32_t c = 0xFFFFFFFFu;
    for (std::size_t i = 0; i < n; i++) {
        c ^= b[i];
        for (int k = 0; k < 8; k++) c = (c & 1) ? 0xEDB88320u ^ (c >> 1) : c >> 1;
    }
    return c ^ 0xFFFFFFFFu;
}

void fixChecksum(Bytes& b) {
    const std::uint32_t c = crcOf(b, b.size() - 4);
    for (int i = 0; i < 4; i++) b[b.size() - 4 + (std::size_t)i] = (std::uint8_t)(c >> (8 * i));
}

}  // namespace

TEST_CASE("project: an empty song round-trips, for every chip") {
    for (Chip chip : {Chip::MA1, Chip::MA2, Chip::MA3, Chip::MA5, Chip::MA7}) {
        Target t;
        t.chip = chip;
        const Song s = makeEmptySong(t);
        Findings f;
        const Song back = roundTrip(s, &f);
        CHECK(f.empty());
        CHECK(describeDifference(s, back) == "");
    }
    const Bytes a = saveProject(makeEmptySong(Target()));
    CHECK(std::string((const char*)a.data(), 6) == "EDIFON");
    CHECK(a == saveProject(makeEmptySong(Target())));  // the same song, the same bytes
    CHECK(a.size() < 5000);  // sixteen channels as compact JSON
}

TEST_CASE("project: a song with every field set round-trips") {
    const Song s = fullSong();
    Findings f;
    const Song back = roundTrip(s, &f);
    CHECK(f.empty());
    CHECK(describeDifference(s, back) == "");
    CHECK(songsEqual(s, back));
    // saving the loaded song gives the same bytes
    CHECK(saveProject(back) == saveProject(s));
    // the comparison notices a difference
    Song changed = back;
    changed.channels[3].pan++;
    CHECK(describeDifference(s, changed) == "channel 3");
    changed = back;
    addNote(editPart(changed, 0, 0), makeNote(5, 5, 5));
    CHECK(describeDifference(s, changed) == "pattern 0");
    changed = back;
    editPart(changed, 1, 4);
    CHECK(describeDifference(s, changed) == "pattern 1");
    changed = back;
    changed.info.revised = "x";
    CHECK(describeDifference(s, changed) == "contents information");
}

TEST_CASE("project: a part that exists but is empty differs from no part, and both survive") {
    Song s = makeEmptySong(Target());
    editPart(s, 0, 3);
    const Song back = roundTrip(s);
    REQUIRE(back.patterns[0]->parts.size() >= 4);
    CHECK(back.patterns[0]->parts[3].get() != nullptr);
    CHECK(back.patterns[0]->parts[2].get() == nullptr);
    CHECK(songsEqual(s, back));
}

TEST_CASE("project: a thousand patterns") {
    Song s = makeEmptySong(Target());
    for (int i = 0; i < 1000; i++) {
        const int p = addPattern(s, "pattern " + std::to_string(i));
        addNote(editPart(s, p, i % 16), makeNote(i, 10 + i, 20 + i % 100));
        Clip c;
        c.pattern = p;
        c.start = i * 1920;
        addClip(s, c);
    }
    const auto t0 = std::chrono::steady_clock::now();
    const Bytes bytes = saveProject(s);
    const auto t1 = std::chrono::steady_clock::now();
    const Song back = loadProject(ByteSpan(bytes));
    const auto t2 = std::chrono::steady_clock::now();
    CHECK(songsEqual(s, back));
    MESSAGE("1000 patterns: " << bytes.size() << " bytes, save " << std::chrono::duration_cast<std::chrono::milliseconds>(t1 - t0).count()
                              << " ms, load " << std::chrono::duration_cast<std::chrono::milliseconds>(t2 - t1).count() << " ms (debug build)");
    CHECK(std::chrono::duration_cast<std::chrono::seconds>(t2 - t0).count() < 20);
}

TEST_CASE("project: a hundred thousand notes stay small and quick") {
    Song s = makeEmptySong(Target());
    std::uint32_t rng = 12345;
    auto next = [&]() { rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5; return rng; };
    for (int ch = 0; ch < 16; ch++) {
        Part& p = editPart(s, 0, ch);
        Tick at = 0;
        for (int i = 0; i < 6250; i++) {
            at += next() % 240;
            p.notes.push_back(makeNote(at, 30 + next() % 400, 24 + next() % 72, 1 + next() % 127));
        }
        for (int i = 0; i < 500; i++) {
            ControlPoint c;
            c.tick = i * 100;
            c.value = (std::int32_t)(next() % 128);
            if (i == 0) {
                ControlLane lane;
                lane.control = kControlModulation;
                p.lanes.push_back(lane);
            }
            p.lanes[0].points.push_back(c);
        }
        normalize(p);
    }
    std::size_t total = 0;
    for (const std::shared_ptr<const Part>& p : s.patterns[0]->parts)
        if (p != nullptr) total += p->notes.size();
    CHECK(total == 100000);
    const auto t0 = std::chrono::steady_clock::now();
    const Bytes bytes = saveProject(s);
    const auto t1 = std::chrono::steady_clock::now();
    Findings f;
    const Song back = loadProject(ByteSpan(bytes), &f);
    const auto t2 = std::chrono::steady_clock::now();
    CHECK(f.empty());
    CHECK(songsEqual(s, back));
    CHECK(bytes.size() < 100000 * 7);
    MESSAGE("100000 notes and 8000 controller points: " << bytes.size() << " bytes (" << (double)bytes.size() / 100000.0 << " per note), save "
                                                        << std::chrono::duration_cast<std::chrono::milliseconds>(t1 - t0).count() << " ms, load "
                                                        << std::chrono::duration_cast<std::chrono::milliseconds>(t2 - t1).count() << " ms (debug build)");
    CHECK(std::chrono::duration_cast<std::chrono::seconds>(t2 - t0).count() < 20);
}

TEST_CASE("project: songs imported from the MIDI corpus round-trip") {
    const std::vector<std::wstring> all = smftest::corpusFiles();
    if (all.empty()) {
        MESSAGE("no MIDI corpus found (set EDIFON_CORPUS_MIDI); test skipped");
        return;
    }
    const std::vector<std::wstring> files = smftest::sampleFiles(all, 12);
    MESSAGE("MIDI corpus: " << all.size() << " files, checking " << files.size() << " (all with EDIFON_LONG_TESTS=1)");
    std::size_t checked = 0, bytesTotal = 0, midiTotal = 0;
    for (const std::wstring& path : files) {
        smftest::Bytes data;
        REQUIRE(smftest::readFileBytes(path, &data));
        const smf::File file = smf::read(ByteSpan(data));
        if (file.tracks.empty()) continue;
        const Song song = importSmf(file);
        const Bytes bytes = saveProject(song);
        Findings f;
        const Song back = loadProject(ByteSpan(bytes), &f);
        INFO(edifon::platform::narrow(path));
        CHECK(f.empty());
        CHECK(describeDifference(song, back) == "");
        CHECK(saveProject(back) == bytes);
        checked++;
        bytesTotal += bytes.size();
        midiTotal += data.size();
    }
    MESSAGE(checked << " files: " << bytesTotal << " bytes as projects, " << midiTotal << " as MIDI");
    CHECK(checked > 0);
}

TEST_CASE("project: not a project, and a newer major version") {
    Findings f;
    Song s = loadProject(ByteSpan(Bytes()), &f);
    CHECK(f.has("project.not_project"));
    CHECK(f.hasErrors());
    CHECK(s.channels.size() == 16);
    const std::string text = "EDIFOM and then some more bytes, not a project file at all";
    Findings g;
    loadProject(ByteSpan((const std::uint8_t*)text.data(), text.size()), &g);
    CHECK(g.has("project.not_project"));
    Bytes mid = smftest::bytes({'M', 'T', 'h', 'd'});
    Findings h;
    loadProject(ByteSpan(mid), &h);
    CHECK(h.hasErrors());

    Bytes b = saveProject(fullSong());
    b[6] = 2;  // major 2
    fixChecksum(b);
    Findings k;
    s = loadProject(ByteSpan(b), &k);
    CHECK(k.has("project.newer_major"));
    CHECK(k.hasErrors());
    CHECK(s.patterns.size() == 1);  // an empty song
    CHECK(s.info.title.empty());
}

TEST_CASE("project: unknown keys and pieces are kept and written back") {
    const Song s = fullSong();
    ProjectExtras extras;
    json::Value top = json::Value::object();
    top.set("futureThing", json::Value::string("x"));
    json::Value nested = json::Value::object();
    nested.set("a", json::Value::integer(1));
    top.set("another", nested);
    extras.unknownKeys.push_back(std::make_pair(std::string(""), top));
    json::Value ch = json::Value::object();
    ch.set("reverb", json::Value::number(0.25));
    extras.unknownKeys.push_back(std::make_pair(std::string("channels/3"), ch));
    json::Value pat = json::Value::object();
    pat.set("tag", json::Value::string("t"));
    extras.unknownKeys.push_back(std::make_pair(std::string("patterns/0"), pat));
    json::Value info = json::Value::object();
    info.set("isrc", json::Value::string("US123"));
    extras.unknownKeys.push_back(std::make_pair(std::string("info"), info));
    extras.unknownPieces.push_back(std::make_pair(std::string("future/blob"), Bytes{1, 2, 3, 4, 5}));
    extras.unknownPieces.push_back(std::make_pair(std::string("future/empty"), Bytes()));

    Bytes b = saveProject(s, &extras);
    // pretend a newer minor version wrote it
    b[8] = 9;
    fixChecksum(b);
    Findings f;
    ProjectExtras got;
    ProjectDetails details;
    const Song back = loadProject(ByteSpan(b), &f, &got, &details);
    CHECK(f.has("project.newer_minor"));
    CHECK(!f.hasErrors());
    CHECK(f.count(Severity::Warning) == 0);
    CHECK(details.minor == 9);
    CHECK(details.checksumOk);
    CHECK(songsEqual(s, back));
    CHECK(got.unknownPieces == extras.unknownPieces);
    REQUIRE(got.unknownKeys.size() == extras.unknownKeys.size());
    for (const std::pair<std::string, json::Value>& u : extras.unknownKeys) {
        bool found = false;
        for (const std::pair<std::string, json::Value>& g : got.unknownKeys) found = found || (g.first == u.first && g.second == u.second);
        INFO(u.first);
        CHECK(found);
    }
    // saved again with what was found: same content (the version is ours, so compare after the header)
    const Bytes again = saveProject(back, &got);
    CHECK(again.size() == b.size());
    Findings f2;
    ProjectExtras got2;
    const Song back2 = loadProject(ByteSpan(again), &f2, &got2);
    CHECK(songsEqual(s, back2));
    CHECK(got2.unknownPieces == extras.unknownPieces);
    CHECK(got2.unknownKeys.size() == extras.unknownKeys.size());
    // an unknown key of a place that no longer exists is dropped without harm
    Song smaller = back;
    smaller.channels.resize(2);
    const Song back3 = loadProject(ByteSpan(saveProject(smaller, &got)));
    CHECK(back3.channels.size() == 2);
}

TEST_CASE("project: a wrong checksum is reported and the song still loads") {
    const Song s = fullSong();
    Bytes b = saveProject(s);
    b[b.size() - 1] ^= 0xFF;
    Findings f;
    ProjectDetails d;
    const Song back = loadProject(ByteSpan(b), &f, nullptr, &d);
    CHECK(f.has("project.checksum"));
    CHECK(!f.hasErrors());
    CHECK(d.checksumChecked);
    CHECK(!d.checksumOk);
    CHECK(songsEqual(s, back));

    Bytes c = saveProject(s);
    c.push_back(0);
    c.push_back(1);
    Findings g;
    const Song back2 = loadProject(ByteSpan(c), &g);
    CHECK(g.has("project.trailing_data"));
    CHECK(songsEqual(s, back2));
}

TEST_CASE("project: a file cut anywhere gives what could be read") {
    const Song s = fullSong();
    const Bytes b = saveProject(s);
    std::size_t withSong = 0;
    const std::size_t step = smftest::longTests() ? 7 : b.size() / 120 + 1;
    for (std::size_t n = 0; n < b.size(); n += (n < 40 ? 1 : step)) {
        Findings f;
        const Song back = loadProject(ByteSpan(b.data(), n), &f);
        if (n < 18) {
            CHECK(f.has("project.not_project"));
        } else {
            CHECK(f.has("project.truncated"));
            if (back.info.title == s.info.title) withSong++;
        }
    }
    CHECK(withSong > 10);
    // cut just before the checksum: all of the song, reported as missing checksum
    Findings g;
    const Song almost = loadProject(ByteSpan(b.data(), b.size() - 2), &g);
    CHECK(g.has("project.truncated"));
    CHECK(songsEqual(s, almost));
}

TEST_CASE("project: damaged pieces and fields do not stop the load") {
    Song s = makeEmptySong(Target());
    Part& p = editPart(s, 0, 0);
    for (int i = 0; i < 100; i++) addNote(p, makeNote(i * 10, 5, 60));
    Bytes b = saveProject(s);
    // find the pattern piece: it is the last piece, just before the checksum
    const std::size_t end = b.size() - 4;
    Bytes cutPiece(b.begin(), b.begin() + (std::ptrdiff_t)(end - 100));
    // the table still says the piece is longer: the file is truncated, the notes that are there are read
    cutPiece.resize(cutPiece.size());
    Findings f;
    loadProject(ByteSpan(cutPiece), &f);
    CHECK(f.has("project.truncated"));

    // flip a byte inside the piece, fix the checksum: the structure holds, the content is wrong but bounded
    Bytes flipped = b;
    flipped[end - 50] = 0xFF;
    flipped[end - 49] = 0xFF;
    flipped[end - 48] = 0xFF;
    fixChecksum(flipped);
    Findings g;
    const Song back = loadProject(ByteSpan(flipped), &g);
    CHECK(back.patterns.size() == 1);
}

TEST_CASE("project: a field of the wrong type gets its default") {
    // a project whose JSON is written by hand
    const std::string json =
        "{\"target\": {\"chip\": 4, \"fmMode\": \"x\"}, \"masterVolume\": 999, \"channels\": [7, {\"volume\": \"loud\", \"pan\": 1000}], "
        "\"patterns\": [{\"name\": 5}], \"playlist\": [\"clip\"], \"info\": {\"title\": 3}, \"markers\": {\"key\": \"H dur\"}}";
    Bytes b;
    const char* magic = "EDIFON";
    b.insert(b.end(), magic, magic + 6);
    b.push_back(1); b.push_back(0); b.push_back(0); b.push_back(0);
    for (int i = 0; i < 4; i++) b.push_back((std::uint8_t)(json.size() >> (8 * i)));
    for (int i = 0; i < 4; i++) b.push_back(0);
    b.insert(b.end(), json.begin(), json.end());
    b.resize(b.size() + 4);
    fixChecksum(b);
    Findings f;
    const Song s = loadProject(ByteSpan(b), &f);
    CHECK(!f.hasErrors());
    CHECK(f.count(Severity::Warning) >= 6);
    CHECK(f.has("project.bad_field"));
    CHECK(s.target.chip == Chip::MA3);
    CHECK(s.masterVolume == 255);
    REQUIRE(s.channels.size() == 2);
    CHECK(s.channels[1].volume == 100);
    CHECK(s.channels[1].pan == 255);
    CHECK(s.patterns.size() == 1);
    CHECK(s.playlist.empty());
    CHECK(!s.markers.key.set());  // a key that is not one: none
}

TEST_CASE("project: hostile counts do not allocate") {
    // 4 billion parts, 4 billion pieces, a table that claims 4 GB pieces
    const std::string json = "{\"patterns\": [{\"parts\": 4000000000}], \"channels\": []}";
    Bytes b;
    const char* magic = "EDIFON";
    b.insert(b.end(), magic, magic + 6);
    b.push_back(1); b.push_back(0); b.push_back(0); b.push_back(0);
    for (int i = 0; i < 4; i++) b.push_back((std::uint8_t)(json.size() >> (8 * i)));
    b.push_back(0xFF); b.push_back(0xFF); b.push_back(0xFF); b.push_back(0xFF);  // pieces
    b.insert(b.end(), json.begin(), json.end());
    b.resize(b.size() + 4);
    Findings f;
    const Song s = loadProject(ByteSpan(b), &f);
    CHECK(f.has("project.truncated"));
    REQUIRE(s.patterns.size() == 1);
    CHECK(s.patterns[0]->parts.size() <= 4096);
}

TEST_CASE("project: damaged files never crash") {
    const Bytes base = saveProject(fullSong());
    std::uint32_t rng = 0xC0FFEEu;
    auto next = [&]() { rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5; return rng; };
    const int iterations = smftest::longTests() ? 3000 : 80;
    for (int i = 0; i < iterations; i++) {
        Bytes data = base;
        const int edits = 1 + (int)(next() % 5);
        for (int e = 0; e < edits && !data.empty(); e++) {
            switch (next() % 5) {
                case 0: data[next() % data.size()] = (std::uint8_t)next(); break;
                case 1: data[next() % data.size()] ^= (std::uint8_t)(1u << (next() % 8)); break;
                case 2: data.resize(next() % (data.size() + 1)); break;
                case 3: {
                    const std::size_t from = next() % data.size();
                    const std::size_t len = 1 + next() % 64;
                    Bytes slice(data.begin() + (std::ptrdiff_t)from, data.begin() + (std::ptrdiff_t)std::min(data.size(), from + len));
                    data.insert(data.begin() + (std::ptrdiff_t)(next() % (data.size() + 1)), slice.begin(), slice.end());
                    break;
                }
                default:
                    if (next() % 2) fixChecksum(data);  // let the damage past the checksum
                    break;
            }
        }
        Findings f;
        ProjectExtras extras;
        const Song s = loadProject(ByteSpan(data), &f, &extras);
        REQUIRE(f.all().size() < 5000);
        // what comes back can be saved and loaded again
        const Song again = loadProject(ByteSpan(saveProject(s, &extras)));
        (void)again;
    }
}

namespace {

// A project file around JSON written by hand, with no pieces.
Bytes projectOf(const std::string& json) {
    Bytes b;
    const char* magic = "EDIFON";
    b.insert(b.end(), magic, magic + 6);
    b.push_back(1); b.push_back(0); b.push_back(0); b.push_back(0);
    for (int i = 0; i < 4; i++) b.push_back((std::uint8_t)(json.size() >> (8 * i)));
    for (int i = 0; i < 4; i++) b.push_back(0);
    b.insert(b.end(), json.begin(), json.end());
    b.resize(b.size() + 4);
    fixChecksum(b);
    return b;
}

}  // namespace

TEST_CASE("project: tempos written backwards load sorted, the later of one tick winning") {
    // they are now sorted before they go into the time map; inserted in file order, a backwards list made the load
    // quadratic (the time is not asserted, which would depend on the machine)
    std::string json = "{\"time\": {\"tempos\": [";
    const int n = 5000;
    for (int i = n; i >= 1; i--) json += "[" + std::to_string(i) + ", " + std::to_string(400000 + i) + "],";
    json += "[7, 1], [7, 2]], \"meters\": [[960, 3, 4], [0, 4, 4]]}}";
    Findings f;
    const Song s = loadProject(ByteSpan(projectOf(json)), &f);
    CHECK(s.time.tempos().size() == (std::size_t)n + 1);  // tick 0 and ticks 1 to n
    CHECK(s.time.microsPerQuarterAt(7) == 2);
    CHECK(s.time.microsPerQuarterAt(n) == (std::uint32_t)(400000 + n));
    CHECK(s.time.meters().size() == 2);
}

TEST_CASE("project: parts are counted over all patterns") {
    std::string json = "{\"channels\": [], \"patterns\": [";
    for (int i = 0; i < 40; i++) json += "{\"parts\": 4096},";
    json += "{\"parts\": 4096}]}";
    Findings f;
    const Song s = loadProject(ByteSpan(projectOf(json)), &f);
    std::size_t parts = 0;
    for (const auto& p : s.patterns) parts += p->parts.size();
    CHECK(parts <= 65536);
    CHECK(f.has("project.too_many"));
    REQUIRE(s.patterns.size() == 41);
    CHECK(s.patterns[0]->parts.size() == 4096);
    CHECK(s.patterns.back()->parts.empty());
}

TEST_CASE("project: unknown keys of many clips are written back") {
    Song s = makeEmptySong(Target());
    s.playlist.clear();
    ProjectExtras extras;
    for (int i = 0; i < 500; i++) {
        Clip c;
        c.start = i * 1920;
        s.playlist.push_back(c);
        json::Value u = json::Value::object();
        u.set("future", json::Value::integer(i));
        extras.unknownKeys.push_back({"playlist/" + std::to_string(i), u});
    }
    const Bytes b = saveProject(s, &extras);
    ProjectExtras back;
    loadProject(ByteSpan(b), nullptr, &back);
    CHECK(back.unknownKeys.size() == 500);
}

TEST_CASE("project: a project with no patterns gets one, which the editors read") {
    for (const char* json : {"{\"patterns\": [], \"channels\": [{}]}", "{\"channels\": [{}, {}]}"}) {
        Findings f;
        const Song s = loadProject(ByteSpan(projectOf(json)), &f);
        REQUIRE(s.patterns.size() == 1);
        REQUIRE(s.patterns[0].get() != nullptr);
        CHECK(s.patterns[0]->part(0) == nullptr);
    }
}

TEST_CASE("project: what a newer version wrote about a pattern is dropped once the pattern was edited") {
    Song s = makeEmptySong(Target());
    s.patterns[0] = std::make_shared<Pattern>();
    addNote(editPart(s, 0, 0), makeNote(0, 480, 60));
    const int second = addPattern(s, "second");
    addNote(editPart(s, second, 1), makeNote(0, 480, 62));
    ProjectExtras made;
    json::Value k0 = json::Value::object();
    k0.set("swing", json::Value::integer(3));
    json::Value k1 = json::Value::object();
    k1.set("swing", json::Value::integer(5));
    made.unknownKeys.push_back(std::make_pair(std::string("patterns/0"), k0));
    made.unknownKeys.push_back(std::make_pair(std::string("patterns/1"), k1));
    made.unknownKeys.push_back(std::make_pair(std::string("channels/0"), k0));
    made.unknownPieces.push_back(std::make_pair(std::string("pattern/0/future"), Bytes{1, 2, 3}));
    made.unknownPieces.push_back(std::make_pair(std::string("pattern/1/future"), Bytes{4, 5}));
    made.unknownPieces.push_back(std::make_pair(std::string("other/thing"), Bytes{9}));
    // made by hand: written as it is
    const Bytes first = saveProject(s, &made);
    ProjectExtras got;
    Findings f;
    const Song loaded = loadProject(ByteSpan(first), &f, &got);
    CHECK(f.count(Severity::Warning) == 0);
    CHECK(got.patternFingerprints.size() == 2);
    // saved again without a change: everything comes back
    Findings f1;
    const Bytes again = saveProject(loaded, &got, &f1);
    CHECK(f1.empty());
    ProjectExtras got2;
    loadProject(ByteSpan(again), nullptr, &got2);
    CHECK(got2.unknownPieces.size() == 3);
    CHECK(got2.unknownKeys.size() == 3);

    // pattern 1 edited: what belonged to it is dropped, the rest stays
    Song edited = loaded;
    addNote(editPart(edited, 1, 2), makeNote(100, 100, 70));
    Findings f2;
    const Bytes afterEdit = saveProject(edited, &got, &f2);
    CHECK(f2.has("project.unknown_dropped"));
    CHECK(f2.count(Severity::Warning) == 1);
    ProjectExtras got3;
    loadProject(ByteSpan(afterEdit), nullptr, &got3);
    bool key0 = false, key1 = false, channel = false, piece0 = false, piece1 = false, other = false;
    for (const std::pair<std::string, json::Value>& u : got3.unknownKeys) {
        key0 = key0 || u.first == "patterns/0";
        key1 = key1 || u.first == "patterns/1";
        channel = channel || u.first == "channels/0";
    }
    for (const std::pair<std::string, Bytes>& u : got3.unknownPieces) {
        piece0 = piece0 || u.first == "pattern/0/future";
        piece1 = piece1 || u.first == "pattern/1/future";
        other = other || u.first == "other/thing";
    }
    CHECK((key0 && piece0 && channel && other));
    CHECK(!key1);
    CHECK(!piece1);

    // pattern 0 removed: pattern 1 moves to its place, and neither pattern's data fits what is there now
    Song removed = loaded;
    removed.patterns.erase(removed.patterns.begin());
    removed.playlist.clear();
    Findings f3;
    const Bytes afterRemove = saveProject(removed, &got, &f3);
    CHECK(f3.count(Severity::Warning) == 2);
    ProjectExtras got4;
    loadProject(ByteSpan(afterRemove), nullptr, &got4);
    for (const std::pair<std::string, json::Value>& u : got4.unknownKeys) CHECK(u.first.compare(0, 9, "patterns/") != 0);
    CHECK(got4.unknownPieces.size() == 1);
}
