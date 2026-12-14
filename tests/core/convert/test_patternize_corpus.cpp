// Finding patterns in real MIDI files (see tests/core/smf/test_corpus.cpp for where they are found): every file must
// come back sounding the same, both ways.
#include "doctest.h"

#include "core/convert/patternize.h"
#include "core/convert/smf_import.h"
#include "core/smf/smf.h"
#include "core/smf/smf_test_util.h"
#include "platform/win32_util.h"

using namespace edifon::core;

TEST_CASE("patternize corpus: real tunes split into patterns and join again without a change of sound") {
    const std::vector<std::wstring> files = smftest::corpusFiles();
    if (files.empty()) {
        MESSAGE("no MIDI corpus found (set EDIFON_CORPUS_MIDI); test skipped");
        return;
    }
    std::size_t checked = 0, gained = 0, gainedApart = 0, patterns = 0, sections = 0, repeated = 0;
    for (const std::wstring& path : files) {
        const std::string name = edifon::platform::narrow(path);
        smftest::Bytes data;
        if (!smftest::readFileBytes(path, &data)) continue;
        const smf::File file = smf::read(ByteSpan(data));
        if (file.tracks.empty() || file.format == 2 || file.division.smpte) continue;
        const Song song = importSmf(file);
        const PatternizeResult r = patternize(song);
        if (!r.ok && r.problem == "The tune has nothing in it to split.") continue;
        CHECK_MESSAGE(r.ok, name << ": " << r.problem);
        if (!r.ok) continue;
        std::string difference;
        CHECK_MESSAGE(soundsTheSame(song, r.song, &difference), name << ": " << difference);
        CHECK_MESSAGE(songLength(r.song) == songLength(song), name << ": the length changed");
        Song back;
        std::string problem;
        CHECK_MESSAGE(onePattern(r.song, &back, &problem), name << ": " << problem);
        CHECK_MESSAGE(soundsTheSame(song, back, &difference), name << " (one pattern again): " << difference);
        checked++;
        patterns += (std::size_t)r.patterns;
        sections += (std::size_t)r.sections;
        repeated += (std::size_t)r.repeatedSections;
        if (r.repeatedSections > 0) gained++;
        // and with the drums apart
        PatternizeOptions apart;
        apart.splitDrums = true;
        const PatternizeResult d = patternize(song, apart);
        CHECK_MESSAGE(d.ok, name << " (drums apart): " << d.problem);
        if (d.ok && d.repeatedSections > 0) gainedApart++;
    }
    MESSAGE("patternize: " << checked << " MIDI files, " << gained << " gained repeating patterns; " << patterns << " patterns for " << sections
                           << " sections, " << repeated << " of them repeats; with the drums apart " << gainedApart << " files gained");
    CHECK(checked > 0);
}
