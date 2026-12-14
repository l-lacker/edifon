#include "core/ini.h"

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>

namespace edifon::core {

namespace {

bool isBlank(char c) { return c == ' ' || c == '\t'; }

std::string_view trim(std::string_view s) {
    while (!s.empty() && isBlank(s.front())) s.remove_prefix(1);
    while (!s.empty() && isBlank(s.back())) s.remove_suffix(1);
    return s;
}

char lower(char c) { return (c >= 'A' && c <= 'Z') ? (char)(c - 'A' + 'a') : c; }

bool sameName(std::string_view a, std::string_view b) {
    if (a.size() != b.size()) return false;
    for (std::size_t i = 0; i < a.size(); i++) {
        if (lower(a[i]) != lower(b[i])) return false;
    }
    return true;
}

// A value in double quotes, unescaped. False if the text is not a well-formed quoted value.
bool unquote(std::string_view v, std::string* out) {
    if (v.size() < 2 || v.front() != '"' || v.back() != '"') return false;
    const std::string_view inner = v.substr(1, v.size() - 2);
    std::string s;
    for (std::size_t i = 0; i < inner.size(); i++) {
        const char c = inner[i];
        if (c != '\\') {
            s += c;
            continue;
        }
        if (i + 1 >= inner.size()) return false;  // the backslash would escape the closing quote
        const char n = inner[++i];
        switch (n) {
            case '\\': s += '\\'; break;
            case '"': s += '"'; break;
            case 'n': s += '\n'; break;
            case 'r': s += '\r'; break;
            case 't': s += '\t'; break;
            default: s += '\\'; s += n; break;  // not an escape: keep it as written
        }
    }
    *out = s;
    return true;
}

bool needsQuotes(const std::string& v) {
    if (v.empty()) return false;
    if (isBlank(v.front()) || isBlank(v.back()) || v.front() == '"') return true;
    return v.find_first_of("\r\n") != std::string::npos;
}

std::string quote(const std::string& v) {
    std::string s = "\"";
    for (char c : v) {
        switch (c) {
            case '\\': s += "\\\\"; break;
            case '"': s += "\\\""; break;
            case '\n': s += "\\n"; break;
            case '\r': s += "\\r"; break;
            case '\t': s += "\\t"; break;
            default: s += c; break;
        }
    }
    s += '"';
    return s;
}

bool validSection(std::string_view s) { return s.find_first_of("]\r\n") == std::string_view::npos && trim(s).size() == s.size(); }

bool validKey(std::string_view k) {
    if (k.empty() || k.front() == ';' || k.front() == '[') return false;
    return k.find_first_of("=\r\n") == std::string_view::npos && trim(k).size() == k.size();
}

bool parseInteger(std::string_view s, std::int64_t* out) {
    bool negative = false;
    if (!s.empty() && (s.front() == '+' || s.front() == '-')) {
        negative = s.front() == '-';
        s.remove_prefix(1);
    }
    unsigned base = 10;
    if (s.size() > 2 && s[0] == '0' && (s[1] == 'x' || s[1] == 'X')) {
        base = 16;
        s.remove_prefix(2);
    }
    if (s.empty()) return false;
    std::uint64_t v = 0;
    for (char c : s) {
        unsigned d;
        if (c >= '0' && c <= '9') d = (unsigned)(c - '0');
        else if (base == 16 && c >= 'a' && c <= 'f') d = (unsigned)(c - 'a' + 10);
        else if (base == 16 && c >= 'A' && c <= 'F') d = (unsigned)(c - 'A' + 10);
        else return false;
        if (v > (UINT64_MAX - d) / base) return false;
        v = v * base + d;
    }
    if (v > (std::uint64_t)INT64_MAX) return false;
    *out = negative ? -(std::int64_t)v : (std::int64_t)v;
    return true;
}

bool parseReal(std::string_view s, double* out) {
    std::string t(s);
    for (char& c : t) {
        if (c == ',') c = '.';
    }
    // Check the shape ourselves so that strtod never sees "nan", "inf" or hexadecimal floats.
    std::size_t i = 0;
    if (i < t.size() && (t[i] == '+' || t[i] == '-')) i++;
    std::size_t digits = 0;
    while (i < t.size() && t[i] >= '0' && t[i] <= '9') { i++; digits++; }
    if (i < t.size() && t[i] == '.') {
        i++;
        while (i < t.size() && t[i] >= '0' && t[i] <= '9') { i++; digits++; }
    }
    if (digits == 0) return false;
    if (i < t.size() && (t[i] == 'e' || t[i] == 'E')) {
        i++;
        if (i < t.size() && (t[i] == '+' || t[i] == '-')) i++;
        std::size_t exp = 0;
        while (i < t.size() && t[i] >= '0' && t[i] <= '9') { i++; exp++; }
        if (exp == 0) return false;
    }
    if (i != t.size()) return false;
    // The program never changes the C locale, so the decimal mark is a point.
    const double v = std::strtod(t.c_str(), nullptr);
    if (!std::isfinite(v)) return false;
    *out = v;
    return true;
}

}  // namespace

std::size_t Ini::load(std::string_view text) {
    lines_.clear();
    newline_ = "\r\n";
    bom_ = false;
    if (text.size() >= 3 && (unsigned char)text[0] == 0xEF && (unsigned char)text[1] == 0xBB && (unsigned char)text[2] == 0xBF) {
        bom_ = true;
        text.remove_prefix(3);
    }
    std::size_t junk = 0;
    bool newlineKnown = false;
    std::size_t pos = 0;
    while (pos < text.size()) {
        std::size_t end = pos;
        while (end < text.size() && text[end] != '\n' && text[end] != '\r') end++;
        const std::string_view raw = text.substr(pos, end - pos);
        std::size_t next = end;
        if (next < text.size()) {
            if (text[next] == '\r' && next + 1 < text.size() && text[next + 1] == '\n') next += 2;
            else next += 1;
            if (!newlineKnown) {
                newline_ = std::string(text.substr(end, next - end));
                newlineKnown = true;
            }
        }
        pos = next;

        Line line;
        line.raw = std::string(raw);
        const std::string_view t = trim(raw);
        if (t.empty()) {
            line.kind = Kind::Blank;
        } else if (t.front() == ';') {
            line.kind = Kind::Comment;
        } else if (t.front() == '[') {
            const std::size_t close = t.find(']');
            if (close == std::string_view::npos) {
                line.kind = Kind::Junk;
                junk++;
            } else {
                line.kind = Kind::Section;
                line.name = std::string(trim(t.substr(1, close - 1)));
            }
        } else {
            const std::size_t eq = t.find('=');
            const std::string_view key = eq == std::string_view::npos ? std::string_view() : trim(t.substr(0, eq));
            if (key.empty()) {
                line.kind = Kind::Junk;
                junk++;
            } else {
                line.kind = Kind::Pair;
                line.name = std::string(key);
                const std::string_view value = trim(t.substr(eq + 1));
                if (!unquote(value, &line.value)) line.value = std::string(value);
            }
        }
        lines_.push_back(std::move(line));
    }
    return junk;
}

std::string Ini::lineText(const Line& line) const {
    if (!line.raw.empty() || line.kind == Kind::Blank) return line.raw;
    if (line.kind == Kind::Section) return "[" + line.name + "]";
    return line.name + " = " + (needsQuotes(line.value) ? quote(line.value) : line.value);
}

std::string Ini::serialise() const {
    std::string out;
    if (bom_) out += "\xEF\xBB\xBF";
    for (const Line& line : lines_) {
        out += lineText(line);
        out += newline_;
    }
    return out;
}

long Ini::find(std::string_view section, std::string_view key) const {
    std::string_view current;
    for (std::size_t i = 0; i < lines_.size(); i++) {
        const Line& l = lines_[i];
        if (l.kind == Kind::Section) current = l.name;
        else if (l.kind == Kind::Pair && sameName(current, section) && sameName(l.name, key)) return (long)i;
    }
    return -1;
}

bool Ini::has(std::string_view section, std::string_view key) const { return find(section, key) >= 0; }

std::string Ini::getString(std::string_view section, std::string_view key, const std::string& fallback) const {
    const long i = find(section, key);
    return i < 0 ? fallback : lines_[(std::size_t)i].value;
}

int Ini::getInt(std::string_view section, std::string_view key, int fallback) const {
    const long i = find(section, key);
    std::int64_t v;
    if (i < 0 || !parseInteger(lines_[(std::size_t)i].value, &v) || v < INT32_MIN || v > INT32_MAX) return fallback;
    return (int)v;
}

double Ini::getDouble(std::string_view section, std::string_view key, double fallback) const {
    const long i = find(section, key);
    double v;
    if (i < 0 || !parseReal(lines_[(std::size_t)i].value, &v)) return fallback;
    return v;
}

bool Ini::getBool(std::string_view section, std::string_view key, bool fallback) const {
    const long i = find(section, key);
    if (i < 0) return fallback;
    std::string v = lines_[(std::size_t)i].value;
    for (char& c : v) c = lower(c);
    if (v == "true" || v == "yes" || v == "on" || v == "1") return true;
    if (v == "false" || v == "no" || v == "off" || v == "0") return false;
    return fallback;
}

bool Ini::set(std::string_view section, std::string_view key, const std::string& value) {
    if (!validSection(section) || !validKey(key)) return false;
    const long found = find(section, key);
    if (found >= 0) {
        Line& l = lines_[(std::size_t)found];
        if (l.value != value) {
            l.value = value;
            l.raw.clear();
        }
        return true;
    }
    Line pair;
    pair.kind = Kind::Pair;
    pair.name = std::string(key);
    pair.value = value;

    // Where the section starts, and where it ends (the next section header or the end of the file).
    long header = -1;
    std::size_t begin = 0;
    if (section.empty()) {
        header = -2;  // the part before the first header
    } else {
        for (std::size_t i = 0; i < lines_.size(); i++) {
            if (lines_[i].kind == Kind::Section && sameName(lines_[i].name, section)) {
                header = (long)i;
                begin = i + 1;
                break;
            }
        }
    }
    if (header == -1) {
        if (!lines_.empty() && lines_.back().kind != Kind::Blank) lines_.push_back(Line());
        Line h;
        h.kind = Kind::Section;
        h.name = std::string(section);
        lines_.push_back(std::move(h));
        lines_.push_back(std::move(pair));
        return true;
    }
    std::size_t end = begin;
    while (end < lines_.size() && lines_[end].kind != Kind::Section) end++;
    // After the last pair of the section; with none, straight after the header, or at the top for the nameless part.
    std::size_t at = begin;
    for (std::size_t i = begin; i < end; i++) {
        if (lines_[i].kind == Kind::Pair) at = i + 1;
    }
    if (section.empty() && at == begin) {
        at = end;
        while (at > begin && lines_[at - 1].kind == Kind::Blank) at--;
    }
    lines_.insert(lines_.begin() + (long)at, std::move(pair));
    if (section.empty() && at + 1 < lines_.size() && lines_[at + 1].kind == Kind::Section) {
        lines_.insert(lines_.begin() + (long)at + 1, Line());  // keep a blank line in front of the first section
    }
    return true;
}

bool Ini::setInt(std::string_view section, std::string_view key, int value) {
    char buf[32];
    std::snprintf(buf, sizeof buf, "%d", value);
    return set(section, key, buf);
}

bool Ini::setDouble(std::string_view section, std::string_view key, double value) {
    if (!std::isfinite(value)) return false;
    char buf[48];
    // the shortest text that reads back as the same number
    for (int precision = 15; precision <= 17; precision++) {
        std::snprintf(buf, sizeof buf, "%.*g", precision, value);
        if (std::strtod(buf, nullptr) == value) break;
    }
    return set(section, key, buf);
}

bool Ini::setBool(std::string_view section, std::string_view key, bool value) { return set(section, key, value ? "true" : "false"); }

bool Ini::erase(std::string_view section, std::string_view key) {
    // Every copy goes: with only the first one removed, a second line of the same key would take its place.
    bool any = false;
    for (long i = find(section, key); i >= 0; i = find(section, key)) {
        lines_.erase(lines_.begin() + i);
        any = true;
    }
    return any;
}

bool Ini::eraseSection(std::string_view section) {
    if (section.empty()) return false;
    // A section may be written more than once; its keys are found in every part, so every part goes.
    bool any = false;
    std::size_t i = 0;
    while (i < lines_.size()) {
        if (lines_[i].kind != Kind::Section || !sameName(lines_[i].name, section)) {
            i++;
            continue;
        }
        std::size_t end = i + 1;
        while (end < lines_.size() && lines_[end].kind != Kind::Section) end++;
        // a blank line that separated this section from the next one goes with it
        lines_.erase(lines_.begin() + (long)i, lines_.begin() + (long)end);
        any = true;
    }
    return any;
}

std::vector<std::string> Ini::sections() const {
    std::vector<std::string> out;
    for (const Line& l : lines_) {
        if (l.kind != Kind::Section) continue;
        bool seen = false;
        for (const std::string& s : out) seen = seen || sameName(s, l.name);
        if (!seen) out.push_back(l.name);
    }
    return out;
}

std::vector<std::string> Ini::keys(std::string_view section) const {
    std::vector<std::string> out;
    std::string_view current;
    for (const Line& l : lines_) {
        if (l.kind == Kind::Section) {
            current = l.name;
        } else if (l.kind == Kind::Pair && sameName(current, section)) {
            bool seen = false;
            for (const std::string& k : out) seen = seen || sameName(k, l.name);
            if (!seen) out.push_back(l.name);
        }
    }
    return out;
}

}  // namespace edifon::core
