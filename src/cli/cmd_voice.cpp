// voice-info, voices, presets: the voices of a file, of a voices folder, and the chips' built-in ones.
#include <cstdio>
#include <cstdlib>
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
#include "core/presets.h"
#include "core/voicelib.h"
#include "platform/file.h"
#include "platform/voice_library_fs.h"
#include "platform/voices_folder.h"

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
            std::printf("%u voices (bank and program read from the voice header)\n", (unsigned)voices.size());
            for (std::size_t i = 0; i < voices.size(); i++) {
                const VoicePlace& p = voices[i].voice.place;
                std::printf("  %4u  %-14s %-6s %02X/%02X/%3d key %3d, FM block %u bytes, PCM block %u bytes\n", (unsigned)i, ("\"" + voices[i].voice.name + "\"").c_str(),
                            voices[i].category.c_str(), p.bankMsb, p.bankLsb, p.program, p.key, (unsigned)voices[i].fmBlock.size(), (unsigned)voices[i].pcmBlock.size());
            }
            break;
        }
        case FileType::Unknown:
            std::fprintf(stderr, "edifon-cli: \"%s\" is neither a voice file nor a SMAF file\n", args[0].c_str());
            return 1;
    }
    printFindings(findings);
    return findings.hasErrors() ? 1 : 0;
}

// --- voices <folder> ---------------------------------------------------------------------------------------------

int runVoices(const std::vector<std::string>& args) {
    if (args.size() > 1) {
        std::fprintf(stderr, "usage: edifon-cli voices [folder]\n");
        return 2;
    }
    std::string folder;
    if (args.empty()) {
        std::vector<std::string> tried;
        folder = edifon::platform::voicesFolder(&tried);
        if (folder.empty()) {
            std::fprintf(stderr, "edifon-cli: there is no voices folder; looked in:\n");
            for (const std::string& t : tried) std::fprintf(stderr, "  %s\n", t.c_str());
            return 1;
        }
    } else {
        folder = args[0];
    }
    VoiceCatalogue catalogue(edifon::platform::voiceLibraryFs());
    Findings findings;
    catalogue.scan(folder, &findings);
    std::printf("%s: %u files in %u libraries\n", folder.c_str(), (unsigned)catalogue.files().size(), (unsigned)catalogue.libraries().size());
    std::string library = "\x01";
    for (int i = 0; i < (int)catalogue.files().size(); i++) {
        catalogue.load(i, &findings);
        const CatalogueFile& f = *catalogue.file(i);
        if (f.library != library) {
            library = f.library;
            std::printf("\n%s\n", library.empty() ? "(the folder itself)" : library.c_str());
        }
        if (f.state == CatalogueFile::State::Failed) {
            std::printf("  %-28s %s\n", f.name.c_str(), f.problem.c_str());
            continue;
        }
        if (!f.hasVoices) {
            std::printf("  %-28s %s, %d waves\n", f.name.c_str(), chipName(f.chip), f.count);
            continue;
        }
        // a summary per file: how many voices of each kind, and the first names
        int fm2 = 0, fm4 = 0, wave = 0, al = 0, raw = 0, drums = 0;
        for (const CatalogueVoice& v : f.voices) {
            if (v.kind == VoiceKind::Fm) (v.operators == 4 ? fm4 : fm2)++;
            else if (v.kind == VoiceKind::Wave) wave++;
            else if (v.kind == VoiceKind::Raw) raw++;
            else al++;
            if (v.drum) drums++;
        }
        std::printf("  %-28s %s, %d voices:", f.name.c_str(), chipName(f.chip), f.count);
        if (fm2) std::printf(" %d FM 2-op", fm2);
        if (fm4) std::printf(" %d FM 4-op", fm4);
        if (wave) std::printf(" %d wave", wave);
        if (al) std::printf(" %d AL", al);
        if (raw) std::printf(" %d raw", raw);
        if (drums) std::printf(", %d drums", drums);
        if (!f.usable) std::printf(" (listed only)");
        std::printf("\n   ");
        for (std::size_t k = 0; k < f.voices.size() && k < 6; k++) std::printf(" \"%s\"", f.voices[k].name.c_str());
        if (f.voices.size() > 6) std::printf(" ...");
        std::printf("\n");
    }
    printFindings(findings);
    return 0;
}

// --- presets --chip ma3 [--mode n] --------------------------------------------------------------------------------

