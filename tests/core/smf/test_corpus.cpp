// Checks against real MIDI files and against damaged ones.
//
// The corpus is every .mid file under the folders in the environment variable EDIFON_CORPUS_MIDI (separated by
// ';', a folder or a file each), or else under the two default folders of the reference material. When none of
// them exists the corpus tests say so and pass, and the damage test uses a file built in the test.
#include "doctest.h"

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

#include <windows.h>

#include "core/smf/ops.h"
#include "core/smf/smf.h"
#include "core/smf/tempo.h"
#include "platform/win32_util.h"
#include "smf_test_util.h"

using namespace edifon::core;
using namespace edifon::core::smf;
using namespace smftest;

namespace {

bool endsWithMid(const std::wstring& name) {
    if (name.size() < 4) return false;
    std::wstring ext = name.substr(name.size() - 4);
    for (wchar_t& c : ext)
        if (c >= L'A' && c <= L'Z') c = (wchar_t)(c - L'A' + L'a');
    return ext == L".mid";
}

void collect(const std::wstring& path, std::vector<std::wstring>* out, int depth) {
    const DWORD attr = GetFileAttributesW(path.c_str());
    if (attr == INVALID_FILE_ATTRIBUTES) return;
    if ((attr & FILE_ATTRIBUTE_DIRECTORY) == 0) {
        out->push_back(path);
        return;
    }
    if (depth > 12) return;
    WIN32_FIND_DATAW fd;
    HANDLE h = FindFirstFileW((path + L"\\*").c_str(), &fd);
    if (h == INVALID_HANDLE_VALUE) return;
    do {
        const std::wstring name = fd.cFileName;
        if (name == L"." || name == L"..") continue;
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) continue;
        const std::wstring full = path + L"\\" + name;
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) collect(full, out, depth + 1);
        else if (endsWithMid(name)) out->push_back(full);
    } while (FindNextFileW(h, &fd));
    FindClose(h);
}

std::vector<std::wstring> corpusFiles() {
    std::vector<std::wstring> roots;
    wchar_t env[4096];
    const DWORD n = GetEnvironmentVariableW(L"EDIFON_CORPUS_MIDI", env, 4096);
    if (n > 0 && n < 4096) {
        std::wstring s(env, n);
        std::size_t start = 0;
        while (start <= s.size()) {
            std::size_t end = s.find(L';', start);
            if (end == std::wstring::npos) end = s.size();
            if (end > start) roots.push_back(s.substr(start, end - start));
            start = end + 1;
        }
    } else {
        roots.push_back(L"D:\\GitHub\\edifon-ref\\yamaha");
        roots.push_back(L"D:\\GitHub\\mmf_web_player\\Yamaha SMAF demo ringtones");
    }
    std::vector<std::wstring> files;
    for (const std::wstring& r : roots) collect(r, &files, 0);
    return files;
}

bool readFile(const std::wstring& path, Bytes* out) {
    std::FILE* f = _wfopen(path.c_str(), L"rb");
    if (f == nullptr) return false;
    std::uint8_t buf[65536];
    std::size_t n;
    while ((n = std::fread(buf, 1, sizeof buf, f)) > 0) out->insert(out->end(), buf, buf + n);
    std::fclose(f);
    return true;
}

std::size_t totalNotes(const File& f) {
    std::size_t n = 0;
    for (const Track& t : f.tracks) n += notesFromTrack(t).size();
    return n;
}

}  // namespace

TEST_CASE("corpus: real MIDI files read without errors and round-trip") {
    const std::vector<std::wstring> files = corpusFiles();
    if (files.empty()) {
        MESSAGE("no MIDI corpus found (set EDIFON_CORPUS_MIDI); test skipped");
        return;
    }
    MESSAGE("MIDI corpus: " << files.size() << " files");
    std::size_t formats[3] = {0, 0, 0};
    for (const std::wstring& path : files) {
        const std::string name = edifon::platform::narrow(path);
        Bytes data;
        REQUIRE_MESSAGE(readFile(path, &data), name);
        Findings f;
        const File file = readBytes(data, &f);
        for (const Finding& fi : f.all())
            if (fi.severity == Severity::Error) FAIL_CHECK(name << ": " << fi.code << ": " << fi.detail);
        if (file.tracks.empty()) continue;
        formats[file.format]++;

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

Bytes syntheticFile() {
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

}  // namespace

TEST_CASE("damage: flipped, cut and repeated bytes never crash or hang") {
    std::vector<Bytes> bases;
    bases.push_back(syntheticFile());
    const std::vector<std::wstring> files = corpusFiles();
    // up to 8 real files spread over the corpus, none larger than 20000 bytes
    for (std::size_t i = 0; i < files.size() && bases.size() < 9; i += (files.size() / 8) + 1) {
        Bytes data;
        if (readFile(files[i], &data) && data.size() <= 20000) bases.push_back(data);
    }
    MESSAGE("damage test on " << bases.size() << " base files");

    Rng rng{0x2545F491u};
    const auto started = std::chrono::steady_clock::now();
    std::size_t withTracks = 0;
    for (int iter = 0; iter < 3000; iter++) {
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
    const auto seconds = std::chrono::duration_cast<std::chrono::seconds>(std::chrono::steady_clock::now() - started).count();
    MESSAGE("damaged inputs that still had tracks: " << withTracks << " of 3000, " << seconds << " s");
    CHECK(withTracks > 500);
    CHECK(seconds < 120);
}
