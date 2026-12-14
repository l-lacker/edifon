#include "engine/manifest.h"

#include <cctype>

namespace edifon::engine {

namespace {

#include "engines_manifest.inc"  // kManifestText, made from tools/engines.manifest by CMake

bool isHex64(const std::string& s) {
    if (s.size() != 64) return false;
    for (char c : s)
        if (!std::isxdigit((unsigned char)c)) return false;
    return true;
}

}  // namespace

std::vector<ManifestEntry> parseManifest(const std::string& text, int* badLines) {
    std::vector<ManifestEntry> out;
    int bad = 0;
    std::size_t at = 0;
    while (at < text.size()) {
        std::size_t end = text.find('\n', at);
        if (end == std::string::npos) end = text.size();
        std::string line = text.substr(at, end - at);
        at = end + 1;
        const std::size_t hash = line.find('#');
        if (hash != std::string::npos) line.erase(hash);
        std::vector<std::string> fields;
        std::string field;
        for (char c : line) {
            if (c == ' ' || c == '\t' || c == '\r') {
                if (!field.empty()) fields.push_back(field);
                field.clear();
            } else {
                field += c;
            }
        }
        if (!field.empty()) fields.push_back(field);
        if (fields.empty()) continue;
        if (fields.size() != 4 || !isHex64(fields[3])) {
            bad++;
            continue;
        }
        ManifestEntry e;
        e.engine = fields[0];
        e.source = fields[1];
        e.file = fields[2];
        for (char& c : fields[3]) c = (char)std::tolower((unsigned char)c);
        e.sha256 = fields[3];
        out.push_back(e);
    }
    if (badLines != nullptr) *badLines = bad;
    return out;
}

const std::string& builtinManifestText() {
    static const std::string text(kManifestText);
    return text;
}

const std::vector<ManifestEntry>& builtinManifest() {
    static const std::vector<ManifestEntry> list = parseManifest(builtinManifestText());
    return list;
}

std::vector<ManifestEntry> manifestFor(const std::vector<ManifestEntry>& all, const std::string& engine) {
    std::vector<ManifestEntry> out;
    for (const ManifestEntry& e : all)
        if (e.engine == engine) out.push_back(e);
    return out;
}

}  // namespace edifon::engine
