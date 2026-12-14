// The HV-Script language: a script cut into tokens with their byte ranges, checked against the rules of Yamaha's
// format documents, and timed with the rules measured on the MA-5 emulator, so that an editor can colour a script
// and draw it on a timeline. See docs/spec/hv-script.md section 4.
//
// Tokens work on the script's bytes as stored (Shift-JIS for HV#J, ASCII for HV#G and HV#C): every byte of the
// script belongs to exactly one token, in order, so the tokens can always be put back together into the script.
//
// Finding codes of check() (each with the byte offset of the token):
//   hv.header            Error    no "HV#" header, or a language letter that is not J, G, C or K
//   hv.clause_length     Warning  a clause of more than 100 bytes (the tools refuse 101 and more)
//   hv.value_range       Warning  a number outside what the command takes (V1..5, S0..99, L0..1, K/X0..15, U0..9,
//                                 W1..5, octave 1..3, accent and punctuation amounts 1..99)
//   hv.missing_value     Warning  a command that needs a number has none
//   hv.comment_open      Warning  a comment that is not closed
//   hv.not_spoken        Note     characters the voice does not say (katakana, kanji, digits, Latin letters in HV#J)
//   hv.unknown           Warning  a byte or romaji that is no part of the language
//   hv.in_long_vowel     Warning  S, L or W between long vowels: the documents do not guarantee what happens
//   hv.lone_long_vowel   Note     a long vowel with no syllable before it in its clause: it does nothing
//   hv.korean            Note     a Korean script: no rules are known, it is one token
#pragma once
#include <cstdint>
#include <string>
#include <vector>

#include "core/bytes.h"
#include "core/findings.h"
#include "core/model/script.h"

namespace edifon::core::hv {

enum class TokenKind : std::uint8_t {
    Header,          // "HV#J"
    Syllable,        // one spoken unit: a kana (with its small kana), a romaji or pinyin syllable
    LongVowel,       // ー, ～, -, ~ ...; value 1 for the vibrato kind (～, ~)
    Silence,         // a space
    ClauseEnd,       // mark , . ? * (full-width or not); value = the amount after ? or *, -1 if none
    HeightAccent,    // mark ' ^ _ $; value = amount 1..99 or -1
    StrengthAccent,  // mark < >
    AccentClear,     // mark / = &
    ClauseRhythm,    // mark @ ! ; : +
    Volume,          // V; value
    Pitch,           // A..G; mark = the letter, sharp, value = octave or -1
    Speed,           // S
    LengthMode,      // L
    Voice,           // K
    ExtendedVoice,   // X
    UserEvent,       // U
    RhythmDegree,    // W
    Comment,         // [ ... ] with its brackets
    LineEnd,         // CR, LF or CR LF
    NotSpoken,       // a character the voice does not say
    Unknown,         // anything else, kept
};

const char* tokenKindName(TokenKind kind);  // "syllable", for logs and the command line

struct Token {
    TokenKind kind = TokenKind::Unknown;
    std::uint32_t begin = 0, end = 0;  // byte range in the script
    std::int32_t value = -1;           // the number that came with it, -1 if none
    char mark = 0;                     // the ASCII form of a mark or command letter
    bool sharp = false;                // Pitch: '#'
    std::string text;                  // Syllable: the unit as UTF-8 kana (J and G) or pinyin (C); others: empty
    std::int32_t tone = -1;            // Chinese syllable: tone 0..4, -1 if none written
};

// The tokens of a script's bytes (header included).
std::vector<Token> tokenize(ByteSpan script);
// The rules of the documents, as findings with byte offsets.
void check(ByteSpan script, const std::vector<Token>& tokens, Findings* findings);

// When each token sounds, in milliseconds after the trigger, by the rules measured on the MA-5 emulator
// (polyfon docs/smaf-voice.md: kana lengths at speed 50, 20 ms per speed step, pauses 20 * (60 - S) ms, stops
// twice that, 20 ms at least, the first syllable 20 ms after the trigger). Those rules are measured for Japanese;
// for Chinese a syllable is taken as 160 ms at speed 50 (assumed) and measured is false.
struct TokenTime {
    std::int32_t start = 0;
    std::int32_t length = 0;  // 0 for tokens that take no time
};
struct Timing {
    std::vector<TokenTime> times;  // one per token
    std::int32_t totalMs = 0;      // from the trigger to the end of the last sound
    bool measured = true;
};
Timing estimate(const std::vector<Token>& tokens, ScriptDialect dialect);

// The length a kana or kana pair has at speed 50 with its own length (L0), in ms; 0 if the table has no entry.
std::int32_t kanaLengthMs(const std::string& kanaUtf8);

}  // namespace edifon::core::hv
