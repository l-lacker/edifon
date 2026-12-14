// Helpers for the tests that run real engine hosts. They need the DLLs (tools\fetch-engines.cmd <bin>) and the demo
// corpus (%EDIFON_CORPUS_DIR%, else the default folder of the reference material); without them the tests say so
// and pass.
#pragma once
#include <windows.h>

#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

#include "doctest.h"
#include "engine/client.h"
#include "engine/locate.h"
#include "platform/file.h"
#include "platform/path.h"
#include "platform/win32_util.h"

namespace enginetest {

using namespace edifon;
using namespace edifon::engine;

inline std::string env(const wchar_t* name) {
    wchar_t buf[1024];
    const DWORD n = GetEnvironmentVariableW(name, buf, 1024);
    return n > 0 && n < 1024 ? platform::narrow(std::wstring(buf, n)) : std::string();
}

inline bool longTests() { return env(L"EDIFON_LONG_TESTS") == "1"; }

inline std::string corpusDir() {
    std::string d = env(L"EDIFON_CORPUS_DIR");
    if (d.empty()) d = "D:\\GitHub\\mmf_web_player\\Yamaha SMAF demo ringtones";
    return platform::dirExists(d) ? d : std::string();
}

// The tests' source folder, from this file's own path.
inline std::string dataFile(const char* name) {
    return platform::join(platform::join(platform::dirName(platform::dirName(__FILE__)), "data\\engine"), name);
}

// Skips (returns false with a message) when the engine or the host program is missing.
inline bool haveEngine(Chip chip) {
    if (!platform::fileExists(hostExecutable())) {
        MESSAGE("edifon-engine.exe is not beside the tests; engine test skipped");
        return false;
    }
    std::string searched;
    if (findEngineFolder(chip, &searched).empty()) {
        const std::string note = std::string(chipName(chip)) + " engine not found (" + searched + "); run tools\\fetch-engines.cmd <bin>. Engine test skipped";
        MESSAGE(note);
        return false;
    }
    return true;
}

struct Golden {
    std::string set;      // short, long
    std::string engine;   // ma5, ma7
    int seconds = 0;
    std::string path;     // relative to the corpus
    std::string expected;
};

inline std::vector<Golden> readGolden() {
    std::vector<Golden> out;
    std::vector<std::uint8_t> bytes;
    if (!platform::readFile(dataFile("golden.txt"), &bytes, nullptr)) return out;
    const std::string text(bytes.begin(), bytes.end());
    std::size_t at = 0;
    while (at < text.size()) {
        std::size_t end = text.find('\n', at);
        if (end == std::string::npos) end = text.size();
        std::string line = text.substr(at, end - at);
        at = end + 1;
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line.empty() || line[0] == '#') continue;
        const std::size_t bar = line.find(" | ");
        if (bar == std::string::npos) continue;
        Golden g;
        const std::string head = line.substr(0, bar);
        g.expected = line.substr(bar + 3);
        const std::size_t s1 = head.find(' '), s2 = head.find(' ', s1 + 1), s3 = head.find(' ', s2 + 1);
        if (s3 == std::string::npos) continue;
        g.set = head.substr(0, s1);
        g.engine = head.substr(s1 + 1, s2 - s1 - 1);
        g.seconds = std::atoi(head.substr(s2 + 1, s3 - s2 - 1).c_str());
        g.path = head.substr(s3 + 1);
        out.push_back(g);
    }
    return out;
}

inline bool silentBlock(const BlockRecord& b) {
    for (unsigned i = 0; i < kBlockSamples; i++)
        if (b.pcm[i] > 1 || b.pcm[i] < -1) return false;
    return true;
}

// Loads and renders a tone the way the reference renderer does and returns its line (without the file name and
// the time), or "load=<n>".
inline std::string renderLine(Client& c, const std::vector<std::uint8_t>& data, int seconds, int loops = 1, int tailMs = 3000) {
    const LoadResult r = c.load(core::ByteSpan(data));
    if (!r.ok) return "load=" + std::to_string(loadErrorNumber(r));
    const int length = c.lengthMs();
    if (c.render(loops) != 0) return "start failed";
    const unsigned limit = seconds > 0 ? (unsigned)seconds * 100 : 180000;
    unsigned blocks = 0, led = 0, motor = 0;
    int end = -1;
    std::uint32_t h = 2166136261u, sum = 0, pos = 0;
    BlockRecord b;
    while (blocks < limit) {
        if (!c.readBlock(&b, 10000)) return "no sound: " + c.lastError();
        if (end < 0) {
            if (!b.playing) end = (int)blocks + 1;
        } else if (seconds <= 0 && ((blocks - (unsigned)end) * 10 >= (unsigned)tailMs || silentBlock(b))) {
            break;
        }
        const std::uint8_t* p = (const std::uint8_t*)b.pcm;
        for (unsigned i = 0; i < kBlockSamples * 2; i++, pos++) {
            h ^= p[i];
            h *= 16777619u;
            sum += p[i] * (pos + 1);
        }
        led += b.lamp ? 1 : 0;
        motor += b.motor ? 1 : 0;
        blocks++;
    }
    c.stop();
    char line[160];
    std::snprintf(line, sizeof line, "0 %u %d %d %08x%08x %u %u", blocks, end < 0 ? (int)blocks : end, length, h, sum, led, motor);
    return line;
}

inline bool readCorpusFile(const std::string& rel, std::vector<std::uint8_t>* data) {
    const std::string dir = corpusDir();
    return !dir.empty() && platform::readFile(platform::join(dir, rel), data, nullptr);
}

}  // namespace enginetest
