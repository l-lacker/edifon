// Checks against real MIDI files and against damaged ones.
//
// The corpus is every .mid file under the folders in the environment variable EDIFON_CORPUS_MIDI (separated by
// ';', a folder or a file each), or else under the two default folders of the reference material. When none of
// them exists the corpus test says so and passes.
//
// Both tests have a short form for every run and a long one for EDIFON_LONG_TESTS=1 (see long_tests.h). The damage
// test always starts from files built here, so that it finds the same things on every machine; the long form adds
// real files from the corpus and many more damaged copies.
#include "doctest.h"

#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

#include "core/smf/ops.h"
#include "core/smf/smf.h"
#include "core/smf/tempo.h"
#include "long_tests.h"
#include "platform/file.h"
#include "platform/path.h"
#include "smf_test_util.h"

using namespace edifon::core;
using namespace edifon::core::smf;
using namespace smftest;
using edifon::testing::longTests;

namespace {

void collect(const std::string& path, std::vector<std::string>* out, int depth) {
    if (edifon::platform::fileExists(path)) {
        out->push_back(path);
        return;
    }
    std::vector<edifon::platform::DirEntry> entries;
    if (depth > 12 || !edifon::platform::listDir(path, &entries)) return;
    for (const edifon::platform::DirEntry& e : entries) {
        const std::string full = edifon::platform::join(path, e.name);
        if (e.isDir) collect(full, out, depth + 1);
        else if (edifon::platform::extension(e.name) == ".mid") out->push_back(full);
    }
}

std::vector<std::string> corpusFiles() {
    std::vector<std::string> roots;
    const char* env = std::getenv("EDIFON_CORPUS_MIDI");
    if (env != nullptr && *env != 0) {
        const std::string s(env);
        std::size_t start = 0;
        while (start <= s.size()) {
            std::size_t end = s.find(';', start);
            if (end == std::string::npos) end = s.size();
            if (end > start) roots.push_back(s.substr(start, end - start));
            start = end + 1;
        }
    } else {
        roots.push_back("D:\\GitHub\\edifon-ref\\yamaha");
        roots.push_back("D:\\GitHub\\mmf_web_player\\Yamaha SMAF demo ringtones");
    }
    std::vector<std::string> files;
    for (const std::string& r : roots) collect(r, &files, 0);
    return files;
}

std::size_t totalNotes(const File& f) {
    std::size_t n = 0;
    for (const Track& t : f.tracks) n += notesFromTrack(t).size();
    return n;
}

}  // namespace

TEST_CASE("corpus: real MIDI files read without errors and round-trip") {
    const std::vector<std::string> files = corpusFiles();
    if (files.empty()) {
        MESSAGE("no MIDI corpus found (set EDIFON_CORPUS_MIDI); test skipped");
        return;
    }
    // Every file is read. Writing it back in three ways, merging it and its tempo map are checked on every eighth
    // file, or on all of them in the long form: they test the writer and the operations, for which a spread of
    // real files serves as well as all of them, and in a debug build they cost most of the time.
    const std::size_t stride = longTests() ? 1 : 8;
    MESSAGE("MIDI corpus: " << files.size() << " files, every " << stride << " fully");
    std::size_t formats[3] = {0, 0, 0};
    for (std::size_t index = 0; index < files.size(); index++) {
        const std::string& name = files[index];
        Bytes data;
        std::string error;
        REQUIRE_MESSAGE(edifon::platform::readFile(name, &data, &error), error);
        Findings f;
        const File file = readBytes(data, &f);
        for (const Finding& fi : f.all())
            if (fi.severity == Severity::Error) FAIL_CHECK(name << ": " << fi.code << ": " << fi.detail);
        if (file.tracks.empty()) continue;
        formats[file.format]++;

        if (index % stride != 0) continue;

        // read, write, read
        for (int variant = 0; variant < 3; variant++) {
            WriteOptions o;
            o.runningStatus = variant == 1;
            o.riff = variant == 2;
            Findings wf;
            const Bytes out = write(file, o, &wf);
            Findings rf;
            const File back = readBytes(out, &rf);
            CHECK_MESSAGE(back == file, name << " variant " << variant);
            CHECK_MESSAGE(!rf.hasErrors(), name);
            CHECK_MESSAGE(!rf.has("smf.truncated"), name);
        }

        // merged to format 0, the notes stay
        WriteOptions o0;
        o0.format = OutputFormat::Format0;
        const File merged = readBytes(write(file, o0));
        CHECK_MESSAGE(merged.tracks.size() == 1, name);
        CHECK_MESSAGE(totalNotes(merged) == totalNotes(file), name);

        // the tempo map works on it
        const TempoMap map = TempoMap::fromFile(file);
        const std::uint64_t last = file.lastTick();
        const std::uint64_t us = map.tickToMicros(last);
        CHECK_MESSAGE(map.microsToTick(us) >= last, name);
    }
    MESSAGE("formats 0/1/2: " << formats[0] << "/" << formats[1] << "/" << formats[2]);
}

