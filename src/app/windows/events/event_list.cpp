#include "app/windows/events/event_list.h"

#include <algorithm>
#include <cstdio>

#include "core/model/edit.h"

namespace edifon::app::events {

using core::ControlLane;
using core::Note;
using core::Part;
using core::Song;

unsigned kindBit(Kind kind) {
    switch (kind) {
        case Kind::Note: return kShowNotes;
        case Kind::Controller: return kShowControllers;
        case Kind::Voice: return kShowVoices;
        case Kind::Other: return kShowOthers;
    }
    return 0;
}

const char* kindName(Kind kind) {
    switch (kind) {
        case Kind::Note: return "Note";
        case Kind::Controller: return "Controller";
        case Kind::Voice: return "Voice change";
        case Kind::Other: return "Other";
    }
    return "Other";
}

bool EventId::operator<(const EventId& o) const {
    if (tick != o.tick) return tick < o.tick;
    if (kind != o.kind) return kind < o.kind;
    if (sub != o.sub) return sub < o.sub;
    return dup < o.dup;
}

const char* noTranslation(const char* english) {
    return english;
}

// --- gathering -----------------------------------------------------------------------------------------------------

std::vector<Entry> enumerate(const Part& part) {
    std::vector<Entry> out;
    std::size_t total = part.notes.size() + part.voiceChanges.size() + part.raw.size();
    for (const ControlLane& l : part.lanes) total += l.points.size();
    out.reserve(total);
    auto add = [&](Kind kind, Tick tick, int sub, int lane, int index) {
        Entry e;
        e.id.kind = kind;
        e.id.tick = tick;
        e.id.sub = sub;
        e.ref.kind = kind;
        e.ref.lane = lane;
        e.ref.index = index;
        // twins are next to each other in a part, which keeps its events sorted
        if (!out.empty()) {
            const EventId& p = out.back().id;
            if (p.kind == kind && p.tick == tick && p.sub == sub) e.id.dup = p.dup + 1;
        }
        out.push_back(e);
    };
    for (std::size_t i = 0; i < part.notes.size(); i++) add(Kind::Note, part.notes[i].start, part.notes[i].key, -1, (int)i);
    for (std::size_t l = 0; l < part.lanes.size(); l++)
        for (std::size_t i = 0; i < part.lanes[l].points.size(); i++) add(Kind::Controller, part.lanes[l].points[i].tick, part.lanes[l].control, (int)l, (int)i);
    for (std::size_t i = 0; i < part.voiceChanges.size(); i++) add(Kind::Voice, part.voiceChanges[i].tick, 0, -1, (int)i);
    for (std::size_t i = 0; i < part.raw.size(); i++) add(Kind::Other, part.raw[i].tick, 0, -1, (int)i);
    return out;
}

std::vector<Row> buildRows(const Part* part, unsigned kinds) {
    std::vector<Row> rows;
    if (part == nullptr) return rows;
    const std::vector<Entry> all = enumerate(*part);
    rows.reserve(all.size());
    for (const Entry& e : all) {
        if ((kindBit(e.id.kind) & kinds) == 0) continue;
        Row r;
        r.id = e.id;
        r.kind = e.id.kind;
        r.tick = e.id.tick;
        r.ref = e.ref;
        switch (e.id.kind) {
            case Kind::Note: {
                const Note& n = part->notes[(std::size_t)e.ref.index];
                r.key = n.key;
                r.velocity = n.velocity;
                r.length = n.length;
                break;
            }
            case Kind::Controller: {
                const ControlLane& l = part->lanes[(std::size_t)e.ref.lane];
                r.control = l.control;
                r.value = l.points[(std::size_t)e.ref.index].value;
                break;
            }
            case Kind::Voice: r.voice = part->voiceChanges[(std::size_t)e.ref.index].voice; break;
            case Kind::Other: {
                const std::vector<std::uint8_t>& b = part->raw[(std::size_t)e.ref.index].bytes;
                r.rawSize = (int)b.size();
                static const char* hex = "0123456789ABCDEF";
                for (std::size_t i = 0; i < b.size() && i < 8; i++) {
                    if (i != 0) r.rawHead += ' ';
                    r.rawHead += hex[b[i] >> 4];
                    r.rawHead += hex[b[i] & 15];
                }
                if (b.size() > 8) r.rawHead += " ...";
                break;
            }
        }
        rows.push_back(std::move(r));
    }
    std::stable_sort(rows.begin(), rows.end(), [](const Row& a, const Row& b) { return a.id < b.id; });
    return rows;
}

// --- saying things -------------------------------------------------------------------------------------------------

namespace {

Tick gcd(Tick a, Tick b) {
    while (b != 0) {
        const Tick t = a % b;
        a = b;
        b = t;
    }
    return a;
}

// Lower case for ASCII and for the Cyrillic letters, so that a search in Russian ignores capitals. Other bytes pass.
std::string lower(const std::string& s) {
    std::string r;
    r.reserve(s.size());
    for (std::size_t i = 0; i < s.size(); i++) {
        const unsigned char c = (unsigned char)s[i];
        if (c >= 'A' && c <= 'Z') {
            r += (char)(c - 'A' + 'a');
        } else if ((c == 0xD0 || c == 0xD1) && i + 1 < s.size() && ((unsigned char)s[i + 1] & 0xC0) == 0x80) {
            unsigned cp = ((c & 0x1Fu) << 6) | ((unsigned char)s[i + 1] & 0x3Fu);
            if (cp >= 0x410 && cp <= 0x42F) cp += 0x20;
            else if (cp >= 0x400 && cp <= 0x40F) cp += 0x50;
            r += (char)(0xC0 | (cp >> 6));
            r += (char)(0x80 | (cp & 0x3F));
            i++;
        } else {
            r += (char)c;
        }
    }
    return r;
}

std::string trimmed(const std::string& s) {
    std::size_t a = 0, b = s.size();
    while (a < b && (s[a] == ' ' || s[a] == '\t')) a++;
    while (b > a && (s[b - 1] == ' ' || s[b - 1] == '\t')) b--;
    return s.substr(a, b - a);
}

std::string format(const char* fmt, long long a) {
    char buf[96];
    std::snprintf(buf, sizeof buf, fmt, a);
    return buf;
}

}  // namespace

std::string formatBarBeatTick(const core::TimeMap& time, Tick tick) {
    const core::TimeMap::BarBeat b = time.barBeatAt(tick);
    char buf[48];
    std::snprintf(buf, sizeof buf, "%d.%d.%03d", b.bar, b.beat, (int)b.tick);
    return buf;
}

std::string formatClock(const core::TimeMap& time, Tick tick) {
    const long long ms = (long long)(time.ticksToMicros(tick) / 1000);
    char buf[48];
    std::snprintf(buf, sizeof buf, "%lld:%02d.%03d", ms / 60000, (int)((ms / 1000) % 60), (int)(ms % 1000));
    return buf;
}

std::string noteName(int key) {
    static const char* names[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
    if (key < 0) key = 0;
    char buf[16];
    std::snprintf(buf, sizeof buf, "%s%d", names[key % 12], key / 12);
    return buf;
}

std::string noteLabel(int key) {
    char buf[32];
    std::snprintf(buf, sizeof buf, "%s (%d)", noteName(key).c_str(), key);
    return buf;
}

std::string formatLength(const core::TimeMap& time, Tick at, Tick length, Translate tr) {
    Tick perBeat = time.ticksPerBeatAt(at);
    if (perBeat <= 0) perBeat = core::kTicksPerQuarter;
    const Tick whole = length / perBeat, rem = length % perBeat;
    std::string fraction;
    if (rem == 0) fraction = format("%lld", whole);
    else {
        const Tick g = gcd(rem, perBeat);
        char buf[64];
        if (perBeat / g > 16) std::snprintf(buf, sizeof buf, "%.3f", (double)length / (double)perBeat);  // 11/24 reads worse than 0.458
        else if (whole > 0) std::snprintf(buf, sizeof buf, "%lld %lld/%lld", (long long)whole, (long long)(rem / g), (long long)(perBeat / g));
        else std::snprintf(buf, sizeof buf, "%lld/%lld", (long long)(rem / g), (long long)(perBeat / g));
        fraction = buf;
    }
    const bool one = length < perBeat || (whole == 1 && rem == 0);
    return format("%lld", length) + "  (" + fraction + " " + tr(one ? "beat" : "beats") + ")";
}

std::string whatText(const Row& row, Translate tr) {
    switch (row.kind) {
        case Kind::Note: return noteLabel(row.key);
        case Kind::Controller: return tr(core::controlName(row.control));
        case Kind::Voice: {
            if (row.voice.source == core::VoiceRef::Source::Song) return format(tr("Voice %d of the song"), row.voice.voice + 1);
            return tr("Voice of the chip");
        }
        case Kind::Other: return tr("Raw bytes");
    }
    return std::string();
}

std::string valueText(const Row& row, Translate tr) {
    char buf[128];
    switch (row.kind) {
        case Kind::Note: return format("%lld", row.velocity);
        case Kind::Controller: return format("%lld", row.value);
        case Kind::Voice:
            if (row.voice.source == core::VoiceRef::Source::Song) return std::string();
            std::snprintf(buf, sizeof buf, tr("bank %d/%d, program %d"), row.voice.bankMsb, row.voice.bankLsb, row.voice.program);
            return buf;
        case Kind::Other: {
            std::snprintf(buf, sizeof buf, tr("%d bytes"), row.rawSize);
            return std::string(buf) + ": " + row.rawHead;
        }
    }
    return std::string();
}

bool rowMatches(const Row& row, const std::string& query, const std::string& shownKind, const std::string& shownWhat) {
    const std::string q = lower(trimmed(query));
    if (q.empty()) return true;
    std::string hay = lower(kindName(row.kind)) + "|" + lower(shownKind) + "|" + lower(whatText(row)) + "|" + lower(shownWhat);
    if (row.kind == Kind::Note) hay += "|" + lower(noteName(row.key));
    return hay.find(q) != std::string::npos;
}

// --- reading what the user typed -----------------------------------------------------------------------------------

bool parseInteger(const std::string& text, long long* value) {
    const std::string s = trimmed(text);
    std::size_t i = 0;
    bool neg = false;
    if (i < s.size() && (s[i] == '+' || s[i] == '-')) neg = s[i++] == '-';
    if (i >= s.size()) return false;
    long long v = 0;
    for (; i < s.size(); i++) {
        if (s[i] < '0' || s[i] > '9') return false;
        v = v * 10 + (s[i] - '0');
        if (v > 1000000000000LL) return false;
    }
    *value = neg ? -v : v;
    return true;
}

namespace {

// Splits on the separators into whole numbers; false for an empty or non-numeric piece.
bool splitNumbers(const std::string& text, const char* separators, std::vector<long long>* out) {
    out->clear();
    std::string piece;
    const std::string s = trimmed(text);
    auto flush = [&]() -> bool {
        long long v = 0;
        if (!parseInteger(piece, &v) || v < 0) return false;
        out->push_back(v);
        piece.clear();
        return true;
    };
    for (char c : s) {
        bool sep = false;
        for (const char* p = separators; *p != 0; p++)
            if (*p == c) sep = true;
        if (sep) {
            if (!flush()) return false;
        } else {
            piece += c;
        }
    }
    return flush();
}

}  // namespace

bool parseTime(const core::TimeMap& time, const std::string& text, Tick* tick) {
    const std::string s = trimmed(text);
    if (s.empty()) return false;
    Tick result = 0;
    if (s.find_first_of(".:") == std::string::npos) {
        long long v = 0;
        if (!parseInteger(s, &v) || v < 0) return false;
        result = v;
    } else {
        std::vector<long long> p;
        if (!splitNumbers(s, ".:", &p) || p.size() < 2 || p.size() > 3) return false;
        if (p[0] < 1 || p[1] < 1 || p[0] > 100000 || p[1] > 1000 || (p.size() == 3 && p[2] > kMaxTick)) return false;
        const Tick barStart = time.tickOfBar((int)p[0]);
        Tick perBeat = time.ticksPerBeatAt(barStart);
        if (perBeat <= 0) perBeat = core::kTicksPerQuarter;
        result = barStart + (p[1] - 1) * perBeat + (p.size() == 3 ? p[2] : 0);
    }
    if (result > kMaxTick) return false;
    *tick = result;
    return true;
}

bool parseNoteKey(const std::string& text, int* key) {
    const std::string s = trimmed(text);
    if (s.empty()) return false;
    if ((s[0] >= '0' && s[0] <= '9') || s[0] == '-' || s[0] == '+') {
        long long v = 0;
        if (!parseInteger(s, &v)) return false;
        *key = v > 100000 ? 100000 : (v < -100000 ? -100000 : (int)v);
        return true;
    }
    int letter = s[0];
    if (letter >= 'a' && letter <= 'g') letter = letter - 'a' + 'A';
    static const int semitone[7] = {9, 11, 0, 2, 4, 5, 7};  // A B C D E F G
    if (letter < 'A' || letter > 'G') return false;
    int n = semitone[letter - 'A'];
    std::size_t i = 1;
    if (i < s.size() && s[i] == '#') { n++; i++; }
    else if (i < s.size() && s[i] == 'b') { n--; i++; }
    const std::string octave = s.substr(i);
    long long o = 0;
    if (octave.empty() || !parseInteger(octave, &o) || o < -20 || o > 20) return false;
    *key = (int)(o * 12 + n);
    return true;
}

bool parseLength(const core::TimeMap& time, Tick at, const std::string& text, Tick* length) {
    const std::string s = trimmed(text);
    const std::size_t slash = s.find('/');
    Tick result = 0;
    if (slash == std::string::npos) {
        long long v = 0;
        if (!parseInteger(s, &v) || v < 0) return false;
        result = v;
    } else {
        long long n = 0, d = 0;
        if (!parseInteger(s.substr(0, slash), &n) || !parseInteger(s.substr(slash + 1), &d) || n < 0 || d < 1 || d > 100000) return false;
        Tick perBeat = time.ticksPerBeatAt(at);
        if (perBeat <= 0) perBeat = core::kTicksPerQuarter;
        if (n > kMaxTick) return false;
        result = (n * perBeat + d / 2) / d;
    }
    if (result > kMaxTick) return false;
    *length = result < 1 ? 1 : result;
    return true;
}

bool parseVoice(const std::string& text, int* bankMsb, int* bankLsb, int* program) {
    std::vector<long long> p;
    if (!splitNumbers(text, " ./:,", &p)) {
        // blanks between numbers make empty pieces; try again with runs of blanks collapsed
        std::string collapsed;
        bool lastSep = true;
        for (char c : trimmed(text)) {
            const bool sep = c == ' ' || c == '.' || c == '/' || c == ':' || c == ',';
            if (sep && lastSep) continue;
            collapsed += c;
            lastSep = sep;
        }
        if (!splitNumbers(collapsed, " ./:,", &p)) return false;
    }
    auto clamp = [](long long v) { return v > 127 ? 127 : (int)v; };
    if (p.size() == 1) {
        *bankMsb = *bankLsb = -1;
        *program = clamp(p[0]);
        return true;
    }
    if (p.size() == 3) {
        *bankMsb = clamp(p[0]);
        *bankLsb = clamp(p[1]);
        *program = clamp(p[2]);
        return true;
    }
    return false;
}

// --- changing a part -----------------------------------------------------------------------------------------------

void fieldRange(Field field, core::ControlId control, int* lo, int* hi) {
    int l = 0, h = 127;
    switch (field) {
        case Field::Time: h = (int)kMaxTick; break;
        case Field::Key: break;
        case Field::Velocity: l = 1; break;
        case Field::Length: l = 1; h = (int)kMaxTick; break;
        case Field::Value: core::controlRange(control, &l, &h); break;
        case Field::Voice: break;
    }
    if (lo != nullptr) *lo = l;
    if (hi != nullptr) *hi = h;
}

namespace {

int clampInt(long long v, int lo, int hi, bool* clamped) {
    if (v < lo) { *clamped = true; return lo; }
    if (v > hi) { *clamped = true; return hi; }
    return (int)v;
}

bool contains(const std::vector<EventId>& sorted, const EventId& id) {
    return std::binary_search(sorted.begin(), sorted.end(), id);
}

}  // namespace

ChangeResult applyChange(Part& part, const std::vector<EventId>& targets, const EventId& primary, const Change& change) {
    ChangeResult result;
    std::vector<EventId> sorted = targets;
    std::sort(sorted.begin(), sorted.end());
    const std::vector<Entry> all = enumerate(part);

    long long delta = 0;
    if (change.field == Field::Time) {
        delta = change.tick - primary.tick;
        Tick lowest = kMaxTick;
        for (const Entry& e : all)
            if (contains(sorted, e.id)) lowest = std::min(lowest, e.id.tick);
        if (lowest + delta < 0) { delta = -lowest; result.clamped = true; }
    } else if (change.field == Field::Key) {
        delta = change.key - primary.sub;
    }

    // which controller points moved, to let them replace the ones they land on
    std::vector<std::vector<char>> moved(part.lanes.size());
    for (std::size_t l = 0; l < part.lanes.size(); l++) moved[l].assign(part.lanes[l].points.size(), 0);
    std::vector<Tick> movedTicks;

    struct Done { Kind kind; Tick tick; int sub; };
    std::vector<Done> done;
    for (const Entry& e : all) {
        if (!contains(sorted, e.id)) continue;
        const Ref& r = e.ref;
        switch (change.field) {
            case Field::Time: {
                const Tick t = std::min<Tick>(e.id.tick + delta, kMaxTick);
                if (t != e.id.tick + delta) result.clamped = true;
                if (r.kind == Kind::Note) part.notes[(std::size_t)r.index].start = t;
                else if (r.kind == Kind::Controller) {
                    part.lanes[(std::size_t)r.lane].points[(std::size_t)r.index].tick = t;
                    moved[(std::size_t)r.lane][(std::size_t)r.index] = 1;
                    movedTicks.push_back(t);
                } else if (r.kind == Kind::Voice) part.voiceChanges[(std::size_t)r.index].tick = t;
                else part.raw[(std::size_t)r.index].tick = t;
                done.push_back(Done{r.kind, t, e.id.sub});
                break;
            }
            case Field::Key:
                if (r.kind != Kind::Note) break;
                {
                    Note& n = part.notes[(std::size_t)r.index];
                    n.key = (std::uint8_t)clampInt((long long)n.key + delta, 0, 127, &result.clamped);
                    done.push_back(Done{Kind::Note, n.start, n.key});
                }
                break;
            case Field::Velocity:
                if (r.kind != Kind::Note) break;
                part.notes[(std::size_t)r.index].velocity = (std::uint8_t)clampInt(change.number, 1, 127, &result.clamped);
                done.push_back(Done{Kind::Note, e.id.tick, e.id.sub});
                break;
            case Field::Length: {
                if (r.kind != Kind::Note) break;
                Tick len = change.length;
                if (len < 1) { len = 1; result.clamped = true; }
                if (len > kMaxTick) { len = kMaxTick; result.clamped = true; }
                part.notes[(std::size_t)r.index].length = len;
                done.push_back(Done{Kind::Note, e.id.tick, e.id.sub});
                break;
            }
            case Field::Value: {
                if (r.kind != Kind::Controller) break;
                ControlLane& l = part.lanes[(std::size_t)r.lane];
                int lo = 0, hi = 127;
                core::controlRange(l.control, &lo, &hi);
                l.points[(std::size_t)r.index].value = clampInt(change.number, lo, hi, &result.clamped);
                done.push_back(Done{Kind::Controller, e.id.tick, e.id.sub});
                break;
            }
            case Field::Voice: {
                if (r.kind != Kind::Voice) break;
                core::VoiceRef& v = part.voiceChanges[(std::size_t)r.index].voice;
                if (v.source != core::VoiceRef::Source::Preset) break;  // a voice of the song is chosen elsewhere
                if (change.bankMsb >= 0) v.bankMsb = (std::uint8_t)clampInt(change.bankMsb, 0, 127, &result.clamped);
                if (change.bankLsb >= 0) v.bankLsb = (std::uint8_t)clampInt(change.bankLsb, 0, 127, &result.clamped);
                if (change.program >= 0) v.program = (std::uint8_t)clampInt(change.program, 0, 127, &result.clamped);
                done.push_back(Done{Kind::Voice, e.id.tick, 0});
                break;
            }
        }
    }

    if (change.field == Field::Time && !movedTicks.empty()) {
        std::sort(movedTicks.begin(), movedTicks.end());
        for (std::size_t l = 0; l < part.lanes.size(); l++) {
            std::vector<core::ControlPoint> keep;
            keep.reserve(part.lanes[l].points.size());
            for (std::size_t i = 0; i < part.lanes[l].points.size(); i++) {
                const core::ControlPoint& p = part.lanes[l].points[i];
                if (!moved[l][i] && std::binary_search(movedTicks.begin(), movedTicks.end(), p.tick)) {
                    // only drop it when a moved point of this lane really sits on it
                    bool covered = false;
                    for (std::size_t k = 0; k < part.lanes[l].points.size(); k++)
                        if (moved[l][k] && part.lanes[l].points[k].tick == p.tick) { covered = true; break; }
                    if (covered) continue;
                }
                keep.push_back(p);
            }
            // keep the moved point of two that landed together: the later one in the list
            part.lanes[l].points.swap(keep);
        }
    }
    core::normalize(part);

    result.changed = (int)done.size();
    for (const Done& d : done) {
        EventId id;
        id.kind = d.kind;
        id.tick = d.tick;
        id.sub = d.sub;
        result.ids.push_back(id);
    }
    return result;
}

int deleteEvents(Part& part, const std::vector<EventId>& ids) {
    std::vector<EventId> sorted = ids;
    std::sort(sorted.begin(), sorted.end());
    const std::vector<Entry> all = enumerate(part);
    std::vector<char> dropNote(part.notes.size(), 0), dropVoice(part.voiceChanges.size(), 0), dropRaw(part.raw.size(), 0);
    std::vector<std::vector<char>> dropPoint(part.lanes.size());
    for (std::size_t l = 0; l < part.lanes.size(); l++) dropPoint[l].assign(part.lanes[l].points.size(), 0);
    int count = 0;
    for (const Entry& e : all) {
        if (!contains(sorted, e.id)) continue;
        count++;
        switch (e.ref.kind) {
            case Kind::Note: dropNote[(std::size_t)e.ref.index] = 1; break;
            case Kind::Controller: dropPoint[(std::size_t)e.ref.lane][(std::size_t)e.ref.index] = 1; break;
            case Kind::Voice: dropVoice[(std::size_t)e.ref.index] = 1; break;
            case Kind::Other: dropRaw[(std::size_t)e.ref.index] = 1; break;
        }
    }
    auto compact = [](auto& v, const std::vector<char>& drop) {
        std::size_t w = 0;
        for (std::size_t r = 0; r < v.size(); r++)
            if (!drop[r]) { if (w != r) v[w] = std::move(v[r]); w++; }
        v.resize(w);
    };
    compact(part.notes, dropNote);
    compact(part.voiceChanges, dropVoice);
    compact(part.raw, dropRaw);
    for (std::size_t l = 0; l < part.lanes.size(); l++) compact(part.lanes[l].points, dropPoint[l]);
    core::normalize(part);  // also removes lanes that became empty
    return count;
}

EventId insertNote(Part& part, Tick tick, int key, int velocity, Tick length) {
    Note n;
    n.start = std::max<Tick>(0, std::min(tick, kMaxTick));
    n.key = (std::uint8_t)std::max(0, std::min(127, key));
    n.velocity = (std::uint8_t)std::max(1, std::min(127, velocity));
    n.length = std::max<Tick>(1, std::min(length, kMaxTick));
    core::addNote(part, n);
    EventId id;
    id.kind = Kind::Note;
    id.tick = n.start;
    id.sub = n.key;
    return id;
}

EventId insertController(Part& part, core::ControlId control, Tick tick, int value) {
    int lo = 0, hi = 127;
    core::controlRange(control, &lo, &hi);
    tick = std::max<Tick>(0, std::min(tick, kMaxTick));
    core::setControl(part, control, tick, std::max(lo, std::min(hi, value)));
    EventId id;
    id.kind = Kind::Controller;
    id.tick = tick;
    id.sub = control;
    return id;
}

EventId insertVoiceChange(Part& part, Tick tick, const core::VoiceRef& voice) {
    core::VoiceChange v;
    v.tick = std::max<Tick>(0, std::min(tick, kMaxTick));
    v.voice = voice;
    part.voiceChanges.push_back(v);
    core::normalize(part);
    EventId id;
    id.kind = Kind::Voice;
    id.tick = v.tick;
    return id;
}

std::vector<ClipItem> copyEvents(const Part& part, const std::vector<EventId>& ids) {
    std::vector<EventId> sorted = ids;
    std::sort(sorted.begin(), sorted.end());
    std::vector<ClipItem> items;
    Tick first = kMaxTick;
    for (const Entry& e : enumerate(part)) {
        if (!contains(sorted, e.id)) continue;
        ClipItem c;
        c.kind = e.id.kind;
        c.offset = e.id.tick;
        switch (e.ref.kind) {
            case Kind::Note: c.note = part.notes[(std::size_t)e.ref.index]; break;
            case Kind::Controller:
                c.control = part.lanes[(std::size_t)e.ref.lane].control;
                c.value = part.lanes[(std::size_t)e.ref.lane].points[(std::size_t)e.ref.index].value;
                break;
            case Kind::Voice: c.voice = part.voiceChanges[(std::size_t)e.ref.index].voice; break;
            case Kind::Other: c.raw = part.raw[(std::size_t)e.ref.index].bytes; break;
        }
        first = std::min(first, c.offset);
        items.push_back(std::move(c));
    }
    for (ClipItem& c : items) c.offset -= first;
    return items;
}

std::vector<EventId> pasteEvents(Part& part, const std::vector<ClipItem>& items, Tick at) {
    std::vector<EventId> ids;
    at = std::max<Tick>(0, at);
    for (const ClipItem& c : items) {
        const Tick t = at + c.offset;
        if (t > kMaxTick) continue;
        switch (c.kind) {
            case Kind::Note: ids.push_back(insertNote(part, t, c.note.key, c.note.velocity, c.note.length)); break;
            case Kind::Controller: ids.push_back(insertController(part, c.control, t, c.value)); break;
            case Kind::Voice: ids.push_back(insertVoiceChange(part, t, c.voice)); break;
            case Kind::Other: {
                core::RawEvent r;
                r.tick = t;
                r.bytes = c.raw;
                part.raw.push_back(r);
                core::normalize(part);
                EventId id;
                id.kind = Kind::Other;
                id.tick = t;
                ids.push_back(id);
                break;
            }
        }
    }
    return ids;
}

// --- time of the play position -------------------------------------------------------------------------------------

Tick patternTickAt(const Song& song, bool songMode, int pattern, Tick position) {
    if (!songMode) return position;
    for (const core::Clip& c : song.playlist) {
        if (c.pattern != pattern || c.muted) continue;
        const Tick whole = core::patternLength(song, pattern);
        const Tick len = c.length > 0 ? c.length : (whole > c.offset ? whole - c.offset : 0);
        if (position >= c.start && position < c.start + len) return position - c.start + c.offset;
    }
    return -1;
}

Tick positionOfPatternTick(const Song& song, bool songMode, int pattern, Tick patternTick) {
    if (!songMode) return patternTick;
    for (const core::Clip& c : song.playlist)
        if (c.pattern == pattern && !c.muted) return std::max<Tick>(0, c.start + patternTick - c.offset);
    return -1;
}

bool soundingAt(const Row& row, Tick patternTick) {
    return row.kind == Kind::Note && patternTick >= row.tick && patternTick < row.tick + row.length;
}

}  // namespace edifon::app::events
