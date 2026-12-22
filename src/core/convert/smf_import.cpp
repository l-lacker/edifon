#include "core/convert/smf_import.h"

#include <algorithm>
#include <iterator>
#include <limits>
#include <map>
#include <set>
#include <string>

#include "core/convert/smf_words.h"
#include "core/convert/text.h"
#include "core/gfx/gtr.h"
#include "core/message.h"
#include "core/model/edit.h"
#include "core/smf/tempo.h"

namespace edifon::core {

namespace {

const Tick kNoNote = std::numeric_limits<Tick>::max();

// File ticks to song ticks.
struct TickMapper {
    bool smpte = false;
    std::uint64_t ppq = kTicksPerQuarter;
    smf::TempoMap map;

    Tick operator()(std::uint64_t t) const {
        if (!smpte) return (Tick)((t * kTicksPerQuarter * 2 + ppq) / (2 * ppq));
        // real time at 120 beats per minute: 480 ticks per 500000 microseconds, so micros * 12 / 12500
        const std::uint64_t us = map.tickToMicros(t);
        return (Tick)((us * 12 + 6250) / 12500);
    }
};

struct OpenNotes {
    std::vector<std::size_t> items;  // indices into the channel's notes, oldest first
    std::size_t head = 0;            // the ones before head are closed
};

struct ChanState {
    std::uint8_t bankMsb = 0, bankLsb = 0, program = 0;
    VoiceRef voice;
    std::uint8_t volume = 100, pan = 64, expression = 127, bendRange = 2;
    bool drums = false;
    std::vector<RawEvent> raw;       // MIDI tunes: messages that have no lane
    int nrpnMsb = 127, nrpnLsb = 127;
    bool nrpn = false;               // the data entry belongs to a non-registered parameter
    int rpnMsb = 127, rpnLsb = 127;  // 127, 127 is "no parameter selected"
    int dataMsb = 0, dataLsb = 0;
    Tick firstNote = kNoNote;
    std::vector<Note> notes;
    OpenNotes open[128];
    std::vector<ControlLane> lanes;
    std::vector<VoiceChange> voiceChanges;
    std::string name;

