// SMAF Phrase (.spf), levels 1 and 2: short sound effects and jingles that an application starts on demand
// (docs/spec/smaf-phrase.md).
//
//   MMMD
//     CNTI     contents class 0x00, type 0xF0; L1 options follow the 5 bytes
//     OPDA     L2 only
//     MMMG     2 bytes: version (1 = L1, 2 = L2), time base in ms (20); then
//       INFO     free bytes
//       VOIC     voices (L1: up to 4): DEVO (a built-in program), EXVO (an FM voice in an exclusive), EXWV (L2: a wave)
//       SEQU     the sequence
//   CRC-16
//
// readPhrase keeps every chunk; writePhrase rebuilds VOIC and SEQU from the decoded voices and events and writes the
// rest as it was, so that writePhrase(readPhrase(x)) == x for every file whose CRC was right (the writer computes
// the CRC anew).
//
// Finding codes:
//   phrase.not_smaf        Error    no MMMD header
//   phrase.size            Warning  the MMMD size does not match the file
//   phrase.crc             Warning  the CRC is wrong
//   phrase.class           Warning  contents class not 0x00 (the L1 player refuses it)
//   phrase.type            Warning  contents type not 0xF0
//   phrase.no_mmmg         Error    no MMMG chunk
//   phrase.version         Note     MMMG version other than 1 (2 is L2; the L1 player refuses it)
//   phrase.timebase        Warning  a time base other than 20 ms
//   phrase.no_sequ         Error    MMMG without SEQU
//   phrase.voices          Warning  an L1 phrase with more than 4 voices; the player takes the first 4 (the L2
//                                   samples have up to 14, smaf-phrase.md 3)
//   phrase.voice_unknown   Note     an EXVO the L1 player does not take (it plays program 0 instead)
//   phrase.sequence        Warning  the sequence ends inside an event; the rest is kept as bytes
//   phrase.short           Warning  the sequence lasts 1 tick or less (the L1 player refuses it)
//   phrase.truncated       Warning  a chunk says more than there is
#pragma once
#include <cstdint>
#include <string>
#include <vector>

#include "core/bytes.h"
#include "core/findings.h"

