// A SMAF Phrase file (.spf) becomes a Song (docs/spec/smaf-phrase.md).
//
// The song is a phrase song: Target::phrase is the file's level (1 or 2), the chip the generation it plays on (MA-3
// for L1, MA-5 for L2), the timebase the file's (20 ms). Time is kept in the format's own units: the tempo is 125
// beats a minute, so one song tick is one millisecond and one phrase tick is 20 song ticks, exactly.
//
//  - The four channels are song channels 0..3. A note's key is the player's: (octave + octave shift + 3) * 12 + key;
//    the octave shift events go into the keys and are not kept. Velocity is 127 (the format has none). A note keeps
//    its gate as its length, even where the next note on the channel cuts it.
//  - Voices: a DEVO voice is the preset (bank 0, program n) of the handset's phrase voice set; an MA-2 FM voice
//    (EXVO 43 03) becomes an FM voice of the song; other EXVO and EXWV chunks become raw voices of the song that keep
//    the chunk's bytes (Voice::rawType 0xF0 for EXVO, 0xF1 for EXWV). Every channel starts on voice 0; the voice
//    selects of the sequence are voice changes, also those at the start.
//  - Volume (short and long), modulation (depth 0..4 as 0, 32, 64, 96, 127), pitch bend, pan and the pitch bend
//    range exclusive become control lanes.
//  - What the model has no place for is kept as raw events: user events FF 1n as the bytes FF 1n on channel 0; the
//    direct FM note exclusives (43 03 90 Bc/Cc) on their channel and other exclusives on channel 0, as F0 + data;
//    control codes the L1 player skips (L2's 1, 3, 5, 6 and others) and the short pitch form as 00 ss [vv] on their
//    channel. phrase_export writes all of these back.
//  - The play length (all durations) is the pattern's length.
//  - The contents information: the CNTI options of an L1 file (ST, AN, SW, WW, AW, CR, CA, VN, CN, MI, CD, UD) fill
//    the song's Info.
//
// Finding codes:
//   convert.phrase.not_phrase       Error    the file is not a SMAF Phrase file (no MMMG); the song is empty
//   convert.phrase.gate_zero        Note     notes with gate 0, which the player does not sound, were left out (a count)
//   convert.phrase.trailing         Warning  bytes after the last whole event were left out
//   convert.phrase.options_dropped  Note     CNTI option records the song has no place for were left out
//   convert.phrase.opda_not_read    Note     an L2 file's OPDA chunk (its title and other text) was not read
#pragma once
#include "core/bytes.h"
#include "core/findings.h"
#include "core/model/song.h"
#include "core/phrase/phrase.h"

namespace edifon::core {

// Whether bytes are a SMAF Phrase file rather than a ringtone: SMAF with CNTI type 0xF0, or with an MMMG chunk. For
// the places that sniff a file's kind (both are .mmf-like MMMD files).
bool isPhraseFile(ByteSpan bytes);

Song importPhrase(const phrase::PhraseFile& file, Findings* findings = nullptr);
// Reads the bytes first (the reader's findings go to findings too).
Song importPhrase(ByteSpan bytes, Findings* findings = nullptr);

// The tempo of a phrase song: one song tick is one millisecond.
constexpr double kPhraseBpm = 125.0;

// The volume and modulation tables of the short forms (smaf-phrase.md 4).
extern const int kPhraseShortVolume[16];
extern const int kPhraseShortModulation[16];
// The modulation lane value of a depth 0..4.
int phraseModulationValue(int depth);

}  // namespace edifon::core
