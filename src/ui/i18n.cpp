#include "ui/i18n.h"

#include "ui/lang_data.h"

#include <cstring>
#include <memory>
#include <unordered_map>

namespace edifon::ui {

namespace {

bool isBlank(char c) { return c == ' ' || c == '\t'; }

// Decodes the escapes of one side of a line.
std::string decode(std::string_view s) {
    std::string out;
    out.reserve(s.size());
    for (std::size_t i = 0; i < s.size(); i++) {
        if (s[i] != '\\' || i + 1 >= s.size()) {
            out += s[i];
            continue;
        }
        const char n = s[++i];
        switch (n) {
            case '\\': out += '\\'; break;
            case '=': out += '='; break;
            case 'n': out += '\n'; break;
            case 't': out += '\t'; break;
            case 's': out += ' '; break;
            case '#': out += '#'; break;
            case '@': out += '@'; break;
            default: out += '\\'; out += n; break;
        }
    }
    return out;
}

std::string_view trim(std::string_view s) {
    while (!s.empty() && isBlank(s.front())) s.remove_prefix(1);
    while (!s.empty() && isBlank(s.back())) s.remove_suffix(1);
    return s;
}

struct Language {
    std::string code;
    std::string name;
    std::string pool;  // every translated text, each ended by a NUL; never changes after loading
    std::unordered_map<std::string_view, const char*> map;
};

struct State {
    std::vector<std::unique_ptr<Language>> languages;  // loaded once, kept for the life of the program
    const Language* current = nullptr;                 // null is English
    bool loaded = false;
};

State& state() {
    static State s;
    return s;
}

void load() {
    State& s = state();
    if (s.loaded) return;
    s.loaded = true;
    for (unsigned i = 0; i < detail::kEmbeddedLanguageCount; i++) {
        const detail::EmbeddedLanguage& e = detail::kEmbeddedLanguages[i];
        if (!e.code) break;
        const TranslationSet set = parseTranslations(std::string_view((const char*)e.data, e.size));
        std::unique_ptr<Language> lang(new Language());
        lang->code = e.code;
        lang->name = set.name.empty() ? lang->code : set.name;
        // size the pool first: the map points into it, so it must not move afterwards
        std::size_t bytes = 0;
        for (const auto& kv : set.entries) bytes += kv.first.size() + kv.second.size() + 2;
        lang->pool.reserve(bytes);
        std::vector<std::pair<std::size_t, std::size_t>> offsets;
        for (const auto& kv : set.entries) {
            const std::size_t k = lang->pool.size();
            lang->pool.append(kv.first);
            lang->pool.push_back('\0');
            const std::size_t v = lang->pool.size();
            lang->pool.append(kv.second);
            lang->pool.push_back('\0');
            offsets.push_back(std::make_pair(k, v));
        }
        lang->map.reserve(set.entries.size() * 2);
        for (std::size_t n = 0; n < set.entries.size(); n++) {
            const char* key = lang->pool.data() + offsets[n].first;
            lang->map.emplace(std::string_view(key, set.entries[n].first.size()), lang->pool.data() + offsets[n].second);
        }
        s.languages.push_back(std::move(lang));
    }
}

}  // namespace

TranslationSet parseTranslations(std::string_view text) {
    TranslationSet set;
    if (text.size() >= 3 && (unsigned char)text[0] == 0xEF && (unsigned char)text[1] == 0xBB && (unsigned char)text[2] == 0xBF) text.remove_prefix(3);
    std::size_t pos = 0;
    while (pos < text.size()) {
        std::size_t end = text.find('\n', pos);
        if (end == std::string_view::npos) end = text.size();
        std::string_view line = trim(text.substr(pos, end - pos > 0 && text[end - 1] == '\r' ? end - pos - 1 : end - pos));
        pos = end + 1;
        if (line.empty() || line.front() == '#') continue;

        // the first '=' that is not escaped
        std::size_t eq = std::string_view::npos;
        for (std::size_t i = 0; i < line.size(); i++) {
            if (line[i] == '\\') i++;
            else if (line[i] == '=') {
                eq = i;
                break;
            }
        }
        if (eq == std::string_view::npos) {
            set.badLines++;
            continue;
        }
        const std::string_view rawKey = trim(line.substr(0, eq));
        const std::string_view rawValue = trim(line.substr(eq + 1));
        if (rawKey.empty()) {
            set.badLines++;
            continue;
        }
        if (rawKey.front() == '@') {
            if (rawKey == "@name") set.name = decode(rawValue);
            continue;
        }
        if (rawValue.empty()) continue;
        set.entries.push_back(std::make_pair(decode(rawKey), decode(rawValue)));
    }
    return set;
}

const char* T(const char* english) {
    if (!english) return "";
    const Language* lang = state().current;
    if (!lang) return english;
    const auto it = lang->map.find(std::string_view(english));
    return it == lang->map.end() ? english : it->second;
}

bool setLanguage(const char* code) {
    if (!code) return false;
    State& s = state();
    if (std::strcmp(code, "en") == 0) {
        s.current = nullptr;
        return true;
    }
    load();
    for (const auto& lang : s.languages) {
        if (lang->code == code) {
            s.current = lang.get();
            return true;
        }
    }
    return false;
}

const char* language() {
    const Language* lang = state().current;
    return lang ? lang->code.c_str() : "en";
}

std::vector<LanguageInfo> languages() {
    load();
    std::vector<LanguageInfo> out;
    LanguageInfo en;
    en.code = "en";
    en.nativeName = "English";
    out.push_back(en);
    for (const auto& lang : state().languages) {
        if (lang->code == "en") continue;
        LanguageInfo info;
        info.code = lang->code;
        info.nativeName = lang->name;
        out.push_back(info);
    }
    return out;
}

}  // namespace edifon::ui
