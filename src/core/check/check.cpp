#include "core/check/check.h"

#include <algorithm>

#include "core/check/check_internal.h"

namespace edifon::core {

using namespace check_detail;

std::string issueText(const Issue& issue) {
    std::string out;
    const std::string& m = issue.message;
    for (size_t i = 0; i < m.size(); i++) {
        if (m[i] == '{') {
            size_t j = i + 1;
            size_t index = 0;
            bool digits = false;
            while (j < m.size() && m[j] >= '0' && m[j] <= '9') { index = index * 10 + (size_t)(m[j] - '0'); j++; digits = true; }
            if (digits && j < m.size() && m[j] == '}' && index < issue.args.size()) {
                out += issue.args[index];
                i = j;
                continue;
            }
        }
        out += m[i];
    }
    return out;
}

bool CheckOptions::enabled(const char* code) const {
    const std::string c = code;
    for (const std::string& d : disabled)
        if (!d.empty() && c.compare(0, d.size(), d) == 0) return false;
    return true;
}

namespace check_detail {

std::string num(long long v) { return std::to_string(v); }

std::string Context::when(Tick tick) const {
    const TimeMap::BarBeat bb = song.time.barBeatAt(tick < 0 ? 0 : tick);
    return "bar " + num(bb.bar) + ", beat " + num(bb.beat);
}

Place Context::placeAt(int channel, Tick tick, int key) const {
    Place p;
    p.channel = channel;
    p.tick = tick;
    p.key = key;
    if (tick >= 0) {
        for (const Clip& c : song.playlist) {
            if (c.muted) continue;
            const Pattern* pat = song.pattern(c.pattern);
            if (pat == nullptr) continue;
            const Tick from = c.offset < 0 ? 0 : c.offset;
            const Tick whole = patternLength(song, c.pattern);
            const Tick to = c.length > 0 ? std::min(whole, from + c.length) : whole;
            if (tick >= c.start && tick < c.start + (to - from)) {
                p.pattern = c.pattern;
                p.patternTick = tick - c.start + from;
                break;
            }
        }
    }
    return p;
}

Issue& Context::add(CheckSeverity severity, const char* code, std::string message, std::vector<std::string> args) {
    Issue issue;
    issue.severity = severity;
    issue.code = code;
    issue.message = std::move(message);
    issue.args = std::move(args);
    out->push_back(std::move(issue));
    return out->back();
}

std::vector<VoiceClass> classesOf(const Song& song) {
    const TargetLimits limits = limitsOf(song.target);
    std::vector<VoiceClass> v(song.channels.size());
    for (size_t i = 0; i < v.size(); i++) {
        const Channel& c = song.channels[i];
        // The one place that decides what kind of voice a channel plays. Voices are not merged into the song yet,
        // so a preset counts as FM; an MA-2 preset of bank LSB 1 has 4 operators (Gl100_e p.5).
        switch (c.role) {
            case ChannelRole::Audio: v[i] = VoiceClass::Stream; break;
            case ChannelRole::Speech: v[i] = VoiceClass::Hv; break;
            case ChannelRole::Drums: v[i] = (limits.voiceTypes & kVoicePcm) ? VoiceClass::Pcm : VoiceClass::Fm2Op; break;
            default:
                v[i] = (limits.chip == Chip::MA2 && c.voice.source == VoiceRef::Source::Preset && c.voice.bankLsb == 1) ? VoiceClass::Fm4Op : VoiceClass::Fm2Op;
                break;
        }
    }
    return v;
}

Song withNoteEnd(const Song& song, int channel, Tick start, int key, Tick newEnd) {
    Song s = song;
    for (const Clip& c : song.playlist) {
        if (c.muted) continue;
        const Pattern* pat = song.pattern(c.pattern);
        if (pat == nullptr || pat->part(channel) == nullptr) continue;
        const Tick from = c.offset < 0 ? 0 : c.offset;
        const Tick local = start - c.start + from;
        for (const Note& n : pat->part(channel)->notes) {
            if (n.start != local || n.key != key) continue;
            Part& part = editPart(s, c.pattern, channel);
            for (Note& m : part.notes)
                if (m.start == local && m.key == key) {
                    m.length = std::max<Tick>(1, newEnd - start);
                    break;
                }
            normalize(part);
            return s;
        }
    }
    return s;
}

}  // namespace check_detail

bool controlKept(Chip chip, ControlId control) {
    if (control == kControlBankMsb || control == kControlBankLsb) return true;
    switch (chip) {
        case Chip::MA1: return control == kControlModulation;
        case Chip::MA2:
            return control == kControlModulation || control == kControlVolume || control == kControlPan || control == kControlPitchBend || control == kControlBendRange;
        case Chip::MA3:
        case Chip::MA5: return control != kControlFineTune && control != kControlCoarseTune;
        case Chip::MA7: return true;
    }
    return true;
}

bool controlUselessOnRole(Chip chip, ChannelRole role, ControlId control) {
    if (role == ChannelRole::Audio)
        return control == kControlVolume || control == kControlExpression || control == kControlModulation || control == kControlHold || control == kControlPitchBend || control == kControlMono;
    if (role == ChannelRole::Speech) return control == kControlModulation || control == kControlHold || control == kControlMono;
    if (chip == Chip::MA2 && role == ChannelRole::Drums) return control == kControlPitchBend;
    return false;
}

VoiceClass voiceClassOf(const Song& song, int channel) {
    if (channel < 0 || (size_t)channel >= song.channels.size()) return VoiceClass::Fm2Op;
    return classesOf(song)[(size_t)channel];
}

std::vector<Issue> checkSong(const Song& song, const CheckOptions& options) {
    std::vector<Issue> issues;
    Context ctx(song, options);
    ctx.out = &issues;
    ctx.limits = limitsOf(song.target);
    ctx.flat = flatten(song);
    ctx.classes = classesOf(song);
    ctx.contentEnd = contentEndOf(ctx.flat);
    if (song.target.phrase != 0) runPhraseRules(ctx);
    else runRules(ctx);
    std::stable_sort(issues.begin(), issues.end(), [](const Issue& a, const Issue& b) {
        if (a.severity != b.severity) return a.severity > b.severity;
        return a.place.tick < b.place.tick;
    });
    return issues;
}

}  // namespace edifon::core
