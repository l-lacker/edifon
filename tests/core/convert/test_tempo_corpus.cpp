// The detector against real tunes: the MIDI files of the corpus folders (see tests/core/smf/test_corpus.cpp for where they
// are found), rendered to milliseconds with their own tempo and rounded to a 4 ms grid, with the tempo taken away.
// The default run takes a sample; EDIFON_LONG_TESTS=1 takes every distinct file and checks the numbers of
// docs/spec/tempo-detect.md.
#include "doctest.h"

#include <cmath>
#include <set>
#include <string>

#include "core/convert/tempo_detect.h"
#include "core/smf/smf_test_util.h"
#include "platform/win32_util.h"

using namespace edifon::core;

namespace {

std::uint64_t fnv(const std::vector<std::uint8_t>& data) {
    std::uint64_t h = 1469598103934665603ull;
    for (std::uint8_t b : data) h = (h ^ b) * 1099511628211ull;
    return h;
}

bool withinRel(double a, double b, double rel) { return std::fabs(a / b - 1.0) <= rel; }

}  // namespace

TEST_CASE("tempo: real tunes without their tempo") {
    const std::vector<std::wstring> all = smftest::corpusFiles();
    if (all.empty()) {
        MESSAGE("no MIDI corpus found (set EDIFON_CORPUS_MIDI); test skipped");
        return;
    }
    const std::vector<std::wstring> files = smftest::sampleFiles(all, 6);
    std::set<std::uint64_t> seen;
    int cuts = 0, singles = 0, exact = 0, octave = 0, multis = 0, multiRight = 0;
    std::string failures, multiFailures;
    for (const std::wstring& path : files) {
        smftest::Bytes data;
        REQUIRE(smftest::readFileBytes(path, &data));
        if (!seen.insert(fnv(data)).second) continue;
        const smf::File file = smf::read(ByteSpan(data));
        SmfTempoTruth truth;
        const std::vector<TimedNote> notes = timedNotesOfSmf(file, 4000, &truth);
        if (notes.size() < 8) continue;
        const TempoGuess g = detectTempo(notes);
        const double found = g.found ? 60e6 / (double)g.microsPerQuarter : 0.0;
        if (g.segments.size() > 1) cuts++;
        const bool isExact = g.found && withinRel(found, truth.bpm, 0.01);
        const bool isOctave = g.found && (withinRel(found, truth.bpm * 2, 0.01) || withinRel(found, truth.bpm / 2, 0.01));
        if (truth.distinctTempos <= 1) {
            singles++;
            if (isExact) exact++;
            else if (isOctave) octave++;
            else failures += "  " + edifon::platform::narrow(path) + ": truth " + std::to_string(truth.bpm) + ", found " + std::to_string(found) + ", confidence " + std::to_string(g.confidence) + "\n";
        } else {
            multis++;
            if (isExact || isOctave) multiRight++;
            else multiFailures += "  " + edifon::platform::narrow(path) + ": main tempo " + std::to_string(truth.bpm) + ", found " + std::to_string(found) + ", " + std::to_string(g.segments.size()) + " segments\n";
        }
    }
    MESSAGE("single-tempo tunes: " << singles << ", exact " << exact << ", half or double " << octave << "; tunes that change tempo: " << multis
                                   << ", the main tempo found (or half or double) for " << multiRight << "; tunes cut at a change of tempo: " << cuts);
    if (!failures.empty()) MESSAGE("single-tempo tunes not found:\n" << failures);
    if (!multiFailures.empty()) MESSAGE("tunes that change tempo, main tempo not found:\n" << multiFailures);
    if (singles > 0) {
        // the numbers of docs/spec/tempo-detect.md are for the full set; a sample must not be much worse than a coin
        const double need = smftest::longTests() ? 0.85 : 0.5;
        CHECK((double)(exact + octave) / (double)singles >= need);
    }
}
