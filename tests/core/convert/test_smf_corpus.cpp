// The converters against real MIDI files (see tests/core/smf/test_corpus.cpp for where they are found).
#include "doctest.h"

#include <algorithm>
#include <tuple>

#include "convert_test_util.h"
#include "core/smf/ops.h"
#include "core/smf/smf_test_util.h"
#include "platform/win32_util.h"

using namespace edifon::core;
using namespace converttest;

typedef std::tuple<Tick, Tick, int, int, int> NoteKey;  // start, length, key, velocity, channel

// The notes of a file as the song should have them, found without the importer: the SMF module pairs the notes
// of the merged track, and the times are rescaled to 480 ticks per quarter note here.
static std::vector<NoteKey> expectedNotes(const smf::File& file) {
    std::vector<NoteKey> out;
    const smf::File merged = smf::mergeTracks(file);
    const std::uint64_t ppq = file.division.ticksPerQuarter;
    auto rescale = [&](std::uint64_t t) { return (Tick)((t * 960 + ppq) / (2 * ppq)); };
    for (const smf::Track& t : merged.tracks)
        for (const smf::Note& n : smf::notesFromTrack(t)) {
            const Tick start = rescale(n.start);
            const Tick end = rescale(n.start + n.length);
            out.push_back(NoteKey(start, std::max<Tick>(1, end - start), n.key, n.velocity, n.channel));
        }
    std::sort(out.begin(), out.end());
    return out;
}

static std::vector<NoteKey> songNotes(const Song& s) {
    std::vector<NoteKey> out;
    const std::vector<FlatChannel> fl = flatten(s);
    for (std::size_t c = 0; c < fl.size(); c++)
        for (const Note& n : fl[c].notes) out.push_back(NoteKey(n.start, n.length, n.key, n.velocity, (int)c));
    std::sort(out.begin(), out.end());
    return out;
}

static bool usesPorts(const smf::File& f) {
    for (const smf::Track& t : f.tracks)
        for (const smf::Event& e : t.events)
            if (e.isMeta(smf::meta::kPort)) return true;
    return false;
}

TEST_CASE("corpus: real MIDI files import without errors and export back to the same notes") {
    const std::vector<std::wstring> all = smftest::corpusFiles();
    if (all.empty()) {
        MESSAGE("no MIDI corpus found (set EDIFON_CORPUS_MIDI); test skipped");
        return;
    }
    const std::vector<std::wstring> files = smftest::sampleFiles(all, 60);
    MESSAGE("MIDI corpus: " << all.size() << " files, checking " << files.size() << " (all with EDIFON_LONG_TESTS=1)");
    std::size_t checked = 0, notes = 0;
    for (const std::wstring& path : files) {
        const std::string name = edifon::platform::narrow(path);
        smftest::Bytes data;
        REQUIRE_MESSAGE(smftest::readFileBytes(path, &data), name);
        const smf::File file = smf::read(ByteSpan(data));
        if (file.tracks.empty() || file.format == 2 || file.division.smpte) continue;

        Findings fin;
        const Song song = importSmf(file, SmfImportOptions(), &fin);
        for (const Finding& f : fin.all())
            if (f.severity == Severity::Error) FAIL_CHECK(name << ": " << f.code << ": " << f.detail);

        // the same song comes back through a file, in both formats
        const Song back = throughFile(song);
        CHECK_MESSAGE(songDifference(song, back).empty(), name << ": " << songDifference(song, back));
        SmfExportOptions zero;
        zero.format = 0;
        Song noNames = song;
        for (Channel& c : noNames.channels) c.name.clear();
        Song back0 = throughFile(song, zero);
        for (Channel& c : back0.channels) c.name.clear();  // a format 0 file has one track: its name is the title, and the name of a lone channel
        CHECK_MESSAGE(songDifference(noNames, back0).empty(), name << " (format 0): " << songDifference(noNames, back0));

        // the notes are the ones the file had
        if (!usesPorts(file)) {
            const std::vector<NoteKey> want = expectedNotes(file);
            CHECK_MESSAGE(songNotes(song) == want, name << ": notes of the import");
            CHECK_MESSAGE(songNotes(back) == want, name << ": notes after export and import");
            notes += want.size();
        }
        checked++;
    }
    MESSAGE(checked << " files checked, " << notes << " notes compared");
    CHECK(checked > 0);
}
