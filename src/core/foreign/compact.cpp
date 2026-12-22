// MFi (.mld, "melo") and Qualcomm's CMF (.pmd, "cmid"): two formats of one family. Up to four tracks of four voices; an
// event is a delta of one byte, then a note (voice and key, gate time, velocity with an octave shift) or FF and a command.
//
// CMF is read by Qualcomm's own description, the Internet Draft draft-atarius-cmf-00 (2004). For MFi none was published:
// its rules are those of polyfon's docs/mfi.md, established there on 1411 files of real phones and against DoCoMo's own
// player library. Where the two differ the code says which it is.
#include <algorithm>
#include <cmath>
#include <map>
#include <memory>
#include <set>

#include "core/convert/text.h"
#include "core/foreign/foreign.h"
#include "core/text/sjis.h"

namespace edifon::core::foreign {

namespace {

const int kPpq = 1920;             // every time base of the formats (6 to 960) divides it
const std::uint64_t kMaxTick = (std::uint64_t)kPpq * 4 * 4000;  // 4000 bars: no ringtone comes near it
const int kMaxSteps = 1000000;
const std::size_t kMaxNotes = 400000;
// ticks a quarter note, by the low four bits of C0..CF; 0: reserved
const int kTimebases[16] = {6, 12, 24, 48, 96, 192, 384, 0, 15, 30, 60, 120, 240, 480, 960, 0};
// the six voices of MFi 1 as the General MIDI programs its players map them to
const int kMfi1Programs[6] = {0, 9, 16, 24, 13, 74};

struct Ev {
    int delta = 0;
    enum Kind : std::uint8_t { Note, Control, Long, Bend, Other } kind = Other;
    std::uint8_t voice = 0, key = 0, gate = 0, velocity = 63, octave = 0;  // Note
    std::uint8_t status = 0xFF, command = 0, value = 0;                     // Control, Long (value: its first byte)
    std::uint16_t bend = 0;                                                 // Bend: CMF's fine pitch bend
};

struct File {
    std::vector<std::vector<Ev>> tracks;
    std::string title, copyright, author;
    bool velocities = false;
    int sounds = 0;    // chunks and packets of recorded sound
    int makers = 0;    // messages for a maker's own sound source
    bool damaged = false;
};

std::string textOf(ByteSpan d) {
    std::size_t n = 0;
    while (n < d.size && d[n] != 0) n++;
    const std::vector<std::uint8_t> bytes(d.data, d.data + n);
    // Japanese phones: Shift-JIS wherever it is that, before any guess
    bool high = false, lossless = true;
    for (std::uint8_t b : bytes) high = high || b >= 0x80;
    if (high) {
        const std::string sjis = text::sjisToUtf8(ByteSpan(bytes), &lossless);
        if (lossless) return sjis;
    }
    return midiTextToUtf8(bytes);
}

void readTrack(ByteSpan d, bool mfi, int noteExtra, int shortExtra, std::size_t* budget, File* out) {
    std::vector<Ev> events;
    ByteReader r(d);
    bool ended = false;
    while (!r.atEnd() && !ended) {
        if (*budget == 0) {
            out->damaged = true;
            break;
        }
        Ev e;
        e.delta = r.u8();
        const int status = r.u8();
        if ((status & 0x3F) != 0x3F) {
            e.kind = Ev::Note;
            e.voice = (std::uint8_t)(status >> 6);
            e.key = (std::uint8_t)(status & 0x3F);
            e.gate = r.u8();
            if (noteExtra > 0) {
                const int v = r.u8();
                e.velocity = (std::uint8_t)(v >> 2);
                e.octave = (std::uint8_t)(v & 3);
                r.skip((std::size_t)noteExtra - 1);
            }
        } else {
            e.status = (std::uint8_t)status;
            e.command = r.u8();
            if (e.command >= 0xF0) {
                const std::size_t n = r.u16be();
                e.kind = Ev::Long;
                e.value = r.peek();
                r.skip(n);
                if (status == 0xFF && !mfi && e.command == 0xF1) out->sounds++;
                if (status == 0xFF && mfi && e.command == 0xFF) out->makers++;
            } else if (e.command >= 0x80) {
                e.kind = Ev::Control;
                e.value = r.u8();
                ended = status == 0xFF && e.command == 0xDF;
            } else if (!mfi && status == 0xFF) {
                // three bits of the voice, thirteen of the bend
                e.kind = Ev::Bend;
                e.voice = (std::uint8_t)((e.command >> 5) & 3);
                e.bend = (std::uint16_t)(((e.command & 0x1F) << 8) | r.u8());
            } else {
                r.skip((std::size_t)(1 + shortExtra));
                if (mfi && status == 0x7F && e.command == 0) out->sounds++;
            }
        }
        if (r.failed()) {
            out->damaged = true;  // cut off inside an event: what came before it counts
            break;
        }
        events.push_back(e);
        (*budget)--;
    }
    if (!ended) out->damaged = true;
    out->tracks.push_back(std::move(events));
}

bool parse(ByteSpan d, bool mfi, File* out) {
    if (d.size < 13) return false;
    ByteReader r(d);
    r.skip(4);
    const std::uint64_t said = (std::uint64_t)r.u32be() + 8;
    std::size_t end = d.size;
    if (said < end) end = std::max<std::size_t>(13, (std::size_t)said);
    else if (said > end) out->damaged = true;
    std::size_t infoEnd = 10u + r.u16be();
    if (infoEnd > end) {
        infoEnd = end;
        out->damaged = true;
    }
    r.seek(13);
    int noteExtra = 0, shortExtra = 0;
    bool haveNote = false, haveExst = false;
    while (r.position() + 6 <= infoEnd) {
        const std::string id((const char*)d.data + r.position(), 4);
        r.skip(4);
        const std::size_t n = r.u16be();
        if (n > infoEnd - r.position()) {
            out->damaged = true;
            break;
        }
        const ByteSpan body = d.sub(r.position(), n);
        r.skip(n);
        if (id == "titl") out->title = textOf(body);
        else if (id == "copy") out->copyright = textOf(body);
        else if (id == "auth") out->author = textOf(body);
        else if (id == "note" && n >= 2 && !haveNote) {
            haveNote = true;
            noteExtra = (body[0] << 8) | body[1];
        } else if (id == "exst" && n >= 2 && mfi && !haveExst) {
            haveExst = true;
            shortExtra = (body[0] << 8) | body[1];
        }
    }
    out->velocities = noteExtra > 0;
    std::size_t budget = kMaxSteps;
    r.seek(infoEnd);
    while (r.position() + 8 <= end && out->tracks.size() < 16) {
        const std::string id((const char*)d.data + r.position(), 4);
        r.skip(4);
        std::size_t n = r.u32be();
        if (n > end - r.position()) {
            n = end - r.position();
            out->damaged = true;
        }
        const ByteSpan body = d.sub(r.position(), n);
        r.skip(n);
        if (id == "trac") readTrack(body, mfi, noteExtra, shortExtra, &budget, out);
        else if (id == "adat") out->sounds++;
    }
    return !out->tracks.empty();
}

// ---- playing the file through, into MIDI events ----------------------------------------------------------------------

struct NoteOut {
    std::uint64_t start = 0, end = 0;
    int channel = 0, key = 0, velocity = 0;
    bool drum = false;
};

struct Message {  // anything of a channel but a note
    std::uint64_t tick = 0;
    int channel = 0;
    bool drum = false;    // Program: of the drum channel
    enum Kind : std::uint8_t { Program, Controller, Bend, BendRange } kind = Program;
    int a = 0, b = 0;
};

class Sequencer {
public:
    Sequencer(const File& file, bool mfi) : file_(file), mfi_(mfi), n_(file.tracks.size()) {
        for (int i = 0; i < 64; i++) {
            voiceMap_[i] = i;
            level_[i] = mfi ? 63 : 50;  // CMF 7.6; MFi: measured by its players at full
            pan_[i] = 32;
            coarse_[i] = fine_[i] = 32;
        }
        if (mfi) mode_[9] = 1;  // channel 10 is a drum channel until FF BA says otherwise
    }

