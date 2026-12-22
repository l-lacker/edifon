// iMelody and RTTTL: one voice, written as text.
//
// iMelody: the rules are those of Android's own reader of the format (platform/external/sonivox, eas_imelody.c): the
// octaves, the lengths and their marks, the rests of the styles, the volumes, the repeats.
// RTTTL: Nokia's "Ringing Tones Text Transfer Language": name, settings (d duration, o octave, b beats a minute; 4, 6 and 63
// where they are missing), notes. A in octave 4 is 440 Hz.
#include <algorithm>
#include <cctype>

#include "core/convert/text.h"
#include "core/foreign/foreign.h"

namespace edifon::core::foreign {

namespace {

const int kPpq = 480;
const std::uint64_t kMaxTick = (std::uint64_t)kPpq * 4 * 2000;
const std::size_t kMaxNotes = 100000;
const int kSquareLead = 80;  // what a phone's buzzer is nearest to, and what Android plays the format with

struct Melody {
    int bpm = 120;
    std::vector<smf::Event> events;
    std::uint64_t at = 0;
    std::size_t notes = 0;
    bool full() const { return at > kMaxTick || notes > kMaxNotes; }
    void note(int key, int velocity, std::uint64_t length, std::uint64_t sounds) {
        if (key >= 0 && key <= 127 && velocity > 0 && length > 0) {
            events.push_back(smf::noteOn(at, 0, key, velocity));
            events.push_back(smf::noteOff(at + std::max<std::uint64_t>(1, sounds), 0, key));
            notes++;
        }
        at += length;
    }
    void write(Tune* out) const {
        smf::File& m = out->midi;
        m.format = 1;
        m.division = smf::Division::perQuarter(kPpq);
        m.tracks.assign(2, smf::Track());
        m.tracks[0].events.push_back(smf::tempo(0, (std::uint32_t)(60000000.0 / bpm + 0.5)));
        m.tracks[0].events.push_back(smf::endOfTrack(at));
        m.tracks[1].events.push_back(smf::programChange(0, 0, kSquareLead));
        m.tracks[1].events.insert(m.tracks[1].events.end(), events.begin(), events.end());
        std::stable_sort(m.tracks[1].events.begin(), m.tracks[1].events.end(), [](const smf::Event& a, const smf::Event& b) { return a.tick < b.tick; });
    }
};

int lower(int c) { return c >= 'A' && c <= 'Z' ? c + 32 : c; }

bool prefix(const std::string& line, const char* word, std::string* rest) {
    std::size_t i = 0;
    for (; word[i] != 0; i++)
        if (i >= line.size() || lower((unsigned char)line[i]) != lower((unsigned char)word[i])) return false;
    *rest = line.substr(i);
    return true;
}

int number(const std::string& s, std::size_t* i, int most) {
    long v = 0;
    while (*i < s.size() && s[*i] >= '0' && s[*i] <= '9') v = std::min<long>(most, v * 10 + (s[(*i)++] - '0'));
    return (int)v;
}

std::string utf8(const std::string& s) { return midiTextToUtf8(std::vector<std::uint8_t>(s.begin(), s.end())); }

}  // namespace

bool readIMelody(ByteSpan d, Tune* out, Findings* findings) {
    Melody m;
    std::string notes;
    int style = 0, volume = 7;
    bool melody = false, ended = false;
    std::string line;
    for (std::size_t i = 0; i <= d.size && i < 1048576 && !ended; i++) {
        if (i < d.size && d[i] != '\n') {
            if (d[i] != '\r' && d[i] != 0) line += (char)d[i];
            continue;
        }
        std::string rest;
        std::size_t at = 0;
        if (prefix(line, "END:IMELODY", &rest)) {
            ended = true;
        } else if (melody) {
            notes += line;  // a long melody goes on over several lines
        } else if (prefix(line, "MELODY:", &rest)) {
            melody = true;
            notes = rest;
        } else if (prefix(line, "NAME:", &rest)) {
            out->title = utf8(rest);
        } else if (prefix(line, "COMPOSER:", &rest)) {
            out->composer = utf8(rest);
        } else if (prefix(line, "BEAT:", &rest)) {
            const int v = number(rest, &at, 9999);
            if (v >= 25 && v <= 900) m.bpm = v;
        } else if (prefix(line, "STYLE:", &rest)) {
            if (!rest.empty() && lower((unsigned char)rest[0]) == 's') at = 1;
            if (at < rest.size() && rest[at] >= '0' && rest[at] <= '2') style = rest[at] - '0';
        } else if (prefix(line, "VOLUME:", &rest)) {
            if (!rest.empty() && lower((unsigned char)rest[0]) == 'v') at = 1;
            const int v = number(rest, &at, 99);
            if (v >= 1 && v <= 15) volume = v;
        }
        line.clear();
    }
    if (!melody) return false;

    int octave = 60, accidental = 0;
    // a section in brackets, played once and then as many times as "@" says; "@0" is without end
    bool open = false;
    std::size_t repeatAt = 0;
    std::uint64_t sectionStart = 0;
    int left = -1;
    for (std::size_t i = 0; i < notes.size() && !m.full();) {
        const int c = lower((unsigned char)notes[i++]);
        std::string word;
        if (c == '#') accidental = 1;
        else if (c == '&') accidental = -1;
        else if (c == '*') {
            if (i < notes.size() && notes[i] >= '0' && notes[i] <= '9') octave = (std::min(notes[i] - '0', 8) + 1) * 12;
            i++;
        } else if (c == 'v') {
            if (i < notes.size() && lower((unsigned char)notes[i]) == 'i') {  // vibeon, vibeoff
                while (i < notes.size() && lower((unsigned char)notes[i]) != 'n' && lower((unsigned char)notes[i]) != 'f') i++;
                if (i < notes.size()) i += lower((unsigned char)notes[i]) == 'f' ? 2 : 1;
            } else if (i < notes.size() && notes[i] == '+') {
                volume = std::min(15, volume + 1);
                i++;
            } else if (i < notes.size() && notes[i] == '-') {
                volume = std::max(0, volume - 1);
                i++;
            } else {
                const std::size_t before = i;
                const int v = number(notes, &i, 99);
                if (i > before && v <= 15) volume = v;
            }
        } else if (c == 'l' || (c == 'b' && i < notes.size() && lower((unsigned char)notes[i]) == 'a')) {
            // ledon, ledoff, backon, backoff: the phone's lights
            while (i < notes.size() && lower((unsigned char)notes[i]) != 'o') i++;
            if (i + 1 < notes.size()) i += lower((unsigned char)notes[i + 1]) == 'f' ? 3 : 2;
        } else if (c == '(') {
            if (!open) {
                open = true;
                repeatAt = i;
                sectionStart = m.at;
                left = -1;
            }
        } else if (c == '@') {
            const int n = number(notes, &i, 9999);
            if (!open) continue;
            if (n == 0) {
                // the tune ends with its first pass through what repeats without end
                out->loopStart = sectionStart;
                left = 0;
                open = false;
                while (i < notes.size() && notes[i] != ')') i++;
                out->loopEnd = m.at;
                findings->note("foreign.loop", "the tune repeats without end; it is written once, with its loop marked");
                break;
            }
            if (left < 0) left = n;
        } else if (c == ')') {
            if (open && left > 0 && m.at > sectionStart) {
                left--;
                i = repeatAt;
                sectionStart = m.at;
                // the count was read; 0 lets the section end at the next bracket
            } else {
                open = false;
            }
        } else if ((c >= 'a' && c <= 'g') || c == 'r') {
            if (i >= notes.size() || notes[i] < '0' || notes[i] > '5') continue;
            const int code = notes[i++] - '0';
            std::uint64_t length = (std::uint64_t)(4 * kPpq) >> code;
            if (i < notes.size()) {
                if (notes[i] == '.') length = length * 3 / 2, i++;
                else if (notes[i] == ':') length = length * 7 / 4, i++;
                else if (notes[i] == ';') length = length * 2 / 3, i++;
            }
            if (c == 'r') {
                m.at += length;
                continue;
            }
            static const int semitone[7] = {9, 11, 0, 2, 4, 5, 7};
            const std::uint64_t rest = style == 0 ? length / 16 : (style == 2 ? length / 2 : 0);
            m.note(octave + semitone[c - 'a'] + accidental, volume == 0 ? 0 : volume * 4 + 67, length, length - rest);
            accidental = 0;
        }
    }
    if (m.full()) findings->warn("foreign.too_long", "the tune does not end; it was cut");
    m.write(out);
    return true;
}

bool readRtttl(ByteSpan d, Tune* out, Findings* findings) {
    std::string s;
    for (std::size_t i = 0; i < d.size && i < 65536; i++)
        if (d[i] != '\r' && d[i] != '\n' && d[i] != 0) s += (char)d[i];
    if (s.compare(0, 3, "\xEF\xBB\xBF") == 0) s.erase(0, 3);
    const std::size_t a = s.find(':'), b = a == std::string::npos ? a : s.find(':', a + 1);
    if (b == std::string::npos) return false;
    const std::string name = s.substr(0, a);
    const std::size_t from = name.find_first_not_of(" \t");
    out->title = from == std::string::npos ? std::string() : utf8(name.substr(from));
    int duration = 4, octave = 6;
    Melody m;
    m.bpm = 63;
    for (std::size_t i = a + 1; i < b; i++) {
        if (i + 1 >= b || s[i + 1] != '=') continue;
        std::size_t at = i + 2;
        const int v = number(s, &at, 9999);
        switch (lower((unsigned char)s[i])) {
            case 'd': if (v == 1 || v == 2 || v == 4 || v == 8 || v == 16 || v == 32) duration = v; break;
            case 'o': if (v >= 1 && v <= 8) octave = v; break;
            case 'b': if (v >= 5 && v <= 900) m.bpm = v; break;
            default: break;
        }
        i = at - 1;
    }
    bool bad = false;
    for (std::size_t i = b + 1; i < s.size() && !m.full();) {
        if (s[i] == ',' || s[i] == ' ' || s[i] == '\t') {
            i++;
            continue;
        }
        const std::size_t begin = i;
        int length = number(s, &i, 999);
        if (length != 1 && length != 2 && length != 4 && length != 8 && length != 16 && length != 32) length = duration;
        const int c = i < s.size() ? lower((unsigned char)s[i]) : 0;
        static const int semitone[8] = {9, 11, 0, 2, 4, 5, 7, 11};  // a to g, and h, the German b
        if (c != 'p' && (c < 'a' || c > 'h')) {
            bad = true;
            i = std::max(begin + 1, s.find(',', begin) == std::string::npos ? s.size() : s.find(',', begin));
            continue;
        }
        i++;
        int sharp = 0, at = octave;
        bool dotted = false;
        while (i < s.size() && s[i] != ',') {
            if (s[i] == '#' || s[i] == '_') sharp = 1;
            else if (s[i] == '.') dotted = true;
            else if (s[i] >= '1' && s[i] <= '8') at = s[i] - '0';
            else if (s[i] != ' ') bad = true;
            i++;
        }
        std::uint64_t ticks = (std::uint64_t)(4 * kPpq / length);
        if (dotted) ticks = ticks * 3 / 2;
        if (c == 'p') m.at += ticks;
        else m.note((at + 1) * 12 + semitone[c - 'a'] + sharp, 100, ticks, ticks);
    }
    if (bad) findings->warn("foreign.damaged", "some notes of the melody could not be understood");
    m.write(out);
    return true;
}

}  // namespace edifon::core::foreign
