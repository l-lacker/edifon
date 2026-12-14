// song-info: what the song model makes of a MIDI file.
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include "cli/command.h"
#include "cli/phrase_print.h"
#include "core/convert/phrase_import.h"
#include "core/convert/smaf_export.h"
#include "core/convert/smaf_import.h"
#include "core/project/project.h"
#include "core/stats.h"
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

std::string timeText(const Song& song, Tick tick) {
    const TimeMap::BarBeat bb = song.time.barBeatAt(tick);
    char buf[48];
    std::snprintf(buf, sizeof buf, "%d.%d", bb.bar, bb.beat);
    return buf;
}

const char* roleText(ChannelRole r) {
    switch (r) {
        case ChannelRole::Drums: return "drums";
        case ChannelRole::Audio: return "audio";
        case ChannelRole::Speech: return "speech";
        default: return "melody";
    }
}

std::string limitText(const CountVsLimit& c) {
    char buf[48];
    if (c.allowed >= 0) std::snprintf(buf, sizeof buf, "%d of %d%s", c.found, c.allowed, c.over() ? " (over)" : "");
    else std::snprintf(buf, sizeof buf, "%d", c.found);
    return buf;
}

// Reads a MIDI file, a ringtone (MMF), a SMAF Phrase or a project into a song.
bool loadAnySong(const std::vector<std::uint8_t>& data, Song* song, Findings* findings, std::string* what) {
    auto starts = [&](const char* magic) {
        const size_t n = std::strlen(magic);
        return data.size() >= n && std::memcmp(data.data(), magic, n) == 0;
    };
    if (starts("EDIFON")) {
        *what = "project";
        ProjectExtras extras;
        *song = loadProject(ByteSpan(data), findings, &extras, nullptr);
    } else if (starts("MMMD")) {
        if (edifon::cli::isPhraseFile(data)) {
            *what = "SMAF Phrase";
            *song = importPhrase(ByteSpan(data), findings);
        } else {
            *what = "ringtone";
            *song = importSmaf(ByteSpan(data), SmafImportOptions(), findings);
        }
    } else {
        *what = "MIDI file";
        const smf::File file = smf::read(ByteSpan(data), findings);
        if (findings->hasErrors()) return false;
        *song = importSmf(file, SmfImportOptions(), findings);
    }
    return !findings->hasErrors();
}