    std::vector<NoteOut> notes;
    std::vector<Message> messages;
    std::vector<std::pair<std::uint64_t, std::uint32_t>> tempos;  // microseconds a quarter note
    std::vector<std::pair<std::uint64_t, int>> masters;
    std::uint64_t end = 0, loopStart = 0;
    bool endless = false, cut = false;

    void run() {
        index_.assign(n_, 0);
        next_.assign(n_, 0);
        done_.assign(n_, false);
        high_.assign(n_, 0);
        for (std::size_t k = 0; k < n_; k++) {
            done_[k] = file_.tracks[k].empty();
            if (!done_[k]) next_[k] = scaled(file_.tracks[k][0].delta);
        }
        setTempo(125);
        for (int c = 0; c < 16; c++) {
            program(c);
            controller(c, 7, seven(level_[c]));
        }
        int steps = 0;
        for (;;) {
            std::size_t k = n_;
            for (std::size_t j = 0; j < n_; j++)
                if (!done_[j] && (k == n_ || next_[j] < next_[k])) k = j;
            if (k == n_) break;
            tick_ = next_[k];
            if (++steps > kMaxSteps || tick_ > kMaxTick || notes.size() > kMaxNotes) {
                cut = true;
                break;
            }
            const Ev& e = file_.tracks[k][index_[k]++];
            loopOp_ = -1;
            event(k, e);
            end = std::max(end, tick_);
            if (!done_[k]) {
                if (index_[k] >= file_.tracks[k].size()) done_[k] = true;
                else next_[k] = tick_ + scaled(file_.tracks[k][index_[k]].delta + high_[k]);
                high_[k] = 0;
            }
            if (loopOp_ == 0) {
                Snapshot& s = slots_[loopSlot_];
                s.valid = true;
                s.tick = tick_;
                s.timebase = timebase_;
                s.index = index_;
                s.done = done_;
                s.wait.resize(n_);
                for (std::size_t j = 0; j < n_; j++) s.wait[j] = done_[j] ? 0 : next_[j] - tick_;
                counters_[loopSlot_] = -1;
            } else if (loopOp_ == 1 && slots_[loopSlot_].valid) {
                const Snapshot& s = slots_[loopSlot_];
                if (s.tick == tick_) break;  // a loop of no length ends the tune
                if (loopCount_ == (mfi_ ? 0 : 15)) {
                    endless = true;  // once through is the tune; the loop is marked
                    loopStart = s.tick;
                    break;
                }
                int& left = counters_[loopSlot_];
                if (left < 0) left = loopCount_;
                if (left > 0) {
                    left--;
                    index_ = s.index;
                    done_ = s.done;
                    for (std::size_t j = 0; j < n_; j++) next_[j] = tick_ + s.wait[j] * (std::uint64_t)s.timebase / (std::uint64_t)timebase_;
                    // an earlier pass's place must not look like this one's: the loop's length is counted from here
                    slots_[loopSlot_].tick = tick_;
                } else {
                    left = -1;
                }
            }
        }
        if (endless)
            for (NoteOut& n : notes) n.end = std::min(n.end, std::max(end, n.start + 1));
    }

private:
    struct Snapshot {
        bool valid = false;
        std::uint64_t tick = 0;
        int timebase = 48;
        std::vector<std::size_t> index;
        std::vector<std::uint64_t> wait;
        std::vector<bool> done;
    };

