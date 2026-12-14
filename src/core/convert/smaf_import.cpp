#include "core/convert/smaf_import.h"

#include <algorithm>
#include <map>
#include <limits>
#include <memory>
#include <set>
#include <string>

#include "core/convert/smaf_media.h"
#include "core/convert/smaf_source.h"
#include "core/audio/smafwave.h"
#include "core/model/edit.h"
#include "core/model/sample.h"
#include "core/model/voice.h"
#include "core/smaf/sequence.h"
#include "core/smaf/text.h"
#include "core/smaf/views.h"
#include "core/smaf/voice_msg.h"

namespace edifon::core {

namespace {

using smaf::Event;
using smaf::EventKind;

const Tick kNoNote = std::numeric_limits<Tick>::max();

Chip chipOf(smaf::Generation g) {
    switch (g) {
        case smaf::Generation::MA1: return Chip::MA1;
        case smaf::Generation::MA2: return Chip::MA2;
        case smaf::Generation::MA5: return Chip::MA5;
        case smaf::Generation::MA7: return Chip::MA7;
        default: return Chip::MA3;
    }
}

struct LaneSet {
    std::vector<ControlLane> lanes;
    void add(ControlId control, Tick tick, int value) {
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
        // two values on one tick are both kept: the last one is what stays, but the engines count every event
        // (conversion.md 5.2), so writing the song again writes both
        ControlPoint p;
        p.tick = tick;
        p.value = value;
        lane->points.push_back(p);
    }
};

struct ChanState {
    int bankMsb = 0, bankLsb = 0;
    Tick bankMsbAt = -1, bankLsbAt = -1;
    bool sawProgram = false;
    VoiceRef voice;  // preset 0/0/0 until a program change says otherwise
    int volume = 100, pan = 64, expression = 127, bendRange = 2;
    int rpnMsb = 127, rpnLsb = 127, dataMsb = 0, dataLsb = 0;
    Tick firstNote = kNoNote;
    std::vector<SourceStateEvent> stateEvents;
    void stateEvent(SourceStateEvent::Field f, Tick at, int value) {
        SourceStateEvent e;
        e.field = f;
        e.ms = at;  // import's ticks are milliseconds
        e.value = value;
        stateEvents.push_back(e);
    }
    std::vector<Note> notes;
    LaneSet lanes;
    std::vector<VoiceChange> voiceChanges;
    std::vector<RawEvent> raw;
};

// The song voice a channel selects, or the preset by its numbers (smaf-voices.md 3.1, 3.4).
VoiceRef resolveVoice(const Song& song, bool handy, int bankMsb, int bankLsb, int program) {
    for (std::size_t i = 0; i < song.voices.size(); i++) {
        const Voice* v = song.voices[i].get();
        if (v == nullptr) continue;
        if (handy) {
            if ((v->chip == Chip::MA1 || v->chip == Chip::MA2) && v->place.bankMsb == bankMsb && v->place.program == (program & 0x7F))
                return VoiceRef::song((int)i);
        } else if (bankMsb == 0x7C && bankLsb <= 9 && v->place.bankMsb == 0x7C && v->place.bankLsb == bankLsb && v->place.program == program) {
            return VoiceRef::song((int)i);
        }
    }
    return VoiceRef::preset(bankMsb, bankLsb, program);
}

void infoFromTag(Info* info, const std::string& tag, const std::string& text) {
    if (text.empty()) return;
    std::string* field = nullptr;
    if (tag == "ST") field = &info->title;
    else if (tag == "AN") field = &info->artist;
    else if (tag == "SW") field = &info->composer;
    else if (tag == "WW") field = &info->lyricist;
    else if (tag == "AW") field = &info->arranger;
    else if (tag == "CR") field = &info->copyright;
    else if (tag == "CA") field = &info->genre;
    else if (tag == "VN") field = &info->vendor;
    else if (tag == "CN") field = &info->carrier;
    else if (tag == "MI") field = &info->management;
    else if (tag == "CD") field = &info->created;
    else if (tag == "UD") field = &info->revised;
    if (field != nullptr && field->empty()) *field = text;
}

// The HV channel of a score track: the CH record of the HV setup (Mthv / Mhvs), or -1.
int hvChannel(const smaf::Chunk& track) {
    const smaf::Chunk* hv = track.child(smaf::id::kHv);
    if (hv == nullptr) return -1;
    const smaf::Chunk* setup = hv->child(smaf::chunkId('M', 'h', 'v', 's'));
    if (setup == nullptr) return -1;
    const std::vector<std::uint8_t>& d = setup->data;
    std::size_t p = 0;
    while (p + 4 <= d.size()) {
        const std::size_t n = ((std::size_t)d[p + 2] << 8) | d[p + 3];
        if (p + 4 + n > d.size()) break;
        if (d[p] == 'C' && d[p + 1] == 'H' && n == 1) return d[p + 4];
        p += 4 + n;
    }
    return -1;
}

struct Counts {
    std::size_t prerollNotes = 0, afterStop = 0, zeroGate = 0, monoCut = 0, ignored = 0, undecodable = 0;
};

}  // namespace

Song importSmaf(ByteSpan data, const SmafImportOptions& options, Findings* findings) {
    Findings sink;
    Findings& fin = findings != nullptr ? *findings : sink;

    auto source = std::make_shared<SourceFile>();
    source->bytes = data.copy();
    source->file = smaf::read(data, &fin);
    const smaf::File& file = source->file;
    if (!file.valid) {
        fin.error("convert.smaf.not_smaf", "the file is not a SMAF file");
        return makeEmptySong(Target());
    }
    const smaf::GenerationInfo gen = smaf::generation(file);
    if (gen.generation == smaf::Generation::Unknown || gen.generation == smaf::Generation::Phrase) {
        fin.error("convert.smaf.unsupported", gen.generation == smaf::Generation::Phrase ? "a SMAF Phrase file has no song to open" : "the generation of the file cannot be told: " + gen.why);
        return makeEmptySong(Target());
    }
    source->generation = gen.generation;

    const smaf::Chunk* cnti = file.find(smaf::id::kContents);
    const smaf::ContentsInfo contents = cnti != nullptr ? smaf::decodeContentsInfo(ByteSpan(cnti->data)) : smaf::ContentsInfo();
    source->contentsType = contents.contentsType;

    // the score tracks of the generation
    Findings seqFindings;
    const std::vector<smaf::ScoreTrack> scores = smaf::readScoreTracks(file, &seqFindings);
    std::vector<const smaf::ScoreTrack*> used;
    const int wanted = smaf::scoreTrackNumber(gen.generation);
    for (const smaf::ScoreTrack& t : scores) {
        const bool take = gen.generation == smaf::Generation::MA2 ? (t.number >= 1 && t.number <= 4) : t.number == wanted;
        if (!take || !t.hasSequence) continue;
        // a track number that occurs twice: the later track counts (smaf-container.md 3)
        bool replaced = false;
        for (const smaf::ScoreTrack*& u : used)
            if (u->number == t.number) {
                u = &t;
                replaced = true;
            }
        if (!replaced) used.push_back(&t);
    }
    for (const Finding& f : seqFindings.all())
        if (f.severity != Severity::Note) fin.add(f.severity, f.code, f.detail);

    Target target;
    target.chip = chipOf(gen.generation);
    if (!used.empty()) {
        const int ms = smaf::timebaseMs(used[0]->header.timebaseD);
        target.timebaseMs = (std::uint8_t)(ms > 0 && ms < 256 ? ms : 4);
        target.compress = used[0]->header.formatType == smaf::kFormatCompressed;
    }
    if (target.chip == Chip::MA3 && (contents.contentsType & 0x0F) == 3) target.fmMode = 1;
    Song song = makeEmptySong(target);
    const int channelTotal = (int)song.channels.size();
    const bool handy = target.chip == Chip::MA1 || target.chip == Chip::MA2;
    bool hasAudioTrack = false;
    if (handy)
        for (const smaf::Chunk& c : file.chunks)
            if (c.container && c.hasPrefix(smaf::id::kAudioTrack) && c.number() == 0) hasAudioTrack = true;
    if (used.empty() && !hasAudioTrack) fin.warn("convert.smaf.no_score", "the file has no score track for " + std::string(chipName(target.chip)) + "; only what else it holds was kept");

    // contents information: the data channels (one language each) first, then the CNTI options
    source->codeType = contents.codeType;
    bool haveText = false;
    if (const smaf::Chunk* opda = file.find(smaf::id::kOptional)) {
        for (const smaf::Chunk& c : opda->children) {
            if (!c.hasPrefix(smaf::id::kDataChannel) || c.number() == smaf::code::kBinary) continue;
            const smaf::DataChannel ch = smaf::decodeDataChannel(c);
            if (!haveText) source->codeType = ch.codeType;
            haveText = true;
            for (const smaf::DataRecord& r : ch.records) {
                std::string text;
                smaf::decodeText(ch.codeType, ByteSpan(r.value), &text);
                infoFromTag(&song.info, r.tag, text);
            }
        }
    }
    for (const smaf::OptionRecord& r : contents.options) {
        if (r.tag == "L2" || r.tag == "M2") continue;
        std::string text;
        contents.text(r.tag, &text);
        infoFromTag(&song.info, r.tag, text);
    }
    if (handy) {
        // SSC-MA1's three states (smaf-container.md 4.4); the bits of the later tools are not known
        song.info.copyAllowed = contents.copyStatus == 0;
        song.info.saveAllowed = contents.copyStatus != 3;
    }

    // voices of the setup data. A wave ID holds one wave: of several messages for one ID the last counts, as the
    // chip loads them one after the other, and only that one becomes a sample (the others stay bytes of the setup),
    // so a file of very many wave messages makes at most 128 samples.
    std::map<int, std::size_t> sampleOfWave;                         // wave ID: index into song.samples
    std::map<int, std::pair<std::size_t, std::size_t>> messageOfWave;  // wave ID: (track, message) that gives it
    std::size_t waveRepeats = 0;
    std::map<std::size_t, Sample> pendingWaves;  // index into song.samples: the wavetable wave to be decoded there
    // A sound of the file is decoded to be heard and edited here: at most kMaxSoundValues 16-bit values each and
    // kMaxSongSoundValues in all, so that a file of 64 MB cannot make the import take hundreds of megabytes (4-bit
    // ADPCM decodes to four times its bytes). A longer sound keeps only its bytes: the file plays it and is saved
    // with it as it was, but it cannot be edited here.
    const std::uint64_t kMaxSoundValues = 8u * 1024 * 1024;       // 16 MB: 17 minutes at 8 kHz, 95 s of 44.1 kHz stereo
    const std::uint64_t kMaxSongSoundValues = 24u * 1024 * 1024;  // 48 MB
    std::uint64_t decodedValues = 0;
    std::size_t notDecoded = 0;
    auto mayDecode = [&](const audio::WaveDescription& d, std::size_t bytes) {
        const std::uint64_t values = (std::uint64_t)audio::waveFramesInBytes(d, bytes) * (std::uint64_t)(d.channels == 2 ? 2 : 1);
        if (values > kMaxSoundValues || decodedValues + values > kMaxSongSoundValues) {
            notDecoded++;
            return false;
        }
        decodedValues += values;
        return true;
    };
    for (const smaf::ScoreTrack* t : used) {
        SourceTrack st;
        st.chunkIndex = t->chunkIndex;
        st.number = t->number;
        st.format = t->header.formatType;
        st.status = t->header.status;
        st.channelCount = (int)t->channels.size();
        st.firstChannel = handy && t->number >= 1 ? (t->number - 1) * 4 : 0;
        const smaf::Chunk& chunk = file.chunks[t->chunkIndex];
        if (const smaf::Chunk* su = chunk.lastChild(smaf::id::kSetup)) {
            st.hasSetup = true;
            const ByteSpan block(su->data);
            const std::vector<smaf::SetupMessage> msgs = smaf::splitSetup(block, handy ? smaf::SetupFormat::HandyPhone : smaf::SetupFormat::MobileStandard);
            if (!msgs.empty() && msgs.back().kind == smaf::SetupKind::Rest)
                fin.note("convert.smaf.setup_many", "the setup data of " + smaf::chunkIdText(chunk.id) + " has more than " + std::to_string(smaf::kMaxSetupMessages) +
                                                        " messages; the rest is kept as bytes, without its voices and waves in the song");
            for (const smaf::SetupMessage& m : msgs) {
                SourceSetupMessage sm;
                sm.bytes = block.sub(m.offset, m.size).copy();
                if (m.kind == smaf::SetupKind::Voice) {
                    Voice v;
                    Findings vf;
                    if (smaf::decodeVoiceMessage(ByteSpan(sm.bytes), &v, &vf)) {
                        sm.voice = (int)song.voices.size();
                        song.voices.push_back(std::make_shared<const Voice>(v));
                    }
                } else if (m.kind == smaf::SetupKind::Wave) {
                    smaf::WaveMessage w;
                    Findings wf;
                    if (smaf::decodeWaveMessage(ByteSpan(sm.bytes), &w, &wf)) {
                        Sample s;
                        s.name = "Wave " + std::to_string(w.id);
                        s.use = Sample::Use::VoiceWave;
                        s.waveNumber = w.id;
                        s.fileWave = std::move(w.samples);
                        s.fileHeader = {w.flags};
                        // the sample is made when the voices are known (below); its place is kept now
                        const auto slot = sampleOfWave.find(w.id);
                        if (slot == sampleOfWave.end()) {
                            sm.sample = (int)song.samples.size();
                            sampleOfWave[w.id] = song.samples.size();
                            song.samples.push_back(nullptr);
                        } else {
                            waveRepeats++;
                            sm.sample = (int)slot->second;
                        }
                        pendingWaves[(std::size_t)sm.sample] = std::move(s);
                        messageOfWave[w.id] = std::make_pair(source->tracks.size(), st.setup.size());
                    }
                }
                st.setup.push_back(std::move(sm));
            }
        }
        source->tracks.push_back(std::move(st));

        // stream waves (Mtsp; the last chunk of a wave number counts, as the engines play it: smaf-audio.md 3.3)
        if (const smaf::Chunk* sp = chunk.lastChild(smaf::id::kStreamPcm)) {
            std::set<int> seen;
            const std::size_t firstStream = song.samples.size();
            // a wave of 20 ms or less is skipped by the engines, so an earlier chunk of its number plays instead
            auto playable = [](const smaf::Chunk& w) {
                audio::StreamWaveHeader h;
                audio::WaveDescription d;
                if (!audio::parseStreamWaveHeader(ByteSpan(w.data), &h) || !audio::headerToDescription(h, &d)) return false;
                return (std::uint64_t)audio::waveFramesInBytes(d, w.data.size() - 3) * 50 > d.rate;  // 64 bits: a wave of 86 M frames wrapped
            };
            std::set<int> withPlayable;
            for (const smaf::Chunk& w : sp->children)
                if (w.hasPrefix(smaf::chunkId3("Mwa", 0)) && playable(w)) withPlayable.insert(w.number());
            for (std::size_t wi = sp->children.size(); wi-- > 0;) {
                const smaf::Chunk& w = sp->children[wi];
                const int n = w.number();
                if (!w.hasPrefix(smaf::chunkId3("Mwa", 0)) || n < 1 || n > 32) continue;
                if (withPlayable.count(n) != 0 && !playable(w)) continue;
                if (!seen.insert(n).second) continue;
                Sample s;
                s.name = "Sound " + std::to_string(n);
                s.use = Sample::Use::StreamWave;
                s.waveNumber = n;
                audio::StreamWaveHeader h;
                Findings wf;
                if (audio::parseStreamWaveHeader(ByteSpan(w.data), &h)) {
                    s.fileHeader.assign(w.data.begin(), w.data.begin() + 3);
                    s.fileWave.assign(w.data.begin() + 3, w.data.end());
                    if (audio::headerToDescription(h, &s.fileDescription)) {
                        if (mayDecode(s.fileDescription, s.fileWave.size())) s.sound = audio::decodeWave(ByteSpan(s.fileWave), s.fileDescription, &wf);
                        s.coding = s.fileDescription.coding;
                        s.rate = s.fileDescription.rate;
                        s.stereo = s.fileDescription.channels == 2;
                    }
                } else {
                    s.fileHeader = w.data;  // shorter than a header: kept as it was
                }
                song.samples.insert(song.samples.begin() + (std::ptrdiff_t)firstStream, std::make_shared<const Sample>(std::move(s)));  // file order
            }
        }
    }
    // a wave message that a later one of its ID replaced is kept as bytes
    for (std::size_t ti = 0; ti < source->tracks.size(); ti++)
        for (std::size_t mi = 0; mi < source->tracks[ti].setup.size(); mi++) {
            SourceSetupMessage& sm = source->tracks[ti].setup[mi];
            if (sm.sample < 0 || pendingWaves.count((std::size_t)sm.sample) == 0) continue;
            const auto holder = messageOfWave.find(pendingWaves[(std::size_t)sm.sample].waveNumber);
            if (holder == messageOfWave.end() || holder->second != std::make_pair(ti, mi)) sm.sample = -1;
        }
    if (waveRepeats > 0)
        fin.note("convert.smaf.wave_repeated", std::to_string(waveRepeats) + " wave " + (waveRepeats == 1 ? "message names" : "messages name") +
                                                   " a wave ID an earlier one has; the last of each ID is the one the chip keeps, the others stay as they are");
    // the waves of wavetable voices: their format and rate are the voice's (MODE, Fs), the first voice that plays the
    // wave, looked up by wave ID (a scan of every voice for every wave made a file of many of both take minutes)
    std::map<int, const Voice*> voiceOfWave;
    for (const std::shared_ptr<const Voice>& v : song.voices)
        if (v && (v->kind == VoiceKind::Wave || v->kind == VoiceKind::AlWave) && !v->wave.rom) voiceOfWave.insert(std::make_pair((int)v->wave.waveId, v.get()));
    for (auto& pending : pendingWaves) {
        Sample& s = pending.second;
        s.fileDescription.coding = audio::WaveCoding::Adpcm4;
        s.fileDescription.rate = 8000;
        const auto found = voiceOfWave.find(s.waveNumber);
        if (found != voiceOfWave.end()) {
            const Voice* v = found->second;
            audio::WaveCoding c;
            if (audio::wavetableModeToCoding(v->wave.mode, &c)) s.fileDescription.coding = c;
            if (v->wave.fs > 0) s.fileDescription.rate = v->wave.fs;
        }
        Findings wf;
        if (mayDecode(s.fileDescription, s.fileWave.size())) s.sound = audio::decodeWave(ByteSpan(s.fileWave), s.fileDescription, &wf);
        // the loop of the first voice that plays it (LP to EP), as the sample's loop: edits move it with the sound,
        // and the exporter gives it back to the voices (smaf_export.cpp fitWaveVoice). Yamaha's files end a wave at
        // EP up to its length, one past the last frame, which a loop of the sound cannot hold.
        if (found != voiceOfWave.end() && s.sound.frames() > 0) {
            const std::uint32_t last = (std::uint32_t)s.sound.frames() - 1;
            const audio::Loop l{std::min<std::uint32_t>(found->second->wave.loop, last), std::min<std::uint32_t>(found->second->wave.end, last)};
            if (l.start <= l.end) s.sound.loops.push_back(l);
        }
        s.coding = s.fileDescription.coding;
        s.rate = s.fileDescription.rate;
        song.samples[pending.first] = std::make_shared<const Sample>(std::move(s));
    }
    pendingWaves.clear();

    // the play range: MA-5 and MA-7 by the Pro chunk, the others by the seek information (offsets)
    bool fromProfile = false;
    std::uint64_t proStart = 0, proStop = 0;
    if (gen.generation == smaf::Generation::MA5 || gen.generation == smaf::Generation::MA7) {
        if (const smaf::Chunk* opda = file.find(smaf::id::kOptional))
            if (const smaf::Chunk* pro = opda->child(smaf::chunkId3("Pro", 5))) {
                const smaf::Profile p = smaf::decodeProfile(ByteSpan(pro->data));
                if (p.complete && p.start < p.stop) {
                    fromProfile = true;
                    proStart = p.start;
                    proStop = p.stop;
                }
            }
    }

    std::vector<ChanState> chans((std::size_t)channelTotal);
    Counts counts;
    Tick startMs = 0, stopMs = -1, endMs = 0;
    Tick lastEventMs = -1;  // the time of the last event of the pattern
    int speech = -1;
    for (std::size_t ti = 0; ti < used.size(); ti++) {
        const smaf::ScoreTrack& t = *used[ti];
        SourceTrack& st = source->tracks[ti];
        const smaf::Sequence& seq = t.sequence;
        const Tick d = smaf::timebaseMs(t.header.timebaseD) > 0 ? smaf::timebaseMs(t.header.timebaseD) : 4;
        const Tick g = smaf::timebaseMs(t.header.timebaseG) > 0 ? smaf::timebaseMs(t.header.timebaseG) : d;
        const bool hps = t.header.formatType == smaf::kFormatHandyPhone;
        if (!seq.rest.empty() && !seq.ended) counts.undecodable += seq.rest.size();

        // where the track starts and stops
        bool hasStart = false, hasStop = false;
        std::uint64_t startTick = 0, stopTick = 0;
        if (fromProfile) {
            hasStart = proStart > 0;
            startTick = proStart;
            hasStop = true;
            stopTick = proStop;
        } else {
            hasStart = t.hasStart && t.startOnEvent && t.startTick > 0;
            startTick = t.startTick;
            hasStop = t.hasStop && t.stopOnEvent;
            stopTick = t.stopTick;
        }
        auto preroll = [&](const Event& e) {
            if (!hasStart) return false;
            return fromProfile ? e.tick < startTick : e.offset < t.startOffset;
        };
        auto afterStop = [&](const Event& e) {
            if (!hasStop) return false;
            return fromProfile ? e.tick >= stopTick : e.offset >= t.stopOffset;
        };

        // the end of one pass of this track
        std::uint64_t endTick = seq.lastTick();
        const bool addGate = target.chip == Chip::MA1 || (!hps && !seq.ended);
        if (addGate)
            for (const Event& e : seq.events)
                if (e.kind == EventKind::Note && e.tick + e.gate > endTick) endTick = e.tick + e.gate;
        // a stop point at the end of the pass is kept too: written back, the file has it again
        if (hasStop && (stopTick < endTick || (!fromProfile && stopTick == endTick))) stopMs = std::max<Tick>(stopMs, std::min<Tick>((Tick)stopTick * d, kMaxTick));
        endMs = std::max<Tick>(endMs, std::min<Tick>((Tick)endTick * d, kMaxTick));
        if (hasStart) startMs = std::max<Tick>(startMs, std::min<Tick>((Tick)startTick * d, kMaxTick));

        auto channelOf = [&](const Event& e) { return st.firstChannel + (int)e.channel; };

        // first notes
        for (const Event& e : seq.events) {
            if (e.kind != EventKind::Note || e.gate == 0 || preroll(e) || afterStop(e)) continue;
            const int c = channelOf(e);
            if (c < channelTotal) chans[(std::size_t)c].firstNote = std::min(chans[(std::size_t)c].firstNote, (Tick)e.tick * d);
        }

        for (const Event& e : seq.events)
            if (e.kind == EventKind::Nop) st.nops.push_back(e.tick);
        st.timebase = t.header.timebaseD;

        // phrase and other seek records: the events their offsets point at, as places in SourceFile::order (every
        // event but the end mark goes there, below, in sequence order)
        {
            const std::size_t orderBase = source->order.size();
            // The event at each offset, and the time the offset names (the tick before that event's duration), looked
            // up once: a scan of the whole sequence for every seek record, and of every record for each tag, made a
            // file of thousands of records and a long sequence take minutes to open.
            struct At {
                std::int64_t event;  // a place in SourceFile::order; -1 the end mark
                std::uint64_t tick;
            };
            std::map<std::uint32_t, At> byOffset;
            {
                std::size_t n = 0;
                for (const Event& e : seq.events) {
                    const std::uint64_t before = e.tick >= e.duration ? e.tick - e.duration : 0;
                    if (e.kind == EventKind::EndOfSequence) {
                        byOffset.insert(std::make_pair(e.offset, At{-1, before}));
                        break;
                    }
                    byOffset.insert(std::make_pair(e.offset, At{(std::int64_t)(orderBase + n), before}));
                    n++;
                }
            }
            auto eventAt = [&](std::uint32_t offset, std::uint64_t* tick) -> std::int64_t {
                const auto it = byOffset.find(offset);
                if (it == byOffset.end()) return -2;
                *tick = it->second.tick;
                return it->second.event;
            };
            // the first phrase record of each tag, as SeekInfo::phrase finds it
            std::map<std::string, std::pair<std::uint32_t, std::uint32_t>> phraseOf;
            for (const smaf::SeekRecord& r : t.seek.records) {
                if (!r.colon || r.value.size() != 8 || phraseOf.count(r.tag) != 0) continue;
                // this record is the first of its tag: read it alone, as SeekInfo::phrase reads it
                smaf::SeekInfo one;
                one.records.push_back(r);
                std::uint32_t a = 0, b = 0;
                if (one.phrase(r.tag, &a, &b)) phraseOf[r.tag] = std::make_pair(a, b);
            }
            if (t.hasStart) st.startEvent = eventAt(t.startOffset, &st.startTick);
            if (t.hasStop) st.stopEvent = eventAt(t.stopOffset, &st.stopTick);
            for (const smaf::SeekRecord& r : t.seek.records) {
                if (r.tag == "st" || r.tag == "sp") continue;
                SourceSeek s;
                s.record = r;
                std::uint32_t a = 0, b = 0;
                const auto found = phraseOf.find(r.tag);
                s.phrase = found != phraseOf.end();
                if (s.phrase) {
                    a = found->second.first;
                    b = found->second.second;
                }
                if (s.phrase) {
                    s.event[0] = eventAt(a, &s.tick[0]);
                    s.event[1] = eventAt(b, &s.tick[1]);
                }
                st.seek.push_back(s);
            }
        }

        for (const Event& e : seq.events) {
            if (e.kind == EventKind::EndOfSequence) continue;
            source->order.push_back(sourceEventKey(e, e.kind == EventKind::Exclusive ? st.firstChannel : channelOf(e)));
            source->withVelocity.push_back(e.kind == EventKind::Note && e.hasVelocity);
            if (e.kind == EventKind::Nop) continue;
            if (afterStop(e)) {
                counts.afterStop++;
                continue;
            }
            const bool pre = preroll(e);
            // an event before the start point keeps its time: written back before the start point, it is set up as before
            // held to kMaxTick, the limit every time of a song keeps (model/time.h): durations of 2^28 steps of 50 ms
            // added up to ticks far past it, and code that works in raw ticks went wrong
            const Tick at = std::min<Tick>((Tick)e.tick * d, kMaxTick);
            const int c = channelOf(e);
            if (e.kind == EventKind::Exclusive) {
                RawEvent r;
                r.tick = at;
                r.bytes.push_back(0xF0);
                r.bytes.insert(r.bytes.end(), e.bytes.begin(), e.bytes.end());
                if (st.firstChannel < channelTotal) chans[(std::size_t)st.firstChannel].raw.push_back(r);
                continue;
            }
            if (c >= channelTotal) continue;
            ChanState& s = chans[(std::size_t)c];
            // the channel's starting state: what is set before the start point or before its first note. A change at
            // the tick of the first note, once playing, stays an event: a level change made as a note starts
            // sounds different from one made earlier (measured, conversion.md 5.2)
            const bool starting = pre || at < s.firstNote || at == 0;
            switch (e.kind) {
                case EventKind::Note: {
                    if (pre) { counts.prerollNotes++; break; }
                    if (e.gate == 0) { counts.zeroGate++; break; }
                    Note n;
                    n.start = at;
                    n.length = std::min<Tick>((Tick)e.gate * g, kMaxTick - at);
                    if (n.length < 1) n.length = 1;
                    n.key = (std::uint8_t)(e.key & 0x7F);
                    n.velocity = hps ? 127 : (std::uint8_t)std::max(1, e.velocity & 0x7F);
                    s.notes.push_back(n);
                    break;
                }
                case EventKind::BankSelect:
                    s.bankMsb = e.value;
                    s.bankMsbAt = at;
                    break;
                case EventKind::ProgramChange: {
                    s.sawProgram = true;
                    const VoiceRef v = resolveVoice(song, hps, s.bankMsb, s.bankLsb, e.value & 0x7F);
                    if (starting) {
                        s.voice = v;
                        SourceStateEvent se;
                        se.field = SourceStateEvent::Voice;
                        se.ms = at;
                        se.voice = v;
                        se.bankMsbMs = s.bankMsbAt;
                        se.bankLsbMs = s.bankLsbAt;
                        s.stateEvents.push_back(se);
                    } else {
                        VoiceChange vc;
                        vc.tick = at;
                        vc.voice = v;
                        s.voiceChanges.push_back(vc);
                    }
                    break;
                }
                case EventKind::Controller: {
                    if (e.shortForm && e.value == 0xFF) break;  // a step that changes nothing
                    const int v = e.value & 0x7F;
                    switch (e.number & 0x7F) {
                        case 0:
                            s.bankMsb = v;
                            s.bankMsbAt = at;
                            break;
                        case 32:
                            s.bankLsb = v;
                            s.bankLsbAt = at;
                            break;
                        case 7:
                            if (starting) {
                                s.volume = v;
                                s.stateEvent(SourceStateEvent::Volume, at, v);
                            }
                            else s.lanes.add(kControlVolume, at, v);
                            break;
                        case 10:
                            if (starting) {
                                s.pan = v;
                                s.stateEvent(SourceStateEvent::Pan, at, v);
                            }
                            else s.lanes.add(kControlPan, at, v);
                            break;
                        case 11:
                            if (starting) {
                                s.expression = v;
                                s.stateEvent(SourceStateEvent::Expression, at, v);
                            }
                            else s.lanes.add(kControlExpression, at, v);
                            break;
                        case 101: s.rpnMsb = v; break;
                        case 100: s.rpnLsb = v; break;
                        case 6:
                            s.dataMsb = v;
                            if (s.rpnMsb == 0 && s.rpnLsb == 0) {
                                const int range = std::min(v, 24);
                                if (starting) {
                                s.bendRange = range;
                                s.stateEvent(SourceStateEvent::BendRange, at, range);
                            }
                                else s.lanes.add(kControlBendRange, at, range);
                            } else if (s.rpnMsb == 0 && s.rpnLsb == 1) {
                                s.lanes.add(kControlFineTune, at, ((s.dataMsb << 7) | s.dataLsb) - 8192);
                            } else if (s.rpnMsb == 0 && s.rpnLsb == 2) {
                                s.lanes.add(kControlCoarseTune, at, v - 64);
                            } else {
                                counts.ignored++;
                            }
                            break;
                        case 38:
                            s.dataLsb = v;
                            if (s.rpnMsb == 0 && s.rpnLsb == 1) s.lanes.add(kControlFineTune, at, ((s.dataMsb << 7) | s.dataLsb) - 8192);
                            else counts.ignored++;
                            break;
                        default: s.lanes.add((ControlId)(e.number & 0x7F), at, v); break;
                    }
                    break;
                }
                case EventKind::PitchBend:
                    if (hps) counts.ignored++;  // the library ignores it (smaf-sequence.md 4.2)
                    else s.lanes.add(kControlPitchBend, at, e.bend14() - 8192);
                    break;
                case EventKind::ChannelPressure:
                    s.lanes.add(kControlChannelPressure, at, e.value & 0x7F);
                    break;
                case EventKind::KeyPressure:
                    counts.ignored++;
                    break;
                case EventKind::OctaveShift: {
                    // already in the keys of the notes; kept for writing the track again (SourceTrack::shifts)
                    SourceShift sh;
                    sh.tick = e.tick;
                    sh.channel = e.channel;
                    sh.value = e.value;
                    st.shifts.push_back(sh);
                    break;
                }
                case EventKind::Raw: {
                    RawEvent r;
                    r.tick = at;
                    r.bytes = e.bytes;
                    s.raw.push_back(r);
                    break;
                }
                default:
                    break;
            }
        }
        if (!hps && st.channelCount > 0) {
            const int hv = hvChannel(file.chunks[t.chunkIndex]);
            if (hv >= 0 && hv < st.channelCount) speech = st.firstChannel + hv;
        }

        // channel flags from the header
        for (int k = 0; k < (int)t.channels.size() && st.firstChannel + k < channelTotal; k++) {
            Channel& ch = song.channels[(std::size_t)(st.firstChannel + k)];
            const smaf::ChannelStatus& cs = t.channels[(std::size_t)k];
            ch.lamp = cs.led;
            ch.motor = cs.vibration;
            ch.followsKey = cs.keyControl != 1;
        }
    }

    // The audio track of MA-1 and MA-2 (ATR number 0, smaf-audio.md 2): its waves become samples, its wave events
    // notes of a channel with the role Audio (key: keyForWave), its volume the channel's volume.
    int audioChannel = -1;
    if (handy) {
        for (std::size_t i = 0; i < file.chunks.size(); i++) {
            const smaf::Chunk& c = file.chunks[i];
            if (!c.container || !c.hasPrefix(smaf::id::kAudioTrack) || c.number() != 0 || c.data.size() < 6) continue;
            source->audioTrack = (std::int64_t)i;
        }
    }
    if (source->audioTrack >= 0) {
        const smaf::Chunk& atr = file.chunks[(std::size_t)source->audioTrack];
        const audio::AudioTrackWaveType wt = audio::parseAudioTrackWaveType(atr.data[2], atr.data[3]);
        // what the engines refuse (smaf-audio.md 2.1): written again from the song, such a file changes
        if (!audio::audioTrackPlayable(wt)) fin.warn("convert.smaf.audio_unplayable", "the audio track's wave type is one no Yamaha engine plays");
        if (atr.data[4] != atr.data[5]) fin.warn("convert.smaf.audio_timebase", "the audio track's two time bases differ, which the engines refuse");
        const smaf::Chunk* atsq = atr.lastChild(smaf::chunkId('A', 't', 's', 'q'));
        if (atsq == nullptr || atsq->data.empty()) fin.warn("convert.smaf.audio_no_sequence", "the audio track has no sequence, which the engines refuse");
        audio::WaveDescription desc;
        desc.coding = audio::WaveCoding::Adpcm4;
        desc.channels = 1;
        desc.rate = audio::audioTrackRate(wt.rateCode) != 0 ? audio::audioTrackRate(wt.rateCode) : 8000;
        std::set<int> seen;
        for (const smaf::Chunk& w : atr.children) {
            const int n = w.number();
            if (!w.hasPrefix(smaf::chunkId3("Awa", 0)) || n < 1 || n > 62 || !seen.insert(n).second) continue;  // the first of a number counts
            Sample s;
            s.name = "Sound " + std::to_string(n);
            s.use = Sample::Use::AudioTrackWave;
            s.waveNumber = n;
            s.fileWave = w.data;
            s.fileHeader = {atr.data[2], atr.data[3]};
            s.fileDescription = desc;
            s.coding = desc.coding;
            s.rate = desc.rate;
            Findings wf;
            if (mayDecode(desc, w.data.size())) s.sound = audio::decodeAudioTrackWave(ByteSpan(w.data), wt, &wf);
            song.samples.push_back(std::make_shared<const Sample>(std::move(s)));
        }
        // the channel that holds the wave events: channel 10 when the score leaves it free, else the last free one
        auto isFree = [&](int i) { return chans[(std::size_t)i].notes.empty() && chans[(std::size_t)i].lanes.lanes.empty() && chans[(std::size_t)i].raw.empty(); };
        if (channelTotal > 9 && isFree(9)) audioChannel = 9;
        for (int i = channelTotal - 1; audioChannel < 0 && i >= 0; i--)
            if (isFree(i)) audioChannel = i;
        const smaf::Chunk* sq = atr.lastChild(smaf::chunkId('A', 't', 's', 'q'));
        if (audioChannel < 0) {
            fin.note("convert.smaf.audio_no_channel", "every channel is used by the score, so the audio track's wave events stay as the file has them (its waves are the tune's sounds)");
        } else if (sq != nullptr) {
            ChanState& s = chans[(std::size_t)audioChannel];
            s.volume = 99;  // the audio track's default (smaf-audio.md 2.3)
            const Tick d = smaf::timebaseMs(atr.data[4]) > 0 ? smaf::timebaseMs(atr.data[4]) : 4;
            const Tick g = smaf::timebaseMs(atr.data[5]) > 0 ? smaf::timebaseMs(atr.data[5]) : d;
            const smaf::Sequence aseq = smaf::decodeSequence(ByteSpan(sq->data), smaf::kFormatHandyPhone);
            Tick firstNote = kNoNote;
            for (const Event& e : aseq.events)
                if (e.kind == EventKind::Note && e.channel == 0 && e.gate > 0) firstNote = std::min(firstNote, (Tick)e.tick * d);
            std::uint64_t endTick = aseq.lastTick();
            endMs = std::max<Tick>(endMs, (Tick)endTick * d);
            if (used.empty()) {
                // an audio-only file: the play range and time base are the audio track's
                target.timebaseMs = (std::uint8_t)d;
                song.target.timebaseMs = (std::uint8_t)d;
                if (const smaf::Chunk* asp = atr.lastChild(smaf::chunkId('A', 's', 'p', 'I'))) {
                    const smaf::SeekInfo si = smaf::decodeSeekInfo(ByteSpan(asp->data));
                    std::uint32_t off = 0;
                    for (const Event& e : aseq.events) {
                        const std::uint64_t before = e.tick >= e.duration ? e.tick - e.duration : 0;
                        if (si.point("st", &off) && e.offset == off && before > 0) startMs = std::max<Tick>(startMs, (Tick)before * d);
                        if (si.point("sp", &off) && e.offset == off) stopMs = std::max<Tick>(stopMs, (Tick)before * d);
                    }
                }
            }
            for (const Event& e : aseq.events) {
                const Tick at = (Tick)e.tick * d;
                if (e.kind == EventKind::Note) {
                    if (e.channel != 0 || e.gate == 0) {
                        counts.ignored++;  // only channel 0 sounds; gate 0 is no wave
                        continue;
                    }
                    const int wave = (e.block & 3) * 16 + (e.keyInBlock & 15);
                    const int key = keyForWave(Sample::Use::AudioTrackWave, wave);
                    if (key < 0) {
                        counts.ignored++;
                        continue;
                    }
                    Note n;
                    n.start = at;
                    n.length = (Tick)e.gate * g;
                    n.key = (std::uint8_t)key;
                    n.velocity = 127;
                    s.notes.push_back(n);
                } else if (e.kind == EventKind::Controller && e.channel == 0 && (e.number & 0x7F) == 7 && !(e.shortForm && e.value == 0xFF)) {
                    const int v = e.value & 0x7F;
                    if (at < firstNote || at == 0) {
                        s.volume = v;
                        s.stateEvent(SourceStateEvent::Volume, at, v);
                    } else {
                        s.lanes.add(kControlVolume, at, v);
                    }
                } else if (e.kind != EventKind::Nop && e.kind != EventKind::EndOfSequence) {
                    counts.ignored++;  // pan, expression, bend and exclusives of the audio track change nothing
                }
            }
        }
    }

    // A HandyPhone channel plays one note at a time: a note sounds until the next one of its channel starts. The
    // notes keep the gate times the file gives them (written back, the file sounds as before; measured, conversion.md
    // 5.2); the overlaps are only counted.
    if (handy) {
        for (ChanState& s : chans) {
            std::vector<Note> sorted = s.notes;
            std::stable_sort(sorted.begin(), sorted.end(), [](const Note& a, const Note& b) { return a.start < b.start; });
            for (std::size_t i = 0; i + 1 < sorted.size(); i++)
                if (sorted[i].end() > sorted[i + 1].start) counts.monoCut++;
        }
    }

    if (counts.prerollNotes != 0) fin.note("convert.smaf.preroll_notes", std::to_string(counts.prerollNotes) + " notes before the start point are not played and were dropped");
    if (counts.afterStop != 0) fin.note("convert.smaf.after_stop", std::to_string(counts.afterStop) + " events after the stop point are never played and were dropped");
    if (counts.zeroGate != 0) fin.note("convert.smaf.zero_gate", std::to_string(counts.zeroGate) + " notes with a gate time of 0 are not played and were dropped");
    if (counts.monoCut != 0) fin.note("convert.smaf.mono_overlap", std::to_string(counts.monoCut) + " notes overlap the next note of their channel; a HandyPhone channel plays one note at a time, so they sound only until the next one starts");
    if (counts.ignored != 0) fin.note("convert.smaf.ignored_events", std::to_string(counts.ignored) + " events the engine ignores were dropped");
    if (counts.undecodable != 0) fin.warn("convert.smaf.undecodable", std::to_string(counts.undecodable) + " bytes of sequence data form no event and were not imported");

    // the song
    auto pattern = std::make_shared<Pattern>();
    pattern->name = song.info.title.empty() ? "Tune" : song.info.title;
    pattern->parts.resize((std::size_t)channelTotal);
    for (int i = 0; i < channelTotal; i++) {
        ChanState& s = chans[(std::size_t)i];
        Channel& ch = song.channels[(std::size_t)i];
        ch.voice = s.voice;
        ch.volume = (std::uint8_t)s.volume;
        ch.pan = (std::uint8_t)s.pan;
        ch.expression = (std::uint8_t)s.expression;
        ch.bendRange = (std::uint8_t)s.bendRange;
        source->stateEvents.push_back(s.stateEvents);
        if (handy) {
            const Voice* v = ch.voice.source == VoiceRef::Source::Song ? song.voices[(std::size_t)ch.voice.voice].get() : nullptr;
            if (v != nullptr && v->isDrum()) ch.role = ChannelRole::Drums;
        } else if (target.chip == Chip::MA7 && i >= 16) {
            ch.role = ChannelRole::Audio;
        } else if (ch.voice.bankMsb == 0x7D && ch.voice.source == VoiceRef::Source::Preset) {
            ch.role = ChannelRole::Drums;
        } else if (i % 16 == 9 && !(ch.voice.source == VoiceRef::Source::Song || ch.voice.bankMsb == 0x7C)) {
            ch.role = ChannelRole::Drums;
        }
        if (i == speech) ch.role = ChannelRole::Speech;
        if (i == audioChannel) {
            ch.role = ChannelRole::Audio;
            ch.followsKey = false;
        }
        // a drum-bank channel whose every note starts a stream wave is the tune's sound channel
        if (!handy && ch.role == ChannelRole::Drums && !s.notes.empty()) {
            bool stream = false;
            for (const std::shared_ptr<const Sample>& smp : song.samples)
                if (smp && smp->use == Sample::Use::StreamWave) stream = true;
            for (const Note& n : s.notes)
                if (waveForKey(Sample::Use::StreamWave, n.key) < 0) stream = false;
            if (stream) ch.role = ChannelRole::Audio;
        }
        auto part = std::make_shared<Part>();
        part->notes = std::move(s.notes);
        part->lanes = std::move(s.lanes.lanes);
        part->voiceChanges = std::move(s.voiceChanges);
        part->raw = std::move(s.raw);
        normalize(*part);
        if (!part->empty()) pattern->parts[(std::size_t)i] = part;
    }
    // A note still sounding at the end of the pass keeps its length, and an event on the last tick stays in the
    // pattern (whose end is exclusive): the pattern runs on past the pass, and the stop point says where the pass
    // ends (conversion.md 1.7).
    Tick noteEnd = 0;
    for (const std::shared_ptr<const Part>& p : pattern->parts) {
        if (p == nullptr) continue;
        for (const Note& n : p->notes) {
            noteEnd = std::max(noteEnd, n.end());
            lastEventMs = std::max(lastEventMs, n.start);
        }
        for (const ControlLane& l : p->lanes)
            for (const ControlPoint& q : l.points) lastEventMs = std::max(lastEventMs, q.tick);
        for (const VoiceChange& v : p->voiceChanges) lastEventMs = std::max(lastEventMs, v.tick);
        for (const RawEvent& r : p->raw) lastEventMs = std::max(lastEventMs, r.tick);
    }
    pattern->length = std::min<Tick>(std::max(std::max(endMs, noteEnd), lastEventMs + 1), kMaxTick);
    song.patterns[0] = pattern;
    song.markers.start = startMs;
    song.markers.stop = stopMs > startMs ? stopMs : pattern->length > endMs && endMs > startMs ? endMs : -1;

    // The speech scripts (Mthv) and the pictures (GTR) go into the song here, before the snapshot, so that
    // SourceFile::imported holds them too and the exporter can tell an edited script or picture from an unedited one
    // (smaf_media.h). The speech channel's role (Speech) and its start events (the pressure lane) are made above.
    importSmafMedia(file, &song, &fin, source.get());
    if (notDecoded > 0)
        fin.warn("convert.smaf.sound_not_decoded", std::to_string(notDecoded) + (notDecoded == 1 ? " sound is" : " sounds are") +
                                                       " longer than Edifon decodes (16 MB of sound each, 48 MB in all); the file plays " +
                                                       (notDecoded == 1 ? "it" : "them") + " and is saved with " + (notDecoded == 1 ? "it" : "them") +
                                                       " as it was, but " + (notDecoded == 1 ? "it" : "they") + " cannot be heard alone or edited here");
    source->imported = song;
    song.source = source;
    if (options.afterImport) options.afterImport(song);
    return song;
}

}  // namespace edifon::core
