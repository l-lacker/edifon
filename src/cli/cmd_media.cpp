// edifon-cli commands for the multimedia parts of SMAF: hv-info (speech scripts), gfx-frames (the graphics track as
// pictures) and phrase-info (SMAF Phrase files).
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

#include "cli/command.h"
#include "core/gfx/gtr.h"
#include "core/gfx/gtr_render.h"
#include "core/gfx/gtr_scene.h"
#include "core/hv/hvfiles.h"
#include "core/hv/hvscript.h"
#include "core/hv/mthv.h"
#include "core/phrase/phrase.h"
#include "core/smaf/container.h"
#include "platform/file.h"

// Pictures are decoded and written with stb (third_party/stb), included by path: edifon-cli does not link the stb
// target. Its code is not ours, so its warnings are not shown.
#ifdef _MSC_VER
#pragma warning(push, 0)
#endif
#define STB_IMAGE_IMPLEMENTATION
#define STBI_ONLY_PNG
#define STBI_ONLY_JPEG
#define STBI_NO_STDIO
#include "../../third_party/stb/stb_image.h"
#define STB_IMAGE_WRITE_IMPLEMENTATION
#define STBI_WRITE_NO_STDIO
#include "../../third_party/stb/stb_image_write.h"
#ifdef _MSC_VER
#pragma warning(pop)
#endif