    std::uint64_t scaled(int ticks) const { return (std::uint64_t)ticks * (std::uint64_t)(kPpq / timebase_); }
    static int seven(int six) { return (six * 127 + 31) / 63; }  // 0..63 as 0..127
    static int panOf(int six) { return six >= 63 ? 127 : six * 2; }  // 32 is the middle and stays it

    void setTempo(int bpm) {
        tempo_ = bpm;
        const std::uint32_t us = (std::uint32_t)(60000000.0 / bpm + 0.5);
        if (!tempos.empty() && tempos.back().first == tick_) tempos.back().second = us;
        else if (tempos.empty() || tempos.back().second != us) tempos.push_back({tick_, us});
    }
    void setMaster(int v) {
        master_ = std::min(127, std::max(0, v));
        masters.push_back({tick_, master_});
    }
    void message(int channel, Message::Kind kind, int a, int b, bool drum = false) {
        if (channel >= 16) return;
        Message m;
        m.tick = tick_;
        m.channel = channel;
        m.kind = kind;
        m.a = a;
        m.b = b;
        m.drum = drum;
        messages.push_back(m);
    }
    void controller(int channel, int number, int value) { message(channel, Message::Controller, number, value); }

    bool drums(int c) const { return mfi_ ? mode_[c] == 1 : bank_[c] == 0x3F; }

