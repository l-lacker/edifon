#include "app/windows/markers/marker_model.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <vector>

namespace edifon::app::markers {

Tick stopTick(const core::Markers& m, Tick songLength) { return m.stop >= 0 ? m.stop : songLength; }

bool hasLoop(const core::Markers& m) { return m.loopStart >= 0 && m.loopEnd > m.loopStart; }

Tick tickOf(const core::Markers& m, Marker which, Tick songLength) {
    switch (which) {
        case Marker::Start: return m.start;
        case Marker::Stop: return stopTick(m, songLength);
        case Marker::LoopStart: return hasLoop(m) ? m.loopStart : -1;
        case Marker::LoopEnd: return hasLoop(m) ? m.loopEnd : -1;
        case Marker::None: break;
    }
    return -1;
}

void setStart(core::Markers& m, Tick tick, Tick songLength) {
    const Tick stop = stopTick(m, songLength);
    if (tick > stop - 1) tick = stop - 1;
    if (tick < 0) tick = 0;
    m.start = tick;
}

void setStop(core::Markers& m, Tick tick, Tick songLength) {
    if (tick < m.start + 1) tick = m.start + 1;
    m.stop = tick >= songLength ? -1 : tick;
}

void setLoop(core::Markers& m, Tick a, Tick b, Tick songLength) {
    if (a > b) std::swap(a, b);
    a = std::max<Tick>(0, a);
    b = std::min(songLength, b);
    if (a >= b) {
        clearLoop(m);
        return;
    }
    m.loopStart = a;
    m.loopEnd = b;
}

void clearLoop(core::Markers& m) { m.loopStart = m.loopEnd = -1; }

void setMarker(core::Markers& m, Marker which, Tick tick, Tick songLength) {
    const bool loop = hasLoop(m);
    if (which == Marker::Start) setStart(m, tick, songLength);
    else if (which == Marker::Stop) setStop(m, tick, songLength);
    else if (which == Marker::LoopStart) {
        const Tick end = loop ? m.loopEnd : songLength;
        if (end > 0) setLoop(m, std::max<Tick>(0, std::min(tick, end - 1)), end, songLength);
    } else if (which == Marker::LoopEnd) {
        const Tick start = loop ? m.loopStart : 0;
        if (start < songLength) setLoop(m, start, std::max(tick, start + 1), songLength);
    }
}

std::string placeText(const core::TimeMap& time, Tick tick) {
    const core::TimeMap::BarBeat b = time.barBeatAt(tick);
    char text[64];
    std::snprintf(text, sizeof text, "%d:%d:%d", b.bar, b.beat, (int)b.tick);
    return text;
}

bool parsePlace(const core::TimeMap& time, const std::string& text, Tick* tick) {
    std::string s = text;
    while (!s.empty() && (s.back() == ' ' || s.back() == '\t')) s.pop_back();
    while (!s.empty() && (s.front() == ' ' || s.front() == '\t')) s.erase(s.begin());
    // a time: a number with its unit, in either language
    const struct { const char* unit; double ms; } units[] = {{"ms", 1.0}, {"\xD0\xBC\xD1\x81", 1.0}, {"s", 1000.0}, {"\xD1\x81", 1000.0}};
    for (const auto& u : units) {
        const std::string unit = u.unit;
        if (s.size() <= unit.size() || s.compare(s.size() - unit.size(), unit.size(), unit) != 0) continue;
        std::string number = s.substr(0, s.size() - unit.size());
        while (!number.empty() && number.back() == ' ') number.pop_back();
        for (char& c : number)
            if (c == ',') c = '.';
        if (number.empty() || number.find_first_not_of("0123456789.") != std::string::npos) return false;
        char* end = nullptr;
        const double v = std::strtod(number.c_str(), &end);
        if (end == nullptr || *end != 0 || !(v * u.ms < 86400000.0)) return false;
        *tick = time.msToTicks(v * u.ms);
        return true;
    }
    std::vector<int> parts;
    std::size_t i = 0;
    while (i < s.size()) {
        if (s[i] < '0' || s[i] > '9') return false;
        int v = 0;
        for (; i < s.size() && s[i] >= '0' && s[i] <= '9'; i++) {
            v = v * 10 + (s[i] - '0');
            if (v > 1000000) return false;
        }
        parts.push_back(v);
        if (i == s.size()) break;
        if (s[i] != ':' && s[i] != '.' && s[i] != ' ') return false;
        i++;
        if (i == s.size()) return false;
    }
    if (parts.empty() || parts.size() > 3 || parts[0] < 1 || (parts.size() > 1 && parts[1] < 1)) return false;
    Tick t = time.tickOfBar(parts[0]);
    if (parts.size() > 1) t += (Tick)(parts[1] - 1) * time.ticksPerBeatAt(t);
    if (parts.size() > 2) t += parts[2];
    *tick = t;
    return true;
}

Place placeOf(const core::Song& song, int pattern, Tick songPosition) {
    Place p;
    for (const core::Clip& c : song.playlist) {
        if (c.pattern != pattern || c.muted || songPosition < c.start) continue;
        const Tick whole = core::patternLength(song, c.pattern);
        const Tick length = c.length > 0 ? c.length : (whole > c.offset ? whole - c.offset : 0);
        if (songPosition >= c.start + length) continue;
        p.placed = p.under = true;
        p.shift = c.start - c.offset;
        return p;
    }
    p.placed = core::patternPlace(song, pattern, &p.shift);
    return p;
}

}  // namespace edifon::app::markers
