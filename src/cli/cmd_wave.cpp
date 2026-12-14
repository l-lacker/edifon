// edifon-cli commands for recorded sound: wave-info and wave-convert.
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

#include "cli/command.h"
#include "core/audio/adpcm.h"
#include "core/audio/audiofile.h"
#include "core/audio/pcm.h"
#include "core/audio/wav.h"
#include "platform/file.h"

namespace {

using namespace edifon::core;
using namespace edifon::core::audio;

const char* severityName(Severity s) {
    return s == Severity::Error ? "error" : (s == Severity::Warning ? "warning" : "note");
}

void printFindings(const Findings& findings) {
    for (const Finding& f : findings.all())
        std::printf("  %s %s: %s\n", severityName(f.severity), f.code.c_str(), f.detail.c_str());
}

bool load(const std::string& path, AudioFile* file, Findings* findings) {
    std::vector<std::uint8_t> bytes;
    std::string error;
    if (!edifon::platform::readFile(path, &bytes, &error)) {
        std::fprintf(stderr, "edifon-cli: %s\n", error.c_str());
        return false;
    }
    *file = readAudioFile(bytes, findings);
    return true;
}

int infoRun(const std::vector<std::string>& args) {
    if (args.size() != 1) {
        std::fprintf(stderr, "edifon-cli: usage: wave-info <file.wav|aif>\n");
        return 2;
    }
    AudioFile f;
    Findings findings;
    if (!load(args[0], &f, &findings)) return 1;
    if (!f.ok) {
        std::printf("not readable\n");
        printFindings(findings);
        return 1;
    }
    const Sound& s = f.sound;
    std::printf("container: %s\nencoding: %s, %d bits", f.container.c_str(), f.encoding.c_str(), f.bitsPerSample);
    if (f.formatTag != 0) std::printf(" (format tag 0x%04X)", (unsigned)f.formatTag);
    std::printf("\nrate: %u Hz\nchannels: %d\nframes: %u\nlength: %.3f s\n", (unsigned)s.rate, s.channels, (unsigned)s.frames(), s.seconds());
    const std::int32_t peak = peakOf(s);
    std::printf("peak: %d (%s)\n", (int)peak, peak >= 32767 ? "full scale" : "below full scale");
    if (s.unityNote >= 0) std::printf("unity note: %d\n", s.unityNote);
    for (const Loop& l : s.loops) std::printf("loop: frames %u..%u\n", (unsigned)l.start, (unsigned)l.end);
    if (!findings.empty()) {
        std::printf("findings:\n");
        printFindings(findings);
    }
    return 0;
}

int convertRun(const std::vector<std::string>& args) {
    const char* usage = "wave-convert <in> <out.wav> [--rate n] [--mono] [--adpcm-roundtrip]";
    std::vector<std::string> paths;
    std::uint32_t rate = 0;
    bool mono = false, roundtrip = false;
    for (std::size_t i = 0; i < args.size(); i++) {
        if (args[i] == "--mono") {
            mono = true;
        } else if (args[i] == "--adpcm-roundtrip") {
            roundtrip = true;
        } else if (args[i] == "--rate" && i + 1 < args.size()) {
            char* end = nullptr;
            const long v = std::strtol(args[++i].c_str(), &end, 10);
            if (end == args[i].c_str() || *end != 0 || v < 4000 || v > 48000) {
                std::fprintf(stderr, "edifon-cli: --rate wants a number from 4000 to 48000, not \"%s\"\n", args[i].c_str());
                return 2;
            }
            rate = (std::uint32_t)v;
        } else if (args[i].size() > 1 && args[i][0] == '-') {
            std::fprintf(stderr, "edifon-cli: unexpected argument \"%s\". Usage: %s\n", args[i].c_str(), usage);
            return 2;
        } else {
            paths.push_back(args[i]);
        }
    }
    if (paths.size() != 2) {
        std::fprintf(stderr, "edifon-cli: usage: %s\n", usage);
        return 2;
    }
    AudioFile f;
    Findings findings;
    if (!load(paths[0], &f, &findings)) return 1;
    if (!f.ok) {
        std::printf("not readable\n");
        printFindings(findings);
        return 1;
    }
    Sound s = f.sound;
    if (mono && s.channels > 1) s = mixToMono(s);
    if (rate != 0 && rate != s.rate) s = resample(s, rate);
    if (roundtrip) {
        if (s.channels > 2) s = mixToMono(s);
        const std::vector<std::uint8_t> coded = adpcmEncode(s.samples, s.channels);
        std::vector<std::int16_t> back = adpcmDecode(coded, s.channels);
        back.resize(s.samples.size());
        double signal = 0.0, noise = 0.0;
        for (std::size_t i = 0; i < back.size(); i++) {
            const double e = (double)back[i] - s.samples[i];
            signal += (double)s.samples[i] * s.samples[i];
            noise += e * e;
        }
        s.samples.swap(back);
        std::printf("ADPCM: %u bytes, signal to noise %.1f dB\n", (unsigned)coded.size(),
                    noise > 0.0 ? 10.0 * std::log10(signal / noise) : 99.0);
    }
    std::string error;
    if (!edifon::platform::writeFileAtomic(paths[1], writeWav(s), &error)) {
        std::fprintf(stderr, "edifon-cli: %s\n", error.c_str());
        return 1;
    }
    std::printf("wrote %s: %u Hz, %d channels, %.3f s\n", paths[1].c_str(), (unsigned)s.rate, s.channels, s.seconds());
    printFindings(findings);
    return 0;
}

edifon::cli::Command infoCommand("wave-info", "describe a WAV or AIFF file", "wave-info <file.wav|aif>", infoRun);
edifon::cli::Command convertCommand("wave-convert", "convert a WAV or AIFF file to 16-bit WAV, optionally through Yamaha ADPCM",
                                    "wave-convert <in> <out.wav> [--rate n] [--mono] [--adpcm-roundtrip]", convertRun);

}  // namespace
