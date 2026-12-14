#include "app/windows/problems/problems_model.h"

#include "platform/time.h"
#include "ui/i18n.h"

#include <cstdio>

namespace edifon::app::problems {

void Cache::refresh(const core::Song& song, std::uint64_t revision) {
    const std::int64_t t0 = platform::monotonicMicros();
    Result r;
    r.valid = true;
    r.revision = revision;
    r.target = song.target;
    r.issues = core::checkSong(song);
    r.polyphony = core::polyphonyOf(song);
    r.density = core::densityOf(song, 1000);
    for (const core::Issue& i : r.issues) {
        if (i.severity == core::CheckSeverity::Error) r.errors++;
        else if (i.severity == core::CheckSeverity::Warning) r.warnings++;
        else r.advice++;
        if (i.fix.valid()) r.fixable++;
    }
    r.milliseconds = (double)(platform::monotonicMicros() - t0) / 1000.0;
    result_ = std::move(r);
    seen_ = revision;
    runs_++;
}

bool Cache::update(const core::Song& song, std::uint64_t revision, bool inGesture, double now) {
    if (!result_.valid) {
        refresh(song, revision);
        changedAt_ = now;
        return true;
    }
    if (revision != seen_ || result_.revision != revision) {
        if (revision != seen_) {
            seen_ = revision;
            changedAt_ = now;
        }
        if (inGesture) return false;  // the song is being dragged about: keep what was shown
        const bool quick = result_.milliseconds < quickMs_;
        if (quick || now - changedAt_ >= kSettleSeconds) {
            refresh(song, revision);
            return true;
        }
    }
    return false;
}

std::string sentence(const core::Issue& issue, Translate translate) {
    core::Issue shown = issue;
    if (translate != nullptr) {
        shown.message = translate(issue.message.c_str());
        // the arguments that are words (a kind of control, a kind of channel, lamp or motor) are translated too;
        // numbers and names have no translation and come back as they are
        for (std::string& a : shown.args) {
            int bar = 0, beat = 0, used = 0;
            if (std::sscanf(a.c_str(), "bar %d, beat %d", &bar, &beat) == 2) {
                char buf[96];
                std::snprintf(buf, sizeof buf, translate("bar %d, beat %d"), bar, beat);
                a = buf;
            } else if (std::sscanf(a.c_str(), "%d to %d%n", &bar, &beat, &used) == 2 && a.size() == (std::size_t)used) {
                char buf[96];
                std::snprintf(buf, sizeof buf, translate("%d to %d"), bar, beat);  // a range of keys
                a = buf;
            } else if (std::sscanf(a.c_str(), "%d ms%n", &bar, &used) == 1 && a.size() == (std::size_t)used) {
                char buf[96];
                std::snprintf(buf, sizeof buf, translate("%d ms"), bar);
                a = buf;
            } else {
                a = translate(a.c_str());
            }
        }
    }
    return core::issueText(shown, ui::language());
}

PlaceParts placeParts(const core::Song& song, const core::Place& place) {
    PlaceParts p;
    if (place.channel >= 0 && (size_t)place.channel < song.channels.size()) {
        p.hasChannel = true;
        p.channel = place.channel + 1;
        p.name = song.channels[(size_t)place.channel].name;
    }
    if (place.tick >= 0) {
        p.hasTime = true;
        p.bar = song.time.barBeatAt(place.tick).bar;
    }
    return p;
}

Destination destination(const core::Place& place, bool songMode) {
    Destination d;
    d.channel = place.channel;
    d.pattern = place.pattern;
    // In pattern mode the play position counts from the start of the pattern, in song mode from the start of the song.
    d.tick = songMode ? place.tick : (place.pattern >= 0 ? place.patternTick : -1);
    return d;
}

std::vector<int> visibleRows(const Result& result, bool errors, bool warnings, bool advice) {
    std::vector<int> rows;
    for (size_t i = 0; i < result.issues.size(); i++) {
        const core::CheckSeverity s = result.issues[i].severity;
        if ((s == core::CheckSeverity::Error && errors) || (s == core::CheckSeverity::Warning && warnings) || (s == core::CheckSeverity::Advice && advice))
            rows.push_back((int)i);
    }
    return rows;
}

const core::Issue* worstIssue(const Result& result) {
    return result.issues.empty() ? nullptr : &result.issues.front();
}

Light lightOf(const Result& result) {
    if (!result.valid) return Light::Off;
    if (result.errors > 0) return Light::Red;
    if (result.warnings > 0) return Light::Amber;
    // Advice alone leaves the light green: it is something to know, not something wrong. A new tune at 120 beats a
    // minute used to show a yellow "1 problem" before its first note, for a rounding of two milliseconds.
    return Light::Good;
}

core::Song applyAllFixes(const core::Song& song, const Result& result, int* applied) {
    core::Song s = song;
    int n = 0;
    std::vector<core::Issue> issues = result.issues;
    // A fix can uncover the next problem of its kind (a song far over its polyphony is cured one moment at a time),
    // so the checks run again on the result and what can still be fixed is fixed, a few rounds at most.
    for (int round = 0; round < kFixRounds; round++) {
        int fixed = 0;
        for (const core::Issue& i : issues) {
            if (!i.fix.valid()) continue;
            s = i.fix.apply(s);
            fixed++;
        }
        n += fixed;
        if (fixed == 0) break;
        issues = core::checkSong(s);
    }
    if (applied != nullptr) *applied = n;
    return s;
}

}  // namespace edifon::app::problems