    void program(int c) {
        if (drums(c)) {
            message(c, Message::Program, 0, 0, true);  // the kits of the phones are one: the standard kit
            return;
        }
        int p = (program_[c] & 63) | ((bank_[c] & 1) << 6);  // bank 2 the first 64 programs of General MIDI, 3 the others
        if (mfi_ && bank_[c] < 2 && program_[c] < 6) p = kMfi1Programs[program_[c]];
        message(c, Message::Program, p, 0);
    }
    void bend(int c) {
        const int v = mfi_ ? (32 * coarse_[c] + fine_[c]) * 8 - 256 : coarse_[c] * 256;
        message(c, Message::Bend, std::min(16383, std::max(0, v)), 0);
    }

    void event(std::size_t k, const Ev& e) {
        const int c = e.kind == Ev::Note || e.kind == Ev::Bend ? voiceMap_[(k * 4 + e.voice) & 63] : 0;
        if (e.kind == Ev::Note) {
            if (c >= 16 || (mfi_ && mode_[c] >= 2) || e.gate == 0) return;  // a gate of 0 is a rest
            static const int octaves[4] = {0, 12, -24, -12};
            const bool drum = drums(c);
            NoteOut n;
            n.key = (drum && mfi_ ? 35 : 45) + e.key + octaves[e.octave] + (drum ? 0 : tune_);
            if (n.key < 0 || n.key > 127) return;
            n.start = tick_;
            n.end = tick_ + scaled(e.gate);
            n.channel = c;
            n.drum = drum;
            // a key that still sounds is held on, not struck again (MFi; CMF says that a gate above 255 is made so)
            const int id = c * 128 + n.key;
            const auto it = sounding_.find(id);
            if (it != sounding_.end() && notes[it->second].end > tick_) {
                notes[it->second].end = n.end;
                return;
            }
            // CMF: a tie begins where the note before it ends
            if (!mfi_ && it != sounding_.end() && notes[it->second].end == tick_ && lastGate_[id] == 255) {
                notes[it->second].end = n.end;
                lastGate_[id] = e.gate;
                return;
            }
            lastGate_[id] = e.gate;
            n.velocity = file_.velocities ? seven(e.velocity) : 127;
            if (n.velocity == 0) return;  // such notes only lit the lamp
            sounding_[id] = notes.size();
            notes.push_back(n);
            return;
        }
        if (e.kind == Ev::Bend) {
            message(c, Message::Bend, std::min(16383, e.bend * 2), 0);
            return;
        }
        if (e.kind != Ev::Control || e.status != 0xFF) return;
        const int v = e.value, low = v & 0x3F, slot = (int)((k * 4 + (std::size_t)(v >> 6)) & 63), ch = voiceMap_[slot];
        switch (e.command) {
            case 0xE0: program_[ch] = low; program(ch); return;
            case 0xE1: bank_[ch] = low; program(ch); return;
            case 0xE2: level_[ch] = low; controller(ch, 7, seven(low)); return;
            case 0xE3: pan_[ch] = low; controller(ch, 10, panOf(low)); return;
            case 0xE4: coarse_[ch] = low; if (!mfi_) fine_[ch] = 32; bend(ch); return;
            case 0xE5: voiceMap_[slot] = low; return;
            case 0xE7: if (low <= 24) message(ch, Message::BendRange, low, 0); return;
            case 0xDC: if (mfi_) high_[k] = v << 8; return;
            case 0xDF: done_[k] = true; return;
            case 0xDE: return;
            default: break;
        }
        if (mfi_) switch (e.command) {
            case 0xE6:
                level_[ch] = std::min(63, std::max(0, level_[ch] + low - 32));
                controller(ch, 7, seven(level_[ch]));
                return;
            case 0xE8: fine_[ch] = low; bend(ch); return;
            case 0xE9: fine_[ch] = low; return;
            case 0xEA: controller(ch, 1, seven(low)); return;
            default: break;
        }
        if (k != 0) return;  // what is for the whole tune counts on the first track only (both formats)
        if (e.command >= 0xC0 && e.command <= 0xCF) {
            const int tb = kTimebases[e.command & 15];
            if (tb == 0) return;
            retime(tb);
            setTempo(std::max(20, v));
            return;
        }
        switch (e.command) {
            case 0xB0: if (v < 0x80) setMaster(v); return;
            case 0xB3: if (!mfi_ && v >= 0x34 && v <= 0x4C) tune_ = v - 0x40; return;
            case 0xBA:
                if (mfi_ && v < 0x80) {
                    const int c2 = (v >> 3) & 15;
                    mode_[c2] = v & 7;
                    program(c2);
                }
                return;
            case 0xBC: if (mfi_ && v < 0x80) setTempo(std::min(255, std::max(20, tempo_ + v - 0x40))); return;
            case 0xBD: if (mfi_ && v < 0x80) setMaster(master_ + v - 0x40); return;
            case 0xBE: stopAll(); return;
            case 0xBF: reset(); return;
            case 0xD1:
                if (!mfi_ && (v >> 6) <= 1) {
                    loopOp_ = v >> 6;
                    loopSlot_ = (v >> 4) & 3;
                    loopCount_ = v & 15;
                }
                return;
            case 0xDD:
                if (mfi_ && (v & 3) <= 1) {
                    loopOp_ = v & 3;
                    loopSlot_ = v >> 6;
                    loopCount_ = (v >> 2) & 15;
                }
                return;
            default: return;
        }
    }

