// A Song becomes a SMAF Phrase file (.spf).
//
// The song should be a phrase song (Target::phrase 1 or 2) and pass the phrase rules of core/check; what does not fit
// is left out with a finding, never refused. The writer follows the rules of docs/spec/smaf-phrase.md section 8.
//
//  - Channels 0..3 of the flattened song are the phrase's channels; the others are left out.
//  - Times go through the song's tempo map to milliseconds and are rounded to the 20 ms tick (the song's timebase for
//    a phrase song). Durations above 16,511 ticks wait behind no-operation events; the play length is the song's.
//  - Notes: key 37..84 need no octave shift; other keys get octave shift events, as few as possible. Velocity is not
//    kept. Every key 0..127 can be written (key 0 as octave 0, key 12 with the shift 4 octaves down).
//  - Voices: slot 0 is the voice channel 0 starts with; then the song's own voices in their order, then the presets
//    used. Presets are DEVO (program), MA-2 FM voices EXVO, raw voices of type F0/F1 their bytes as EXVO/EXWV.
//    A channel that starts on another voice gets a voice select at the start.
//  - Lanes: volume (the short form when the table has the value), pan, pitch bend, modulation (the short form, the
//    nearest depth), the pitch bend range (the exclusive 43 04 02); other lanes are left out.
//  - A channel's starting volume, pan and bend range are written at the start when they differ from the player's
//    (100, 64, 2).
//  - Raw events: FF 1n user events, 00 ss [vv] controls and F0 exclusives are written back (see phrase_import.h).
//  - CNTI: class 0x00, type 0xF0, copy status and count 0 (no restriction); an L1 file carries the song's Info as
//    options (ST, AN, SW, WW, AW, CR, CA, VN, CN, MI, CD, UD) in Shift-JIS when it can, else UTF-8.
//
// When options.original holds the bytes the song was imported from and importing them gives the same song, those
// bytes are returned unchanged: a phrase that was not edited is saved byte for byte.
//
// Finding codes:
//   convert.phrase.channel_dropped   Warning  events on channels above 4 were left out (one finding per channel)
//   convert.phrase.lane_dropped      Warning  control lanes a phrase cannot hold were left out (a count)
//   convert.phrase.voice_dropped     Warning  a voice a phrase cannot hold (it plays program 0) or above the limit
//   convert.phrase.key_clamped       Warning  keys that cannot be written were moved (a count)
//   convert.phrase.gate_clamped      Warning  notes longer than 16,511 ticks were shortened (a count)
//   convert.phrase.raw_dropped       Note     raw events that are not phrase events were left out (a count)
//   convert.phrase.text_lossy        Warning  a text needed characters no code page here can write
#pragma once
#include <cstdint>
#include <vector>

#include "core/findings.h"
#include "core/model/song.h"

namespace edifon::core {

struct PhraseExportOptions {
    const std::vector<std::uint8_t>* original = nullptr;  // the file the song came from, if it is known
};

std::vector<std::uint8_t> exportPhrase(const Song& song, const PhraseExportOptions& options = PhraseExportOptions(), Findings* findings = nullptr);

// What a phrase makes of a song voice (for the checks, which cannot include core/model/voice.h beside core/target.h):
// whether it can be written (an MA-2 FM voice, or a phrase voice chunk kept as a raw voice), its kind and chip in
// words, and what it takes of an L2 phrase's voice memory (the L2 manual 3.5.1: FM 2-op 16 bytes, 4-op 30, PCM 14).
struct PhraseVoiceFacts {
    bool carried = false;
    const char* kind = "";
    Chip chip = Chip::MA3;
    int memoryBytes = 16;
};
PhraseVoiceFacts phraseVoiceFacts(const Voice& voice);

// The phrase key of a MIDI key with an octave shift: octave 0..3 and key 1..12. False when the key cannot be written
// with that shift.
bool phraseKey(int midiKey, int shift, int* octave, int* key);
// The octave shift to use for a key, staying at current when it can: -4..4.
int phraseShiftFor(int midiKey, int current);

}  // namespace edifon::core
