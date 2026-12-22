// What a tune is made of: see stats.h.
#include "core/stats.h"

#include <algorithm>
#include <utility>

#include "core/model/voice.h"
#include "core/presets.h"

namespace edifon::core {

namespace {

ChannelKind kindOfRole(ChannelRole role) {
    switch (role) {
        case ChannelRole::Drums: return ChannelKind::Drum;
        case ChannelRole::Audio: return ChannelKind::Stream;
        case ChannelRole::Speech: return ChannelKind::Hv;
        default: return ChannelKind::Melody;
    }
}

void keyRange(const TargetLimits& l, ChannelKind kind, int* low, int* high) {
    *low = *high = -1;
    switch (kind) {
        case ChannelKind::Melody: *low = l.melodyKeyMin; *high = l.melodyKeyMax; break;
        case ChannelKind::Drum: *low = l.drumKeyMin; *high = l.drumKeyMax; break;
        case ChannelKind::Stream: *low = 0; *high = l.streamKeyHighMax; break;
        case ChannelKind::Hv: *low = 0; *high = l.hvKeyMax; break;
    }
}

int polyphonyLimit(const TargetLimits& l, VoiceClass c) {
    switch (c) {
        case VoiceClass::Fm2Op:
        case VoiceClass::Fm4Op: return l.fmVoices;
        case VoiceClass::Pcm: return l.pcmVoices;
        case VoiceClass::Stream: return l.streamVoices;
        case VoiceClass::Hv: return l.hvVoices;
    }
    return -1;
}

// The voice a channel starts with, by name: the song's own voice, or the chip's preset or drum kit.
void nameVoice(const Song& song, const Channel& c, ChannelStats* out) {
    const VoiceRef& v = c.voice;
    if (c.role == ChannelRole::Audio || c.role == ChannelRole::Speech) return;
    if (v.source == VoiceRef::Source::Song) {
        if (v.voice >= 0 && (size_t)v.voice < song.voices.size() && song.voices[(size_t)v.voice] != nullptr) {
            out->voiceName = song.voices[(size_t)v.voice]->name;
        }
        return;
    }
    if (v.source != VoiceRef::Source::Preset) return;
    out->program = v.program;
    if (song.target.isMidi()) {
        out->voiceName = channelVoiceLabel(song, (int)(&c - song.channels.data()), v);
    } else if (c.role == ChannelRole::Drums) {
        for (const PresetBank& kit : drumKits(song.target.chip))
            if (kit.kit == v.program) {
                out->voiceName = kit.name;
                break;
            }
    } else {
        const char* name = presetName(song.target.chip, v.bankMsb, v.bankLsb, v.program);
        if (name != nullptr) out->voiceName = name;
    }
    // no name known: what the interface shows for such a voice ("Bank 124/3, program 5")
    if (out->voiceName.empty()) out->voiceName = voiceLabel(song, v);
}

// The most notes sounding together: a note sounds from its start up to, not including, its end.
int mostAtOnce(const std::vector<Note>& notes) {
    std::vector<std::pair<Tick, int>> events;
    events.reserve(notes.size() * 2);
    for (const Note& n : notes) {
        events.push_back(std::make_pair(n.start, 1));
        events.push_back(std::make_pair(n.end(), -1));
    }
    std::sort(events.begin(), events.end());  // at one tick the ends (-1) come before the starts
    int now = 0, best = 0;
    for (const std::pair<Tick, int>& e : events) {
        now += e.second;
        best = std::max(best, now);
    }
    return best;
}

}  // namespace

SongStats statsOf(const Song& song, const SmafExportReport* sizes) {
    SongStats s;
    s.target = song.target;
    const TargetLimits limits = limitsOf(song.target);
    s.lengthTicks = songLength(song);
    s.lengthMicros = song.time.ticksToMicros(s.lengthTicks);
    for (const TempoChange& t : song.time.tempos()) {
        TempoPoint p;
        p.tick = t.tick;
        p.bpm = bpmFromMicros(t.microsPerQuarter);
        s.tempos.push_back(p);
    }
    s.songVoices = (int)song.voices.size();
    s.samples = (int)song.samples.size();
    s.scripts = (int)song.scripts.size();

    const std::vector<FlatChannel> flat = flatten(song);
    for (size_t i = 0; i < song.channels.size() && i < flat.size(); i++) {
        const Channel& c = song.channels[i];
        const FlatChannel& f = flat[i];
        bool hasLane = false;
        for (const ControlLane& l : f.lanes) hasLane = hasLane || !l.points.empty();
        if (f.notes.empty() && !hasLane && f.voiceChanges.empty()) continue;

        ChannelStats ch;
        ch.channel = (int)i;
        ch.role = c.role;
        ch.voiceClass = voiceClassOf(song, (int)i);
        ch.name = c.name;
        ch.lamp = c.lamp;
        ch.motor = c.motor;
        ch.changesVoice = !f.voiceChanges.empty();
        nameVoice(song, c, &ch);
        ch.notes = (long long)f.notes.size();
        if (!f.notes.empty()) {
            ch.lowKey = 127;
            ch.highKey = 0;
            ch.softest = 127;
            ch.loudest = 0;
            ch.firstStart = f.notes.front().start;
            ch.lastStart = f.notes.front().start;
            ch.lastEnd = f.notes.front().end();
            for (const Note& n : f.notes) {
                ch.lowKey = std::min<int>(ch.lowKey, n.key);
                ch.highKey = std::max<int>(ch.highKey, n.key);
                ch.softest = std::min<int>(ch.softest, n.velocity);
                ch.loudest = std::max<int>(ch.loudest, n.velocity);
                ch.firstStart = std::min(ch.firstStart, n.start);
                ch.lastStart = std::max(ch.lastStart, n.start);
                ch.lastEnd = std::max(ch.lastEnd, n.end());
            }
            ch.mostAtOnce = mostAtOnce(f.notes);
        }
        for (const ControlLane& l : f.lanes)
            if (!l.points.empty()) ch.controls.push_back(l.control);
        std::sort(ch.controls.begin(), ch.controls.end());

        const ChannelKind kind = kindOfRole(c.role);
        keyRange(limits, kind, &ch.keyAllowedLow, &ch.keyAllowedHigh);
        for (const Note& n : f.notes)
            if (!keyPlayable(limits, kind, n.key)) {
                ch.keyOver = true;
                break;
            }
        ch.atOnce.found = ch.mostAtOnce;
        ch.atOnce.allowed = polyphonyLimit(limits, ch.voiceClass);

        s.notes += ch.notes;
        s.channels.push_back(ch);
        if (ch.notes > 0) {
            s.channelsPlaying++;
            switch (ch.voiceClass) {
                case VoiceClass::Fm2Op: s.usesFm2Op = true; break;
                case VoiceClass::Fm4Op: s.usesFm4Op = true; break;
                case VoiceClass::Pcm: s.usesWaveVoices = true; break;
                case VoiceClass::Stream: s.usesRecordedSound = true; break;
                case VoiceClass::Hv: s.usesSpeech = true; break;
            }
        }
    }
    s.usesRecordedSound = s.usesRecordedSound || s.samples > 0;
    s.usesSpeech = s.usesSpeech || s.scripts > 0;
    s.usesPictures = song.graphics != nullptr;

    const Polyphony p = polyphonyOf(song);
    s.fm.found = p.fm;
    s.fm.allowed = limits.fmVoices;
    s.pcm.found = p.pcm;
    s.pcm.allowed = limits.pcmVoices;
    s.stream.found = p.stream;
    s.stream.allowed = limits.streamVoices;
    s.hv.found = p.hv;
    s.hv.allowed = limits.hvVoices;
    s.total.found = p.total;
    s.total.allowed = limits.totalVoices;
    s.operators.found = p.operators;
    s.operators.allowed = limits.operatorsMax;
    s.mostAt = p.totalAt;

    if (sizes != nullptr) {
        s.size.known = true;
        s.size.file = sizes->fileBytes;
        s.size.sequence = sizes->sequenceBytes;
        s.size.voices = sizes->voiceBytes;
        s.size.waves = sizes->waveBytes;
        s.size.allowedFile = limits.fileSizeMax;
    }
    return s;
}

}  // namespace edifon::core
