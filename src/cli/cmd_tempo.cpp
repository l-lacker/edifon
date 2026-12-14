// tempo: strip the tempo from a MIDI file as a SMAF would, find it again, and show both.
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

#include "cli/command.h"
#include "core/convert/tempo_detect.h"
#include "core/findings.h"
#include "core/smf/smf.h"
#include "core/smf/tempo.h"
#include "platform/file.h"

namespace {

using namespace edifon::core;

int runTempo(const std::vector<std::string>& args) {
    if (args.size() < 1 || args.size() > 2) {
        std::fprintf(stderr, "usage: edifon-cli tempo <file.mid> [grid in ms]\n");
        return 2;
    }
    std::vector<std::uint8_t> data;
    std::string error;
    if (!edifon::platform::readFile(args[0], &data, &error)) {
        std::fprintf(stderr, "edifon-cli: cannot read \"%s\": %s\n", args[0].c_str(), error.c_str());
        return 1;
    }
    Findings findings;
    const smf::File file = smf::read(ByteSpan(data), &findings);
    if (findings.hasErrors() || file.tracks.empty()) {
        std::fprintf(stderr, "edifon-cli: \"%s\" is not a usable MIDI file\n", args[0].c_str());
        return 1;
    }
    const int gridMs = args.size() > 1 ? std::atoi(args[1].c_str()) : 4;
    TempoDetectOptions options;
    options.gridMicros = (gridMs > 0 && gridMs <= 1000 ? gridMs : 4) * 1000;  // gridMs * 1000 overflowed for large values
    SmfTempoTruth truth;
    const std::vector<TimedNote> notes = timedNotesOfSmf(file, options.gridMicros, &truth);
    const std::size_t distinct = truth.distinctTempos;
    const double trueBpm = truth.bpm;
    const TempoGuess g = detectTempo(notes, options);
    std::printf("notes: %u, grid %d ms\n", (unsigned)notes.size(), (int)(options.gridMicros / 1000));
    std::printf("truth: %.2f beats per minute%s\n", trueBpm, distinct > 1 ? " at the start (the file changes tempo)" : "");
    if (!g.found) {
        std::printf("found: nothing (too few notes)\n");
        return 0;
    }
    std::printf("found: %.2f beats per minute, meter %d/%d, confidence %.2f%s\n", 60e6 / (double)g.microsPerQuarter, g.meterNumerator,
                g.meterDenominator, g.confidence, g.confidence < kTempoConfidenceThreshold ? " (too low: 125 would be kept)" : "");
    std::printf("first beat at %.1f ms, first bar at %.1f ms\n", (double)g.firstBeatMicros / 1000.0, (double)g.firstBarMicros / 1000.0);
    for (std::size_t i = 0; i < g.segments.size(); i++)
        std::printf("segment %u: from %.1f ms, %.2f beats per minute, fit %.2f\n", (unsigned)i, (double)g.segments[i].startMicros / 1000.0,
                    60e6 / (double)g.segments[i].microsPerQuarter, g.segments[i].fit);
    for (const TempoCandidate& c : g.runnersUp) std::printf("  also %.2f beats per minute (%.0f %%)\n", 60e6 / (double)c.microsPerQuarter, c.share * 100.0);
    return 0;
}

edifon::cli::Command tempoCommand("tempo", "find the tempo of a MIDI file that has been reduced to milliseconds", "tempo <file.mid> [grid in ms]", runTempo);

}  // namespace
