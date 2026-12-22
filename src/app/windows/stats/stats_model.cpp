// What the "About this tune" window shows: see stats_model.h.
#include "app/windows/stats/stats_model.h"

#include <algorithm>
#include <cstdio>

#include "app/app.h"
#include "app/default_voices.h"
#include "app/tr.h"
#include "app/windows/events/event_list.h"
#include "core/convert/smaf_export.h"
#include "core/target.h"

namespace edifon::app::stats {

namespace {

std::string fmt(const char* format, long long a = 0, long long b = 0, long long c = 0) {
    char buf[512];
    std::snprintf(buf, sizeof buf, format, a, b, c);
    return buf;
}

// "3 of 26" or "3" when the chip says nothing.
std::string against(const core::CountVsLimit& c) {
    char buf[64];
    if (c.allowed >= 0) std::snprintf(buf, sizeof buf, TR("%d of %d"), c.found, c.allowed);
    else std::snprintf(buf, sizeof buf, "%d", c.found);
    return buf;
}

std::string lengthText(std::int64_t micros) {
    const std::int64_t ms = micros / 1000;
    char buf[48];
    std::snprintf(buf, sizeof buf, "%lld:%02lld.%03lld", (long long)(ms / 60000), (long long)(ms / 1000 % 60), (long long)(ms % 1000));
    return buf;
}

std::string barText(const core::Song& song, core::Tick tick) {
    const core::TimeMap::BarBeat bb = song.time.barBeatAt(tick);
    char buf[32];
    std::snprintf(buf, sizeof buf, "%d.%d", bb.bar, bb.beat);
    return buf;
}

}  // namespace

bool Cache::update(const core::Song& song, std::uint64_t revision, bool busy) {
    if (valid_ && revision == revision_) return false;
    // During a drag every mouse move is a new revision, and each update writes the whole tune as a ringtone: the
    // window keeps what it shows until the gesture ends.
    if (valid_ && busy) return false;
    core::SmafExportReport report;
    bool haveReport = false;
    if (song.target.phrase == 0) {
        core::Findings ignored;
        const DefaultVoices defaults = defaultVoiceSet(song.target);  // the file a save would write
        core::SmafExportOptions options;
        options.defaultVoices = defaults.get();
        haveReport = !core::exportSmaf(song, options, &ignored, &report).empty();
    }
    stats_ = core::statsOf(song, haveReport ? &report : nullptr);
    revision_ = revision;
    valid_ = true;
    runs_++;
    return true;
}

std::vector<Line> summaryLines(const core::SongStats& st, const core::Song& song) {
    std::vector<Line> out;
    char buf[512];
    {
        Line l;
        std::snprintf(buf, sizeof buf, TC("Length %s, %d {1#bar|bars}, %lld {2#note|notes} in %d {3#channel|channels}.", {0, (long long)song.time.barBeatAt(st.lengthTicks).bar - 1, st.notes, st.channelsPlaying}).c_str(),
                      lengthText(st.lengthMicros).c_str(), song.time.barBeatAt(st.lengthTicks).bar - 1, st.notes, st.channelsPlaying);
        l.text = buf;
        out.push_back(l);
    }
    {
        Line l;
        double lo = st.tempos.front().bpm, hi = lo;
        for (const core::TempoPoint& t : st.tempos) {
            lo = std::min(lo, t.bpm);
            hi = std::max(hi, t.bpm);
        }
        if (st.tempos.size() <= 1) std::snprintf(buf, sizeof buf, TR("Tempo %.0f beats per minute."), lo);
        else std::snprintf(buf, sizeof buf, TC("Tempo from %.0f to %.0f beats per minute, %d {#change|changes}.", {(long long)st.tempos.size() - 1}).c_str(), lo, hi, (int)st.tempos.size() - 1);
        l.text = buf;
        out.push_back(l);
    }
    if (st.total.found > 0) {
        Line l;
        std::snprintf(buf, sizeof buf, TR("Most notes at once: %s, first at bar %s."), against(st.total).c_str(), barText(song, st.mostAt).c_str());
        l.text = buf;
        if (st.total.over()) {
            l.over = true;
            std::snprintf(buf, sizeof buf, TR("The chip plays at most %d notes at once; this tune has %d at one moment."), st.total.allowed, st.total.found);
            l.hint = buf;
        }
        out.push_back(l);
        // by kind: only the kinds the tune has notes of
        struct Kind { const char* sentence; const core::CountVsLimit* c; };
        const Kind kinds[] = {{TR("FM notes at once: %s"), &st.fm}, {TR("Wave notes at once: %s"), &st.pcm}, {TR("Recorded sounds at once: %s"), &st.stream}, {TR("Speech notes at once: %s"), &st.hv}};
        for (const Kind& k : kinds) {
            if (k.c->found == 0) continue;
            Line kl;
            std::snprintf(buf, sizeof buf, k.sentence, against(*k.c).c_str());
            kl.text = buf;
            if (k.c->over()) {
                kl.over = true;
                std::snprintf(buf, sizeof buf, TR("The chip has %d voices of this kind; the tune sounds %d at one moment."), k.c->allowed, k.c->found);
                kl.hint = buf;
            }
            out.push_back(kl);
        }
        if (st.operators.allowed >= 0 && st.operators.found > 0) {
            Line ol;
            std::snprintf(buf, sizeof buf, TR("Operators sounding at once: %s"), against(st.operators).c_str());
            ol.text = buf;
            if (st.operators.over()) {
                ol.over = true;
                std::snprintf(buf, sizeof buf, TR("The chip has %d operators; the tune needs %d at one moment."), st.operators.allowed, st.operators.found);
                ol.hint = buf;
            }
            out.push_back(ol);
        }
    }
    {
        Line l;
        std::string uses;
        auto add = [&](bool on, const char* word) {
            if (!on) return;
            if (!uses.empty()) uses += ", ";
            uses += word;
        };
        add(st.usesFm2Op, TR("FM voices of 2 operators"));
        add(st.usesFm4Op, TR("FM voices of 4 operators"));
        add(st.usesWaveVoices, TR("wave voices"));
        add(st.usesRecordedSound, TR("recorded sound"));
        add(st.usesSpeech, TR("speech"));
        add(st.usesPictures, TR("pictures"));
        if (uses.empty()) {
            l.text = TR("Uses no voices yet.");
        } else {
            std::snprintf(buf, sizeof buf, TR("Uses: %s."), uses.c_str());
            l.text = buf;
        }
        out.push_back(l);
    }
    if (st.size.known) {
        Line l;
        std::snprintf(buf, sizeof buf, TR("File size %u bytes: sequence %u, voices %u, waves %u."), (unsigned)st.size.file, (unsigned)st.size.sequence, (unsigned)st.size.voices,
                      (unsigned)st.size.waves);
        l.text = buf;
        if (st.size.allowedFile >= 0) {
            std::snprintf(buf, sizeof buf, TR("The chip allows %d."), st.size.allowedFile);
            l.text += std::string(" ") + buf;
        }
        if (st.size.over()) {
            l.over = true;
            l.hint = TR("The file is larger than the chip takes.");
        }
        out.push_back(l);
    }
    return out;
}

const char* columnTitle(Column c) {
    switch (c) {
        case CChannel: return TR("Channel");
        case CVoice: return TR("Voice");
        case CNotes: return TR("Notes");
        case CKeys: return TR("Keys");
        case CVelocity: return TR("Velocity");
        case CAtOnce: return TR("At once");
        case CFirst: return TR("First");
        case CLast: return TR("Last");
        case CControls: return TR("Controls");
        case CLamp: return TR("Lamp, motor");
        default: return "";
    }
}

const char* columnHint(Column c) {
    switch (c) {
        case CChannel: return TR("The channel's number and name. Click a row to choose the channel.");
        case CVoice: return TR("The voice the channel starts with.");
        case CNotes: return TR("How many notes the channel plays in the whole tune.");
        case CKeys: return TR("The lowest and the highest key the channel plays.");
        case CVelocity: return TR("The softest and the loudest note, from 1 to 127.");
        case CAtOnce: return TR("The most notes of this channel that sound together.");
        case CFirst: return TR("The bar and beat where the first note starts.");
        case CLast: return TR("The bar and beat where the last note starts.");
        case CControls: return TR("The controls the channel changes: volume, pan, pitch bend and so on.");
        case CLamp: return TR("Whether the channel's notes light the handset's lamp or run its motor.");
        default: return "";
    }
}

std::string keysText(const core::ChannelStats& c) {
    if (c.notes == 0) return std::string();
    return events::noteName(c.lowKey) + " " + TR("to") + " " + events::noteName(c.highKey);
}

std::string cellText(const core::SongStats&, const core::ChannelStats& c, const core::Song& song, Column column) {
    char buf[96];
    switch (column) {
        case CChannel: {
            std::snprintf(buf, sizeof buf, "%d ", c.channel + 1);
            return buf + channelLabel(song, c.channel);
        }
        case CVoice: {
            if (c.role == core::ChannelRole::Audio) return TR("Recorded sound");
            if (c.role == core::ChannelRole::Speech) return TR("Speech");
            return c.voiceName;
        }
        case CNotes: return fmt("%lld", c.notes);
        case CKeys: return keysText(c);
        case CVelocity: return c.notes == 0 ? std::string() : fmt("%lld", c.softest) + " " + TR("to") + " " + fmt("%lld", c.loudest);
        case CAtOnce: return c.notes == 0 ? std::string() : fmt("%lld", c.mostAtOnce);
        case CFirst: return c.notes == 0 ? std::string() : barText(song, c.firstStart);
        case CLast: return c.notes == 0 ? std::string() : barText(song, c.lastStart);
        case CControls: {
            std::string s;
            for (core::ControlId id : c.controls) {
                if (!s.empty()) s += ", ";
                s += TR(core::controlName(id));
            }
            if (c.changesVoice) {
                if (!s.empty()) s += ", ";
                s += TR("voice changes");
            }
            return s;
        }
        case CLamp: {
            std::string s;
            if (c.lamp) s += TR("Lamp");
            if (c.motor) {
                if (!s.empty()) s += ", ";
                s += TR("Motor");
            }
            return s;
        }
        default: return std::string();
    }
}

bool cellOver(const core::ChannelStats& c, Column column, std::string* reason) {
    char buf[320];
    if (column == CKeys && c.keyOver) {
        if (reason != nullptr) {
            if (c.keyAllowedLow >= 0 && c.keyAllowedHigh >= 0)
                std::snprintf(buf, sizeof buf, TR("The chip plays this kind of channel from %s to %s; some notes are outside."), events::noteName(c.keyAllowedLow).c_str(), events::noteName(c.keyAllowedHigh).c_str());
            else std::snprintf(buf, sizeof buf, "%s", TR("Some notes are outside the keys the chip plays on this kind of channel."));
            *reason = buf;
        }
        return true;
    }
    if (column == CAtOnce && c.atOnce.over()) {
        if (reason != nullptr) {
            std::snprintf(buf, sizeof buf, TR("The chip plays %d notes of this kind at once; this channel has %d."), c.atOnce.allowed, c.atOnce.found);
            *reason = buf;
        }
        return true;
    }
    return false;
}

bool lessBy(Column column, const core::ChannelStats& a, const core::ChannelStats& b, const core::Song& song) {
    switch (column) {
        case CChannel: return a.channel < b.channel;
        case CVoice: return cellText(core::SongStats(), a, song, CVoice) < cellText(core::SongStats(), b, song, CVoice);
        case CNotes: return a.notes < b.notes;
        case CKeys: return a.lowKey != b.lowKey ? a.lowKey < b.lowKey : a.highKey < b.highKey;
        case CVelocity: return a.softest != b.softest ? a.softest < b.softest : a.loudest < b.loudest;
        case CAtOnce: return a.mostAtOnce < b.mostAtOnce;
        case CFirst: return a.firstStart < b.firstStart;
        case CLast: return a.lastStart < b.lastStart;
        case CControls: return a.controls.size() < b.controls.size();
        case CLamp: return (a.lamp ? 2 : 0) + (a.motor ? 1 : 0) < (b.lamp ? 2 : 0) + (b.motor ? 1 : 0);
        default: return false;
    }
}

std::vector<int> order(const core::SongStats& stats, const core::Song& song, Column column, bool ascending) {
    std::vector<int> rows;
    for (size_t i = 0; i < stats.channels.size(); i++) rows.push_back((int)i);
    std::stable_sort(rows.begin(), rows.end(), [&](int x, int y) {
        const core::ChannelStats& a = stats.channels[(size_t)x];
        const core::ChannelStats& b = stats.channels[(size_t)y];
        return ascending ? lessBy(column, a, b, song) : lessBy(column, b, a, song);
    });
    return rows;
}

std::string tableText(const core::SongStats& stats, const core::Song& song, const std::vector<int>& rows) {
    std::string out;
    for (int c = 0; c < CColumnCount; c++) {
        if (c > 0) out += "\t";
        out += columnTitle((Column)c);
    }
    out += "\n";
    for (int r : rows) {
        if (r < 0 || (size_t)r >= stats.channels.size()) continue;
        for (int c = 0; c < CColumnCount; c++) {
            if (c > 0) out += "\t";
            out += cellText(stats, stats.channels[(size_t)r], song, (Column)c);
        }
        out += "\n";
    }
    return out;
}

}  // namespace edifon::app::stats
