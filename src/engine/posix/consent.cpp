#include "engine/consent.h"

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <vector>

#include "platform/file.h"
#include "platform/path.h"

namespace edifon::engine::consent {

namespace {

std::string filePath() {
    const char* named = getenv("EDIFON_CONSENT_KEY");
    if (named != nullptr && *named != 0) return named;
    const std::string data = platform::appDataDir();
    return data.empty() ? std::string() : platform::join(data, "engine-consent.txt");
}

struct Line {
    std::string engine, chip, middleware, folder;
};

// One line for a folder and engine: "ma5 <sha256> <sha256> /the/folder".
std::vector<Line> readLines() {
    std::vector<Line> lines;
    std::vector<std::uint8_t> data;
    if (!platform::readFile(filePath(), &data, nullptr, 1024 * 1024)) return lines;
    const std::string text(data.begin(), data.end());
    std::size_t at = 0;
    while (at < text.size()) {
        std::size_t end = text.find('\n', at);
        if (end == std::string::npos) end = text.size();
        const std::string l = text.substr(at, end - at);
        at = end + 1;
        const std::size_t a = l.find(' ');
        if (a == std::string::npos || l.size() < a + 1 + 64 + 1 + 64 + 1 + 1 || l[a + 65] != ' ' || l[a + 130] != ' ') continue;
        lines.push_back(Line{l.substr(0, a), l.substr(a + 1, 64), l.substr(a + 66, 64), l.substr(a + 131)});
    }
    return lines;
}

bool writeLines(const std::vector<Line>& lines) {
    std::string text;
    for (const Line& l : lines) text += l.engine + " " + l.chip + " " + l.middleware + " " + l.folder + "\n";
    const std::string path = filePath();
    return !path.empty() && platform::writeFileAtomic(path, text.data(), text.size(), nullptr);
}

}  // namespace

std::string folderKey(const std::string& folder) {
    std::string s = platform::normalise(folder);
    while (s.size() > 1 && s.back() == '/') s.pop_back();
    return s;
}

bool record(const std::string& folder, const std::string& engine, const std::string& chipSha256, const std::string& middlewareSha256) {
    const std::string key = folderKey(folder);
    if (chipSha256.size() != 64 || middlewareSha256.size() != 64 || key.find('\n') != std::string::npos) return false;
    std::vector<Line> lines;
    for (const Line& l : readLines())
        if (l.folder != key || l.engine != engine) lines.push_back(l);
    lines.push_back(Line{engine, chipSha256, middlewareSha256, key});
    return writeLines(lines);
}

bool forget(const std::string& folder, const std::string& engine) {
    const std::string key = folderKey(folder);
    std::vector<Line> lines;
    bool found = false;
    for (const Line& l : readLines()) {
        if (l.folder == key && l.engine == engine) found = true;
        else lines.push_back(l);
    }
    return !found || writeLines(lines);
}

bool lookup(const std::string& folder, const std::string& engine, std::string* chipSha256, std::string* middlewareSha256) {
    const std::string key = folderKey(folder);
    for (const Line& l : readLines()) {
        if (l.folder != key || l.engine != engine) continue;
        if (chipSha256 != nullptr) *chipSha256 = l.chip;
        if (middlewareSha256 != nullptr) *middlewareSha256 = l.middleware;
        return true;
    }
    return false;
}

}  // namespace edifon::engine::consent

namespace edifon::engine {

// VS_FIXEDFILEINFO begins with its signature and its own version, 1.0; the file's version follows.
std::string fileVersionOf(const std::string& path) {
    std::vector<std::uint8_t> b;
    if (!platform::readFile(path, &b, nullptr, 32 * 1024 * 1024)) return std::string();
    static const std::uint8_t start[8] = {0xBD, 0x04, 0xEF, 0xFE, 0x00, 0x00, 0x01, 0x00};
    for (std::size_t i = 0; i + 16 <= b.size(); i += 4) {
        bool same = true;
        for (int k = 0; same && k < 8; k++) same = b[i + (std::size_t)k] == start[k];
        if (!same) continue;
        auto u16 = [&](std::size_t at) { return (unsigned)(b[i + at] | b[i + at + 1] << 8); };
        char text[64];
        std::snprintf(text, sizeof text, "%u.%u.%u.%u", u16(10), u16(8), u16(14), u16(12));
        return text;
    }
    return std::string();
}

}  // namespace edifon::engine
