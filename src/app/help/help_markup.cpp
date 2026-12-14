#include "app/help/help_markup.h"

#include <algorithm>
#include <cctype>
#include <cstdlib>

namespace edifon::app::help {

namespace {

std::string trim(std::string_view s) {
    size_t a = 0, b = s.size();
    while (a < b && (s[a] == ' ' || s[a] == '\t' || s[a] == '\r')) a++;
    while (b > a && (s[b - 1] == ' ' || s[b - 1] == '\t' || s[b - 1] == '\r')) b--;
    return std::string(s.substr(a, b - a));
}

std::string at(int line) { return "line " + std::to_string(line) + ": "; }

void addText(Spans* out, const std::string& s) {
    if (s.empty()) return;
    if (!out->empty() && out->back().kind == Span::Kind::Text) out->back().text += s;
    else {
        Span sp;
        sp.text = s;
        out->push_back(sp);
    }
}

Spans parseInline(const std::string& s, std::vector<std::string>* problems, int line) {
    Spans out;
    std::string text;
    size_t i = 0;
    while (i < s.size()) {
        const char c = s[i];
        if (c == '\\' && i + 1 < s.size() && (s[i + 1] == '[' || s[i + 1] == ']' || s[i + 1] == '*' || s[i + 1] == '`' || s[i + 1] == '\\' || s[i + 1] == '|')) {
            text += s[i + 1];
            i += 2;
        } else if (c == '*' && i + 1 < s.size() && s[i + 1] == '*') {
            const size_t end = s.find("**", i + 2);
            if (end == std::string::npos || end == i + 2) {
                problems->push_back(at(line) + "** without a closing **");
                text += "**";
                i += 2;
            } else {
                addText(&out, text);
                text.clear();
                Span sp;
                sp.kind = Span::Kind::Bold;
                sp.text = s.substr(i + 2, end - i - 2);
                out.push_back(sp);
                i = end + 2;
            }
        } else if (c == '[' && i + 1 < s.size() && s[i + 1] == '[') {
            const size_t end = s.find("]]", i + 2);
            if (end == std::string::npos) {
                problems->push_back(at(line) + "[[ without a closing ]]");
                text += "[[";
                i += 2;
            } else {
                addText(&out, text);
                text.clear();
                const std::string body = s.substr(i + 2, end - i - 2);
                Span sp;
                sp.kind = Span::Kind::Link;
                const size_t bar = body.find('|');
                sp.target = trim(bar == std::string::npos ? body : body.substr(0, bar));
                if (bar != std::string::npos) sp.text = trim(body.substr(bar + 1));
                if (sp.target.empty()) problems->push_back(at(line) + "a link without a page");
                out.push_back(sp);
                i = end + 2;
            }
        } else if (c == '[') {
            const size_t end = s.find(']', i + 1);
            if (end == std::string::npos || end == i + 1 || end - i > 26) {
                problems->push_back(at(line) + "[ without a key name and a closing ]; write \\[ for a bracket");
                text += '[';
                i++;
            } else {
                addText(&out, text);
                text.clear();
                Span sp;
                sp.kind = Span::Kind::Key;
                sp.text = s.substr(i + 1, end - i - 1);
                out.push_back(sp);
                i = end + 1;
            }
        } else if (c == '`') {
            const size_t end = s.find('`', i + 1);
            if (end == std::string::npos) {
                problems->push_back(at(line) + "` without a closing `");
                text += '`';
                i++;
            } else {
                addText(&out, text);
                text.clear();
                Span sp;
                sp.kind = Span::Kind::Mono;
                sp.text = s.substr(i + 1, end - i - 1);
                out.push_back(sp);
                i = end + 1;
            }
        } else {
            text += c;
            i++;
        }
    }
    addText(&out, text);
    return out;
}

bool isStep(const std::string& l, int* number, size_t* textAt) {
    size_t i = 0;
    while (i < l.size() && l[i] >= '0' && l[i] <= '9') i++;
    if (i == 0 || i > 3 || i + 1 >= l.size() || l[i] != '.' || l[i + 1] != ' ') return false;
    *number = std::atoi(l.substr(0, i).c_str());
    *textAt = i + 2;
    return true;
}

bool isSeparatorRow(const std::vector<std::string>& cells) {
    for (const std::string& c : cells) {
        if (c.empty()) return false;
        for (char ch : c)
            if (ch != '-' && ch != ':' && ch != ' ') return false;
    }
    return !cells.empty();
}

// Splits a table row at its bars, except the bars inside a link ([[page|words]]) or between backticks.
std::vector<std::string> splitRow(const std::string& l) {
    std::vector<std::string> cells;
    size_t a = 0;
    if (!l.empty() && l[0] == '|') a = 1;
    size_t end = l.size();
    if (end > a && l[end - 1] == '|') end--;
    std::string cur;
    bool inLink = false, inMono = false;
    for (size_t i = a; i < end; i++) {
        const char c = l[i];
        if (c == '\\' && i + 1 < end) {
            cur += c;
            cur += l[++i];
            continue;
        }
        if (!inMono && c == '[' && i + 1 < end && l[i + 1] == '[') inLink = true;
        else if (inLink && c == ']' && i + 1 < end && l[i + 1] == ']') inLink = false;
        else if (!inLink && c == '`') inMono = !inMono;
        if (c == '|' && !inLink && !inMono) {
            cells.push_back(trim(cur));
            cur.clear();
        } else {
            cur += c;
        }
    }
    cells.push_back(trim(cur));
    return cells;
}

}  // namespace

std::string plainText(const Spans& spans) {
    std::string s;
    for (const Span& sp : spans) s += (sp.kind == Span::Kind::Link && sp.text.empty()) ? sp.target : sp.text;
    return s;
}

std::string plainText(const Block& block) {
    if (block.kind != Block::Kind::Table) return plainText(block.spans);
    std::string s;
    for (size_t r = 0; r < block.rows.size(); r++) {
        if (r > 0) s += ", ";
        for (size_t c = 0; c < block.rows[r].size(); c++) {
            if (c > 0) s += " | ";
            s += plainText(block.rows[r][c]);
        }
    }
    return s;
}

ParseResult parsePage(const std::string& id, std::string_view text) {
    ParseResult result;
    Page& page = result.page;
    page.id = id;
    std::vector<std::string>& problems = result.problems;

    // the lines
    std::vector<std::string> lines;
    {
        size_t a = 0;
        while (a <= text.size()) {
            size_t b = text.find('\n', a);
            if (b == std::string_view::npos) b = text.size();
            std::string l(text.substr(a, b - a));
            if (!l.empty() && l.back() == '\r') l.pop_back();
            lines.push_back(l);
            a = b + 1;
        }
    }
    if (!lines.empty() && lines[0].size() >= 3 && (unsigned char)lines[0][0] == 0xEF && (unsigned char)lines[0][1] == 0xBB && (unsigned char)lines[0][2] == 0xBF) lines[0].erase(0, 3);

    enum class Open { None, Paragraph, Step, Note } open = Open::None;
    std::string pending;
    int pendingNumber = 0;
    int pendingLine = 0;
    bool headers = true;
    std::vector<std::vector<Spans>> table;
    size_t tableColumns = 0;

    auto flush = [&]() {
        if (open == Open::None) return;
        Block b;
        b.kind = open == Open::Paragraph ? Block::Kind::Paragraph : (open == Open::Step ? Block::Kind::Step : Block::Kind::Note);
        b.number = pendingNumber;
        b.spans = parseInline(pending, &problems, pendingLine);
        page.blocks.push_back(b);
        open = Open::None;
        pending.clear();
    };
    auto flushTable = [&]() {
        if (table.empty()) return;
        Block b;
        b.kind = Block::Kind::Table;
        b.rows = table;
        page.blocks.push_back(b);
        table.clear();
        tableColumns = 0;
    };
    auto append = [&](const std::string& piece, int line) {
        if (!pending.empty()) pending += ' ';
        else pendingLine = line;
        pending += piece;
    };

    for (size_t n = 0; n < lines.size(); n++) {
        const int line = (int)n + 1;
        const std::string l = trim(lines[n]);
        if (l.empty()) {
            flush();
            flushTable();
            continue;
        }
        if (l[0] == ';') {
            if (l.compare(0, 8, "; REVISE") == 0 || l.compare(0, 7, ";REVISE") == 0) page.needsRevision = true;
            continue;
        }
        if (headers && l[0] == '@') {
            const size_t eq = l.find('=');
            if (eq == std::string::npos) {
                problems.push_back(at(line) + "a header line needs =");
                continue;
            }
            const std::string key = trim(l.substr(1, eq - 1));
            const std::string value = trim(l.substr(eq + 1));
            if (key == "title") page.title = value;
            else if (key == "keywords") page.keywords = value;
            else problems.push_back(at(line) + "unknown header @" + key);
            continue;
        }
        headers = false;
        if (l[0] == '|') {
            flush();
            std::vector<std::string> cells = splitRow(l);
            if (isSeparatorRow(cells)) continue;
            if (tableColumns != 0 && cells.size() != tableColumns) problems.push_back(at(line) + "a table row with " + std::to_string(cells.size()) + " cells where the first has " + std::to_string(tableColumns));
            if (tableColumns == 0) tableColumns = cells.size();
            std::vector<Spans> row;
            for (const std::string& c : cells) row.push_back(parseInline(c, &problems, line));
            table.push_back(row);
            continue;
        }
        flushTable();
        int number = 0;
        size_t textAt = 0;
        if (l.compare(0, 3, "## ") == 0 || l.compare(0, 2, "# ") == 0) {
            flush();
            const bool sub = l[1] == '#';
            Block b;
            b.kind = sub ? Block::Kind::Subheading : Block::Kind::Heading;
            b.spans = parseInline(trim(l.substr(sub ? 3 : 2)), &problems, line);
            page.blocks.push_back(b);
        } else if (isStep(l, &number, &textAt)) {
            flush();
            open = Open::Step;
            pendingNumber = number;
            append(l.substr(textAt), line);
        } else if (l[0] == '>' && (l.size() == 1 || l[1] == ' ')) {
            if (open != Open::Note) flush();
            open = Open::Note;
            append(trim(l.substr(1)), line);
        } else {
            if (open == Open::None) open = Open::Paragraph;
            append(l, line);
        }
    }
    flush();
    flushTable();
    if (page.title.empty()) problems.push_back("the page has no @title");
    return result;
}

ContentsResult parseContents(std::string_view text) {
    ContentsResult r;
    size_t a = 0;
    int line = 0;
    while (a <= text.size()) {
        size_t b = text.find('\n', a);
        if (b == std::string_view::npos) b = text.size();
        const std::string l = trim(text.substr(a, b - a));
        a = b + 1;
        line++;
        if (l.empty() || l[0] == ';') continue;
        if (l[0] == '#') {
            Group g;
            g.title = trim(l.substr(1));
            r.groups.push_back(g);
        } else if (r.groups.empty()) {
            r.problems.push_back(at(line) + "a page before the first group");
        } else {
            r.groups.back().pages.push_back(l);
        }
    }
    return r;
}

// --- search --------------------------------------------------------------------------------------------------------

std::string foldCase(std::string_view text) {
    std::string out(text);
    for (size_t i = 0; i < out.size(); i++) {
        unsigned char c = (unsigned char)out[i];
        if (c >= 'A' && c <= 'Z') out[i] = (char)(c + 32);
        else if (c == 0xD0 && i + 1 < out.size()) {
            unsigned char d = (unsigned char)out[i + 1];
            if (d >= 0x90 && d <= 0x9F) { out[i + 1] = (char)(d + 0x20); }            // А..П -> а..п
            else if (d >= 0xA0 && d <= 0xAF) { out[i] = (char)(unsigned char)0xD1; out[i + 1] = (char)(d - 0x20); }  // Р..Я -> р..я
            else if (d >= 0x80 && d <= 0x8F) { out[i] = (char)(unsigned char)0xD1; out[i + 1] = (char)(d + 0x10); }  // Ѐ..Џ -> ѐ..џ
            i++;
        } else if (c >= 0xC0 && i + 1 < out.size()) {
            i++;  // other two-byte letters stay as they are
        }
    }
    return out;
}

namespace {

std::vector<std::string> words(std::string_view q) {
    std::vector<std::string> w;
    std::string cur;
    for (char c : q) {
        if (c == ' ' || c == '\t') {
            if (!cur.empty()) w.push_back(cur);
            cur.clear();
        } else cur += c;
    }
    if (!cur.empty()) w.push_back(cur);
    return w;
}

int countOf(const std::string& hay, const std::string& needle) {
    int n = 0;
    size_t p = 0;
    while ((p = hay.find(needle, p)) != std::string::npos) {
        n++;
        p += needle.size();
    }
    return n;
}

// Moves a byte position back onto the start of a UTF-8 character.
size_t charStart(const std::string& s, size_t p) {
    while (p > 0 && p < s.size() && ((unsigned char)s[p] & 0xC0) == 0x80) p--;
    return p;
}

}  // namespace

std::vector<Hit> search(const std::vector<const Page*>& pages, std::string_view query) {
    std::vector<Hit> hits;
    const std::vector<std::string> ws = words(foldCase(query));
    if (ws.empty()) return hits;
    for (size_t pi = 0; pi < pages.size(); pi++) {
        const Page& page = *pages[pi];
        const std::string title = foldCase(page.title + " " + page.keywords);
        std::vector<std::string> blocks;
        std::vector<std::string> original;
        std::string all = title;
        for (const Block& b : page.blocks) {
            original.push_back(plainText(b));
            blocks.push_back(foldCase(original.back()));
            all += '\n' + blocks.back();
        }
        bool every = true;
        int score = 0;
        for (const std::string& w : ws) {
            const int n = countOf(all, w);
            if (n == 0) { every = false; break; }
            if (title.find(w) != std::string::npos) score += 50;
            score += std::min(n, 10);
        }
        if (!every) continue;
        // the line to show: the block with the most of the words, the earliest of them
        // (a heading shows less than the sentence under it, so it only wins when nothing else matches)
        int best = -1, bestScore = 0;
        for (size_t bi = 0; bi < blocks.size(); bi++) {
            int have = 0;
            for (const std::string& w : ws)
                if (blocks[bi].find(w) != std::string::npos) have++;
            if (have == 0) continue;
            const bool heading = page.blocks[bi].kind == Block::Kind::Heading || page.blocks[bi].kind == Block::Kind::Subheading;
            const int s = have * 2 + (heading ? 0 : 1);
            if (s > bestScore) { bestScore = s; best = (int)bi; }
        }
        Hit h;
        h.page = (int)pi;
        h.score = score;
        if (best >= 0) {
            const std::string& orig = original[(size_t)best];
            const std::string& fold = blocks[(size_t)best];
            size_t at = std::string::npos;
            size_t len = 0;
            for (const std::string& w : ws) {
                const size_t p = fold.find(w);
                if (p != std::string::npos && (at == std::string::npos || p < at)) { at = p; len = w.size(); }
            }
            size_t from = at > 40 ? charStart(orig, at - 40) : 0;
            if (from > 0) {
                const size_t sp = orig.find(' ', from);
                if (sp != std::string::npos && sp < at) from = sp + 1;
            }
            size_t to = std::min(orig.size(), at + len + 70);
            to = charStart(orig, to);
            if (to < orig.size()) {
                const size_t sp = orig.rfind(' ', to);
                if (sp != std::string::npos && sp > at + len) to = sp;
            }
            h.before = (from > 0 ? "..." : "") + orig.substr(from, at - from);
            h.match = orig.substr(at, len);
            h.after = orig.substr(at + len, to - (at + len)) + (to < orig.size() ? "..." : "");
        }
        hits.push_back(h);
    }
    std::stable_sort(hits.begin(), hits.end(), [](const Hit& a, const Hit& b) { return a.score > b.score; });
    return hits;
}

// --- history ---------------------------------------------------------------------------------------------------------

void History::go(const std::string& id) {
    if (index_ >= 0 && pages_[(size_t)index_] == id) return;
    pages_.resize((size_t)(index_ + 1));
    pages_.push_back(id);
    index_ = (int)pages_.size() - 1;
}

void History::back() {
    if (canBack()) index_--;
}

void History::forward() {
    if (canForward()) index_++;
}

const std::string& History::current() const {
    static const std::string none;
    return index_ >= 0 ? pages_[(size_t)index_] : none;
}

}  // namespace edifon::app::help
