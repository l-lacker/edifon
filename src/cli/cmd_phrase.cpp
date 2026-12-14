// SMAF Phrase commands of edifon-cli: phrase-to-midi and midi-to-phrase, and what info, events and check print for a
// phrase file (phrase_print.h).
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

#include "cli/command.h"
#include "cli/phrase_print.h"
#include "core/check/check.h"
#include "core/convert/phrase_export.h"
#include "core/convert/phrase_import.h"
#include "core/convert/smf_export.h"
#include "core/convert/smf_import.h"
#include "core/findings.h"
#include "core/model/edit.h"
#include "core/phrase/phrase.h"
#include "core/smf/smf.h"
#include "platform/file.h"

namespace edifon::cli {

using namespace edifon::core;

namespace {

constexpr std::uint64_t kMaxBytes = 64ull * 1024 * 1024;

void printFindings(const Findings& findings, FILE* to) {
    for (const Finding& f : findings.all()) {
        const char* sev = f.severity == Severity::Error ? "error" : f.severity == Severity::Warning ? "warning" : "note";
        std::fprintf(to, "  %s: %s: %s\n", sev, f.code.c_str(), f.detail.c_str());
    }
}

bool readAll(const std::string& path, std::vector<std::uint8_t>* data) {
    std::string error;
    if (!platform::readFile(path, data, &error, kMaxBytes)) {
        std::fprintf(stderr, "edifon-cli: cannot read \"%s\": %s\n", path.c_str(), error.c_str());
        return false;
    }
    return true;
}

bool writeAll(const std::string& path, const std::vector<std::uint8_t>& data) {
    std::string error;
    if (!platform::writeFileAtomic(path, data, &error)) {
        std::fprintf(stderr, "edifon-cli: cannot write \"%s\": %s\n", path.c_str(), error.c_str());
        return false;
    }
    return true;
}

const char* voiceKindText(phrase::PhraseVoice::Kind k) {
    switch (k) {
        case phrase::PhraseVoice::Kind::Default: return "built-in phrase voice";
        case phrase::PhraseVoice::Kind::Ma2Fm: return "MA-2 FM voice";
        case phrase::PhraseVoice::Kind::Ma3Fm: return "MA-3 FM voice";
        case phrase::PhraseVoice::Kind::Ma5Fm: return "MA-5 FM voice";
        case phrase::PhraseVoice::Kind::Wave: return "wave";
        default: return "voice the player does not take";
    }
}

std::string eventText(const phrase::PhraseEvent& e, int* shift) {
    char buf[160];
    using K = phrase::PhraseEvent::Kind;
    switch (e.kind) {
        case K::Note: {
            int key = (e.octave + shift[e.channel & 3] + 3) * 12 + e.key;
            key = key < 0 ? 0 : (key > 127 ? 127 : key);
            std::snprintf(buf, sizeof buf, "note key %d (octave %d, key %d) gate %u%s", key, e.octave, e.key, e.gate, e.gate == 0 ? " (silent)" : "");
            break;
        }
        case K::ShortVolume: std::snprintf(buf, sizeof buf, "volume %d (short form %d)", kPhraseShortVolume[e.code & 15], e.code); break;
        case K::ShortPitch: std::snprintf(buf, sizeof buf, "short pitch form %d (ignored by the player)", e.code); break;
        case K::ShortModulation: std::snprintf(buf, sizeof buf, "modulation depth %d (short form %d)", kPhraseShortModulation[e.code & 15], e.code); break;
        case K::Control:
            switch (e.code) {
                case 0x0: std::snprintf(buf, sizeof buf, "voice %d", e.value & 3); break;
                case 0x2: {
                    const int v = e.value;
                    shift[e.channel & 3] = v <= 4 ? v : (v >= 0x81 && v <= 0x84 ? -(v - 0x80) : 0);
                    std::snprintf(buf, sizeof buf, "octave shift %+d", shift[e.channel & 3]);
                    break;
                }
                case 0x4: std::snprintf(buf, sizeof buf, "pitch bend %d", (e.value & 0x7F) - 64); break;
                case 0xA: std::snprintf(buf, sizeof buf, "pan %d", e.value & 0x7F); break;
                case 0xB: std::snprintf(buf, sizeof buf, "volume %d", e.value & 0x7F); break;
                default: std::snprintf(buf, sizeof buf, "control code %d value %d (skipped by the L1 player)", e.code, e.value); break;
            }
            break;
        case K::Exclusive: {
            std::string hex;
            char b[4];
            for (std::size_t i = 0; i < e.data.size() && i < 16; i++) {
                std::snprintf(b, sizeof b, "%02X ", e.data[i]);
                hex += b;
            }
            std::snprintf(buf, sizeof buf, "exclusive %s", hex.c_str());
            break;
        }
        case K::UserEvent: std::snprintf(buf, sizeof buf, "user event %d", e.code); break;
        case K::Nop: std::snprintf(buf, sizeof buf, "no operation"); break;
    }
    return buf;
}

bool channelEvent(const phrase::PhraseEvent& e) {
    using K = phrase::PhraseEvent::Kind;
    return e.kind == K::Note || e.kind == K::ShortVolume || e.kind == K::ShortPitch || e.kind == K::ShortModulation || e.kind == K::Control;
}

}  // namespace

bool isPhraseFile(const std::vector<std::uint8_t>& raw) {
    if (raw.size() < 16 || raw[0] != 'M' || raw[1] != 'M' || raw[2] != 'M' || raw[3] != 'D') return false;
    // CNTI first: its type byte; else any MMMG
    if (raw[8] == 'C' && raw[9] == 'N' && raw[10] == 'T' && raw[11] == 'I' && raw.size() > 17 && raw[17] == 0xF0) return true;
    for (std::size_t i = 8; i + 4 <= raw.size(); i++)
        if (raw[i] == 'M' && raw[i + 1] == 'M' && raw[i + 2] == 'M' && raw[i + 3] == 'G') return true;
    return false;
}

bool printPhraseInfo(const std::vector<std::uint8_t>& raw) {
    Findings f;
    const phrase::PhraseFile p = phrase::readPhrase(ByteSpan(raw), &f);
    if (!p.decoded) return false;
    std::printf("SMAF Phrase level %d (MMMG version %d), %d ms a tick\n", p.version == 2 ? 2 : 1, p.version, p.timebase);
    for (std::size_t i = 0; i < p.voices.size(); i++) {
        const phrase::PhraseVoice& v = p.voices[i];
        std::printf("  voice %u: %s %s", (unsigned)i, v.tag.c_str(), voiceKindText(v.kind));
        if (v.program >= 0) std::printf(", program %d", v.program);
        if (v.operators > 0) std::printf(", %d operators", v.operators);
        std::printf(", %u bytes\n", (unsigned)v.data.size());
    }
    if (p.voices.empty()) std::printf("  no voices: every channel plays program 0\n");
    const phrase::PhraseScore s = phrase::toScore(p);
    for (int c = 0; c < 4; c++)
        std::printf("  channel %d: %u notes\n", c + 1, (unsigned)s.channels[c].notes.size());
    if (!s.userEvents.empty()) std::printf("  user events: %u\n", (unsigned)s.userEvents.size());
    std::printf("phrase length: %u ticks, %u ms\n", p.lengthTicks, p.lengthTicks * p.timebase);
    if (!f.empty()) {
        std::printf("findings:\n");
        printFindings(f, stdout);
    }
    return true;
}

bool printPhraseEvents(const std::vector<std::uint8_t>& raw, int channel) {
    Findings f;
    const phrase::PhraseFile p = phrase::readPhrase(ByteSpan(raw), &f);
    if (!p.decoded) return false;
    std::printf("SEQU, SMAF Phrase, %d ms a tick:\n", p.timebase);
    std::printf("      tick        ms  ch  event\n");
    int shift[4] = {0, 0, 0, 0};
    for (const phrase::PhraseEvent& e : p.events) {
        const bool own = channelEvent(e);
        const std::string text = eventText(e, shift);  // keeps the octave shifts even for events not printed
        if (channel >= 1 && (!own || e.channel + 1 != channel)) continue;
        std::printf("%10u %9u  %2s  %s\n", e.tick, e.tick * p.timebase, own ? std::to_string(e.channel + 1).c_str() : "-", text.c_str());
    }
    if (!p.sequenceTrailing.empty()) std::printf("  %u bytes form no event\n", (unsigned)p.sequenceTrailing.size());
    if (!f.empty()) {
        std::printf("findings:\n");
        printFindings(f, stdout);
    }
    return true;
}

namespace {

int runPhraseToMidi(const std::vector<std::string>& args) {
    std::vector<std::string> plain;
    int format = 1;
    for (std::size_t i = 0; i < args.size(); i++) {
        if (args[i] == "--format" && i + 1 < args.size()) format = std::atoi(args[++i].c_str());
        else plain.push_back(args[i]);
    }
    if (plain.size() != 2 || (format != 0 && format != 1)) {
        std::fprintf(stderr, "usage: edifon-cli phrase-to-midi <in.spf> <out.mid> [--format 0|1]\n");
        return 2;
    }
    std::vector<std::uint8_t> in;
    if (!readAll(plain[0], &in)) return 1;
    Findings f;
    Song song = importPhrase(ByteSpan(in), &f);
    if (f.hasErrors()) {
        printFindings(f, stderr);
        std::fprintf(stderr, "edifon-cli: \"%s\" is not a SMAF Phrase file\n", plain[0].c_str());
        return 1;
    }
    // what is no MIDI message (user events, the controls the L1 player skips) stays behind
    int left = 0;
    for (std::size_t p = 0; p < song.patterns.size(); p++)
        for (int c = 0; c < 4; c++) {
            const Part* part = song.patterns[p]->part(c);
            if (part == nullptr || part->raw.empty()) continue;
            Part& w = editPart(song, (int)p, c);
            for (std::size_t i = w.raw.size(); i-- > 0;)
                if (w.raw[i].bytes.empty() || w.raw[i].bytes[0] != 0xF0) {
                    w.raw.erase(w.raw.begin() + (long)i);
                    left++;
                }
        }
    SmfExportOptions o;
    o.format = format;
    const smf::File midi = exportSmf(song, o, &f);
    const std::vector<std::uint8_t> bytes = smf::write(midi);
    if (!writeAll(plain[1], bytes)) return 1;
    std::printf("wrote %u bytes: %d ms at %.0f beats per minute (one tick a millisecond)\n", (unsigned)bytes.size(), (int)song.time.ticksToMs(songLength(song)), kPhraseBpm);
    if (left > 0) std::printf("%d user events and phrase-only controls have no MIDI form and were left out\n", left);
    if (!f.empty()) printFindings(f, stdout);
    return 0;
}

int runMidiToPhrase(const std::vector<std::string>& args) {
    std::vector<std::string> plain;
    int level = 1;
    for (std::size_t i = 0; i < args.size(); i++) {
        if (args[i] == "--level" && i + 1 < args.size()) level = std::atoi(args[++i].c_str());
        else plain.push_back(args[i]);
    }
    if (plain.size() != 2 || (level != 1 && level != 2)) {
        std::fprintf(stderr, "usage: edifon-cli midi-to-phrase <in.mid> <out.spf> [--level 1|2]\n");
        return 2;
    }
    std::vector<std::uint8_t> in;
    if (!readAll(plain[0], &in)) return 1;
    Findings f;
    const smf::File midi = smf::read(ByteSpan(in), &f);
    if (f.hasErrors()) {
        printFindings(f, stderr);
        std::fprintf(stderr, "edifon-cli: \"%s\" is not a usable MIDI file\n", plain[0].c_str());
        return 1;
    }
    SmfImportOptions io;
    io.target.chip = level == 2 ? Chip::MA5 : Chip::MA3;
    Song song = importSmf(midi, io, &f);
    song.target.phrase = (std::uint8_t)level;
    song.target.timebaseMs = 20;
    // before writing: what a phrase cannot do, in the words of the checks
    int errors = 0;
    for (const Issue& i : checkSong(song)) {
        const char* sev = i.severity == CheckSeverity::Error ? "error" : i.severity == CheckSeverity::Warning ? "warning" : "advice";
        errors += i.severity == CheckSeverity::Error ? 1 : 0;
        std::printf("%s: %s\n", sev, issueText(i).c_str());
    }
    const std::vector<std::uint8_t> bytes = exportPhrase(song, PhraseExportOptions(), &f);
    if (!writeAll(plain[1], bytes)) return 1;
    std::printf("wrote %u bytes, a level %d phrase%s\n", (unsigned)bytes.size(), level, errors > 0 ? "; the errors above mean a phone may refuse it or play it differently" : "");
    if (!f.empty()) printFindings(f, stdout);
    return 0;
}

Command toMidiCommand("phrase-to-midi", "turn a SMAF Phrase file into a MIDI file", "phrase-to-midi <in.spf> <out.mid> [--format 0|1]", runPhraseToMidi);
Command toPhraseCommand("midi-to-phrase", "turn a MIDI file into a SMAF Phrase file, checked first", "midi-to-phrase <in.mid> <out.spf> [--level 1|2]", runMidiToPhrase);

}  // namespace

}  // namespace edifon::cli
