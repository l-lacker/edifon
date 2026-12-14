#include "app/windows/speech/speech_model.h"

#include <algorithm>
#include <cstdio>
#include <cstring>

#include "core/convert/text.h"
#include "core/hv/mthv.h"
#include "core/hv/romaji.h"
#include "core/model/edit.h"
#include "core/text/sjis.h"

namespace edifon::app::speech {

using core::ScriptDialect;
using core::Tick;
using core::hv::Token;
using core::hv::TokenKind;

bool chipHasSpeech(core::Chip chip) {
    return chip == core::Chip::MA5 || chip == core::Chip::MA7;
}

// --- text and bytes -----------------------------------------------------------------------------------------------

ScriptDialect dialectOfText(const std::string& text) {
    return core::hv::dialectOf(core::ByteSpan((const std::uint8_t*)text.data(), text.size() < 4 ? text.size() : 4));
}

std::uint32_t TextMap::byteAt(std::uint32_t textOffset) const {
    if (charText.empty()) return 0;
    // the last character that starts at or before the offset
    std::vector<std::uint32_t>::const_iterator it = std::upper_bound(charText.begin(), charText.end(), textOffset);
    const std::size_t i = it == charText.begin() ? 0 : (std::size_t)(it - charText.begin()) - 1;
    return charByte[i];
}

std::uint32_t TextMap::textAt(std::uint32_t byteOffset) const {
    if (charByte.empty()) return 0;
    std::vector<std::uint32_t>::const_iterator it = std::upper_bound(charByte.begin(), charByte.end(), byteOffset);
    const std::size_t i = it == charByte.begin() ? 0 : (std::size_t)(it - charByte.begin()) - 1;
    return charText[i];
}

std::vector<std::uint8_t> encodeScript(const std::string& text, ScriptDialect dialect, TextMap* map) {
    // the same encoders as core/hv's scriptToBytes, a character at a time, so that the places are known
    const bool oneByte = dialect == ScriptDialect::Chinese || dialect == ScriptDialect::Korean;
    std::vector<std::uint8_t> bytes;
    map->charText.clear();
    map->charByte.clear();
    std::size_t at = 0;
    while (at < text.size()) {
        const std::size_t from = at;
        core::text::nextCodePoint(text, &at);
        if (at <= from) at = from + 1;
        map->charText.push_back((std::uint32_t)from);
        map->charByte.push_back((std::uint32_t)bytes.size());
        const std::string one = text.substr(from, at - from);
        const std::vector<std::uint8_t> b = oneByte ? core::utf8ToLatin1(one) : core::text::utf8ToSjis(one);
        bytes.insert(bytes.end(), b.begin(), b.end());
    }
    map->charText.push_back((std::uint32_t)text.size());
    map->charByte.push_back((std::uint32_t)bytes.size());
    return bytes;
}

// --- the time line ------------------------------------------------------------------------------------------------

namespace {

bool isMark(TokenKind k) {
    switch (k) {
        case TokenKind::HeightAccent: case TokenKind::StrengthAccent: case TokenKind::AccentClear: case TokenKind::ClauseRhythm:
        case TokenKind::Volume: case TokenKind::Pitch: case TokenKind::Speed: case TokenKind::LengthMode: case TokenKind::Voice:
        case TokenKind::ExtendedVoice: case TokenKind::UserEvent: case TokenKind::RhythmDegree:
            return true;
        default: return false;
    }
}

void rangeOf(TokenKind k, int* lo, int* hi) {
    switch (k) {
        case TokenKind::Volume: *lo = 1; *hi = 5; return;
        case TokenKind::Speed: *lo = 0; *hi = 99; return;
        case TokenKind::LengthMode: *lo = 0; *hi = 1; return;
        case TokenKind::Voice: case TokenKind::ExtendedVoice: *lo = 0; *hi = 15; return;
        case TokenKind::UserEvent: *lo = 0; *hi = 9; return;
        case TokenKind::RhythmDegree: *lo = 1; *hi = 5; return;
        case TokenKind::Pitch: *lo = 1; *hi = 3; return;
        default: *lo = 1; *hi = 99; return;
    }
}

}  // namespace

Layout layoutScript(const std::string& text) {
    Layout l;
    l.text = text;
    l.dialect = dialectOfText(text);
    l.bytes = encodeScript(text, l.dialect, &l.map);
    l.tokens = core::hv::tokenize(l.bytes);
    l.timing = core::hv::estimate(l.tokens, l.dialect);
    l.totalMs = l.timing.totalMs;
    for (const Token& t : l.tokens) {
        l.tokenBegin.push_back(l.map.textAt(t.begin));
        l.tokenEnd.push_back(l.map.textAt(t.end));
    }
    for (std::size_t i = 0; i < l.tokens.size(); i++) {
        const Token& t = l.tokens[i];
        Block b;
        b.token = (int)i;
        b.startMs = l.timing.times[i].start;
        b.lengthMs = l.timing.times[i].length;
        b.textBegin = l.tokenBegin[i];
        b.textEnd = l.tokenEnd[i];
        b.label = text.substr(b.textBegin, b.textEnd - b.textBegin);
        if (t.kind == TokenKind::Syllable || t.kind == TokenKind::LongVowel) {
            if (b.lengthMs <= 0) continue;  // a long vowel after a pause says nothing
            b.kind = BlockKind::Unit;
            if (t.kind == TokenKind::Syllable) l.units++;
        } else if (t.kind == TokenKind::Silence || t.kind == TokenKind::ClauseEnd) {
            b.kind = BlockKind::Pause;
        } else if (isMark(t.kind)) {
            b.kind = BlockKind::Mark;
            b.lengthMs = 0;
        } else {
            continue;
        }
        l.blocks.push_back(b);
    }

    core::Findings f;
    core::hv::check(l.bytes, l.tokens, &f);
    for (const core::Finding& x : f.all()) {
        Problem p;
        p.code = x.code;
        p.severity = x.severity;
        const std::uint32_t byte = (std::uint32_t)x.offset;
        p.textBegin = l.map.textAt(byte);
        p.textEnd = p.textBegin;
        // the tokens are in byte order: the one that starts at the finding's byte, found by halving
        const std::vector<Token>::const_iterator found = std::lower_bound(l.tokens.begin(), l.tokens.end(), byte,
                                                                          [](const Token& t, std::uint32_t b) { return t.begin < b; });
        if (found != l.tokens.end() && found->begin == byte) {
            const std::size_t i = (std::size_t)(found - l.tokens.begin());
            p.token = (int)i;
            p.textEnd = l.tokenEnd[i];
            p.mark = l.tokens[i].mark;
            p.value = l.tokens[i].value;
            rangeOf(l.tokens[i].kind, &p.lo, &p.hi);
        }
        if (p.code == "hv.clause_length") {
            // the check's detail: "a clause of N bytes; ..."; the clause runs from its start to the next clause end
            int n = 0;
            if (std::sscanf(x.detail.c_str(), "a clause of %d", &n) == 1) p.value = n;
            p.textEnd = (std::uint32_t)text.size();
            const std::size_t first = (std::size_t)(std::lower_bound(l.tokenBegin.begin(), l.tokenBegin.end(), p.textBegin) - l.tokenBegin.begin());
            for (std::size_t i = first; i < l.tokens.size(); i++)
                if (l.tokens[i].kind == TokenKind::ClauseEnd && l.tokenBegin[i] >= p.textBegin) {
                    p.textEnd = l.tokenEnd[i];
                    break;
                }
        }
        if (p.textEnd == p.textBegin && p.textBegin < text.size()) {
            std::size_t at = p.textBegin;
            core::text::nextCodePoint(text, &at);
            p.textEnd = (std::uint32_t)at;
        }
        l.problems.push_back(p);
    }
    std::stable_sort(l.problems.begin(), l.problems.end(), [](const Problem& a, const Problem& b) { return a.textBegin < b.textBegin; });
    return l;
}

int blockAtText(const Layout& l, std::uint32_t textOffset) {
    int best = -1;
    for (std::size_t i = 0; i < l.blocks.size(); i++) {
        const Block& b = l.blocks[i];
        if (b.kind == BlockKind::Mark) continue;
        if (textOffset >= b.textBegin && textOffset < b.textEnd) return (int)i;
        if (b.textEnd == textOffset) best = (int)i;  // the cursor stands right after it
    }
    return best;
}

int blockAtMs(const Layout& l, std::int32_t ms) {
    for (std::size_t i = 0; i < l.blocks.size(); i++) {
        const Block& b = l.blocks[i];
        if (b.kind != BlockKind::Mark && ms >= b.startMs && ms < b.startMs + b.lengthMs) return (int)i;
    }
    return -1;
}

// --- the list of scripts ------------------------------------------------------------------------------------------

std::string firstWords(const std::string& text, std::size_t maxChars) {
    const Layout l = layoutScript(text);
    std::string out;
    std::size_t chars = 0;
    bool cut = false;
    bool space = false;
    for (std::size_t i = 0; i < l.tokens.size() && !cut; i++) {
        const TokenKind k = l.tokens[i].kind;
        std::string piece;
        if (k == TokenKind::Syllable || k == TokenKind::LongVowel || k == TokenKind::NotSpoken || k == TokenKind::ClauseEnd) {
            piece = text.substr(l.tokenBegin[i], l.tokenEnd[i] - l.tokenBegin[i]);
        } else if (k == TokenKind::Silence || k == TokenKind::LineEnd) {
            space = !out.empty();
            continue;
        } else {
            continue;
        }
        if (space) {
            piece = " " + piece;
            space = false;
        }
        std::size_t at = 0;
        while (at < piece.size()) {
            const std::size_t from = at;
            core::text::nextCodePoint(piece, &at);
            if (chars >= maxChars) {
                cut = true;
                break;
            }
            out.append(piece, from, at - from);
            chars++;
        }
    }
    if (cut) out += "...";
    return out;
}

int nextScriptNumber(const core::Song& song) {
    for (int n = 0; n <= kMaxScriptNumber; n++) {
        bool used = false;
        for (const auto& s : song.scripts)
            if (s && s->number == n) used = true;
        if (!used) return n;
    }
    return -1;
}

std::string newScriptText(ScriptDialect d) {
    switch (d) {
        case ScriptDialect::Global: return "HV#Gkonnnitiha.";
        case ScriptDialect::Chinese: return "HV#Cni3hao3.";
        default: return "HV#J\xE3\x81\x93\xE3\x82\x93\xE3\x81\xAB\xE3\x81\xA1\xE3\x81\xAF\xE3\x80\x82";  // こんにちは。
    }
}

std::string withDialect(const std::string& text, ScriptDialect d) {
    const std::string header = core::dialectHeader(d);
    if (text.size() >= 4 && text.compare(0, 3, "HV#") == 0) return header + text.substr(4);
    return header + text;
}

bool convertJapanese(const std::string& text, std::string* out, bool* lossy) {
    core::Findings f;
    const ScriptDialect d = dialectOfText(text);
    if (d == ScriptDialect::Japanese) *out = core::hv::japaneseToGlobal(text, &f);
    else if (d == ScriptDialect::Global) *out = core::hv::globalToJapanese(text, &f);
    else return false;
    *lossy = !f.empty();
    return true;
}

// --- the palette of marks -----------------------------------------------------------------------------------------

const std::vector<MarkInfo>& marks(ScriptDialect d) {
    static const std::vector<MarkInfo> japanese = {
        {"pause", ",", false, 0, 0, 0, "Pause", "Inserts a short pause, which also ends a phrase (a comma)."},
        {"stop", ".", false, 0, 0, 0, "Stop", "Inserts a longer pause that ends a sentence (a full stop)."},
        {"question", "?", false, 0, 0, 0, "Question", "Ends a sentence as a question: the last syllable rises (a question mark)."},
        {"long", "\xE3\x83\xBC", false, 0, 0, 0, "Long sound", "Holds the syllable before it for as long again (a long vowel mark). Repeat it to hold longer."},
        {"silence", " ", false, 0, 0, 0, "Silence", "Inserts a short silence (a space)."},
        {"speed", "S", true, 0, 99, 50, "Speed", "Sets how fast the voice speaks from here on, from 0 (slow) to 99 (fast); 50 is normal."},
        {"volume", "V", true, 1, 5, 4, "Volume", "Sets how loud the voice is from here on, from 1 (quiet) to 5 (full); 4 is normal."},
        {"higher", "^", false, 0, 0, 0, "Higher", "Raises the pitch of the next syllable. Repeat it, or add a number from 1 to 99, to raise it more."},
        {"lower", "$", false, 0, 0, 0, "Lower", "Lowers the pitch of the next syllable. Repeat it, or add a number from 1 to 99, to lower it more."},
        {"louder", "<", false, 0, 0, 0, "Louder", "Makes the next syllable louder. Repeat it to make it louder still."},
        {"softer", ">", false, 0, 0, 0, "Softer", "Makes the next syllable softer. Repeat it to make it softer still."},
        {"plain", "&", false, 0, 0, 0, "Plain", "Takes back the pitch and loudness changes made so far in the phrase."},
        {"voice", "K", true, 0, 15, 0, "Voice", "Chooses who speaks, from 0 to 15: 0 a man, 1 a woman, 4 a boy, 5 a girl, 14 a robot, and others."},
        {"even", "L", true, 0, 1, 1, "Even", "With 1 every syllable lasts the same; with 0 each has its natural length (the default)."},
        {"expression", "W", true, 1, 5, 3, "Expression", "How strongly accents and phrase melody are made, from 1 (flat) to 5 (strong); 3 is normal."},
        {"event", "U", true, 0, 9, 0, "Signal", "Sends a numbered signal, from 0 to 9, to the phone's program when the voice reaches it."},
        {"comment", "[]", false, 0, 0, 0, "Comment", "Inserts brackets for a note to yourself; what is inside them is not spoken."},
    };
    static std::vector<MarkInfo> global, chinese;
    if (global.empty()) {
        global = japanese;
        for (MarkInfo& m : global)
            if (std::strcmp(m.id, "long") == 0) m.text = "-";
        chinese = global;
    }
    if (d == ScriptDialect::Global) return global;
    if (d == ScriptDialect::Chinese || d == ScriptDialect::Korean) return chinese;
    return japanese;
}

std::string markText(const MarkInfo& m, int value) {
    if (!m.number) return m.text;
    if (value < m.lo) value = m.lo;
    if (value > m.hi) value = m.hi;
    return std::string(m.text) + std::to_string(value);
}

std::string insertText(const std::string& text, std::uint32_t at, const std::string& what, std::uint32_t* cursor) {
    std::size_t p = at > text.size() ? text.size() : at;
    while (p > 0 && p < text.size() && ((unsigned char)text[p] & 0xC0) == 0x80) p--;
    // nothing goes into the header
    if (p < 4 && text.size() >= 4 && text.compare(0, 3, "HV#") == 0) p = 4;
    std::string out = text.substr(0, p) + what + text.substr(p);
    // a comment's brackets: the cursor between them
    *cursor = (std::uint32_t)(p + (what == "[]" ? 1 : what.size()));
    return out;
}

// --- where the tune starts a script -------------------------------------------------------------------------------

int speechChannel(const core::Song& song) {
    for (std::size_t c = 0; c < song.channels.size(); c++)
        if (song.channels[c].role == core::ChannelRole::Speech) return (int)c;
    return -1;
}

int freeChannelForSpeech(const core::Song& song) {
    for (int c = (int)song.channels.size() - 1; c >= 0; c--) {
        const core::Channel& ch = song.channels[(std::size_t)c];
        if (c == 9 || ch.role != core::ChannelRole::Melody || !ch.name.empty()) continue;
        bool used = false;
        for (const auto& p : song.patterns) {
            const core::Part* part = p ? p->part(c) : nullptr;
            if (part != nullptr && !part->empty()) used = true;
        }
        if (!used) return c;
    }
    return -1;
}

int makeSpeechChannel(core::Song& song) {
    const int c = freeChannelForSpeech(song);
    if (c >= 0) song.channels[(std::size_t)c].role = core::ChannelRole::Speech;
    return c;
}

std::vector<Start> findStarts(const core::Song& song, int channel, int number) {
    std::vector<Start> out;
    if (channel < 0) return out;
    for (std::size_t p = 0; p < song.patterns.size(); p++) {
        const core::Part* part = song.patterns[p] ? song.patterns[p]->part(channel) : nullptr;
        const core::ControlLane* lane = part != nullptr ? part->lane(core::kControlChannelPressure) : nullptr;
        if (lane == nullptr) continue;
        for (const core::ControlPoint& pt : lane->points) {
            if (pt.value != number) continue;
            Start s;
            s.pattern = (int)p;
            s.tick = pt.tick;
            const Tick whole = core::patternLength(song, (int)p);
            for (const core::Clip& c : song.playlist) {
                if (c.pattern != (int)p || c.muted) continue;
                const Tick len = c.length > 0 ? c.length : (whole > c.offset ? whole - c.offset : 0);
                if (pt.tick >= c.offset && pt.tick < c.offset + len) s.songTicks.push_back(c.start + pt.tick - c.offset);
            }
            std::sort(s.songTicks.begin(), s.songTicks.end());
            out.push_back(s);
        }
    }
    std::stable_sort(out.begin(), out.end(), [](const Start& a, const Start& b) {
        const Tick ta = a.songTicks.empty() ? core::kMaxTick : a.songTicks.front();
        const Tick tb = b.songTicks.empty() ? core::kMaxTick : b.songTicks.front();
        return ta != tb ? ta < tb : (a.pattern != b.pattern ? a.pattern < b.pattern : a.tick < b.tick);
    });
    return out;
}

bool playPlace(const core::Song& song, bool songMode, int pattern, Tick position, int* outPattern, Tick* outTick) {
    if (!songMode) {
        if (pattern < 0 || pattern >= (int)song.patterns.size()) return false;
        *outPattern = pattern;
        *outTick = position < 0 ? 0 : position;
        return true;
    }
    // the topmost row wins where clips overlap, as the playlist draws it: the lowest row number
    const core::Clip* best = nullptr;
    for (const core::Clip& c : song.playlist) {
        if (c.muted || c.pattern < 0 || c.pattern >= (int)song.patterns.size()) continue;
        const Tick whole = core::patternLength(song, c.pattern);
        const Tick len = c.length > 0 ? c.length : (whole > c.offset ? whole - c.offset : 0);
        if (position < c.start || position >= c.start + len) continue;
        if (best == nullptr || c.row < best->row) best = &c;
    }
    if (best == nullptr) return false;
    *outPattern = best->pattern;
    *outTick = position - best->start + best->offset;
    return true;
}

void addStart(core::Song& song, int channel, int pattern, Tick tick, int number) {
    core::setControl(core::editPart(song, pattern, channel), core::kControlChannelPressure, tick, number);
}

void removeStart(core::Song& song, int channel, int pattern, Tick tick) {
    core::clearControl(core::editPart(song, pattern, channel), core::kControlChannelPressure, tick, tick + 1);
}

}  // namespace edifon::app::speech