namespace {

using namespace edifon::core;
typedef std::vector<std::uint8_t> Bytes;

const char* severityName(Severity s) {
    return s == Severity::Error ? "error" : (s == Severity::Warning ? "warning" : "note");
}

void printFindings(const Findings& findings) {
    for (const Finding& f : findings.all()) {
        if (f.hasOffset) std::printf("  %s %s at %llu: %s\n", severityName(f.severity), f.code.c_str(), (unsigned long long)f.offset, f.detail.c_str());
        else std::printf("  %s %s: %s\n", severityName(f.severity), f.code.c_str(), f.detail.c_str());
    }
}

bool load(const std::string& path, Bytes* bytes) {
    std::string error;
    if (!edifon::platform::readFile(path, bytes, &error)) {
        std::fprintf(stderr, "edifon-cli: %s\n", error.c_str());
        return false;
    }
    return true;
}

bool endsWith(const std::string& s, const char* ext) {
    const std::string e(ext);
    if (s.size() < e.size()) return false;
    for (std::size_t i = 0; i < e.size(); i++) {
        char c = s[s.size() - e.size() + i];
        if (c >= 'A' && c <= 'Z') c = (char)(c + 32);
        if (c != e[i]) return false;
    }
    return true;
}

// --- hv-info ------------------------------------------------------------------------------------------------------

const char* dialectName(ScriptDialect d) {
    switch (d) {
        case ScriptDialect::Japanese: return "Japanese (HV#J)";
        case ScriptDialect::Global: return "Global (HV#G)";
        case ScriptDialect::Chinese: return "Chinese (HV#C)";
        case ScriptDialect::Korean: return "Korean (HV#K)";
        default: return "unknown";
    }
}

void printScript(const Script& s) {
    const Bytes bytes = hv::scriptToBytes(s);
    const std::vector<hv::Token> tokens = hv::tokenize(bytes);
    const hv::Timing timing = hv::estimate(tokens, s.dialect);
    std::printf("script %d: %s, %u bytes, about %.2f s (%s)\n", (int)s.number, dialectName(s.dialect), (unsigned)bytes.size(),
                timing.totalMs / 1000.0, timing.measured ? "timing rules measured on MA-5" : "timing assumed");
    std::string oneLine;
    for (char c : s.text) oneLine += (c == '\r' || c == '\n') ? ' ' : c;
    std::printf("  text: %s\n", oneLine.c_str());
    for (std::size_t i = 0; i < tokens.size(); i++) {
        const hv::Token& t = tokens[i];
        std::string shown = t.text;
        if (shown.empty()) {
            const Script piece = hv::scriptFromBytes(0, ByteSpan(bytes).sub(t.begin, t.end - t.begin));
            for (char c : piece.text) shown += (c == '\r' || c == '\n') ? ' ' : c;
        }
        std::printf("  %5u..%-5u %-15s %-12s", (unsigned)t.begin, (unsigned)t.end, hv::tokenKindName(t.kind), shown.c_str());
        if (t.value >= 0) std::printf(" value %d", (int)t.value);
        if (t.tone >= 0) std::printf(" tone %d", (int)t.tone);
        if (timing.times[i].length > 0) std::printf("  at %d ms for %d ms", (int)timing.times[i].start, (int)timing.times[i].length);
        std::printf("\n");
    }
    Findings f;
    hv::check(bytes, tokens, &f);
    printFindings(f);
}

int hvRun(const std::vector<std::string>& args) {
    if (args.size() != 1) {
        std::fprintf(stderr, "edifon-cli: usage: hv-info <file.mmf|.hvs|.hs5>\n");
        return 2;
    }
    Bytes bytes;
    if (!load(args[0], &bytes)) return 1;
    Findings findings;
    if (endsWith(args[0], ".hvs")) {
        printScript(hv::scriptFromBytes(0, bytes));
        return 0;
    }
    if (endsWith(args[0], ".hs5")) {
        const hv::ScriptSet set = hv::readHs5(bytes, &findings);
        printFindings(findings);
        for (const hv::NamedScript& s : set.scripts) {
            std::printf("name: %s\n", hv::nameText(s.name).c_str());
            printScript(s.script);
        }
        return findings.hasErrors() ? 1 : 0;
    }
    const smaf::File file = smaf::read(bytes, &findings);
    if (!file.valid) {
        printFindings(findings);
        return 1;
    }
    int found = 0;
    for (const smaf::Chunk& track : file.chunks) {
        if (!track.hasPrefix(smaf::id::kScoreTrack) || !track.container) continue;
        for (const smaf::Chunk& c : track.children) {
            if (c.id != smaf::id::kHv) continue;
            found++;
            Findings hf;
            const hv::HvData hv = hv::decodeMthv(c.body(), &hf);
            std::printf("%s Mthv: voice on channel %d, %u scripts", smaf::chunkIdText(track.id).c_str(), (int)hv.channel, (unsigned)hv.scripts.size());
            if (hv.hasVoiceBlock) std::printf(", voice parameters %u bytes", (unsigned)hv.voiceBlock.size());
            std::printf("\n");
            printFindings(hf);
            for (const Script& s : hv.scripts) printScript(s);
        }
    }
    if (found == 0) std::printf("no speech (Mthv) in this file\n");
    return 0;
}

// --- gfx-frames ---------------------------------------------------------------------------------------------------

bool stbDecode(ByteSpan file, gfx::GtrImage* out) {
    if (file.size > 0x7FFFFFFF) return false;
    int w = 0, h = 0, n = 0;
    unsigned char* p = stbi_load_from_memory(file.data, (int)file.size, &w, &h, &n, 4);
    if (p == nullptr) return false;
    out->width = w;
    out->height = h;
    out->argb.resize((std::size_t)w * (std::size_t)h);
    for (std::size_t i = 0; i < out->argb.size(); i++)
        out->argb[i] = (std::uint32_t)p[i * 4 + 3] << 24 | (std::uint32_t)p[i * 4] << 16 | (std::uint32_t)p[i * 4 + 1] << 8 | p[i * 4 + 2];
    stbi_image_free(p);
    return true;
}

void appendPng(void* context, void* data, int size) {
    Bytes* out = (Bytes*)context;
    const std::uint8_t* p = (const std::uint8_t*)data;
    out->insert(out->end(), p, p + size);
}

int gfxRun(const std::vector<std::string>& args) {
    std::vector<std::string> plain;
    int every = 0;
    for (std::size_t i = 0; i < args.size(); i++) {
        if (args[i] == "--every" && i + 1 < args.size()) every = std::atoi(args[++i].c_str());
        else plain.push_back(args[i]);
    }
    if (plain.size() != 2 || (every < 0)) {
        std::fprintf(stderr, "edifon-cli: usage: gfx-frames <file.mmf> <out folder> [--every ms]\n");
        return 2;
    }
    Bytes bytes;
    if (!load(plain[0], &bytes)) return 1;
    Findings findings;
    const smaf::File file = smaf::read(bytes, &findings);
    const smaf::Chunk* chunk = file.findPrefix(smaf::id::kGraphicsTrack);
    if (chunk == nullptr) {
        printFindings(findings);
        std::printf("no graphics track (GTR) in this file\n");
        return 1;
    }
    const gfx::GtrTrack track = gfx::decodeGtr(chunk->body(), &findings);
    const gfx::GtrScene scene = gfx::buildScene(track, stbDecode, &findings);
    printFindings(findings);
    if (!scene.valid) {
        std::printf("the graphics track shows nothing\n");
        return 1;
    }
    std::printf("screen %d x %d, %d ms a tick, %.2f s, %u display events on %u planes, %u pictures\n", (int)scene.width, (int)scene.height,
                (int)scene.tickMs, scene.durationMs / 1000.0, (unsigned)scene.eventCount(), (unsigned)scene.planes.size(), (unsigned)scene.images.size());
    static const char* const kinds[] = {"?", "text", "bitmap", "picture", "rectangle", "text block", "picture tile", "bitmap tile"};
    for (std::size_t p = 0; p < scene.planes.size(); p++) {
        for (const gfx::GtrShow& e : scene.planes[p]) {
            std::printf("  plane %u %7d..%-7d ms %-12s %4d,%-4d %dx%d", (unsigned)p, (int)(e.startTick * scene.tickMs), (int)(e.endTick * scene.tickMs),
                        kinds[(int)e.kind & 7], (int)e.x, (int)e.y, (int)e.w, (int)e.h);
            if (!e.text.empty()) std::printf("  \"%s\"", e.text.c_str());
            if (e.picture >= 0) std::printf("  #%d", (int)e.picture);
            std::printf("\n");
        }
    }
    std::string error;
    if (!edifon::platform::makeDirs(plain[1], &error)) {
        std::fprintf(stderr, "edifon-cli: %s\n", error.c_str());
        return 1;
    }
    // without --every: a picture whenever the screen changes, looked at once a tick
    const std::int32_t step = every > 0 ? every : scene.tickMs;
    std::vector<std::uint32_t> argb((std::size_t)scene.width * (std::size_t)scene.height);
    std::vector<std::uint8_t> rgba(argb.size() * 4);
    gfx::GtrRenderer renderer(scene, true);
    int written = 0;
    for (std::int32_t ms = 0; ms <= scene.durationMs; ms += step) {
        if (!renderer.render(ms, argb.data()) && every == 0) continue;
        for (std::size_t i = 0; i < argb.size(); i++) {
            rgba[i * 4] = (std::uint8_t)(argb[i] >> 16);
            rgba[i * 4 + 1] = (std::uint8_t)(argb[i] >> 8);
            rgba[i * 4 + 2] = (std::uint8_t)argb[i];
            rgba[i * 4 + 3] = 255;
        }
        Bytes png;
        if (!stbi_write_png_to_func(appendPng, &png, scene.width, scene.height, 4, rgba.data(), scene.width * 4)) {
            std::fprintf(stderr, "edifon-cli: could not encode the picture at %d ms\n", (int)ms);
            return 1;
        }
        char name[64];
        std::snprintf(name, sizeof name, "/frame_%07d.png", (int)ms);
        if (!edifon::platform::writeFileAtomic(plain[1] + name, png, &error)) {
            std::fprintf(stderr, "edifon-cli: %s\n", error.c_str());
            return 1;
        }
        written++;
    }
    std::printf("%d pictures written to %s\n", written, plain[1].c_str());
    return 0;
}

// --- phrase-info --------------------------------------------------------------------------------------------------

const char* voiceKindName(phrase::PhraseVoice::Kind k) {
    switch (k) {
        case phrase::PhraseVoice::Kind::Default: return "built-in program";
        case phrase::PhraseVoice::Kind::Ma2Fm: return "MA-2 FM";
        case phrase::PhraseVoice::Kind::Ma3Fm: return "MA-3 FM";
        case phrase::PhraseVoice::Kind::Ma5Fm: return "MA-5 FM";
        case phrase::PhraseVoice::Kind::Wave: return "wave";
        default: return "unknown";
    }
}

int phraseRun(const std::vector<std::string>& args) {
    if (args.size() != 1) {
        std::fprintf(stderr, "edifon-cli: usage: phrase-info <file.spf>\n");
        return 2;
    }
    Bytes bytes;
    if (!load(args[0], &bytes)) return 1;
    Findings findings;
    const phrase::PhraseFile p = phrase::readPhrase(bytes, &findings);
    printFindings(findings);
    if (!p.decoded) return 1;
    std::printf("SMAF Phrase level %d, %d ms a tick, %.2f s, CRC %s\n", (int)p.version, (int)p.timebase,
                p.lengthTicks * (double)p.timebase / 1000.0, p.crcOk() ? "right" : "wrong");
    std::printf("contents class 0x%02X, type 0x%02X\n", (unsigned)p.contentsClass, (unsigned)p.contentsType);
    for (std::size_t i = 0; i < p.voices.size(); i++) {
        const phrase::PhraseVoice& v = p.voices[i];
        std::printf("voice %u: %s %s, %u bytes", (unsigned)i, v.tag.c_str(), voiceKindName(v.kind), (unsigned)v.data.size());
        if (v.program >= 0) std::printf(", program %d", (int)v.program);
        if (v.operators > 0) std::printf(", %d operators", (int)v.operators);
        std::printf("\n");
    }
    std::printf("%u events\n", (unsigned)p.events.size());
    const phrase::PhraseScore s = phrase::toScore(p);
    for (int c = 0; c < 4; c++) {
        const phrase::PhraseChannel& ch = s.channels[c];
        if (ch.notes.empty() && ch.controls.empty() && ch.voiceChanges.empty() && ch.direct.empty()) continue;
        std::printf("channel %d: %u notes, %u controls, %u voice changes, %u direct FM messages\n", c, (unsigned)ch.notes.size(),
                    (unsigned)ch.controls.size(), (unsigned)ch.voiceChanges.size(), (unsigned)ch.direct.size());
        for (const phrase::PhraseNote& n : ch.notes)
            std::printf("  note %3d at %6u ms for %5u ms\n", (int)n.key, (unsigned)(n.start * s.tickMs), (unsigned)(n.length * s.tickMs));
    }
    for (std::size_t i = 0; i < s.userEvents.size(); i++)
        std::printf("user event %d at %u ms\n", (int)s.userEventNumbers[i], (unsigned)(s.userEvents[i] * s.tickMs));
    return 0;
}

edifon::cli::Command hvCommand("hv-info", "list the speech scripts of a SMAF or HV-Script file with their tokens and times",
                               "hv-info <file.mmf|.hvs|.hs5>", hvRun);
edifon::cli::Command gfxCommand("gfx-frames", "write the graphics track of a SMAF file as PNG pictures",
                                "gfx-frames <file.mmf> <out folder> [--every ms]", gfxRun);
edifon::cli::Command phraseCommand("phrase-info", "show what a SMAF Phrase file holds", "phrase-info <file.spf>", phraseRun);

}  // namespace
