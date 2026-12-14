// A fuzzer for the converter: damaged and hostile SMAF and Phrase files as a user may open or drop them, through
// import (with the tempo hook the workstation uses), export of what was imported (as it is and after an edit), the
// project round trip of the source file, and Phrase both ways. Each case must not crash, must finish in bounded time
// and must not take unbounded memory.
#include "doctest.h"

#include <windows.h>
#include <psapi.h>

#include <algorithm>
#include <cstring>

#include "core/convert/phrase_export.h"
#include "core/convert/phrase_import.h"
#include "core/convert/smaf_export.h"
#include "core/convert/smaf_import.h"
#include "core/convert/tempo_detect.h"
#include "core/media_test_util.h"
#include "core/model/compare.h"
#include "core/model/edit.h"
#include "core/project/project.h"
#include "platform/time.h"

using namespace edifon::core;
using mediatest::Bytes;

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

std::size_t peakCommit() {
    typedef BOOL(WINAPI * GetInfo)(HANDLE, PROCESS_MEMORY_COUNTERS*, DWORD);
    static GetInfo get = (GetInfo)(void*)GetProcAddress(GetModuleHandleW(L"kernel32.dll"), "K32GetProcessMemoryInfo");
    if (get == nullptr) return 0;
    PROCESS_MEMORY_COUNTERS c;
    std::memset(&c, 0, sizeof c);
    c.cb = sizeof c;
    return get(GetCurrentProcess(), &c, sizeof c) ? c.PeakPagefileUsage : 0;
}

bool isTag(const Bytes& d, std::size_t i) {
    for (int k = 0; k < 3; k++)
        if (!((d[i + k] >= 'A' && d[i + k] <= 'Z') || (d[i + k] >= 'a' && d[i + k] <= 'z'))) return false;
    return true;
}

void damage(Bytes& data, Rng& rng) {
    const int edits = 1 + (int)rng.below(4);
    for (int e = 0; e < edits && data.size() > 8; e++) {
        switch (rng.below(7)) {
            case 0: data[rng.below(data.size())] ^= (std::uint8_t)(1u << rng.below(8)); break;
            case 1: data[rng.below(data.size())] = (std::uint8_t)rng.next(); break;
            case 2: data.resize(8 + rng.below(data.size() - 8)); break;
            case 3: data.insert(data.begin() + (long)rng.below(data.size()), (std::uint8_t)rng.next()); break;
            case 4: data.erase(data.begin() + (long)rng.below(data.size())); break;
            default: {  // the size of a chunk: zero, huge, off by a little
                for (int tries = 0; tries < 50; tries++) {
                    const std::size_t i = rng.below(data.size() - 8);
                    if (!isTag(data, i)) continue;
                    static const std::uint32_t sizes[] = {0u, 0xFFFFFFFFu, 0x7FFFFFFFu, 1u, 3u};
                    std::uint32_t v = sizes[rng.below(5)];
                    if (rng.below(2)) v = ((std::uint32_t)data[i + 4] << 24 | data[i + 5] << 16 | data[i + 6] << 8 | data[i + 7]) + (std::uint32_t)rng.below(9) - 4u;
                    for (int k = 0; k < 4; k++) data[i + 4 + k] = (std::uint8_t)(v >> (24 - 8 * k));
                    break;
                }
            }
        }
    }
}

// The workstation's import of a ringtone (app/files_ringtone.cpp): the tempo hook included.
Song importAsWorkstation(const Bytes& data, Findings* f) {
    SmafImportOptions o;
    o.afterImport = [](Song& s) {
        TempoDetectOptions t;
        if (s.target.timebaseMs > 0) t.gridMicros = (std::int64_t)s.target.timebaseMs * 1000;
        const TempoGuess g = detectTempo(timedNotesOf(s), t);
        if (g.found && g.confidence >= kTempoConfidenceThreshold) applyTempo(s, g);
    };
    return importSmaf(ByteSpan(data), o, f);
}

// One note changed somewhere, so that export encodes a part instead of copying it.
bool editOneNote(Song& s) {
    for (std::size_t p = 0; p < s.patterns.size(); p++)
        for (int ch = 0; ch < (int)s.patterns[p]->parts.size(); ch++) {
            const Part* part = s.patterns[p]->part(ch);
            if (part == nullptr || part->notes.empty()) continue;
            Part& w = editPart(s, (int)p, ch);
            w.notes[0].velocity = (std::uint8_t)(w.notes[0].velocity == 127 ? 100 : 127);
            return true;
        }
    return false;
}

void everything(const Bytes& data) {
    Findings f;
    const Song s = importAsWorkstation(data, &f);
    Findings g;
    const Bytes out = exportSmaf(s, SmafExportOptions(), &g);
    if (!out.empty()) {
        Findings h;
        importSmaf(ByteSpan(out), SmafImportOptions(), &h);
    }
    Song edited = s;
    if (editOneNote(edited)) {
        Findings h;
        const Bytes again = exportSmaf(edited, SmafExportOptions(), &h);
        Findings k;
        if (!again.empty()) importSmaf(ByteSpan(again), SmafImportOptions(), &k);
    }
    SmafExportOptions re;
    re.reencode = true;
    Findings r;
    exportSmaf(s, re, &r);
    // the project round trip keeps the source file
    Findings p;
    const Song back = loadProject(ByteSpan(saveProject(s, nullptr, &p)), &p);
    CHECK((back.source != nullptr) == (s.source != nullptr));
    // Phrase both ways
    if (isPhraseFile(ByteSpan(data))) {
        Findings q;
        const Song ph = importPhrase(ByteSpan(data), &q);
        Findings q2;
        const Bytes pb = exportPhrase(ph, PhraseExportOptions(), &q2);
        Findings q3;
        if (!pb.empty()) importPhrase(ByteSpan(pb), &q3);
    }
    Findings q4;
    exportPhrase(s, PhraseExportOptions(), &q4);
}

