// voice-info: list the voices of a voice library file or of a SMAF file.
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include "cli/command.h"
#include "core/bytes.h"
#include "core/findings.h"
#include "core/model/voice.h"
#include "core/smaf/voice_msg.h"
#include "core/voicefile/m7p.h"
#include "core/voicefile/stream_list.h"
#include "core/voicefile/vma.h"
#include "core/voicefile/voice_file.h"
#include "core/voicefile/voice_list.h"
#include "platform/file.h"

namespace {

using namespace edifon::core;

void printFindings(const Findings& findings) {
    for (const Finding& f : findings.all()) {
        const char* sev = f.severity == Severity::Error ? "error" : f.severity == Severity::Warning ? "warning" : "note";
        if (f.hasOffset) std::fprintf(stderr, "%s: %s at byte %llu: %s\n", sev, f.code.c_str(), (unsigned long long)f.offset, f.detail.c_str());
        else std::fprintf(stderr, "%s: %s: %s\n", sev, f.code.c_str(), f.detail.c_str());
    }
}

// The main parameters of a voice on one line.
std::string summary(const Voice& v) {
    char buf[256];
    switch (v.kind) {
        case VoiceKind::Fm:
        case VoiceKind::AlFm: {
            std::string s;
            std::snprintf(buf, sizeof buf, "%s %d-op ALG %d LFO %d BO %d", voiceKindName(v.kind), operatorCount(v), v.fm.alg, v.fm.lfo, v.fm.bo);
            s = buf;
            if (v.chip == Chip::MA3 || v.chip == Chip::MA5) {
                if (v.fm.pe) {
                    std::snprintf(buf, sizeof buf, " pan %d", v.fm.panpot);
                    s += buf;
                }
            }
            s += " TL";
            for (int k = 0; k < operatorCount(v); k++) {
                std::snprintf(buf, sizeof buf, "%s%d", k == 0 ? " " : "/", v.fm.op[k].tl);
                s += buf;
            }
            s += " MULTI";
            for (int k = 0; k < operatorCount(v); k++) {
                std::snprintf(buf, sizeof buf, "%s%d", k == 0 ? " " : "/", v.fm.op[k].multi);
                s += buf;
            }
            s += " WS";
            for (int k = 0; k < operatorCount(v); k++) {
                std::snprintf(buf, sizeof buf, "%s%d", k == 0 ? " " : "/", v.fm.op[k].ws);
                s += buf;
            }
            return s;
        }
        case VoiceKind::Wave:
        case VoiceKind::AlWave:
            std::snprintf(buf, sizeof buf, "%s %s wave %d, %u Hz, loop %u, end %u, mode %d, TL %d", voiceKindName(v.kind), v.wave.rom ? "ROM" : "RAM",
                          v.wave.waveId, (unsigned)v.wave.fs, (unsigned)v.wave.loop, (unsigned)v.wave.end, v.wave.mode, v.wave.tl);
            return buf;
        case VoiceKind::Raw:
            std::snprintf(buf, sizeof buf, "raw, type %02X, %u bytes kept as they are", v.rawType, (unsigned)v.extra.size());
            return buf;
    }
    return "";
}

std::string place(const Voice& v) {
    char buf[64];
    if (v.chip == Chip::MA1 || v.chip == Chip::MA2) {
        std::snprintf(buf, sizeof buf, "bank %3d program %3d", v.place.bankMsb, v.place.program);
    } else if (v.isDrum()) {
        std::snprintf(buf, sizeof buf, "%02X/%02X/%3d key %3d", v.place.bankMsb, v.place.bankLsb, v.place.program, v.place.key);
    } else {
        std::snprintf(buf, sizeof buf, "%02X/%02X/%3d        ", v.place.bankMsb, v.place.bankLsb, v.place.program);
    }
    return buf;
}

void printVoice(std::size_t index, const Voice& v) {
    std::printf("  %4u  %-16s %s %s  %s%s\n", (unsigned)index, ("\"" + v.name + "\"").c_str(), chipName(v.chip), place(v).c_str(), summary(v).c_str(),
                v.isDrum() ? " (drum)" : "");
}

// TODO: replace with the chunk reader of core/smaf once the SMAF container module exists.
struct Chunk {
    char tag[5];
    ByteSpan body;
};

std::vector<Chunk> chunks(ByteSpan data) {
    std::vector<Chunk> out;
    std::size_t o = 0;
    while (data.size - o >= 8) {
        ByteReader r(data.sub(o, 8));
        Chunk c;
        std::memcpy(c.tag, data.data + o, 4);
        c.tag[4] = 0;
        r.skip(4);
        const std::uint32_t len = r.u32be();
        if (len > data.size - o - 8) break;
        c.body = data.sub(o + 8, len);
        out.push_back(c);
        o += 8 + len;
    }
    return out;
}

int infoSmaf(ByteSpan data) {
    ByteReader r(data);
    r.skip(4);
    const std::uint32_t len = r.u32be();
    const ByteSpan contents = data.sub(8, len);
    std::size_t total = 0;
    bool errors = false;
    for (const Chunk& c : chunks(contents)) {
        if (std::memcmp(c.tag, "MTR", 3) != 0 || c.body.size < 4) continue;
        const int format = c.body[0];
        const std::size_t status = format == 0 ? 2 : format == 3 ? 32 : (format == 1 || format == 2) ? 16 : 0;
        if (status == 0) continue;
        for (const Chunk& s : chunks(c.body.sub(4 + status, c.body.size))) {
            if (std::memcmp(s.tag, "Mtsu", 4) != 0) continue;
            Findings findings;
            const smaf::SetupFormat sf = format == 0 ? smaf::SetupFormat::HandyPhone : smaf::SetupFormat::MobileStandard;
            const std::vector<smaf::SetupMessage> msgs = smaf::splitSetup(s.body, sf, &findings);
            std::printf("track %u (format type %d): %u setup messages\n", (unsigned)(unsigned char)c.tag[3], format, (unsigned)msgs.size());
            for (const smaf::SetupMessage& m : msgs) {
                const ByteSpan bytes = s.body.sub(m.offset, m.size);
                if (m.kind == smaf::SetupKind::Voice) {
                    Voice v;
                    if (smaf::decodeVoiceMessage(bytes, &v, &findings)) printVoice(total++, v);
                } else if (m.kind == smaf::SetupKind::Wave) {
                    smaf::WaveMessage w;
                    if (smaf::decodeWaveMessage(bytes, &w, &findings))
                        std::printf("        wave %u: %u bytes, flags %02X\n", w.id, (unsigned)w.samples.size(), w.flags);
                } else {
                    std::printf("        %s message", smaf::setupKindName(m.kind));
                    if (m.yamaha && sf == smaf::SetupFormat::MobileStandard) std::printf(" %02X", m.number);
                    std::printf(", %u bytes\n", (unsigned)m.size);
                }
            }
            printFindings(findings);
            errors = errors || findings.hasErrors();
        }
    }
    if (total == 0) std::printf("no voices defined in the file\n");
    return errors ? 1 : 0;
}

int run(const std::vector<std::string>& args) {
    if (args.size() != 1) {
        std::fprintf(stderr, "usage: edifon-cli voice-info <file>\n");
        return 2;
    }
    std::vector<std::uint8_t> bytes;
    std::string error;
    if (!edifon::platform::readFile(args[0], &bytes, &error)) {
        std::fprintf(stderr, "edifon-cli: %s\n", error.c_str());
        return 1;
    }
    const ByteSpan data(bytes);
    if (data.size >= 8 && std::memcmp(data.data, "MMMD", 4) == 0) return infoSmaf(data);

    using namespace edifon::core::voicefile;
    const FileType type = detectFileType(data);
    Findings findings;
    std::printf("%s\n", fileTypeName(type));
    switch (type) {
        case FileType::VmaFm: {
            const VmaFmBank bank = readVmaFm(data, &findings);
            std::printf("%u voices\n", (unsigned)bank.voices.size());
            for (std::size_t i = 0; i < bank.voices.size(); i++) printVoice(i, bank.voices[i].voice);
            break;
        }
        case FileType::VmaAdpcm: {
            const VmaAdpcmSet set = readVmaAdpcm(data, &findings);
            std::printf("%u waves\n", (unsigned)set.infos.size());
            for (const AdpcmWaveInfo& w : set.infos) std::printf("  %4u  %-18s %u Hz, group %u\n", w.id, ("\"" + w.name + "\"").c_str(), (unsigned)w.rate, w.group);
            break;
        }
        case FileType::Vm3:
        case FileType::Vm5: {
            const VoiceList list = readVoiceList(data, &findings);
            std::printf("%u voices\n", (unsigned)list.voices.size());
            for (std::size_t i = 0; i < list.voices.size(); i++) printVoice(i, list.voices[i].voice);
            for (const ListChunk& c : list.chunks) {
                std::printf("chunk %.4s:", c.tag);
                if (c.kind == ListChunk::Kind::Waves) std::printf(" %u waves\n", (unsigned)c.waves.size());
                else if (c.kind == ListChunk::Kind::UserWaveforms) std::printf(" %u user waveforms\n", (unsigned)c.userWaveforms.size());
                else std::printf(" %u bytes\n", (unsigned)c.raw.size());
            }
            break;
        }
        case FileType::Sm3:
        case FileType::Sm5: {
            const StreamWaveList list = readStreamWaveList(data, &findings);
            std::printf("%u waves\n", (unsigned)list.waves.size());
            for (const StreamWave& w : list.waves)
                std::printf("  %4u  %-18s %u Hz, format %02X, %u bytes\n", w.id, ("\"" + w.name + "\"").c_str(), (unsigned)w.rate, w.format, (unsigned)w.samples.size());
            break;
        }
        case FileType::M7p: {
            const M7pFile file = readM7p(data, &findings);
            const std::vector<M7pVoice> voices = m7pVoices(file);
            std::printf("%u voices (program and bank read from the voice header, assumed)\n", (unsigned)voices.size());
            for (std::size_t i = 0; i < voices.size(); i++)
                std::printf("  %4u  %-12s %-6s program %3d, FM block %u bytes, PCM block %u bytes\n", (unsigned)i, ("\"" + voices[i].voice.name + "\"").c_str(),
                            voices[i].category.c_str(), voices[i].voice.place.program, (unsigned)voices[i].fmBlock.size(), (unsigned)voices[i].pcmBlock.size());
            break;
        }
        case FileType::Unknown:
            std::fprintf(stderr, "edifon-cli: \"%s\" is neither a voice file nor a SMAF file\n", args[0].c_str());
            return 1;
    }
    printFindings(findings);
    return findings.hasErrors() ? 1 : 0;
}

edifon::cli::Command command("voice-info", "list the voices of a voice file or a SMAF file", "voice-info <file>", run);

}  // namespace
