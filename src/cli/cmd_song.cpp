// song-info: what the song model makes of a MIDI file.
#include <cstdio>
#include <string>
#include <vector>

#include "cli/command.h"
#include "core/convert/smf_import.h"
#include "core/findings.h"
#include "core/model/song.h"
#include "core/smf/smf.h"
#include "platform/file.h"

namespace {

using namespace edifon::core;

std::string voiceText(const VoiceRef& v) {
    char buf[64];
    switch (v.source) {
        case VoiceRef::Source::Preset:
            std::snprintf(buf, sizeof buf, "bank %d/%d program %d", v.bankMsb, v.bankLsb, v.program);
            return buf;
        case VoiceRef::Source::Song:
            std::snprintf(buf, sizeof buf, "song voice %d", (int)v.voice);
            return buf;
        default: return "none";
    }
}

// Track names and other text are bytes of an unknown code page; show printable ASCII only.
std::string printable(const std::string& s) {
    std::string r;
    for (char c : s) r += (c >= 0x20 && c < 0x7F) ? c : '?';
    return r;
}

std::string formatTime(std::int64_t micros) {
    const std::int64_t ms = micros / 1000;
    char buf[48];
    std::snprintf(buf, sizeof buf, "%lld:%02lld.%03lld", (long long)(ms / 60000), (long long)(ms / 1000 % 60), (long long)(ms % 1000));
    return buf;
}

int runSongInfo(const std::vector<std::string>& args) {
    if (args.size() != 1) {
        std::fprintf(stderr, "usage: edifon-cli song-info <file.mid>\n");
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
    if (findings.hasErrors()) {
        for (const Finding& f : findings.all()) std::fprintf(stderr, "%s: %s\n", f.code.c_str(), f.detail.c_str());
        std::fprintf(stderr, "edifon-cli: \"%s\" is not a usable MIDI file\n", args[0].c_str());
        return 1;
    }
    const Song song = importSmf(file, SmfImportOptions(), &findings);

    std::printf("title: %s\n", song.info.title.empty() ? "(none)" : printable(song.info.title).c_str());
    if (!song.info.copyright.empty()) std::printf("copyright: %s\n", printable(song.info.copyright).c_str());
    std::printf("target: %s, %d channels\n", chipName(song.target.chip), (int)song.channels.size());
    std::printf("master volume: %d\n", song.masterVolume);

    std::printf("channels:\n");
    const std::vector<FlatChannel> flat = flatten(song);
    for (std::size_t i = 0; i < song.channels.size(); i++) {
        const Channel& c = song.channels[i];
        const FlatChannel& f = flat[i];
        if (f.notes.empty() && f.lanes.empty() && f.voiceChanges.empty() && f.raw.empty()) continue;
        std::printf("  %2d %-6s %s, volume %d, pan %d, expression %d, bend range %d, %u notes, %u lanes, %u voice changes%s%s\n", (int)i + 1,
                    c.role == ChannelRole::Drums ? "drums" : "melody", voiceText(c.voice).c_str(), c.volume, c.pan, c.expression, c.bendRange,
                    (unsigned)f.notes.size(), (unsigned)f.lanes.size(), (unsigned)f.voiceChanges.size(), c.name.empty() ? "" : ", name ",
                    printable(c.name).c_str());
    }

    std::printf("tempo:\n");
    for (const TempoChange& t : song.time.tempos())
        std::printf("  tick %lld: %.2f beats per minute\n", (long long)t.tick, bpmFromMicros(t.microsPerQuarter));
    std::printf("meter:\n");
    for (const MeterChange& m : song.time.meters()) std::printf("  tick %lld: %d/%d\n", (long long)m.tick, m.numerator, m.denominator);
    if (song.markers.start != 0 || song.markers.stop >= 0)
        std::printf("markers: start %lld, stop %lld\n", (long long)song.markers.start, (long long)song.markers.stop);

    const Tick length = songLength(song);
    const TimeMap::BarBeat end = song.time.barBeatAt(length);
    std::printf("length: %lld ticks, %d bars, %s\n", (long long)length, end.bar - 1, formatTime(song.time.ticksToMicros(length)).c_str());

    if (!findings.empty()) {
        std::printf("findings:\n");
        for (const Finding& f : findings.all()) {
            const char* sev = f.severity == Severity::Error ? "error" : f.severity == Severity::Warning ? "warning" : "note";
            std::printf("  %s %s: %s\n", sev, f.code.c_str(), f.detail.c_str());
        }
    }
    return 0;
}

edifon::cli::Command songInfoCommand("song-info", "show the song a MIDI file becomes", "song-info <file.mid>", runSongInfo);

}  // namespace