    void retime(int timebase) {
        if (timebase == timebase_) return;
        // what the other tracks still wait for is counted in the new ticks from here on
        for (std::size_t j = 0; j < n_; j++)
            if (!done_[j] && next_[j] > tick_) next_[j] = tick_ + (next_[j] - tick_) * (std::uint64_t)timebase_ / (std::uint64_t)timebase;
        for (auto& s : sounding_)
            if (notes[s.second].end > tick_) notes[s.second].end = tick_ + std::max<std::uint64_t>(1, (notes[s.second].end - tick_) * (std::uint64_t)timebase_ / (std::uint64_t)timebase);
        timebase_ = timebase;
    }
    void stopAll() {
        for (auto& s : sounding_)
            if (notes[s.second].end > tick_) notes[s.second].end = std::max(tick_, notes[s.second].start + 1);
        sounding_.clear();
    }
    void reset() {
        stopAll();
        setTempo(125);
        setMaster(100);
        for (int c = 0; c < 64; c++) {
            voiceMap_[c] = c;
            mode_[c] = mfi_ && c == 9 ? 1 : 0;
            bank_[c] = program_[c] = 0;
            level_[c] = mfi_ ? 63 : 50;
            coarse_[c] = fine_[c] = 32;
            if (c >= 16) continue;
            program(c);
            controller(c, 7, seven(level_[c]));
            bend(c);
        }
    }