namespace {

struct Rng {
    std::uint32_t s;
    std::uint32_t next() {
        s ^= s << 13;
        s ^= s >> 17;
        s ^= s << 5;
        return s;
    }
    std::size_t below(std::size_t n) { return n == 0 ? 0 : next() % n; }
};

// A format 1 file with running status, tempo and signature changes, notes, controllers and a system exclusive.
Bytes syntheticFormat1() {
    File f;
    f.format = 1;
    f.division = Division::perQuarter(480);
    Track c;
    c.events = {trackName(0, "Conductor"), tempo(0, 500000), timeSignature(0, 4, 2), tempo(960, 400000), endOfTrack(1920)};
    Track t;
    t.events.push_back(trackName(0, "Piano"));
    t.events.push_back(programChange(0, 0, 1));
    for (int i = 0; i < 40; i++) {
        t.events.push_back(noteOn(i * 48, 0, 50 + i % 12, 90));
        t.events.push_back(controller(i * 48 + 10, 0, 1, i));
        t.events.push_back(noteOff(i * 48 + 40, 0, 50 + i % 12, 0));
    }
    t.events.push_back(sysEx(2000, 0xF0, bytes({0x43, 0x10, 0x4C, 0x00, 0x00, 0x7E, 0x00, 0xF7})));
    t.events.push_back(endOfTrack(2000));
    f.tracks = {c, t};
    WriteOptions o;
    o.runningStatus = true;
    return write(f, o);
}

// A format 0 file with SMPTE time in a RIFF wrapper: packets of system exclusive, rare meta events, every kind of
// channel message.
Bytes syntheticRiffSmpte() {
    File f;
    f.format = 0;
    f.division = Division::perFrame(25, 40);
    Track t;
    t.events.push_back(textEvent(0, meta::kCopyright, "(c) test"));
    t.events.push_back(keySignature(0, -3, true));
    t.events.push_back(metaEvent(0, 0x60, bytes({1, 2, 3})));
    t.events.push_back(sequencerSpecific(0, bytes({0x43, 0x79, 0x06})));
    t.events.push_back(sysEx(5, 0xF0, bytes({0x43, 0x12, 0x00})));
    t.events.push_back(sysEx(9, 0xF7, bytes({0x43, 0x12, 0x00, 0xF7})));
    for (int i = 0; i < 24; i++) {
        const int ch = i % 16;
        t.events.push_back(noteOn(10 + i * 20, ch, 40 + i, 100));
        t.events.push_back(keyPressure(12 + i * 20, ch, 40 + i, 30));
        t.events.push_back(channelPressure(14 + i * 20, ch, 50));
        t.events.push_back(pitchBend(16 + i * 20, ch, 8192 + i * 100));
        t.events.push_back(noteOff(18 + i * 20, ch, 40 + i, 64));
    }
    t.events.push_back(endOfTrack(600));
    f.tracks = {t};
    WriteOptions o;
    o.riff = true;
    return write(f, o);
}

// A format 2 file built by hand: a long header, an unknown chunk between the tracks, note-ons with velocity 0.
Bytes syntheticOddChunks() {
    Bytes b = header(2, 2, 96, 8);
    b.push_back(0);
    b.push_back(0);
    Bytes first = bytes({0x00, 0xFF, 0x03, 0x01, 'A', 0x00, 0x90, 0x3C, 0x40, 0x60, 0x3C, 0x00, 0x00, 0x3E, 0x40, 0x60, 0x3E, 0x00});
    append(first, endOfTrackBytes());
    append(b, track(first));
    append(b, chunk("XFIH", bytes({1, 2, 3, 4, 5})));
    Bytes second = bytes({0x00, 0xFF, 0x51, 0x03, 0x07, 0xA1, 0x20, 0x00, 0xC1, 0x05, 0x10, 0xB1, 0x07, 0x64, 0x00, 0x91, 0x30, 0x50,
                          0x83, 0x60, 0x81, 0x30, 0x00});
    append(second, endOfTrackBytes());
    append(b, track(second));
    return b;
}

}  // namespace