namespace edifon::core::phrase {

struct PhraseChunk {
    std::string tag;                  // 4 bytes
    std::vector<std::uint8_t> data;
    std::uint32_t declaredSize = 0;
    bool rebuilt = false;             // written from the decoded fields
};

struct PhraseVoice {
    enum class Kind : std::uint8_t {
        Default,   // DEVO: a program of the handset's own phrase voices
        Ma2Fm,     // EXVO: FF F0 len 43 03 ... F7, len 18 (2 operators) or 28 (4)
        Ma3Fm,     // EXVO: FF F0 len 43 04 01 ... F7, len 20 or 34
        Ma5Fm,     // EXVO of L2: FF F0 len 43 05 ... F7 (the MA-5 voice format)
        Wave,      // EXWV of L2: FF F1, a 2-byte length (low byte first), 43 05 00 nn, the wave, F7
        Unknown,   // kept as bytes; the L1 player plays program 0
    };
    Kind kind = Kind::Unknown;
    std::string tag;                  // DEVO, EXVO, EXWV or another
    std::vector<std::uint8_t> data;   // the chunk's data as stored
    std::int32_t program = -1;        // Default: the program number
    std::int32_t operators = 0;       // FM: 2 or 4
};

struct PhraseEvent {
    enum class Kind : std::uint8_t {
        Note,             // channel, octave 0..3, key 1..12 (the byte's low nibble), gate
        ShortVolume,      // 00 0x: volume from a table of 16
        ShortPitch,       // 00 1x: ignored by the player
        ShortModulation,  // 00 2x
        Control,          // 00 3x vv: code = low nibble, value
        Exclusive,        // FF F0 len data
        UserEvent,        // FF 1n
        Nop,              // FF xx (FF 00 in practice)
    };
    Kind kind = Kind::Nop;
    std::uint32_t tick = 0;           // absolute, in ticks of the time base (20 ms)
    std::uint32_t delta = 0;          // the duration before it
    std::int32_t channel = 0;         // 0..3
    std::int32_t octave = 0;
    std::int32_t key = 0;
    std::uint32_t gate = 0;
    std::int32_t code = 0;            // Control: the code; Short*: the nibble; UserEvent: n; Nop: the second byte
    std::int32_t value = 0;           // Control: the value
    std::vector<std::uint8_t> data;   // Exclusive: the bytes after the length
    std::vector<std::uint8_t> raw;    // the event as stored, duration included; empty for an event made in the program
};

struct PhraseFile {
    std::vector<PhraseChunk> chunks;       // the file's chunks in order; MMMG is rebuilt
    std::uint8_t version = 1, timebase = 20;
    std::vector<PhraseChunk> mmmg;         // MMMG's sub-chunks in order; VOIC and SEQU are rebuilt
    std::vector<PhraseChunk> voic;         // VOIC's sub-chunks in order: voices rebuilt, others kept
    std::vector<PhraseVoice> voices;       // DEVO, EXVO, EXWV in order (in L1 the first four are voices 0..3)
    std::vector<PhraseEvent> events;
    std::vector<std::uint8_t> sequenceTrailing;  // bytes after the last whole event
    std::vector<std::uint8_t> fileTrailing;      // bytes after the declared end of MMMD
    std::uint8_t contentsClass = 0, contentsType = 0xF0, codeType = 0, copyStatus = 0, copyCount = 0;
    std::vector<std::uint8_t> cntiOptions;       // L1 options text after the 5 bytes
    bool crcOk = false;
    std::uint32_t lengthTicks = 0;               // the sum of all durations
};

PhraseFile readPhrase(ByteSpan bytes, Findings* findings);
std::vector<std::uint8_t> writePhrase(const PhraseFile& file);
std::vector<std::uint8_t> encodeEvent(const PhraseEvent& event);  // raw if present, else built from the fields
std::uint16_t smafCrc(ByteSpan bytes);                              // SMAF's CRC-16 over these bytes

// The sequence as a score: what each of the four channels plays, with times in ticks of the time base.
struct PhraseNote {
    std::uint32_t start = 0, length = 0;  // length = the gate; a note is cut by the next note on its channel
    std::int32_t key = 60;                // MIDI key: (octave + shift + 3) * 12 + key, clamped to 0..127
};
struct PhraseControl {
    std::uint32_t tick = 0;
    std::int32_t control = 0;             // MIDI controller (7 volume, 10 pan, 1 modulation) or 128 pitch bend
    std::int32_t value = 0;
};
struct PhraseVoiceChange {
    std::uint32_t tick = 0;
    std::int32_t voice = 0;               // 0..3: the voice of VOIC
};
// The L1 player's direct notes: exclusive 43 03 90 Bc ll F7 then 43 03 90 Cc hh F7 set the FM block and F-number of
// channel c (bit 5 of hh: key on). The bit layout beyond the key-on bit and the pitch of an F-number on each chip were
// not traced (smaf-phrase.md 4), so they are kept as the two bytes.
struct PhraseDirect {
    std::uint32_t tick = 0;
    bool high = false;        // the Cc message (hh), else the Bc message (ll)
    std::uint8_t value = 0;
    bool keyOn = false;       // high only: bit 5
};
struct PhraseChannel {
    std::vector<PhraseNote> notes;
    std::vector<PhraseDirect> direct;
    std::vector<PhraseControl> controls;
    std::vector<PhraseVoiceChange> voiceChanges;
};
struct PhraseScore {
    PhraseChannel channels[4];
    std::vector<std::uint32_t> userEvents;  // ticks of FF 1n events (n in userEventNumbers)
    std::vector<std::int32_t> userEventNumbers;
    std::uint32_t lengthTicks = 0;
    std::uint32_t tickMs = 20;
};
PhraseScore toScore(const PhraseFile& file);

}  // namespace edifon::core::phrase
