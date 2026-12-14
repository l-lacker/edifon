// The rules of a SMAF Phrase song (Target::phrase). The sources are docs/spec/smaf-phrase.md: the L1 player and its
// file checker in Yamaha's MA-3 middleware (maphrcnv.c, malib.c), the L1 and L2 authoring tools' guidelines and
// manuals. Each rule names its section.
#include <algorithm>
#include <cmath>
#include <set>

#include "core/check/check_internal.h"
#include "core/convert/phrase_export.h"

namespace edifon::core {

PhraseProfile phraseProfile(int level) {
    PhraseProfile p;
    p.level = level == 2 ? 2 : 1;
    if (p.level == 1) {
        p.plays = "phones with MA-2 or MA-3 and later chips";
    } else {
        p.plays = "phones with an MA-5 chip";
        p.voices = -1;           // the L2 samples hold up to 14 voice chunks; how a sequence selects them is not known
        p.voiceRamBytes = 1792;  // the L2 manual 3.5.1
    }
    return p;
}

namespace check_detail {

namespace {

bool hasContent(const FlatChannel& fc) { return !fc.notes.empty() || !fc.lanes.empty() || !fc.voiceChanges.empty() || !fc.raw.empty(); }

// Section 6: four channels; everything else is left out by the writer.
void ruleChannels(Context& c, const PhraseProfile& p) {
    if (!c.on("check.phrase.channels")) return;
    for (int ch = p.channels; ch < (int)c.flat.size(); ch++) {
        if (!hasContent(c.flat[(size_t)ch])) continue;
        Tick first = c.flat[(size_t)ch].notes.empty() ? 0 : c.flat[(size_t)ch].notes.front().start;
        Issue& is = c.add(CheckSeverity::Error, "check.phrase.channels", "A phrase has {0} channels; channel {1} plays too and will be left out.", {num(p.channels), num(ch + 1)});
        is.place = c.placeAt(ch, first);
        is.found = ch + 1;
        is.allowed = p.channels;
        is.fix.description = "Leave channel " + num(ch + 1) + " out";
        is.fix.apply = [ch](const Song& s) {
            Song r = s;
            for (std::size_t i = 0; i < r.patterns.size(); i++)
                if (r.patterns[i] && r.patterns[i]->part(ch) != nullptr) editPattern(r, (int)i).parts[(std::size_t)ch].reset();
            return r;
        };
    }
}

// Sections 3 and 7: no recorded sound, no speech, no drum kits (each drum sound takes a channel of its own).
void ruleRoles(Context& c, const PhraseProfile& p) {
    if (!c.on("check.phrase.role")) return;
    for (int ch = 0; ch < p.channels && ch < c.channelCount(); ch++) {
        const ChannelRole role = c.role(ch);
        if (role == ChannelRole::Melody || !hasContent(c.flat[(size_t)ch])) continue;
        const bool drums = role == ChannelRole::Drums;
        Issue& is = c.add(drums ? CheckSeverity::Warning : CheckSeverity::Error, "check.phrase.role",
                          drums ? "Channel {0} is a drum channel, which a phrase does not have: its notes play the channel's voice at their pitch. Give each drum sound a channel and a voice of its own."
                                : "Channel {0} is a {1} channel; a phrase has only melody channels, so it would play as one.",
                          {num(ch + 1), role == ChannelRole::Audio ? "recorded sound" : "speech"});
        is.place = c.placeAt(ch, 0);
        is.fix.description = "Make channel " + num(ch + 1) + " a melody channel";
        is.fix.apply = [ch](const Song& s) { Song r = s; r.channels[(size_t)ch].role = ChannelRole::Melody; return r; };
    }
}

// Section 4: one note at a time on a channel; the player cuts the earlier note when the next starts.
void rulePolyphony(Context& c, const PhraseProfile& p) {
    if (!c.on("check.phrase.polyphony")) return;
    for (int ch = 0; ch < p.channels && ch < (int)c.flat.size(); ch++) {
        long long bad = 0;
        Tick firstAt = 0;
        Tick end = -1;
        for (const Note& n : c.flat[(size_t)ch].notes) {
            if (end > n.start && bad++ == 0) firstAt = n.start;
            end = std::max(end, n.end());
        }
        if (bad == 0) continue;
        Issue& is = c.add(CheckSeverity::Warning, "check.phrase.polyphony",
                          "Channel {0} plays notes at once ({1} times, the first at {2}); a phrase channel plays one note at a time, so each new note cuts the one before.",
                          {num(ch + 1), num(bad), c.when(firstAt)});
        is.place = c.placeAt(ch, firstAt);
        is.found = bad;
        is.fix.description = "Shorten each note to where the next one starts";
        is.fix.apply = [ch](const Song& s) {
            Song r = s;
            forEachPart(r, ch, [](Part& part) {
                for (std::size_t i = 0; i + 1 < part.notes.size(); i++) {
                    Note& n = part.notes[i];
                    std::size_t j = i + 1;
                    while (j < part.notes.size() && part.notes[j].start == n.start) j++;
                    if (j < part.notes.size() && n.end() > part.notes[j].start) n.length = std::max<Tick>(1, part.notes[j].start - n.start);
                }
            });
            return r;
        };
    }
}

// Section 3: the voices a phrase can carry, and how many.
void ruleVoices(Context& c, const PhraseProfile& p) {
    std::set<std::pair<int, int>> used;  // (source, preset program or song voice)
    auto use = [&](const VoiceRef& r) { used.insert(std::make_pair((int)r.source, r.source == VoiceRef::Source::Song ? r.voice : r.program)); };
    for (int ch = 0; ch < p.channels && ch < c.channelCount(); ch++) {
        if (!hasContent(c.flat[(size_t)ch])) continue;
        use(c.song.channels[(size_t)ch].voice);
        for (const VoiceChange& vc : c.flat[(size_t)ch].voiceChanges) use(vc.voice);
    }
    for (std::size_t i = 0; i < c.song.voices.size(); i++) {
        const Voice* v = c.song.voices[i].get();
        if (v == nullptr) continue;
        const PhraseVoiceFacts facts = phraseVoiceFacts(*v);
        if (facts.carried || !c.on("check.phrase.voice_kind")) continue;
        const std::string name = "Voice " + num((long long)i + 1);
        Issue& is = c.add(CheckSeverity::Error, "check.phrase.voice_kind",
                          "{0} is a {1} voice for {2}, which a phrase cannot carry; the phone would play its first built-in phrase voice instead. Use an MA-2 FM voice or one of the phone's phrase voices.",
                          {name, facts.kind, chipName(facts.chip)});
        is.place.voice = (int)i;
    }
    if (p.voices > 0 && (int)used.size() > p.voices && c.on("check.phrase.voices")) {
        Issue& is = c.add(CheckSeverity::Error, "check.phrase.voices", "The phrase uses {0} voices; a phrase holds {1}, and the player takes the first {1}.",
                          {num((long long)used.size()), num(p.voices)});
        is.found = (long long)used.size();
        is.allowed = p.voices;
    }
    // L2 manual 3.5.1: voice memory of one phrase
    if (p.voiceRamBytes > 0 && c.on("check.phrase.voice_memory")) {
        long long bytes = 0;
        for (const auto& u : used) {
            if (u.first != (int)VoiceRef::Source::Song || u.second < 0 || u.second >= (int)c.song.voices.size() || !c.song.voices[(size_t)u.second]) continue;
            bytes += phraseVoiceFacts(*c.song.voices[(size_t)u.second]).memoryBytes;
        }
        if (bytes > p.voiceRamBytes) {
            Issue& is = c.add(CheckSeverity::Warning, "check.phrase.voice_memory", "The voices of this phrase take {0} bytes of the phone's voice memory; an L2 phrase may use {1}.",
                              {num(bytes), num(p.voiceRamBytes)});
            is.found = bytes;
            is.allowed = p.voiceRamBytes;
        }
    }
}

// Section 4: what the sequence can say. Lanes other than volume, pan, pitch bend, modulation and bend range are
// left out; velocity does not exist.
void ruleEvents(Context& c, const PhraseProfile& p) {
    long long soft = 0;
    Tick softAt = 0;
    int softChannel = 0;
    std::set<ControlId> dropped;
    int droppedChannel = -1;
    Tick droppedAt = 0;
    long long longNotes = 0;
    const double maxLength = (double)p.maxTicks * p.tickMs;  // in milliseconds
    for (int ch = 0; ch < p.channels && ch < (int)c.flat.size(); ch++) {
        for (const Note& n : c.flat[(size_t)ch].notes) {
            if (n.velocity != 127 && soft++ == 0) {
                softAt = n.start;
                softChannel = ch;
            }
            if (c.song.time.ticksToMs(n.end()) - c.song.time.ticksToMs(n.start) > maxLength) longNotes++;
        }
        for (const ControlLane& l : c.flat[(size_t)ch].lanes) {
            if (l.control == kControlVolume || l.control == kControlPan || l.control == kControlPitchBend || l.control == kControlModulation || l.control == kControlBendRange) continue;
            if (dropped.insert(l.control).second && droppedChannel < 0 && !l.points.empty()) {
                droppedChannel = ch;
                droppedAt = l.points.front().tick;
            }
        }
    }
    if (soft > 0 && c.on("check.phrase.velocity")) {
        Issue& is = c.add(CheckSeverity::Advice, "check.phrase.velocity",
                          "A phrase has no velocity: every note plays at full strength ({0} notes are softer here). Use the channel's volume to make notes softer.", {num(soft)});
        is.place = c.placeAt(softChannel, softAt);
        is.found = soft;
    }
    if (!dropped.empty() && c.on("check.phrase.controls")) {
        std::string names;
        for (ControlId id : dropped) names += (names.empty() ? "" : ", ") + std::string(controlName(id));
        Issue& is = c.add(CheckSeverity::Warning, "check.phrase.controls", "A phrase keeps volume, pan, pitch bend, its range and modulation only; these changes are left out: {0}.", {names});
        is.place = c.placeAt(droppedChannel, droppedAt);
        is.fix.description = "Remove those changes";
        is.fix.apply = [p](const Song& s) {
            Song r = s;
            for (int ch = 0; ch < p.channels && ch < (int)r.channels.size(); ch++)
                forEachPart(r, ch, [](Part& part) {
                    part.lanes.erase(std::remove_if(part.lanes.begin(), part.lanes.end(), [](const ControlLane& l) {
                                         return !(l.control == kControlVolume || l.control == kControlPan || l.control == kControlPitchBend ||
                                                  l.control == kControlModulation || l.control == kControlBendRange);
                                     }),
                                     part.lanes.end());
                });
            return r;
        };
    }
    if (longNotes > 0 && c.on("check.phrase.long_note")) {
        Issue& is = c.add(CheckSeverity::Warning, "check.phrase.long_note", "{0} notes last longer than a phrase note can, 330 seconds; they are shortened.", {num(longNotes)});
        is.found = longNotes;
    }
}

// Section 4 and 6: the play length must be more than one tick; the time base is 20 ms, so times are rounded to it.
void ruleTime(Context& c, const PhraseProfile& p) {
    const double ms = c.song.time.ticksToMs(songLength(c.song));
    if (ms < p.minLengthMs && c.on("check.phrase.length")) {
        Issue& is = c.add(CheckSeverity::Error, "check.phrase.length", "The phrase lasts {0} ms; a phone plays only phrases longer than {1} ms.",
                          {num((long long)std::floor(ms + 0.5)), num(p.tickMs)});
        is.found = (long long)ms;
        is.allowed = p.minLengthMs;
    }
    if (c.on("check.phrase.timebase") && c.song.target.timebaseMs != p.tickMs) {
        Issue& is = c.add(CheckSeverity::Error, "check.phrase.timebase", "A phrase's time base is {0} ms, and this song has {1} ms; the player refuses any other.",
                          {num(p.tickMs), num(c.song.target.timebaseMs)});
        is.fix.description = "Use a time base of " + num(p.tickMs) + " ms";
        const int tb = p.tickMs;
        is.fix.apply = [tb](const Song& s) { Song r = s; r.target.timebaseMs = (std::uint8_t)tb; return r; };
    }
    if (!c.on("check.phrase.grid")) return;
    long long off = 0;
    int firstChannel = 0;
    Tick firstAt = 0;
    auto onGrid = [&](Tick t) {
        const double m = c.song.time.ticksToMs(t);
        return std::fabs(m / p.tickMs - std::floor(m / p.tickMs + 0.5)) < 1e-6;
    };
    for (int ch = 0; ch < p.channels && ch < (int)c.flat.size(); ch++)
        for (const Note& n : c.flat[(size_t)ch].notes)
            if ((!onGrid(n.start) || !onGrid(n.end())) && off++ == 0) {
                firstChannel = ch;
                firstAt = n.start;
            }
    if (off > 0) {
        Issue& is = c.add(CheckSeverity::Advice, "check.phrase.grid", "A phrase counts time in steps of {0} ms; {1} notes do not start or end on a step and move by less than {0} ms.",
                          {num(p.tickMs), num(off)});
        is.place = c.placeAt(firstChannel, firstAt);
        is.found = off;
    }
}

// The MA-3 and MA-5 phrase guidelines 4.5 and 4.7: the converted size.
void ruleSize(Context& c, const PhraseProfile& p) {
    if (c.options.fileBytes < 0 || !c.on("check.phrase.size") || c.options.fileBytes <= p.maxBytes) return;
    Issue& is = c.add(CheckSeverity::Error, "check.phrase.size", "The phrase would take {0} bytes; the authoring tools allow {1}.", {num(c.options.fileBytes), num(p.maxBytes)});
    is.found = c.options.fileBytes;
    is.allowed = p.maxBytes;
}

}  // namespace

void runPhraseRules(Context& c) {
    const PhraseProfile p = phraseProfile(c.song.target.phrase);
    ruleChannels(c, p);
    ruleRoles(c, p);
    rulePolyphony(c, p);
    ruleVoices(c, p);
    ruleEvents(c, p);
    ruleTime(c, p);
    ruleSize(c, p);
}

}  // namespace check_detail

}  // namespace edifon::core
