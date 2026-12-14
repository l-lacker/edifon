#include "core/convert/smf_import.h"

#include <algorithm>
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

    Song song = makeEmptySong(options.target);
    const int channelTotal = channelCount(options.target);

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
        fin.warn("convert.smf.channel_dropped", "channel " + std::to_string(d.first + 1) + " does not exist on " + chipName(options.target.chip) + "; its " + count(d.second, "event|events") + verb(d.second, " was| were") + " dropped");

    std::vector<ChanState> chans((std::size_t)channelTotal);

    // where each channel's first note is: what happens up to that tick is the channel's starting state
    Tick lastTick = 0;
    for (const Ev& ev : events) {
        const smf::Event& e = file.tracks[ev.track].events[ev.index];
        const Tick t = mapper(ev.fileTick);
        lastTick = std::max(lastTick, t);
        if (ev.channel >= 0 && e.isNoteOn()) {
            ChanState& c = chans[(std::size_t)ev.channel];
            c.firstNote = std::min(c.firstNote, t);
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
                controllersDropped++;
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
                    case 101: c.rpnMsb = v; break;
                    case 100: c.rpnLsb = v; break;
                    case 98:
                    case 99:  // a non-registered parameter is selected: the data entry that follows is not ours
                        c.rpnMsb = c.rpnLsb = 127;
                        controllersDropped++;
                        break;
                    case 6:
                        c.dataMsb = v;
                        if (c.rpnMsb == 0 && c.rpnLsb == 0) {
                            const int range = std::min(v, 24);
                            if (starting) c.bendRange = (std::uint8_t)range; else c.addPoint(kControlBendRange, t, range);
                        } else if (c.rpnMsb == 0 && c.rpnLsb == 1) {
                            c.addPoint(kControlFineTune, t, ((c.dataMsb << 7) | c.dataLsb) - 8192);
                        } else if (c.rpnMsb == 0 && c.rpnLsb == 2) {
                            c.addPoint(kControlCoarseTune, t, v - 64);
                        } else {
                            controllersDropped++;
                        }
                        break;
                    case 38:
                        c.dataLsb = v;
                        if (c.rpnMsb == 0 && c.rpnLsb == 1) c.addPoint(kControlFineTune, t, ((c.dataMsb << 7) | c.dataLsb) - 8192);
                        else if (!(c.rpnMsb == 0 && (c.rpnLsb == 0 || c.rpnLsb == 2))) controllersDropped++;
                        break;
                    default: controllersDropped++; break;
                }
            }
        } else if (e.isSysEx()) {
            int master = 0;
            if (e.status == 0xF0 && isReset(e.bytes)) {
                resetsDropped++;
            } else if (e.status == 0xF0 && isMasterVolume(e.bytes, &master)) {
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
                    song.info.copyright = latin1ToUtf8(e.bytes);
                    haveCopyright = true;
                }
            } else if ((e.isCuePoint() || e.isMarker()) && e.text() == "START") {
                if (!haveStart) song.markers.start = t;
                haveStart = true;
            } else if ((e.isCuePoint() || e.isMarker()) && e.text() == "STOP") {
                if (!haveStop) song.markers.stop = t;
                haveStop = true;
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
                name = latin1ToUtf8(e.bytes);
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
            if (e.isMeta(smf::meta::kText) && xfTitle(latin1ToUtf8(e.bytes), &title)) {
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
    if (!raw.empty()) fin.note("convert.smf.sysex_kept", count(raw.size(), "system exclusive message|system exclusive messages") + verb(raw.size(), " was| were") + " kept as raw " + pluralForm("en", (long long)raw.size(), "event|events") + " of channel 1");
    if (unterminated != 0) fin.warn("convert.smf.unterminated_note", count(unterminated, "note|notes") + verb(unterminated, " has| have") + " no note-off; " + verb(unterminated, "it ends|they end") + " at the end of the file");
    if (strayOffs != 0) fin.note("convert.smf.stray_note_off", count(strayOffs, "note-off|note-offs") + verb(strayOffs, " has| have") + " no note-on and " + verb(strayOffs, "was|were") + " ignored");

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
        if (i % 16 == 9) {
            ch.role = ChannelRole::Drums;
            ch.followsKey = false;
        }
        auto part = std::make_shared<Part>();
        part->notes = std::move(c.notes);
        part->lanes = std::move(c.lanes);
        part->voiceChanges = std::move(c.voiceChanges);
        if (i == 0) part->raw = std::move(raw);
        normalize(*part);
        if (!part->empty()) pattern->parts[(std::size_t)i] = part;
    }
    // as long as the content, up to the end of its last bar
    const Tick end = pattern->contentEnd();
    const TimeMap::BarBeat bb = song.time.barBeatAt(end);
    pattern->length = (end > 0 && bb.beat == 1 && bb.tick == 0) ? end : song.time.tickOfBar(bb.bar + 1);
    song.patterns[0] = pattern;
    // the words, as karaoke on the phone's screen
    if (options.words) {
        const smf::Words words = smf::readWords(file, options.wordsCharset);
        std::shared_ptr<const gfx::GtrTrack> track = wordsTrack(file, words, options.wordsLineLength, &fin);
        if (track) song.graphics = std::move(track);
    }
    return song;
}

}  // namespace edifon::core
