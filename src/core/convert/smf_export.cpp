#include "core/convert/smf_export.h"

#include <algorithm>

#include "core/convert/text.h"
#include "core/message.h"
#include "core/model/edit.h"

namespace edifon::core {

namespace {

// The three resets a MIDI tune can begin with.
std::vector<std::uint8_t> resetMessage(MidiSystem system) {
    switch (system) {
        case MidiSystem::None: break;
        case MidiSystem::Gm: return {0x7E, 0x7F, 0x09, 0x01, 0xF7};
        case MidiSystem::Gm2: return {0x7E, 0x7F, 0x09, 0x03, 0xF7};
        case MidiSystem::Gs: return {0x41, 0x10, 0x42, 0x12, 0x40, 0x00, 0x7F, 0x00, 0x41, 0xF7};
        case MidiSystem::Xg: return {0x43, 0x10, 0x4C, 0x00, 0x00, 0x7E, 0x00, 0xF7};
    }
    return {};
}

// Makes a part a drum part or a melodic one: XG's "part mode" in an XG tune, else GS's "use for rhythm part".
std::vector<std::uint8_t> rhythmMessage(MidiSystem system, int channel, bool drums) {
    if (system == MidiSystem::Xg) return {0x43, 0x10, 0x4C, 0x08, (std::uint8_t)channel, 0x07, (std::uint8_t)(drums ? 2 : 0), 0xF7};
    const std::uint8_t block = (std::uint8_t)(0x10 | (channel >= 10 ? channel : (channel == 9 ? 0 : channel + 1)));
    const std::uint8_t on = drums ? 1 : 0;
    const std::uint8_t sum = (std::uint8_t)((0x80 - ((0x40 + block + 0x15 + on) & 0x7F)) & 0x7F);
    return {0x41, 0x10, 0x42, 0x12, 0x40, block, 0x15, on, sum, 0xF7};
}

// Whether the bank of a drum channel already says that it is one.
bool drumBank(MidiSystem system, const VoiceRef& v) {
    return (system == MidiSystem::Xg && (v.bankMsb == 126 || v.bankMsb == 127)) || (system == MidiSystem::Gm2 && v.bankMsb == 120);
}

int log2Of(int denominator) {
    int p = 0;
    while ((1 << p) < denominator && p < 5) p++;
    return p;
}

std::uint64_t unsignedTick(Tick t) { return t < 0 ? 0 : (std::uint64_t)t; }

int clampInt(int v, int lo, int hi) { return v < lo ? lo : (v > hi ? hi : v); }

// Selects a registered parameter, sends its data and deselects it again, so that a stray data entry later in the
// file cannot change it.
void registeredParameter(std::vector<smf::Event>& out, std::uint64_t tick, int channel, int lsb, int dataMsb, int dataLsb) {
    out.push_back(smf::controller(tick, channel, 101, 0));
    out.push_back(smf::controller(tick, channel, 100, lsb));
    out.push_back(smf::controller(tick, channel, 6, dataMsb));
    out.push_back(smf::controller(tick, channel, 38, dataLsb));
    out.push_back(smf::controller(tick, channel, 101, 127));
    out.push_back(smf::controller(tick, channel, 100, 127));
}

void laneEvents(std::vector<smf::Event>& out, ControlId control, Tick at, int value, int channel) {
    const std::uint64_t tick = unsignedTick(at);
    int lo = 0, hi = 127;
    controlRange(control, &lo, &hi);
    value = clampInt(value, lo, hi);
    switch (control) {
        case kControlPitchBend: out.push_back(smf::pitchBend(tick, channel, value + 8192)); break;
        case kControlChannelPressure: out.push_back(smf::channelPressure(tick, channel, value)); break;
        case kControlBendRange: registeredParameter(out, tick, channel, 0, value, 0); break;
        case kControlFineTune: registeredParameter(out, tick, channel, 1, (value + 8192) >> 7, (value + 8192) & 0x7F); break;
        case kControlCoarseTune: registeredParameter(out, tick, channel, 2, value + 64, 0); break;
        case kControlMono: out.push_back(value != 0 ? smf::controller(tick, channel, 126, 1) : smf::controller(tick, channel, 127, 0)); break;
        default: out.push_back(smf::controller(tick, channel, control & 0x7F, value)); break;
    }
}

struct Stream {
    int port = 0;
    smf::Event name;
    bool hasName = false;
    std::vector<smf::Event> events;
};

struct Item {
    std::uint64_t tick;
    int phase;  // order inside one tick: note-off, voice change, controllers, raw, note-on
    std::size_t seq;
    smf::Event event;
};

// What a MIDI file cannot hold is brought into range when the events are made (a velocity above 127, a controller value outside its
// range, a time before the start); this counts those cases beforehand so that nothing is cut without a word.
void reportCuts(const Song& song, const std::vector<FlatChannel>& flat, Findings& fin) {
    long long values = 0, times = 0;
    auto badTick = [&](Tick t) { times += t < 0; };
    for (const Channel& c : song.channels) {
        values += c.volume > 127 || c.pan > 127 || c.expression > 127 || c.bendRange > (song.target.isMidi() ? 127 : 24);
        values += c.voice.source == VoiceRef::Source::Preset && (c.voice.bankMsb > 127 || c.voice.bankLsb > 127 || c.voice.program > 127);
    }
    values += song.masterVolume > 127;
    badTick(song.markers.start);
    // what lies before the start of its pattern is left out by flatten
    for (const std::shared_ptr<const Pattern>& p : song.patterns)
        for (const std::shared_ptr<const Part>& part : p->parts) {
            if (part == nullptr) continue;
            for (const Note& n : part->notes) badTick(n.start);
            for (const ControlLane& l : part->lanes)
                for (const ControlPoint& pt : l.points) badTick(pt.tick);
            for (const VoiceChange& v : part->voiceChanges) badTick(v.tick);
            for (const RawEvent& r : part->raw) badTick(r.tick);
        }
    for (const FlatChannel& f : flat) {
        for (const Note& n : f.notes) values += n.key > 127 || n.velocity == 0 || n.velocity > 127;
        for (const ControlLane& l : f.lanes)
            for (const ControlPoint& p : l.points) {
                int lo = 0, hi = 127;
                controlRange(l.control, &lo, &hi);
                values += p.value < lo || p.value > hi;
            }
        for (const VoiceChange& v : f.voiceChanges) {
            values += v.voice.source == VoiceRef::Source::Preset && (v.voice.bankMsb > 127 || v.voice.bankLsb > 127 || v.voice.program > 127);
        }
    }
    if (values > 0)
        fin.warn("convert.smf.value_cut", counted(values, "value|values") + pluralForm("en", values, " was| were") + " outside what a MIDI file holds and " + pluralForm("en", values, "was|were") + " brought into range");
    if (times > 0)
        fin.warn("convert.smf.tick_cut", counted(times, "event|events") + " before the start of the tune " + pluralForm("en", times, "was|were") + " left out (a marker before it is written at the start)");
}

}  // namespace

smf::File exportSmf(const Song& song, const SmfExportOptions& options, Findings* findings) {
    Findings sink;
    Findings& fin = findings != nullptr ? *findings : sink;
    bool lossy = false;
    // A MIDI tune is written as a file for any player: with its reset message first, its drum channels named as such, its
    // texts and messages where they were, and none of the marks a ringtone needs.
    const bool midi = song.target.isMidi();
    auto textMeta = [&](std::uint8_t type, const std::string& text) {
        return smf::metaEvent(0, type, midi ? utf8ToMidiText(text) : utf8ToLatin1(text, &lossy));
    };

    smf::File file;
    file.format = options.format == 0 ? 0 : 1;
    file.division = smf::Division::perQuarter(kTicksPerQuarter);

    const std::vector<FlatChannel> flat = flatten(song);
    reportCuts(song, flat, fin);
    const std::uint64_t songEnd = unsignedTick(songLength(song));

    std::vector<Stream> streams;

    // Where the channels' starting state is written: at 0, or after the messages that set the tune up, which some files
    // spread over the time before the first note so that a synthesizer keeps up.
    std::uint64_t setup = 0;
    if (midi) {
        std::uint64_t firstNote = songEnd;
        for (const FlatChannel& f : flat)
            if (!f.notes.empty()) firstNote = std::min(firstNote, unsignedTick(f.notes.front().start));
        for (const FlatChannel& f : flat)
            for (const RawEvent& e : f.raw)
                if (!e.bytes.empty() && e.bytes[0] == 0xF0 && unsignedTick(e.tick) < firstNote) setup = std::max(setup, unsignedTick(e.tick));
    }

    // the conductor
    {
        Stream s;
        std::vector<smf::Event>& ev = s.events;
        if (!song.info.title.empty()) {
            s.name = textMeta(smf::meta::kTrackName, song.info.title);
            s.hasName = true;
        }
        if (!song.info.copyright.empty()) ev.push_back(textMeta(smf::meta::kCopyright, song.info.copyright));
        for (const TempoChange& t : song.time.tempos()) ev.push_back(smf::tempo(unsignedTick(t.tick), t.microsPerQuarter));
        for (const MeterChange& m : song.time.meters()) ev.push_back(smf::timeSignature(unsignedTick(m.tick), m.numerator, log2Of(m.denominator)));
        if (midi) {
            const std::vector<std::uint8_t> reset = resetMessage(song.midiSystem);
            if (!reset.empty()) ev.push_back(smf::sysEx(0, 0xF0, reset));
            for (std::size_t i = 0; i < song.channels.size() && i < 16; i++) {
                const Channel& c = song.channels[i];
                const bool drums = c.role == ChannelRole::Drums;
                if (i >= flat.size() || flat[i].notes.empty()) continue;  // a channel that plays nothing is what it is
                // from this message on GS and XG play the part so; General MIDI knows drums on channel 10 only, and a
                // synthesizer that does not understand the message loses nothing by it
                if (drums != (i == 9) && !(drums && drumBank(song.midiSystem, c.voice))) ev.push_back(smf::sysEx(0, 0xF0, rhythmMessage(song.midiSystem, (int)i, drums)));
            }
        }
        std::vector<std::uint8_t> master;
        master.push_back(0x7F);
        master.push_back(0x7F);
        master.push_back(0x04);
        master.push_back(0x01);
        master.push_back(0x00);
        master.push_back(song.masterVolume & 0x7F);
        master.push_back(0xF7);
        if (!midi || song.masterVolume != 127) ev.push_back(smf::sysEx(0, 0xF0, master));
        if (midi)  // the messages and texts of the file, which stay when the channel they are kept with is silent
            for (const FlatChannel& f : flat)
                for (const RawEvent& e : f.raw) {
                    if (e.bytes.size() < 2) continue;
                    const std::uint8_t kind = e.bytes[0];
                    if (kind == 0xFF) ev.push_back(smf::metaEvent(unsignedTick(e.tick), e.bytes[1], std::vector<std::uint8_t>(e.bytes.begin() + 2, e.bytes.end())));
                    else if (kind == 0xF0 || kind == 0xF7) ev.push_back(smf::sysEx(unsignedTick(e.tick), kind, std::vector<std::uint8_t>(e.bytes.begin() + 1, e.bytes.end())));
                }
        if (!midi || song.markers.start > 0) ev.push_back(smf::textEvent(unsignedTick(song.markers.start), smf::meta::kCuePoint, "START"));
        if (song.markers.stop >= 0) ev.push_back(smf::textEvent(unsignedTick(song.markers.stop), smf::meta::kCuePoint, "STOP"));
        std::stable_sort(ev.begin(), ev.end(), [](const smf::Event& a, const smf::Event& b) { return a.tick < b.tick; });
        streams.push_back(s);
    }

    bool songVoiceNoted = false;
    for (std::size_t index = 0; index < song.channels.size() && index < flat.size(); index++) {
        const Channel& ch = song.channels[index];
        const FlatChannel& fc = flat[index];
        if (options.skipMuted && ch.muted) continue;
        const int channel = (int)(index % 16);

        const Channel plain;
        const bool stateDiffers = !(ch.voice == plain.voice) || ch.volume != plain.volume || ch.pan != plain.pan ||
                                  ch.expression != plain.expression || ch.bendRange != plain.bendRange || !ch.name.empty();
        const bool rawContent = midi ? std::any_of(fc.raw.begin(), fc.raw.end(), [](const RawEvent& e) { return !e.bytes.empty() && e.bytes[0] >= 0x80 && e.bytes[0] < 0xF0; })
                                     : !fc.raw.empty();
        const bool content = !fc.notes.empty() || !fc.lanes.empty() || !fc.voiceChanges.empty() || rawContent;
        if (!content && !stateDiffers) continue;

        Stream s;
        s.port = (int)(index / 16);
        if (!ch.name.empty()) {
            s.name = textMeta(smf::meta::kTrackName, ch.name);
            s.hasName = true;
        }
        std::vector<smf::Event>& ev = s.events;

        // the starting state
        int bankMsb = 0, bankLsb = 0;
        if (ch.voice.source == VoiceRef::Source::Preset) {
            bankMsb = ch.voice.bankMsb & 0x7F;
            bankLsb = ch.voice.bankLsb & 0x7F;
            ev.push_back(smf::controller(setup, channel, 0, bankMsb));
            ev.push_back(smf::controller(setup, channel, 32, bankLsb));
            ev.push_back(smf::programChange(setup, channel, ch.voice.program & 0x7F));
        } else if (!songVoiceNoted) {
            fin.note("convert.smf.song_voice_not_written", "a channel uses a voice defined in the song; a MIDI file cannot say that, so no bank or program was written");
            songVoiceNoted = true;
        }
        ev.push_back(smf::controller(setup, channel, 7, ch.volume & 0x7F));
        ev.push_back(smf::controller(setup, channel, 10, ch.pan & 0x7F));
        ev.push_back(smf::controller(setup, channel, 11, ch.expression & 0x7F));
        registeredParameter(ev, setup, channel, 0, clampInt(ch.bendRange, 0, midi ? 127 : 24), 0);

        // what happens later
        std::vector<Item> items;
        std::size_t seq = 0;
        for (const Note& n : fc.notes) {
            const std::uint64_t start = unsignedTick(n.start);
            items.push_back(Item{start, 4, seq++, smf::noteOn(start, channel, n.key, clampInt(n.velocity, 1, 127))});
            const std::uint64_t end = start + (std::uint64_t)(n.length > 0 ? n.length : 1);
            items.push_back(Item{end, 0, seq++, smf::noteOff(end, channel, n.key, 64)});
        }
        for (const VoiceChange& v : fc.voiceChanges) {
            if (v.voice.source != VoiceRef::Source::Preset) {
                if (!songVoiceNoted) {
                    fin.note("convert.smf.song_voice_not_written", "a channel uses a voice defined in the song; a MIDI file cannot say that, so no bank or program was written");
                    songVoiceNoted = true;
                }
                continue;
            }
            const std::uint64_t tick = unsignedTick(v.tick);
            std::vector<smf::Event> out;
            if (v.voice.bankMsb != bankMsb) out.push_back(smf::controller(tick, channel, 0, v.voice.bankMsb & 0x7F));
            if (v.voice.bankLsb != bankLsb) out.push_back(smf::controller(tick, channel, 32, v.voice.bankLsb & 0x7F));
            out.push_back(smf::programChange(tick, channel, v.voice.program & 0x7F));
            bankMsb = v.voice.bankMsb & 0x7F;
            bankLsb = v.voice.bankLsb & 0x7F;
            for (smf::Event& e : out) items.push_back(Item{tick, 1, seq++, e});
        }
        for (const ControlLane& lane : fc.lanes)
            for (const ControlPoint& p : lane.points) {
                std::vector<smf::Event> out;
                laneEvents(out, lane.control, p.tick, p.value, channel);
                for (smf::Event& e : out) items.push_back(Item{e.tick, 2, seq++, e});
            }
        for (const RawEvent& r : fc.raw) {
            const std::uint64_t tick = unsignedTick(r.tick);
            if (midi) {
                // whole channel messages, one after the other; what is no channel message went to the conductor
                for (std::size_t i = 0; i < r.bytes.size() && r.bytes[i] >= 0x80 && r.bytes[i] < 0xF0;) {
                    const int type = r.bytes[i] & 0xF0;
                    const std::size_t n = type == 0xC0 || type == 0xD0 ? 2 : 3;
                    if (i + n > r.bytes.size()) break;
                    smf::Event e;
                    e.tick = tick;
                    e.kind = smf::EventKind::Channel;
                    e.status = (std::uint8_t)(type | channel);
                    e.data1 = r.bytes[i + 1] & 0x7F;
                    e.data2 = n == 3 ? r.bytes[i + 2] & 0x7F : 0;
                    items.push_back(Item{tick, 3, seq++, e});
                    i += n;
                }
                continue;
            }
            std::vector<std::uint8_t> body;
            std::uint8_t kind = 0xF0;
            if (!r.bytes.empty() && (r.bytes[0] == 0xF0 || r.bytes[0] == 0xF7)) {
                kind = r.bytes[0];
                body.assign(r.bytes.begin() + 1, r.bytes.end());
            } else {
                body = r.bytes;
            }
            items.push_back(Item{tick, 3, seq++, smf::sysEx(tick, kind, body)});
        }
        std::stable_sort(items.begin(), items.end(), [](const Item& a, const Item& b) {
            if (a.tick != b.tick) return a.tick < b.tick;
            if (a.phase != b.phase) return a.phase < b.phase;
            return a.seq < b.seq;
        });
        for (Item& it : items) ev.push_back(std::move(it.event));
        if (setup > 0) std::stable_sort(ev.begin(), ev.end(), [](const smf::Event& a, const smf::Event& b) { return a.tick < b.tick; });
        streams.push_back(std::move(s));
    }

    // to tracks
    std::uint64_t end = songEnd;
    for (const Stream& s : streams)
        for (const smf::Event& e : s.events) end = std::max(end, e.tick);

    if (file.format == 1) {
        for (const Stream& s : streams) {
            smf::Track t;
            if (s.hasName) t.events.push_back(s.name);
            if (s.port != 0) t.events.push_back(smf::metaEvent(0, smf::meta::kPort, std::vector<std::uint8_t>(1, (std::uint8_t)s.port)));
            t.events.insert(t.events.end(), s.events.begin(), s.events.end());
            t.events.push_back(smf::endOfTrack(end));
            file.tracks.push_back(std::move(t));
        }
    } else {
        struct Ref {
            std::uint64_t tick;
            std::size_t stream;
            std::size_t index;
        };
        std::vector<Ref> refs;
        smf::Track t;
        if (streams[0].hasName) t.events.push_back(streams[0].name);
        for (std::size_t si = 0; si < streams.size(); si++)
            for (std::size_t i = 0; i < streams[si].events.size(); i++) refs.push_back(Ref{streams[si].events[i].tick, si, i});
        std::stable_sort(refs.begin(), refs.end(), [](const Ref& a, const Ref& b) { return a.tick != b.tick ? a.tick < b.tick : a.stream < b.stream; });
        int port = 0;
        for (const Ref& r : refs) {
            const smf::Event& e = streams[r.stream].events[r.index];
            if (e.isChannel() && streams[r.stream].port != port) {
                port = streams[r.stream].port;
                t.events.push_back(smf::metaEvent(e.tick, smf::meta::kPort, std::vector<std::uint8_t>(1, (std::uint8_t)port)));
            }
            t.events.push_back(e);
        }
        t.events.push_back(smf::endOfTrack(end));
        file.tracks.push_back(std::move(t));
    }

    if (lossy) fin.warn("convert.smf.text_lossy", "a title, copyright or name has characters above U+00FF that a MIDI file cannot hold; they were written as \"?\"");
    return file;
}

}  // namespace edifon::core
