#include "core/convert/midi_file.h"

#include <algorithm>
#include <cstring>

namespace edifon::core {

std::shared_ptr<const std::vector<std::uint8_t>> embeddedBank(ByteSpan d) {
    if (d.size < 12 || std::memcmp(d.data, "RIFF", 4) != 0 || std::memcmp(d.data + 8, "RMID", 4) != 0) return nullptr;
    std::size_t at = 12;
    while (at + 8 <= d.size) {
        const std::size_t body = at + 8;
        const std::size_t said = (std::size_t)d[at + 4] | ((std::size_t)d[at + 5] << 8) | ((std::size_t)d[at + 6] << 16) | ((std::size_t)d[at + 7] << 24);
        const std::size_t n = std::min(said, d.size - body);
        if (std::memcmp(d.data + at, "RIFF", 4) == 0 && n >= 4 && (std::memcmp(d.data + body, "DLS ", 4) == 0 || std::memcmp(d.data + body, "sfbk", 4) == 0))
            return std::make_shared<const std::vector<std::uint8_t>>(d.data + at, d.data + body + n);
        at = body + n + (n & 1);
    }
    return nullptr;
}

Song readMidiTune(ByteSpan data, Findings* findings) {
    Findings sink;
    Findings& fin = findings != nullptr ? *findings : sink;
    SmfImportOptions options;
    options.target = Target::midi();
    const smf::File file = smf::read(data, &fin);
    if (fin.hasErrors()) return makeEmptySong(options.target);
    Song song = importSmf(file, options, &fin);
    song.soundBank = embeddedBank(data);
    return song;
}

std::vector<std::uint8_t> wrapRmid(const std::vector<std::uint8_t>& smf, const std::vector<std::uint8_t>& bank) {
    ByteWriter w;
    const std::size_t data = 8 + smf.size() + (smf.size() & 1);
    w.text("RIFF");
    w.u32le((std::uint32_t)(4 + data + bank.size() + (bank.size() & 1)));
    w.text("RMIDdata");
    w.u32le((std::uint32_t)smf.size());
    w.bytes(smf.data(), smf.size());
    if (smf.size() & 1) w.u8(0);
    w.bytes(bank.data(), bank.size());
    if (bank.size() & 1) w.u8(0);
    return std::move(w.buffer());
}

std::vector<std::uint8_t> writeMidiFile(const Song& song, const MidiFileOptions& options, Findings* findings) {
    const std::vector<std::uint8_t> smf = smf::write(exportSmf(song, options.smf, findings));
    if (options.bank && song.soundBank && !song.soundBank->empty()) return wrapRmid(smf, *song.soundBank);
    return smf;
}

}  // namespace edifon::core
