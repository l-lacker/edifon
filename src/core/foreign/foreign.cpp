#include "core/foreign/foreign.h"

#include <algorithm>
#include <cstring>

#include "core/convert/smf_import.h"

namespace edifon::core {

namespace {

bool starts(ByteSpan d, const char* text) {
    const std::size_t n = std::strlen(text);
    if (d.size < n) return false;
    for (std::size_t i = 0; i < n; i++) {
        const std::uint8_t c = d[i] >= 'a' && d[i] <= 'z' ? (std::uint8_t)(d[i] - 32) : d[i];
        const std::uint8_t w = text[i] >= 'a' && text[i] <= 'z' ? (std::uint8_t)(text[i] - 32) : (std::uint8_t)text[i];
        if (c != w) return false;
    }
    return true;
}

bool mark(ByteSpan d, const char* text) { return d.size >= 4 && std::memcmp(d.data, text, 4) == 0; }

// "name:d=4,o=5,b=100:notes": two colons in the first line and settings between them.
bool looksLikeRtttl(ByteSpan d) {
    std::size_t i = d.size >= 3 && d[0] == 0xEF && d[1] == 0xBB && d[2] == 0xBF ? 3 : 0;
    while (i < d.size && (d[i] == ' ' || d[i] == '\r' || d[i] == '\n' || d[i] == '\t')) i++;
    std::size_t first = 0;
    for (std::size_t n = 0; i < d.size && n < 200; i++, n++) {
        const std::uint8_t c = d[i];
        if (c < 9 || c == 127) return false;
        if (c != ':') continue;
        if (first == 0) {
            first = i + 1;
            continue;
        }
        bool any = first == i;  // "name::notes" has the usual settings
        for (std::size_t k = first; k + 1 < i; k++) any = any || (std::strchr("dobDOB", d[k]) != nullptr && d[k + 1] == '=');
        return any;
    }
    return false;
}

}  // namespace

ForeignKind foreignKind(ByteSpan d) {
    if (mark(d, "melo")) return ForeignKind::Mfi;
    if (mark(d, "cmid")) return ForeignKind::Cmf;
    if (mark(d, "XMF_")) return ForeignKind::Xmf;
    if (starts(d, "BEGIN:IMELODY")) return ForeignKind::IMelody;
    if (d.size < 65536 && looksLikeRtttl(d)) return ForeignKind::Rtttl;
    return ForeignKind::None;
}

const char* foreignKindName(ForeignKind kind) {
    switch (kind) {
        case ForeignKind::None: return "";
        case ForeignKind::Mfi: return "MFi (i-mode)";
        case ForeignKind::Cmf: return "CMF (Qualcomm CMX)";
        case ForeignKind::IMelody: return "iMelody";
        case ForeignKind::Rtttl: return "RTTTL";
        case ForeignKind::Xmf: return "XMF";
    }
    return "";
}

ForeignKind foreignKindOfExtension(const std::string& e) {
    if (e == ".mld") return ForeignKind::Mfi;
    if (e == ".pmd" || e == ".cmf") return ForeignKind::Cmf;
    if (e == ".imy" || e == ".ime") return ForeignKind::IMelody;
    if (e == ".rtttl" || e == ".rttl" || e == ".rtx") return ForeignKind::Rtttl;
    if (e == ".xmf" || e == ".mxmf") return ForeignKind::Xmf;
    return ForeignKind::None;
}

Song readForeign(ByteSpan file, Findings* findings) {
    Findings sink;
    Findings& fin = findings != nullptr ? *findings : sink;
    SmfImportOptions options;
    options.target = Target::midi();
    foreign::Tune tune;
    bool ok = false;
    switch (foreignKind(file)) {
        case ForeignKind::None: fin.error("foreign.unreadable", "the file is of no kind that is read here"); break;
        case ForeignKind::Mfi: ok = foreign::readCompact(file, true, &tune, &fin); break;
        case ForeignKind::Cmf: ok = foreign::readCompact(file, false, &tune, &fin); break;
        case ForeignKind::IMelody: ok = foreign::readIMelody(file, &tune, &fin); break;
        case ForeignKind::Rtttl: ok = foreign::readRtttl(file, &tune, &fin); break;
        case ForeignKind::Xmf: ok = foreign::readXmf(file, &tune, &fin); break;
    }
    if (!ok && !fin.hasErrors()) fin.error("foreign.unreadable", "the file is damaged");
    if (fin.hasErrors()) return makeEmptySong(options.target);
    bool notes = false;
    for (const smf::Track& t : tune.midi.tracks)
        for (const smf::Event& e : t.events) notes = notes || e.isNoteOn();
    if (!notes) {
        fin.error("foreign.no_notes", "the file has no notes, only what a MIDI tune cannot hold (recorded sounds, pictures or a phone maker's own sounds)");
        return makeEmptySong(options.target);
    }
    Song song = importSmf(tune.midi, options, &fin);
    if (!tune.title.empty()) {
        song.info.title = tune.title;
        auto pattern = std::make_shared<Pattern>(*song.patterns[0]);
        pattern->name = tune.title;
        song.patterns[0] = pattern;
    }
    if (!tune.composer.empty()) song.info.composer = tune.composer;
    if (!tune.copyright.empty()) song.info.copyright = tune.copyright;
    // XMF tunes of phones number their banks as General MIDI 2 does, whether they say so or not (RP-042)
    if (foreignKind(file) == ForeignKind::Xmf && song.midiSystem == MidiSystem::None) song.midiSystem = MidiSystem::Gm2;
    if (!tune.bank.empty()) song.soundBank = std::make_shared<const std::vector<std::uint8_t>>(std::move(tune.bank));
    if (tune.loopEnd > tune.loopStart && !tune.midi.division.smpte && tune.midi.division.ticksPerQuarter > 0) {
        const std::uint64_t ppq = tune.midi.division.ticksPerQuarter;
        song.markers.loopStart = (Tick)(tune.loopStart * kTicksPerQuarter / ppq);
        song.markers.loopEnd = (Tick)(tune.loopEnd * kTicksPerQuarter / ppq);
    }
    return song;
}

}  // namespace edifon::core
