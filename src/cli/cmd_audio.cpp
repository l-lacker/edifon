// edifon-cli commands for the audio module: audio-devices, audio-test, midi-monitor.
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

#include "audio/audio.h"
#include "audio/midi_in.h"
#include "audio/output.h"
#include "cli/command.h"
#include "platform/time.h"

namespace {

using namespace edifon::audio;

// Reads "--name value" pairs; anything else is an error. Returns false and prints why.
bool parseOptions(const std::vector<std::string>& args, const char* usage, std::string* device, double* seconds) {
    for (size_t i = 0; i < args.size(); i++) {
        const bool isDevice = device != nullptr && args[i] == "--device";
        const bool isSeconds = args[i] == "--seconds";
        if ((!isDevice && !isSeconds) || i + 1 >= args.size()) {
            std::fprintf(stderr, "edifon-cli: unexpected argument \"%s\". Usage: %s\n", args[i].c_str(), usage);
            return false;
        }
        const std::string& value = args[++i];
        if (isDevice) {
            *device = value;
        } else {
            char* end = nullptr;
            const double v = std::strtod(value.c_str(), &end);
            if (end == value.c_str() || *end != 0 || !(v > 0.0) || v > 3600.0) {
                std::fprintf(stderr, "edifon-cli: --seconds wants a number between 0 and 3600, not \"%s\"\n", value.c_str());
                return false;
            }
            *seconds = v;
        }
    }
    return true;
}

int devicesRun(const std::vector<std::string>& args) {
    if (!args.empty()) {
        std::fprintf(stderr, "edifon-cli: audio-devices takes no arguments\n");
        return 2;
    }
    const std::vector<DeviceInfo> out = playbackDevices();
    std::printf("playback devices (%u)\n", static_cast<unsigned>(out.size()));
    for (const DeviceInfo& d : out) std::printf("  %s%s\n    id: %s\n", d.name.c_str(), d.isDefault ? "  (default)" : "", d.id.c_str());
    const std::vector<MidiDevice> in = midiInputDevices();
    std::printf("MIDI input devices (%u)\n", static_cast<unsigned>(in.size()));
    for (const MidiDevice& d : in) std::printf("  %s\n    id: %s\n", d.name.c_str(), d.id.c_str());
    return 0;
}

struct Sine {
    double phase = 0.0;
};

int testRun(const std::vector<std::string>& args) {
    std::string device;
    double seconds = 2.0;
    if (!parseOptions(args, "audio-test [--device id] [--seconds n]", &device, &seconds)) return 2;

    Sine sine;
    Output output;
    output.setCallback([&sine](std::int16_t* pcm, std::uint32_t frames) {
        const double step = 2.0 * 3.14159265358979323846 * 440.0 / kSampleRate;
        for (std::uint32_t i = 0; i < frames; i++) {
            const std::int16_t v = static_cast<std::int16_t>(std::sin(sine.phase) * 0.1 * 32767.0);  // about -20 dB
            pcm[i * 2] = v;
            pcm[i * 2 + 1] = v;
            sine.phase += step;
            if (sine.phase > 2.0 * 3.14159265358979323846) sine.phase -= 2.0 * 3.14159265358979323846;
        }
    });
    OutputOptions options;
    options.deviceId = device;
    std::string error;
    if (!output.open(options, &error) || !output.start(&error)) {
        std::fprintf(stderr, "edifon-cli: %s\n", error.c_str());
        return 1;
    }
    const DeviceFormat f = output.format();
    std::printf("device: %s\nbackend: %s\nformat: %u Hz, %u channels, %d-bit %s%s\nbuffer: %u frames\ndelay estimate: %.1f ms\n", output.deviceName().c_str(), f.backend.c_str(), static_cast<unsigned>(f.sampleRate), static_cast<unsigned>(f.channels), f.bitsPerSample, f.isFloat ? "float" : "integer", f.converted ? " (converted from 48000 Hz, 2 channels, 16-bit)" : "", static_cast<unsigned>(f.bufferFrames), output.latencyMs());
    const std::int64_t end = edifon::platform::monotonicMicros() + static_cast<std::int64_t>(seconds * 1e6);
    while (edifon::platform::monotonicMicros() < end) {
        edifon::platform::sleepMs(20);
        if (output.poll()) std::printf("%s\n", output.message().c_str());
    }
    output.stop();
    std::printf("frames delivered: %llu\nlate callbacks: %u\n", static_cast<unsigned long long>(output.framesDelivered()), static_cast<unsigned>(output.lateCallbacks()));
    return 0;
}

const char* shortName(std::uint8_t status) {
    switch (status & 0xF0) {
        case 0x80: return "note off";
        case 0x90: return "note on";
        case 0xA0: return "key pressure";
        case 0xB0: return "control change";
        case 0xC0: return "program change";
        case 0xD0: return "channel pressure";
        case 0xE0: return "pitch bend";
        default: break;
    }
    switch (status) {
        case 0xF1: return "time code";
        case 0xF2: return "song position";
        case 0xF3: return "song select";
        case 0xF6: return "tune request";
        case 0xF8: return "clock";
        case 0xFA: return "start";
        case 0xFB: return "continue";
        case 0xFC: return "stop";
        case 0xFE: return "active sensing";
        case 0xFF: return "reset";
        default: return "other";
    }
}

int monitorRun(const std::vector<std::string>& args) {
    double seconds = 10.0;
    if (!parseOptions(args, "midi-monitor [--seconds n]", nullptr, &seconds)) return 2;
    MidiInput input;
    std::string error;
    if (!input.openAll(&error)) {
        std::fprintf(stderr, "edifon-cli: %s\n", error.c_str());
        return 1;
    }
    const std::vector<MidiInput::Source> sources = input.sources();
    for (size_t i = 0; i < sources.size(); i++) std::printf("listening to [%u] %s\n", static_cast<unsigned>(i), sources[i].name.c_str());
    std::printf("for %.0f seconds\n", seconds);
    const std::int64_t begin = edifon::platform::monotonicMicros();
    const std::int64_t end = begin + static_cast<std::int64_t>(seconds * 1e6);
    std::vector<MidiEvent> events;
    while (edifon::platform::monotonicMicros() < end) {
        edifon::platform::sleepMs(10);
        events.clear();
        input.drain(&events);
        for (const MidiEvent& e : events) {
            std::printf("%10.3f s  [%d]  ", static_cast<double>(e.timeMicros - begin) / 1e6, e.source);
            if (e.sysex) {
                std::printf("system exclusive, %u bytes:", static_cast<unsigned>(e.bytes.size()));
                for (size_t i = 0; i < e.bytes.size() && i < 16; i++) std::printf(" %02X", e.bytes[i]);
                std::printf(e.bytes.size() > 16 ? " ...\n" : "\n");
            } else {
                std::printf("%02X", e.status);
                if (e.length > 1) std::printf(" %02X", e.data1);
                if (e.length > 2) std::printf(" %02X", e.data2);
                std::printf("  %s", shortName(e.status));
                if (e.status < 0xF0) std::printf(", channel %d", (e.status & 15) + 1);
                std::printf("\n");
            }
        }
        std::fflush(stdout);
    }
    if (input.droppedEvents() > 0) std::printf("%u events were dropped\n", static_cast<unsigned>(input.droppedEvents()));
    return 0;
}

edifon::cli::Command devicesCommand("audio-devices", "list the sound output and MIDI input devices", "audio-devices", devicesRun);
edifon::cli::Command testCommand("audio-test", "play a quiet 440 Hz tone and report the device's format and delay", "audio-test [--device id] [--seconds n]", testRun);
edifon::cli::Command monitorCommand("midi-monitor", "print the MIDI messages that arrive", "midi-monitor [--seconds n]", monitorRun);

}  // namespace