TEST_CASE("damage: flipped, cut and repeated bytes never crash or hang") {
    std::vector<Bytes> bases;
    bases.push_back(syntheticFormat1());
    bases.push_back(syntheticRiffSmpte());
    bases.push_back(syntheticOddChunks());
    const bool full = longTests();
    if (full) {
        // up to 8 real files spread over the corpus, none larger than 20000 bytes
        const std::vector<std::string> files = corpusFiles();
        for (std::size_t i = 0; i < files.size() && bases.size() < 11; i += (files.size() / 8) + 1) {
            Bytes data;
            if (edifon::platform::readFile(files[i], &data, nullptr) && data.size() <= 20000) bases.push_back(data);
        }
    }
    const int iterations = full ? 20000 : 400;
    MESSAGE("damage test: " << iterations << " inputs made from " << bases.size() << " base files");

    // A fixed seed: a failure comes back on the next run, and the short form is the start of the long one.
    Rng rng{0x2545F491u};
    int withTracks = 0;
    for (int iter = 0; iter < iterations; iter++) {
        Bytes data = bases[rng.below(bases.size())];
        const int edits = 1 + (int)rng.below(4);
        for (int e = 0; e < edits && !data.empty(); e++) {
            switch (rng.below(6)) {
                case 0: data[rng.below(data.size())] ^= (std::uint8_t)(1u << rng.below(8)); break;  // flip a bit
                case 1: data[rng.below(data.size())] = (std::uint8_t)rng.next(); break;              // any byte
                case 2: data[rng.below(data.size())] = (rng.next() & 1) ? 0xFF : 0x00; break;
                case 3: data.resize(rng.below(data.size() + 1)); break;                               // cut
                case 4: {                                                                              // repeat a slice
                    const std::size_t from = rng.below(data.size());
                    const std::size_t len = 1 + rng.below(64);
                    const std::size_t to = rng.below(data.size() + 1);
                    Bytes slice(data.begin() + from, data.begin() + std::min(data.size(), from + len));
                    data.insert(data.begin() + to, slice.begin(), slice.end());
                    break;
                }
                default: {                                                                             // drop a slice
                    const std::size_t from = rng.below(data.size());
                    const std::size_t len = 1 + rng.below(32);
                    data.erase(data.begin() + from, data.begin() + std::min(data.size(), from + len));
                    break;
                }
            }
        }
        Findings f;
        const File file = readBytes(data, &f);
        // bounded: an event needs at least a delta time and a status or data byte (the added end-of-track needs none)
        REQUIRE(file.eventCount() <= data.size() + file.tracks.size());
        REQUIRE(f.all().size() < 400);
        for (const Track& t : file.tracks) {
            REQUIRE(!t.events.empty());
            CHECK(t.events.back().isEndOfTrack());
        }
        if (file.tracks.empty()) continue;
        withTracks++;
        // what the reader returns is writable and reads back the same, and the other functions cope with it
        const File back = readBytes(write(file));
        REQUIRE(back == file);
        const TempoMap map = TempoMap::fromFile(file);
        map.tickToMicros(file.lastTick());
        map.tickToBarBeat(file.lastTick());
        const File merged = mergeTracks(file);
        REQUIRE(merged.tracks.size() == 1);
        for (const Track& t : file.tracks) {
            const std::vector<Note> notes = notesFromTrack(t);
            splitByChannel(t);
            replaceNotes(t, notes);
        }
    }
    MESSAGE("damaged inputs that still had tracks: " << withTracks << " of " << iterations);
    // most damage leaves something readable, so the checks after the reader did run
    CHECK(withTracks > iterations / 2);
}
