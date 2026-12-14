// targets: print what each chip can do, as a table.
#include <cstdio>
#include <string>
#include <vector>

#include "cli/command.h"
#include "core/target.h"

namespace {

using namespace edifon::core;

struct Column {
    Target target;
    TargetLimits limits;
    std::string name;
};

std::string number(int v) {
    if (v == kUnknown) return "?";
    return std::to_string(v);
}

std::string keyRange(int lo, int hi) {
    if (lo == kUnknown) return "?";
    return std::to_string(lo) + "-" + (hi == kUnknown ? std::string("?") : std::to_string(hi));
}

std::string formats(const TargetLimits& l) {
    static const char* names[kStreamFormatCount] = {"A4", "P8", "P16", "A4s", "P8s", "P16s"};
    std::string s;
    for (int i = 0; i < kStreamFormatCount; i++) {
        if (!streamFormatAllowed(l, (StreamFormat)i)) continue;
        if (!s.empty()) s += ",";
        s += names[i];
    }
    return s.empty() ? "none" : s;
}

std::string timebases(const TargetLimits& l) {
    std::string s;
    for (int i = 0; i < kTimebaseCount; i++) {
        if (!timebaseAllowed(l, kTimebases[i])) continue;
        if (!s.empty()) s += ",";
        s += std::to_string(kTimebases[i]);
    }
    return s.empty() ? "?" : s;
}

const char* curve(VelocityCurve c) {
    switch (c) {
        case VelocityCurve::None: return "none";
        case VelocityCurve::Table32: return "table32";
        case VelocityCurve::Log20: return "20log";
        case VelocityCurve::Log40: return "40log";
        default: return "?";
    }
}

const char* lamp(LampControl c) {
    switch (c) {
        case LampControl::ChipChannel: return "chip-ch";
        case LampControl::PerChannel: return "channel";
        case LampControl::PerTrack: return "track";
        default: return "?";
    }
}

typedef std::string (*Getter)(const TargetLimits&);

struct Row {
    const char* label;
    Getter get;
};

#define NUM(field) [](const TargetLimits& l) { return number(l.field); }

const Row kRows[] = {
    {"MIDI channels", NUM(midiChannels)},
    {"audio tracks", NUM(audioTracks)},
    {"FM notes at once", NUM(fmVoices)},
    {"sampled notes at once", NUM(pcmVoices)},
    {"stream waves at once", NUM(streamVoices)},
    {"HV notes at once", NUM(hvVoices)},
    {"total as documented", NUM(totalVoices)},
    {"4 operator notes", NUM(fourOpVoicesMax)},
    {"voices per song", NUM(voicesPerSongMax)},
    {"voice memory (bytes)", NUM(voiceMemoryBytes)},
    {"stream waves", NUM(streamWaves)},
    {"stream bandwidth (B/s)", NUM(streamBandwidth)},
    {"stream formats", formats},
    {"HV scripts", NUM(hvScriptsPerSong)},
    {"melody keys", [](const TargetLimits& l) { return keyRange(l.melodyKeyMin, l.melodyKeyMax); }},
    {"drum keys", [](const TargetLimits& l) { return keyRange(l.drumKeyMin, l.drumKeyMax); }},
    {"stream keys low", [](const TargetLimits& l) { return keyRange(l.streamKeyLowMax == kUnknown ? kUnknown : 0, l.streamKeyLowMax); }},
    {"stream keys high", [](const TargetLimits& l) { return keyRange(l.streamKeyHighMin, l.streamKeyHighMax); }},
    {"timebase (ms)", timebases},
    {"tempo", [](const TargetLimits& l) { return keyRange(l.tempoMin, l.tempoMax); }},
    {"length (ms)", [](const TargetLimits& l) { return keyRange(l.totalLengthMinMs, l.totalLengthMaxMs); }},
    {"file size (bytes)", NUM(fileSizeMax)},
    {"density avg / peak (B/s)", [](const TargetLimits& l) { return number(l.densityAverageMax) + "/" + number(l.densityPeakMax); }},
    {"velocity curve", [](const TargetLimits& l) { return std::string(curve(l.velocityCurve)); }},
    {"volume, pan, master default", [](const TargetLimits& l) { return number(l.channelVolumeDefault) + "," + number(l.panDefault) + "," + number(l.masterVolumeDefault); }},
    {"control to note gap (ms)", NUM(controlToNoteGapMs)},
    {"LED", [](const TargetLimits& l) { return std::string(lamp(l.ledControl)); }},
    {"vibration", [](const TargetLimits& l) { return std::string(lamp(l.vibrationControl)); }},
    {"effect units", NUM(effectUnits)},
    {"3D sources", NUM(threeDSources)},
};

bool matches(const std::string& arg, Chip chip) {
    return arg == "ma" + std::to_string((int)chip) || arg == "ma-" + std::to_string((int)chip) || arg == std::to_string((int)chip);
}

int run(const std::vector<std::string>& args) {
    if (args.size() > 1) {
        std::fprintf(stderr, "usage: edifon-cli targets [ma1|ma2|ma3|ma5|ma7]\n");
        return 2;
    }
    static const Chip chips[] = {Chip::MA1, Chip::MA2, Chip::MA3, Chip::MA5, Chip::MA7};
    std::vector<Column> columns;
    for (Chip chip : chips) {
        if (!args.empty() && !matches(args[0], chip)) continue;
        for (int m = 0; m < modeCount(chip); m++) {
            Column c;
            c.target.chip = chip;
            c.target.fmMode = (std::uint8_t)m;
            c.limits = limitsOf(c.target);
            c.name = chipName(chip);
            if (modeCount(chip) > 1) c.name += std::string(" ") + modeName(chip, m);
            columns.push_back(c);
        }
    }
    if (columns.empty()) {
        std::fprintf(stderr, "edifon-cli: unknown chip \"%s\"; use ma1, ma2, ma3, ma5 or ma7\n", args[0].c_str());
        return 2;
    }
    for (Chip chip : chips)
        if (args.empty() || matches(args[0], chip)) std::printf("%s\n", chipDescription(chip));
    std::printf("\n? means that no document states it. A4 is 4-bit ADPCM, P8 and P16 are 8 and 16-bit PCM, s is stereo.\n\n");

    std::printf("%-28s", "");
    for (const Column& c : columns) std::printf(" %-14s", c.name.c_str());
    std::printf("\n");
    for (const Row& r : kRows) {
        std::printf("%-28s", r.label);
        for (const Column& c : columns) std::printf(" %-14s", r.get(c.limits).c_str());
        std::printf("\n");
    }
    return 0;
}

edifon::cli::Command command("targets", "print what each chip can do", "targets [ma1|ma2|ma3|ma5|ma7]", run);

}  // namespace