int runSongInfo(const std::vector<std::string>& args) {
    if (args.size() != 1) {
        std::fprintf(stderr, "usage: edifon-cli song-info <file.mid|file.mmf|file.edifon>\n");
        return 2;
    }
    std::vector<std::uint8_t> data;
    std::string error;
    if (!edifon::platform::readFile(args[0], &data, &error)) {
        std::fprintf(stderr, "edifon-cli: cannot read \"%s\": %s\n", args[0].c_str(), error.c_str());
        return 1;
    }
    Findings findings;
    Song song;
    std::string what;
    if (!loadAnySong(data, &song, &findings, &what)) {
        for (const Finding& f : findings.all()) std::fprintf(stderr, "%s: %s\n", f.code.c_str(), f.detail.c_str());
        std::fprintf(stderr, "edifon-cli: \"%s\" is not a usable MIDI, ringtone or project file\n", args[0].c_str());
        return 1;
    }

    // the sizes the file would have, by part: a ringtone is written as the exporter would
    SmafExportReport report;
    bool haveReport = false;
    if (song.target.phrase == 0) {
        Findings ignored;
        const std::vector<std::uint8_t> bytes = exportSmaf(song, SmafExportOptions(), &ignored, &report);
        haveReport = !bytes.empty();
    }
    const SongStats st = statsOf(song, haveReport ? &report : nullptr);

    std::printf("file: %s\n", what.c_str());
    std::printf("title: %s\n", song.info.title.empty() ? "(none)" : printable(song.info.title).c_str());
    if (!song.info.copyright.empty()) std::printf("copyright: %s\n", printable(song.info.copyright).c_str());
    std::printf("target: %s, %d channels\n", chipName(song.target.chip), (int)song.channels.size());
    std::printf("master volume: %d\n", song.masterVolume);
    const TimeMap::BarBeat end = song.time.barBeatAt(st.lengthTicks);
    std::printf("length: %lld ticks, %d bars, %s\n", (long long)st.lengthTicks, end.bar - 1, formatTime(st.lengthMicros).c_str());
    std::printf("notes: %lld in %d channels\n", st.notes, st.channelsPlaying);
    std::printf("most notes at once: %s", limitText(st.total).c_str());
    if (st.total.found > 0) std::printf(", first at bar %s", timeText(song, st.mostAt).c_str());
    std::printf("\n");
    std::printf("  by kind: FM %s, wave %s, recorded sound %s, speech %s\n", limitText(st.fm).c_str(), limitText(st.pcm).c_str(),
                limitText(st.stream).c_str(), limitText(st.hv).c_str());
    if (st.operators.allowed >= 0) std::printf("  operators at once: %s\n", limitText(st.operators).c_str());
    std::printf("features:");
    bool any = false;
    auto feature = [&](bool on, const char* name) {
        if (!on) return;
        std::printf("%s %s", any ? "," : "", name);
        any = true;
    };
    feature(st.usesFm2Op, "FM 2 operators");
    feature(st.usesFm4Op, "FM 4 operators");
    feature(st.usesWaveVoices, "wave voices");
    feature(st.usesRecordedSound, "recorded sound");
    feature(st.usesSpeech, "speech");
    feature(st.usesPictures, "pictures");
    std::printf("%s\n", any ? "" : " none");
    std::printf("the song defines: %d voices, %d samples, %d scripts\n", st.songVoices, st.samples, st.scripts);
    if (st.size.known) {
        std::printf("size: %u bytes as a ringtone (sequence %u, voices %u, waves %u)", (unsigned)st.size.file, (unsigned)st.size.sequence, (unsigned)st.size.voices,
                    (unsigned)st.size.waves);
        if (st.size.allowedFile >= 0) std::printf(", the chip allows %d%s", st.size.allowedFile, st.size.over() ? " (over)" : "");
        std::printf("\n");
    }

    std::printf("channels:\n");
    for (const ChannelStats& c : st.channels) {
        const Channel& ch = song.channels[(size_t)c.channel];
        std::printf("  %2d %-6s %s", c.channel + 1, roleText(c.role), c.voiceName.empty() ? voiceText(ch.voice).c_str() : printable(c.voiceName).c_str());
        if (c.program >= 0 && !c.voiceName.empty()) std::printf(" (program %d)", c.program);
        if (!ch.name.empty()) std::printf(", name %s", printable(ch.name).c_str());
        std::printf(": %lld notes", c.notes);
        if (c.notes > 0) {
            std::printf(", keys %d to %d%s, velocity %d to %d, at most %d at once%s, first at bar %s, last at bar %s", c.lowKey, c.highKey, c.keyOver ? " (outside the chip's range)" : "",
                        c.softest, c.loudest, c.mostAtOnce, c.atOnce.over() ? " (over the chip's polyphony)" : "", timeText(song, c.firstStart).c_str(),
                        timeText(song, c.lastStart).c_str());
        }
        if (!c.controls.empty()) {
            std::printf(", controls");
            for (size_t i = 0; i < c.controls.size(); i++) std::printf("%s %s", i ? "," : "", controlName(c.controls[i]));
        }
        if (c.changesVoice) std::printf(", changes voice");
        if (c.lamp) std::printf(", lamp");
        if (c.motor) std::printf(", motor");
        std::printf("\n");
    }

    std::printf("tempo:\n");
    for (const TempoPoint& t : st.tempos) std::printf("  tick %lld: %.2f beats per minute\n", (long long)t.tick, t.bpm);
    std::printf("meter:\n");
    for (const MeterChange& m : song.time.meters()) std::printf("  tick %lld: %d/%d\n", (long long)m.tick, m.numerator, m.denominator);
    if (song.markers.start != 0 || song.markers.stop >= 0)
        std::printf("markers: start %lld, stop %lld\n", (long long)song.markers.start, (long long)song.markers.stop);

    if (!findings.empty()) {
        std::printf("findings:\n");
        for (const Finding& f : findings.all()) {
            const char* sev = f.severity == Severity::Error ? "error" : f.severity == Severity::Warning ? "warning" : "note";
            std::printf("  %s %s: %s\n", sev, f.code.c_str(), f.detail.c_str());
        }
    }
    return 0;
}

edifon::cli::Command songInfoCommand("song-info", "show what a MIDI file, ringtone or project is made of", "song-info <file.mid|file.mmf|file.edifon>", runSongInfo);

}  // namespace