    void addPoint(ControlId control, Tick tick, int value) {
        int lo = 0, hi = 0;
        controlRange(control, &lo, &hi);
        value = std::min(hi, std::max(lo, value));
        ControlLane* lane = nullptr;
        for (ControlLane& l : lanes)
            if (l.control == control) lane = &l;
        if (lane == nullptr) {
            lanes.emplace_back();
            lane = &lanes.back();
            lane->control = control;
        }
        if (!lane->points.empty() && lane->points.back().tick == tick) {
            lane->points.back().value = value;
        } else {
            ControlPoint p;
            p.tick = tick;
            p.value = value;
            lane->points.push_back(p);
        }
    }
};

struct Ev {
    std::uint64_t fileTick;
    std::size_t track;
    std::size_t index;
    int channel;  // song channel, -1 for events that have none
};

// Which system a reset message starts; None when it is no reset (or GM Off).
MidiSystem resetSystem(const std::vector<std::uint8_t>& b) {
    if (b.size() >= 4 && b[0] == 0x7E && b[2] == 0x09) return b[3] == 1 ? MidiSystem::Gm : (b[3] == 3 ? MidiSystem::Gm2 : MidiSystem::None);
    if (b.size() >= 8 && b[0] == 0x41 && b[2] == 0x42 && b[3] == 0x12 && (b[4] == 0x40 || b[4] == 0x00) && b[5] == 0x00 && b[6] == 0x7F)
        return b[4] == 0x40 && b[7] == 0x7F ? MidiSystem::Gm : MidiSystem::Gs;
    if (b.size() >= 7 && b[0] == 0x43 && (b[1] & 0xF0) == 0x10 && b[2] == 0x4C && b[3] == 0x00 && b[4] == 0x00 && (b[5] == 0x7E || b[5] == 0x7F)) return MidiSystem::Xg;
    return MidiSystem::None;
}

// A message that makes a part a drum part or a melodic one: GS "use for rhythm part", XG "part mode".
bool isRhythmPart(const std::vector<std::uint8_t>& b, int* channel, bool* drums) {
    if (b.size() >= 9 && b[0] == 0x41 && b[2] == 0x42 && b[3] == 0x12 && b[4] == 0x40 && (b[5] & 0xF0) == 0x10 && b[6] == 0x15) {
        const int block = b[5] & 0x0F;
        *channel = block >= 10 ? block : (block == 0 ? 9 : block - 1);
        *drums = b[7] != 0;
        return true;
    }
    if (b.size() >= 7 && b[0] == 0x43 && (b[1] & 0xF0) == 0x10 && b[2] == 0x4C && b[3] == 0x08 && b[4] < 16 && b[5] == 0x07) {
        *channel = b[4];
        *drums = b[6] != 0;
        return true;
    }
    return false;
}

bool isReset(const std::vector<std::uint8_t>& b) {
    if (b.size() >= 4 && b[0] == 0x7E && b[2] == 0x09 && b[3] >= 1 && b[3] <= 3) return true;  // GM on, off, GM2 on
    if (b.size() >= 7 && b[0] == 0x41 && b[2] == 0x42 && b[3] == 0x12 && b[4] == 0x40 && b[5] == 0x00 && b[6] == 0x7F) return true;  // GS
    if (b.size() >= 7 && b[0] == 0x43 && (b[1] & 0xF0) == 0x10 && b[2] == 0x4C && b[3] == 0x00 && b[4] == 0x00 && b[5] == 0x7E && b[6] == 0x00) return true;  // XG
    return false;
}

bool isMasterVolume(const std::vector<std::uint8_t>& b, int* value) {
    if (b.size() >= 6 && b[0] == 0x7F && b[2] == 0x04 && b[3] == 0x01) {
        *value = b[5] & 0x7F;
        return true;
    }
    return false;
}

// The song title of an XF information header: "XFln:<language>:<title>:<composer>:...".
bool xfTitle(const std::string& text, std::string* title) {
    if (text.compare(0, 5, "XFln:") != 0) return false;
    const std::size_t a = text.find(':', 5);
    if (a == std::string::npos) return false;
    const std::size_t b = text.find(':', a + 1);
    *title = text.substr(a + 1, b == std::string::npos ? std::string::npos : b - a - 1);
    return true;
}

std::string count(std::size_t n, const char* forms) { return counted((long long)n, forms); }

std::string verb(std::size_t n, const char* forms) { return pluralForm("en", (long long)n, forms); }

}  // namespace

Song importSmf(const smf::File& file, const SmfImportOptions& options, Findings* findings) {
    Findings sink;
    Findings& fin = findings != nullptr ? *findings : sink;

    Target target = options.target;
    const bool keep = target.isMidi();
    auto text = [keep](const std::vector<std::uint8_t>& bytes) { return keep ? midiTextToUtf8(bytes) : latin1ToUtf8(bytes); };
    if (keep) {  // as many ports as the file plays on
        int ports = 1;
        for (std::size_t t = 0; t < file.tracks.size(); t++) {
            int port = 0;
            for (const smf::Event& e : file.tracks[t].events) {
                if (e.isMeta(smf::meta::kPort) && e.bytes.size() == 1) port = e.bytes[0];
                else if (e.isNoteOn() && port < 4) ports = std::max(ports, port + 1);
            }
        }
        target = Target::midi(ports);
    }
    Song song = makeEmptySong(target);
    const int channelTotal = channelCount(target);

    // time
    TickMapper mapper;
    mapper.smpte = file.division.smpte;
    if (file.division.smpte) {
        mapper.map = smf::TempoMap::fromFile(file);
        fin.note("convert.smf.smpte", "the file counts time in SMPTE frames; it was converted at 120 beats per minute and its tempo events were ignored");
    } else {
        mapper.ppq = file.division.ticksPerQuarter == 0 ? kTicksPerQuarter : file.division.ticksPerQuarter;
        if (kTicksPerQuarter % mapper.ppq != 0)
            fin.note("convert.smf.division_rescaled", std::to_string(mapper.ppq) + " ticks per quarter note do not divide 480 evenly; events moved by less than a tick");
    }

    std::size_t trackLimit = file.tracks.size();
    if (file.format == 2 && file.tracks.size() > 1) {
        trackLimit = 1;
        fin.warn("convert.smf.format2", "a format 2 file holds independent songs; only the first of its " + std::to_string(file.tracks.size()) + " tracks was imported");
    }

    // every event with its song channel, in time order
    std::vector<Ev> events;
    std::size_t total = 0;
    for (std::size_t t = 0; t < trackLimit; t++) total += file.tracks[t].events.size();
    events.reserve(total);
    std::map<int, std::size_t> droppedChannelEvents;
    std::vector<std::set<int>> trackChannels(trackLimit);
    for (std::size_t t = 0; t < trackLimit; t++) {
        int port = 0;
        const std::vector<smf::Event>& ev = file.tracks[t].events;
        for (std::size_t i = 0; i < ev.size(); i++) {
            Ev e{ev[i].tick, t, i, -1};
            if (ev[i].isMeta(smf::meta::kPort) && ev[i].bytes.size() == 1) port = ev[i].bytes[0];
            if (ev[i].isChannel()) {
                e.channel = port * 16 + ev[i].channel();
                trackChannels[t].insert(e.channel);
                if (e.channel >= channelTotal) {
                    droppedChannelEvents[e.channel]++;
                    continue;
                }
            }
            events.push_back(e);
        }
    }
    std::stable_sort(events.begin(), events.end(), [](const Ev& a, const Ev& b) {
        if (a.fileTick != b.fileTick) return a.fileTick < b.fileTick;
        if (a.track != b.track) return a.track < b.track;
        return a.index < b.index;
    });
    for (const std::pair<const int, std::size_t>& d : droppedChannelEvents)
        fin.warn("convert.smf.channel_dropped", "channel " + std::to_string(d.first + 1) + " does not exist on " + chipName(target.chip) + "; its " + count(d.second, "event|events") + verb(d.second, " was| were") + " dropped");

    std::vector<ChanState> chans((std::size_t)channelTotal);
    for (int i = 9; i < channelTotal; i += 16) chans[(std::size_t)i].drums = true;

    // where each channel's first note is: what happens up to that tick is the channel's starting state
    Tick lastTick = 0, firstNote = kNoNote;
    for (const Ev& ev : events) {
        const smf::Event& e = file.tracks[ev.track].events[ev.index];
        const Tick t = mapper(ev.fileTick);
        lastTick = std::max(lastTick, t);
        if (ev.channel >= 0 && e.isNoteOn()) {
            ChanState& c = chans[(std::size_t)ev.channel];
            c.firstNote = std::min(c.firstNote, t);
            firstNote = std::min(firstNote, t);
        }
    }

    // the pass over the events
    std::size_t controllersDropped = 0, metaDropped = 0, resetsDropped = 0, strayOffs = 0;
    std::vector<RawEvent> raw;
    bool haveTempo = false;
    bool haveStart = false, haveStop = false;
    bool haveCopyright = false;
    bool meterClamped = false;
    song.time.setTempo(0, 500000);  // the file format's default; a tempo event at tick 0 replaces it

    for (const Ev& ev : events) {
        const smf::Event& e = file.tracks[ev.track].events[ev.index];
        const Tick t = mapper(ev.fileTick);

        if (e.isChannel()) {
            ChanState& c = chans[(std::size_t)ev.channel];
            const bool starting = t <= c.firstNote;  // at or before the first note
            // a message of a MIDI tune that has no lane, kept as it is
            auto keepRaw = [&](std::vector<std::uint8_t> bytes) {
                RawEvent r;
                r.tick = t;
                r.bytes = std::move(bytes);
                c.raw.push_back(std::move(r));
            };
            if (e.isNoteOn()) {
                Note n;
                n.start = t;
                n.length = 0;
                n.key = e.key() & 0x7F;
                n.velocity = e.velocity() & 0x7F;
                c.open[n.key].items.push_back(c.notes.size());
                c.notes.push_back(n);
            } else if (e.isNoteOff()) {
                OpenNotes& o = c.open[e.key() & 0x7F];
                if (o.head >= o.items.size()) {
                    strayOffs++;
                } else {
                    Note& n = c.notes[o.items[o.head++]];
                    n.length = std::max<Tick>(1, t - n.start);
                }
            } else if (e.isProgramChange()) {
                c.program = e.program() & 0x7F;
                if (starting) {
                    c.voice = VoiceRef::preset(c.bankMsb, c.bankLsb, c.program);
                } else {
                    VoiceChange v;
                    v.tick = t;
                    v.voice = VoiceRef::preset(c.bankMsb, c.bankLsb, c.program);
                    c.voiceChanges.push_back(v);
                }
            } else if (e.isPitchBend()) {
                c.addPoint(kControlPitchBend, t, (int)e.pitchBendValue() - 8192);
            } else if (e.isChannelPressure()) {
                c.addPoint(kControlChannelPressure, t, e.pressure());
            } else if (e.isKeyPressure()) {
                if (keep) keepRaw({0xA0, e.data1, e.data2});
                else controllersDropped++;
            } else if (e.isController()) {
                const int v = e.controllerValue() & 0x7F;
                switch (e.controller()) {
                    case 0: c.bankMsb = (std::uint8_t)v; if (starting) c.voice = VoiceRef::preset(c.bankMsb, c.bankLsb, c.program); break;
                    case 32: c.bankLsb = (std::uint8_t)v; if (starting) c.voice = VoiceRef::preset(c.bankMsb, c.bankLsb, c.program); break;
                    case 1: c.addPoint(kControlModulation, t, v); break;
                    case 64: c.addPoint(kControlHold, t, v); break;
                    case 7:
                        if (starting) c.volume = (std::uint8_t)v; else c.addPoint(kControlVolume, t, v);
                        break;
                    case 10:
                        if (starting) c.pan = (std::uint8_t)v; else c.addPoint(kControlPan, t, v);
                        break;
                    case 11:
                        if (starting) c.expression = (std::uint8_t)v; else c.addPoint(kControlExpression, t, v);
                        break;
                    case 101: c.rpnMsb = v; c.nrpn = false; break;
                    case 100: c.rpnLsb = v; c.nrpn = false; break;
                    case 98:
                    case 99:  // a non-registered parameter is selected: the data entry that follows is not ours
                        c.rpnMsb = c.rpnLsb = 127;
                        (e.controller() == 99 ? c.nrpnMsb : c.nrpnLsb) = v;
                        c.nrpn = true;
                        if (!keep) controllersDropped++;
                        break;
                    case 96:
                    case 97:
                        if (!keep) controllersDropped++;
                        else if (c.nrpn) keepRaw({0xB0, 99, (std::uint8_t)c.nrpnMsb, 0xB0, 98, (std::uint8_t)c.nrpnLsb, 0xB0, e.controller(), (std::uint8_t)v});
                        else keepRaw({0xB0, 101, (std::uint8_t)c.rpnMsb, 0xB0, 100, (std::uint8_t)c.rpnLsb, 0xB0, e.controller(), (std::uint8_t)v, 0xB0, 101, 127, 0xB0, 100, 127});
                        break;
                    case 120:
                    case 121:
                    case 123:
                    case 124:
                    case 125:
                        // commands, not values: a lane would make a curve of them. "All notes off" in front of the first
                        // note is what every sequencer sends; it says nothing about the tune.
                        if (!keep) controllersDropped++;
                        else if (e.controller() == 121 && starting) {
                            c.expression = 127;
                            for (ControlId id : {kControlModulation, kControlHold, kControlPitchBend, kControlChannelPressure})
                                for (std::size_t i = 0; i < c.lanes.size(); i++)
                                    if (c.lanes[i].control == id) c.lanes.erase(c.lanes.begin() + (std::ptrdiff_t)i--);
                        } else if (!starting) keepRaw({0xB0, e.controller(), (std::uint8_t)v});
                        break;
                    case 126: if (keep) c.addPoint(kControlMono, t, 1); else controllersDropped++; break;
                    case 127: if (keep) c.addPoint(kControlMono, t, 0); else controllersDropped++; break;
                    case 6:
                        c.dataMsb = v;
                        if (keep && c.nrpn) {
                            keepRaw({0xB0, 99, (std::uint8_t)c.nrpnMsb, 0xB0, 98, (std::uint8_t)c.nrpnLsb, 0xB0, 6, (std::uint8_t)v});
                        } else if (keep && c.rpnMsb == 0 && c.rpnLsb == 0 && v > 24) {
                            // wider than the lane goes (guitar controllers bend over two octaves and more)
                            if (starting) c.bendRange = (std::uint8_t)v;
                            else keepRaw({0xB0, 101, 0, 0xB0, 100, 0, 0xB0, 6, (std::uint8_t)v, 0xB0, 101, 127, 0xB0, 100, 127});
                        } else if (c.rpnMsb == 0 && c.rpnLsb == 0) {
                            const int range = std::min(v, 24);
                            if (starting) c.bendRange = (std::uint8_t)range; else c.addPoint(kControlBendRange, t, range);
                        } else if (c.rpnMsb == 0 && c.rpnLsb == 1) {
                            c.addPoint(kControlFineTune, t, ((c.dataMsb << 7) | c.dataLsb) - 8192);
                        } else if (c.rpnMsb == 0 && c.rpnLsb == 2) {
                            c.addPoint(kControlCoarseTune, t, v - 64);
                        } else if (keep) {
                            if (c.rpnMsb != 127 || c.rpnLsb != 127) keepRaw({0xB0, 101, (std::uint8_t)c.rpnMsb, 0xB0, 100, (std::uint8_t)c.rpnLsb, 0xB0, 6, (std::uint8_t)v, 0xB0, 101, 127, 0xB0, 100, 127});
                        } else {
                            controllersDropped++;
                        }
                        break;
                    case 38:
                        c.dataLsb = v;
                        if (keep && c.nrpn) keepRaw({0xB0, 99, (std::uint8_t)c.nrpnMsb, 0xB0, 98, (std::uint8_t)c.nrpnLsb, 0xB0, 38, (std::uint8_t)v});
                        else if (keep && c.rpnMsb != 127 && !(c.rpnMsb == 0 && c.rpnLsb <= 2)) keepRaw({0xB0, 101, (std::uint8_t)c.rpnMsb, 0xB0, 100, (std::uint8_t)c.rpnLsb, 0xB0, 38, (std::uint8_t)v, 0xB0, 101, 127, 0xB0, 100, 127});
                        else if (keep && c.rpnMsb == 127) break;  // no parameter is selected
                        else if (c.rpnMsb == 0 && c.rpnLsb == 1) c.addPoint(kControlFineTune, t, ((c.dataMsb << 7) | c.dataLsb) - 8192);
                        else if (!(c.rpnMsb == 0 && (c.rpnLsb == 0 || c.rpnLsb == 2))) controllersDropped++;
                        break;
                    default:
                        if (keep) c.addPoint((ControlId)e.controller(), t, v);
                        else controllersDropped++;
                        break;
                }
            }
        } else if (e.isSysEx()) {
            int master = 0, part = 0;
            bool drums = false;
            const bool before = t <= firstNote;  // it sets the tune up
            const MidiSystem system = keep && e.status == 0xF0 ? resetSystem(e.bytes) : MidiSystem::None;
            if (system != MidiSystem::None && before) {
                // everything said before it is undone by it
                song.midiSystem = system;
                song.masterVolume = 127;
                raw.erase(std::remove_if(raw.begin(), raw.end(), [](const RawEvent& r) { return r.bytes[0] != 0xFF; }), raw.end());
                for (std::size_t i = 0; i < chans.size(); i++) {
                    ChanState fresh;
                    fresh.firstNote = chans[i].firstNote;
                    fresh.drums = i % 16 == 9;
                    fresh.notes = std::move(chans[i].notes);
                    for (int k = 0; k < 128; k++) fresh.open[k] = std::move(chans[i].open[k]);
                    chans[i] = std::move(fresh);
                }
            } else if (keep && before && e.status == 0xF0 && isRhythmPart(e.bytes, &part, &drums)) {
                if (part < channelTotal && chans[(std::size_t)part].drums != drums) {
                    chans[(std::size_t)part].drums = drums;
                    chans[(std::size_t)part].bankMsb = chans[(std::size_t)part].bankLsb = 0;
                    chans[(std::size_t)part].voice = VoiceRef();  // the standard kit, or the piano
                }
            } else if (!keep && e.status == 0xF0 && isReset(e.bytes)) {
                resetsDropped++;
            } else if (e.status == 0xF0 && isMasterVolume(e.bytes, &master) && (!keep || before)) {
                song.masterVolume = (std::uint8_t)master;
            } else {
                RawEvent r;
                r.tick = t;
                r.bytes.push_back(e.status);
                r.bytes.insert(r.bytes.end(), e.bytes.begin(), e.bytes.end());
                raw.push_back(r);
            }
        } else if (e.isMeta()) {
            std::uint32_t us = 0;
            std::uint8_t n = 0, d = 0, cl = 0, q = 0;
            if (e.isTempo() && e.tempoMicrosPerQuarter(&us)) {
                if (!file.division.smpte && us != 0) {
                    song.time.setTempo(t, us);
                    haveTempo = true;
                }
            } else if (e.timeSignature(&n, &d, &cl, &q)) {
                if (n != 0) {
                    if (n > 64 || d > 5) meterClamped = true;
                    song.time.setMeter(t, n, 1 << std::min<int>(d, 5));
                }
            } else if (e.isEndOfTrack() || e.isMeta(smf::meta::kPort)) {
                // nothing to keep
            } else if (e.isTrackName()) {
                // handled below, with the tracks
            } else if (e.isMeta(smf::meta::kCopyright)) {
                if (!haveCopyright) {
                    song.info.copyright = text(e.bytes);
                    haveCopyright = true;
                }
            } else if ((e.isCuePoint() || e.isMarker()) && e.text() == "START") {
                if (!haveStart) song.markers.start = t;
                haveStart = true;
            } else if ((e.isCuePoint() || e.isMarker()) && e.text() == "STOP") {
                if (!haveStop) song.markers.stop = t;
                haveStop = true;
            } else if (keep && !e.isMeta(smf::meta::kChannelPrefix)) {
                RawEvent r;
                r.tick = t;
                r.bytes.push_back(0xFF);
                r.bytes.push_back(e.metaType);
                r.bytes.insert(r.bytes.end(), e.bytes.begin(), e.bytes.end());
                raw.push_back(r);
            } else {
                metaDropped++;
            }
        }
    }

    // notes that never ended last until the end of the file
    std::size_t unterminated = 0;
    for (ChanState& c : chans)
        for (OpenNotes& o : c.open)
            for (std::size_t i = o.head; i < o.items.size(); i++) {
                Note& n = c.notes[o.items[i]];
                n.length = std::max<Tick>(1, lastTick - n.start);
                unterminated++;
            }

    // track names: the first track's is the title, a track that holds one channel names it
    for (std::size_t t = 0; t < trackLimit; t++) {
        const smf::Track& tr = file.tracks[t];
        std::string name;
        bool have = false;
        for (const smf::Event& e : tr.events)
            if (e.isTrackName()) {
                name = text(e.bytes);
                have = true;
                break;
            }
        if (t == 0 && have) song.info.title = name;
        if (have && trackChannels[t].size() == 1) {
            const int ch = *trackChannels[t].begin();
            if (ch < channelTotal && chans[(std::size_t)ch].name.empty()) chans[(std::size_t)ch].name = name;
        }
    }
    if (song.info.title.empty() && trackLimit > 0) {
        for (const smf::Event& e : file.tracks[0].events) {
            std::string title;
            if (e.isMeta(smf::meta::kText) && xfTitle(text(e.bytes), &title)) {
                song.info.title = title;
                break;
            }
        }
    }

    if (!haveTempo && !file.division.smpte) fin.note("convert.smf.no_tempo", "the file has no tempo event; 120 beats per minute was assumed");
    if (meterClamped) fin.warn("convert.smf.meter_unsupported", "a time signature outside 1/32 to 64/32 was clamped");
    if (controllersDropped != 0) fin.warn("convert.smf.controllers_dropped", count(controllersDropped, "controller or pressure event|controller or pressure events") + verb(controllersDropped, " has| have") + " no place in the song and " + verb(controllersDropped, "was|were") + " dropped");
    if (metaDropped != 0) fin.note("convert.smf.meta_dropped", count(metaDropped, "meta event|meta events") + verb(metaDropped, " has| have") + " no place in the song and " + verb(metaDropped, "was|were") + " dropped");
    if (resetsDropped != 0) fin.note("convert.smf.reset_dropped", count(resetsDropped, "GM, GS or XG reset message|GM, GS or XG reset messages") + verb(resetsDropped, " was| were") + " dropped");
    if (!raw.empty() && !keep) fin.note("convert.smf.sysex_kept", count(raw.size(), "system exclusive message|system exclusive messages") + verb(raw.size(), " was| were") + " kept as raw " + pluralForm("en", (long long)raw.size(), "event|events") + " of channel 1");
    if (unterminated != 0) fin.warn("convert.smf.unterminated_note", count(unterminated, "note|notes") + verb(unterminated, " has| have") + " no note-off; " + verb(unterminated, "it ends|they end") + " at the end of the file");
    if (strayOffs != 0) fin.note("convert.smf.stray_note_off", count(strayOffs, "note-off|note-offs") + verb(strayOffs, " has| have") + " no note-on and " + verb(strayOffs, "was|were") + " ignored");

    // the messages and texts of the whole tune go with the first channel that plays: one of their own would be an empty row
    int keeper = 0;
    if (keep)
        while (keeper < channelTotal - 1 && chans[(std::size_t)keeper].notes.empty()) keeper++;
    if (chans[(std::size_t)keeper].notes.empty()) keeper = 0;

    // the song
    auto pattern = std::make_shared<Pattern>();
    pattern->name = song.info.title.empty() ? "Tune" : song.info.title;
    pattern->parts.resize((std::size_t)channelTotal);
    for (int i = 0; i < channelTotal; i++) {
        ChanState& c = chans[(std::size_t)i];
        Channel& ch = song.channels[(std::size_t)i];
        ch.name = c.name;
        ch.voice = c.voice;
        ch.volume = c.volume;
        ch.pan = c.pan;
        ch.expression = c.expression;
        ch.bendRange = c.bendRange;
        if (keep) {
            // the banks that hold drum kits: XG's 126 and 127, GM2's 120
            const int msb = c.voice.bankMsb;
            const bool xg = song.midiSystem == MidiSystem::Xg, gm2 = song.midiSystem == MidiSystem::Gm2;
            if ((xg && (msb == 126 || msb == 127)) || (gm2 && msb == 120)) c.drums = true;
            if (gm2 && msb == 121) c.drums = false;
            ch.role = c.drums ? ChannelRole::Drums : ChannelRole::Melody;
            ch.followsKey = !c.drums;
        } else if (i % 16 == 9) {
            ch.role = ChannelRole::Drums;
            ch.followsKey = false;
        }
        auto part = std::make_shared<Part>();
        part->notes = std::move(c.notes);
        part->lanes = std::move(c.lanes);
        part->voiceChanges = std::move(c.voiceChanges);
        part->raw = std::move(c.raw);
        if (i == keeper) part->raw.insert(part->raw.begin(), std::make_move_iterator(raw.begin()), std::make_move_iterator(raw.end()));
        normalize(*part);
        if (!part->empty()) pattern->parts[(std::size_t)i] = part;
    }
    // as long as the content, up to the end of its last bar
    const Tick end = pattern->contentEnd();
    const TimeMap::BarBeat bb = song.time.barBeatAt(end);
    pattern->length = (end > 0 && bb.beat == 1 && bb.tick == 0) ? end : song.time.tickOfBar(bb.bar + 1);
    song.patterns[0] = pattern;
    // the words, as karaoke on the phone's screen
    if (options.words && !keep) {
        const smf::Words words = smf::readWords(file, options.wordsCharset);
        std::shared_ptr<const gfx::GtrTrack> track = wordsTrack(file, words, options.wordsLineLength, &fin);
        if (track) song.graphics = std::move(track);
    }
    return song;
}

}  // namespace edifon::core
