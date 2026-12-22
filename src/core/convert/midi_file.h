// A MIDI file on its way in or out with the sound bank it carries: RIFF MIDI files (.rmi) hold a Standard MIDI File and
// may hold a DLS or SoundFont bank beside it.
#pragma once
#include <cstdint>
#include <memory>
#include <vector>

#include "core/convert/smf_export.h"
#include "core/convert/smf_import.h"

namespace edifon::core {

// The bank inside a RIFF MIDI file, null when there is none.
std::shared_ptr<const std::vector<std::uint8_t>> embeddedBank(ByteSpan file);

// The tune as a MIDI tune (Target::midi), with its bank. Errors are in the findings.
Song readMidiTune(ByteSpan file, Findings* findings = nullptr);

struct MidiFileOptions {
    SmfExportOptions smf;
    bool bank = false;  // with the tune's own bank, as a RIFF MIDI file, when it has one
};
std::vector<std::uint8_t> writeMidiFile(const Song& song, const MidiFileOptions& options = MidiFileOptions(), Findings* findings = nullptr);

// A RIFF MIDI file of a Standard MIDI File and a bank (a RIFF form of type "DLS " or "sfbk").
std::vector<std::uint8_t> wrapRmid(const std::vector<std::uint8_t>& smf, const std::vector<std::uint8_t>& bank);

}  // namespace edifon::core