std::vector<Bytes> bases(bool full) {
    std::vector<Bytes> out;
    std::vector<std::string> files;
    mediatest::findFiles(mediatest::corpusRoot(), ".mmf", &files);
    mediatest::findFiles(mediatest::corpusRoot(), ".spf", &files);
    const std::size_t want = full ? 80 : 10;
    std::size_t taken = 0;
    for (std::size_t i = 0; i < files.size() && taken < want; i += files.size() / want + 1) {
        Bytes b;
        if (mediatest::readBytes(files[i], &b) && b.size() <= 48 * 1024) {
            out.push_back(b);
            taken++;
        }
    }
    return out;
}

}  // namespace

TEST_CASE("convert fuzz: damaged ringtones and phrases import, export and round-trip without a crash or a hang") {
    const bool full = mediatest::longTests();
    const std::vector<Bytes> base = bases(full);
    if (base.empty()) {
        MESSAGE("no corpus files; skipped");
        return;
    }
    const int iterations = full ? 5000 : 60;
    const std::size_t startPeak = peakCommit();
    Rng rng{0xC0417E57u};
    std::int64_t slowest = 0;
    for (const Bytes& b : base) everything(b);
    for (int iter = 0; iter < iterations; iter++) {
        Bytes data = base[rng.below(base.size())];
        damage(data, rng);
        const std::int64_t t0 = edifon::platform::monotonicMicros();
        everything(data);
        const std::int64_t us = edifon::platform::monotonicMicros() - t0;
        slowest = std::max(slowest, us);
        INFO("case " << iter << " of " << data.size() << " bytes");
        REQUIRE(us < 10000000);
        if (startPeak != 0) REQUIRE(peakCommit() - startPeak < 400u * 1024 * 1024);
    }
    MESSAGE(base.size() << " files, " << iterations << " damaged cases, the slowest " << slowest / 1000 << " ms");
}

TEST_CASE("convert: songs at the limits are written for every chip and read back") {
    for (Chip chip : {Chip::MA1, Chip::MA2, Chip::MA3, Chip::MA5, Chip::MA7}) {
        Target t;
        t.chip = chip;
        INFO("chip " << (int)chip);
        // empty
        {
            Findings f;
            const Bytes b = exportSmaf(makeEmptySong(t), SmafExportOptions(), &f);
            if (!b.empty()) importSmaf(ByteSpan(b));
            exportPhrase(makeEmptySong(t));
        }
        // keys 0 and 127, a note at the end of time, a very long note, a tempo of one microsecond and the slowest
        Song s = makeEmptySong(t);
        s.time.setTempo(0, 1);
        s.time.setTempo(480, 16777215);
        Part& p = editPart(s, 0, 0);
        for (int key : {0, 127}) {
            Note n;
            n.start = key;
            n.length = 1;
            n.key = (std::uint8_t)key;
            addNote(p, n);
        }
        Note late;
        late.start = kMaxTick - 1;
        late.length = 1;
        late.key = 60;
        addNote(p, late);
        Note longNote;
        longNote.start = 10;
        longNote.length = kMaxTick;
        longNote.key = 61;
        addNote(p, longNote);
        editPattern(s, 0).length = kMaxTick;
        Findings f;
        const Bytes b = exportSmaf(s, SmafExportOptions(), &f);
        // millions of hours long: refused, not written with millions of NOPs (bad_alloc on MA-2) or wrapped durations
        if (chip != Chip::MA1) {
            CHECK(b.empty());
            CHECK(f.has("convert.smaf.too_long"));
        }
        Findings g;
        exportPhrase(s, PhraseExportOptions(), &g);
        // within the limit, with a start marker after the end: the start point stays inside the track
        Song ok = makeEmptySong(t);
        Note n;
        n.start = 0;
        n.length = 480;
        n.key = 60;
        addNote(editPart(ok, 0, 0), n);
        ok.markers.start = 480 * 64;
        Findings h;
        const Bytes c = exportSmaf(ok, SmafExportOptions(), &h);
        if (chip != Chip::MA1 && chip != Chip::MA2) {
            REQUIRE_FALSE(c.empty());
            Findings k;
            const Song back = importSmaf(ByteSpan(c), SmafImportOptions(), &k);
            CHECK_FALSE(k.hasErrors());
            CHECK(back.markers.start <= songLength(back));
        }
    }
}

TEST_CASE("convert: a file of 16 or 17 bytes is not read past its end when sniffed for Phrase") {
    for (std::size_t n : {16u, 17u}) {
        // on the heap, sized exactly, so that a read past the end is one the debug heap can see
        std::vector<std::uint8_t> b(n, 0);
        std::memcpy(b.data(), "MMMD\0\0\0\x08CNTI", 12);
        CHECK_FALSE(isPhraseFile(ByteSpan(b)));
    }
}