    const File& file_;
    const bool mfi_;
    const std::size_t n_;
    std::uint64_t tick_ = 0;
    int timebase_ = 48, tempo_ = 125, master_ = 100, tune_ = 0;
    std::vector<std::size_t> index_;
    std::vector<std::uint64_t> next_;
    std::vector<bool> done_;
    std::vector<int> high_;
    int voiceMap_[64], mode_[64] = {}, bank_[64] = {}, program_[64] = {}, level_[64], pan_[64], coarse_[64], fine_[64];
    std::map<int, std::size_t> sounding_;
    std::map<int, int> lastGate_;
    Snapshot slots_[4];
    int counters_[4] = {-1, -1, -1, -1};
    int loopOp_ = -1, loopSlot_ = 0, loopCount_ = 0;
};

// The key a drum of a CMF file starts from. The draft says that the drum bank has "identical keys as the General MIDI
// Percussion Key Map" and that key number 15 is middle C, which makes it 45, as for the instruments; MFi's drums start
// from 35. The one that puts more notes on a kick, a snare, a hi-hat or a crash is taken, 45 where they are even.
int cmfDrumBase(const std::vector<NoteOut>& notes) {
    static const std::set<int> usual = {35, 36, 38, 40, 42, 44, 46, 49, 51, 57};
    int as45 = 0, as35 = 0;
    for (const NoteOut& n : notes) {
        if (!n.drum) continue;
        as45 += (int)usual.count(n.key);
        as35 += (int)usual.count(n.key - 10);
    }
    return as35 > as45 ? 35 : 45;
}

}  // namespace

bool readCompact(ByteSpan d, bool mfi, Tune* out, Findings* findings) {
    File file;
    if (!parse(d, mfi, &file)) return false;
    Sequencer s(file, mfi);
    s.run();
    out->title = file.title;
    out->copyright = file.copyright;
    out->composer = file.author;
    if (!mfi && cmfDrumBase(s.notes) == 35)
        for (NoteOut& n : s.notes)
            if (n.drum && n.key >= 10) n.key -= 10;

    // Where the notes go: a channel keeps its number. One that plays drums and an instrument by turns is two channels in a
    // MIDI file, the drums on 10 when that is free.
    bool melodic[16] = {}, drums[16] = {}, taken[16] = {};
    for (const NoteOut& n : s.notes) (n.drum ? drums : melodic)[n.channel] = true;
    for (int c = 0; c < 16; c++) taken[c] = melodic[c] || drums[c];
    int drumTo[16];
    for (int c = 0; c < 16; c++) {
        drumTo[c] = c;
        if (!melodic[c] || !drums[c]) continue;
        int to = !taken[9] ? 9 : -1;
        for (int f = 15; f >= 0 && to < 0; f--)
            if (!taken[f]) to = f;
        if (to < 0) to = 9;
        taken[to] = true;
        drumTo[c] = to;
    }

    smf::File& m = out->midi;
    m.format = 1;
    m.division = smf::Division::perQuarter(kPpq);
    m.tracks.assign(17, smf::Track());
    std::vector<smf::Event>& head = m.tracks[0].events;
    for (const auto& t : s.tempos) head.push_back(smf::tempo(t.first, t.second));
    // the master volume: 100 is the level a file has that sets none (CMF: "0 dB"); a file that goes above it is brought
    // down as a whole, since a MIDI master volume only goes down from full
    int top = 100;
    for (const auto& v : s.masters) top = std::max(top, v.second);
    int last = top == 100 ? 127 : -1;
    if (top > 100 && (s.masters.empty() || s.masters.front().first > 0)) s.masters.insert(s.masters.begin(), {0, 100});
    for (const auto& v : s.masters) {
        const int value = (v.second * 127 + top / 2) / top;
        if (value == last) continue;
        last = value;
        head.push_back(smf::sysEx(v.first, 0xF0, {0x7F, 0x7F, 0x04, 0x01, 0x00, (std::uint8_t)value, 0xF7}));
    }
    for (int c = 0; c < 16; c++) {
        bool drum = false;
        for (int from = 0; from < 16; from++) drum = drum || (drums[from] && drumTo[from] == c);
        if (!taken[c] || drum == (c == 9)) continue;
        // GS "use for rhythm part", which the import takes as the channel's role
        const std::uint8_t block = (std::uint8_t)(0x10 | (c >= 10 ? c : (c == 9 ? 0 : c + 1))), on = drum ? 1 : 0;
        head.push_back(smf::sysEx(0, 0xF0, {0x41, 0x10, 0x42, 0x12, 0x40, block, 0x15, on, (std::uint8_t)((0x80 - ((0x40 + block + 0x15 + on) & 0x7F)) & 0x7F), 0xF7}));
    }
    std::stable_sort(head.begin(), head.end(), [](const smf::Event& a, const smf::Event& b) { return a.tick < b.tick; });

    struct Item {
        std::uint64_t tick;
        int order;
        smf::Event event;
    };
    std::vector<std::vector<Item>> items(16);
    auto say = [&](int channel, const Message& e) {
        std::vector<Item>& to = items[(std::size_t)channel];
        switch (e.kind) {
            case Message::Program: to.push_back({e.tick, 1, smf::programChange(e.tick, channel, e.a)}); break;
            case Message::Controller: to.push_back({e.tick, 1, smf::controller(e.tick, channel, e.a, e.b)}); break;
            case Message::Bend: to.push_back({e.tick, 1, smf::pitchBend(e.tick, channel, e.a)}); break;
            case Message::BendRange:
                to.push_back({e.tick, 1, smf::controller(e.tick, channel, 101, 0)});
                to.push_back({e.tick, 1, smf::controller(e.tick, channel, 100, 0)});
                to.push_back({e.tick, 1, smf::controller(e.tick, channel, 6, e.a)});
                break;
        }
    };
    for (const Message& e : s.messages) {
        const int c = e.channel;
        const bool split = drumTo[c] != c;
        if (e.kind == Message::Program) {
            if (e.drum ? drums[c] : melodic[c]) say(e.drum ? drumTo[c] : c, e);
            continue;
        }
        if (melodic[c] || (drums[c] && !split)) say(c, e);
        if (split) say(drumTo[c], e);
    }
    for (const NoteOut& n : s.notes) {
        const int c = n.drum ? drumTo[n.channel] : n.channel;
        items[(std::size_t)c].push_back({n.start, 2, smf::noteOn(n.start, c, n.key, n.velocity)});
        items[(std::size_t)c].push_back({n.end, 0, smf::noteOff(n.end, c, n.key)});
    }
    for (std::size_t c = 0; c < 16; c++) {
        std::stable_sort(items[c].begin(), items[c].end(), [](const Item& a, const Item& b) { return a.tick != b.tick ? a.tick < b.tick : a.order < b.order; });
        for (Item& i : items[c]) m.tracks[c + 1].events.push_back(std::move(i.event));
    }
    m.tracks[0].events.push_back(smf::endOfTrack(s.end));

    if (s.endless) {
        out->loopStart = s.loopStart;
        out->loopEnd = s.end;
        findings->note("foreign.loop", "the tune repeats without end; it is written once, with its loop marked");
    }
    if (file.damaged) findings->warn("foreign.damaged", "the file is cut short or damaged; what could be read is here");
    if (s.cut) findings->warn("foreign.too_long", "the tune does not end; it was cut");
    if (file.sounds > 0) findings->warn("foreign.sounds", "the recorded sounds of the file were left out: a MIDI tune cannot hold them");
    if (file.makers > 0) findings->note("foreign.voices", "the file has voices for the sound source of one phone maker; General MIDI instruments play instead");
    return true;
}

}  // namespace edifon::core::foreign