bool parseChip(const std::string& s, Chip* chip) {
    std::string t;
    for (char c : s)
        if (c != '-') t += (char)((c >= 'A' && c <= 'Z') ? c - 'A' + 'a' : c);
    if (t == "ma1") *chip = Chip::MA1;
    else if (t == "ma2") *chip = Chip::MA2;
    else if (t == "ma3") *chip = Chip::MA3;
    else if (t == "ma5") *chip = Chip::MA5;
    else if (t == "ma7") *chip = Chip::MA7;
    else return false;
    return true;
}

const char* roleName(BankRole role) {
    switch (role) {
        case BankRole::Preset: return "preset";
        case BankRole::Rom: return "ROM";
        case BankRole::User: return "user";
    }
    return "";
}

int runPresets(const std::vector<std::string>& args) {
    Target target;
    bool haveChip = false;
    for (std::size_t i = 0; i < args.size(); i++) {
        if (args[i] == "--chip" && i + 1 < args.size()) {
            haveChip = parseChip(args[++i], &target.chip);
            if (!haveChip) {
                std::fprintf(stderr, "edifon-cli: \"%s\" is not a chip; use ma1, ma2, ma3, ma5 or ma7\n", args[i].c_str());
                return 2;
            }
        } else if (args[i] == "--mode" && i + 1 < args.size()) {
            target.fmMode = (std::uint8_t)std::atoi(args[++i].c_str());
        } else {
            std::fprintf(stderr, "usage: edifon-cli presets --chip <ma1|ma2|ma3|ma5|ma7> [--mode 0|1|2]\n");
            return 2;
        }
    }
    if (!haveChip) {
        std::fprintf(stderr, "usage: edifon-cli presets --chip <ma1|ma2|ma3|ma5|ma7> [--mode 0|1|2]\n");
        return 2;
    }
    const Chip chip = target.chip;
    std::printf("%s%s\n", chipName(chip), hasBuiltInVoices(chip) ? "" : ": no built-in voices");
    if (presetNote(chip)[0] != 0) std::printf("%s\n", presetNote(chip));
    std::printf("\nmelody banks (MSB/LSB):\n");
    for (const PresetBank& b : melodyBanks(chip)) std::printf("  %3d/%-3d %-8s %-12s %s\n", b.bankMsb, b.bankLsb, roleName(b.role), b.name, b.meaning);
    std::printf("\ndrum kits (MSB/LSB, program):\n");
    for (const PresetBank& b : drumKits(chip)) std::printf("  %3d/%-3d %3d %-8s %-12s %s\n", b.bankMsb, b.bankLsb, b.kit, roleName(b.role), b.name, b.meaning);
    for (const PresetBank& b : melodyBanks(chip)) {
        if (b.role == BankRole::User) continue;
        std::printf("\nbank %d/%d, %s:\n", b.bankMsb, b.bankLsb, b.name);
        for (int g = 0; g < kGmGroupCount; g++) {
            const GmGroup& group = gmGroup(g);
            std::printf("  %s\n", group.name);
            for (int p = group.first; p <= group.last; p++)
                std::printf("    %3d %-9s %s\n", p, presetName(chip, b.bankMsb, b.bankLsb, p), presetKindName(presetKind(target, b.bankMsb, b.bankLsb, p)));
        }
    }
    for (const PresetBank& b : drumKits(chip)) {
        if (b.role == BankRole::User) continue;
        std::printf("\nkit %d, %s:\n", b.kit, b.name);
        for (int key = 0; key < 128; key++) {
            const char* name = drumName(chip, b.kit, key);
            if (name[0] == 0) continue;
            bool keyOff = false;
            int group = 0;
            drumKeyInfo(chip, b.kit, key, &keyOff, &group);
            std::printf("    %3d %-16s %-8s%s", key, name, presetKindName(drumKind(target, b.kit, key)), keyOff ? " key-off" : "");
            if (group) std::printf(" group %d", group);
            std::printf("\n");
        }
    }
    return 0;
}

edifon::cli::Command command("voice-info", "list the voices of a voice file or a SMAF file", "voice-info <file>", run);
edifon::cli::Command voicesCommand("voices", "list the voice libraries of a folder", "voices [folder]   (without a folder: the program's voices folder)", runVoices);
edifon::cli::Command presetsCommand("presets", "print a chip's built-in banks, voices and drum kits", "presets --chip <ma1|ma2|ma3|ma5|ma7> [--mode 0|1|2]", runPresets);

}  // namespace
