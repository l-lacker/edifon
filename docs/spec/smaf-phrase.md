# SMAF Phrase (.spf), levels L1 and L2

SMAF Phrase is Yamaha's format for short sound effects and jingles that an application (Java, BREW, a game, the phone
menu) plays on demand, several at once, beside or instead of a ringtone. It keeps the SMAF container (MMMD, CNTI,
CRC) but replaces the score tracks with one `MMMG` chunk that holds up to four voices (more in L2, section 3) and one 4-channel sequence.
Files have the extension `.spf` (Yamaha's PLF-L1 library renamed them from `.mmf` to `.spf` in version 1.1.0, read:
`D:/GitHub/edifon-ref/text/SMAF Voice Libraries/PLF-L1-e/Document/PLF-L1_v110-e.txt`).

How each statement is known: **measured** (corpus parse or emulator, script named), **read** (document or source
named), **assumed**. The scripts are in `D:/GitHub/edifon-ref/scratch/spec-audio-gfx-hv-phrase/audio/` (e30.py to
e36.py). "Middleware source" is Yamaha's MA-3 sound middleware, public at
https://github.com/wegi1/MA3_YMU762_AND_DISCOVERY_F407VG (commit c43e4d2, folder YMU762): `malib.c` 0.8.0.3 (2002,
"SMAF/Phrase/Audio Error Check Module", the file checker), `maphrcnv.c`/`maphrcnv.h` 1.6.0.0 (2002, the SMAF/Phrase
player), `maphrwrp.h` (the application API). It implements L1 only.

**No emulator measurement is possible with the reference renderer:** `render-ma5.exe` and `render-ma7.exe` load files
through the SMAF converter and refuse every `.spf` with -2018 (contents type) (measured: `OK.spf`, `DeadHeat.spf`).
The emulator DLLs refuse the phrase converter id 2 (`MASMW_CNVID_PHR`) but carry the middleware's own Phrase functions
(engine-dll-api.md section 13, read); measuring needs a harness that calls them. Until then the middleware source is the
strongest evidence.

Corpus: 244 distinct `.spf` files (by MD5): 153 in Yamaha's middleware tests
(`D:/GitHub/mmf_web_player/Yamaha SMAF demo ringtones/MA-3 middleware test audio/smaf_phrase/`: `default`, `Ma2`,
`Ma3`, `default/Error`), 91 in the tools and libraries under `D:/GitHub/edifon-ref/yamaha/` (PLF-L1 effects,
ATS-SMAFPhraseL1/L2 samples) (measured: e30.py). All numbers are big-endian unless said otherwise.

## 1. Levels

| | L1 | L2 |
| --- | --- | --- |
| MMMG version byte | 1 | 2 |
| Authoring tool | ATS-SMAFPhraseL1 (ATS-PL1, plays through an MA-2 emulator `ma2syn.dll`); ATS-SMAFPhraseL2 in "L1 (MA-3 mode)" (version byte assumed) | ATS-SMAFPhraseL2 in "L2 (MA-5 mode)" |
| Target | MA-2, MA-3 (and later, compatible) | MA-5 |
| Voices | built-in program (DEVO), MA-2 FM 2-op/4-op, MA-3 FM (EXVO) | MA-5 FM 2-op/4-op voices and PCM waves (EXVO, EXWV) |
| Contents info | options inside CNTI | CNTI plus OPDA |
| Corpus | 240 files | 4 files (3 Yamaha samples, 1 error test) |

Read: L1 user manual and guidelines in `D:/GitHub/edifon-ref/text/SMAF Phrase Authoring Tool/ATS-SMAFPhraseL1-120-e/Doc/`;
L2 manual `ATS-SMAFPhraseL2-1341-e/Doc/ATS-SMAFPL2_UM_1341_e.txt` 3.3.1 and 3.7 (AT mode L1 "MA-3 mode", L2 "MA-5 mode";
files saved as "SMAF/MA-3" or "SMAF/MA-3/5"); installation guide `ATS-SMAFPhraseL1_insGl100-e.txt` (ATS-PL1 ships
`ma2syn.dll` "MA-2 Emulator"). Version numbers measured on the corpus (e30.py): MMMG header `01 14` in 238 files,
`02 14` in 4, `01 04` in 1 (Yamaha's `xTimeBase.spf` error test).

## 2. Container

| Offset | Size | Field |
| --- | --- | --- |
| 0 | 4 | `MMMD` |
| 4 | 4 | size of the rest of the file; must equal file size - 8 exactly (read: `PhrChk_OverallChunkCheck`; all 244 files, measured) |
| 8 | ... | `CNTI`, optional `OPDA`, `MMMG`, other chunks |
| end - 2 | 2 | CRC-16 over everything before it, the same CRC as ordinary SMAF. Checked (read); 243 of 244 files are right, the one wrong is Yamaha's test `xCRC.spf` (measured) |

Top-level chunk lists in the corpus: `CNTI MMMG` 240, `CNTI OPDA MMMG` 3 (the L2 samples), `CNTI MMMF` 1 (the
`NoMMMG.spf` test) (measured).

The checker reads the chunks in this order (read: `smafpharse_checker`):

1. `CNTI` must be the first chunk, at least 5 bytes.
2. `OPDA`, if the next chunk is one; any other ID is left for step 3.
3. Chunks until the first `MMMG`; other chunks are skipped. Only the first `MMMG` is played. No `MMMG`: error.

### 2.1 CNTI

| Offset | Size | Field | Phrase rule |
| --- | --- | --- | --- |
| 0 | 1 | contents class | must be 0x00 (read: `MALIB_CNTI_CLASS_YAMAHA 0x00`); else -17 |
| 1 | 1 | contents type | must be 0xF0 (`MALIB_CNTI_TYPE_PHRASE`); else -18 |
| 2 | 1 | code type | text encoding of the options: 0x00 Shift-JIS, 0x01 Latin-1, 0x23 UTF-8 (read: `mammfcnv.h` `CONTENTS_CODE_*`) |
| 3 | 1 | copy status | |
| 4 | 1 | copy count | |
| 5 | ... | options (L1) | text records `XX:value,`; in Yamaha's tests `ST:` title, `CR:` copyright, `CD:` date |

Corpus CNTI headers (measured): `00 F0 00 FF 00` 138, `00 F0 00 00 00` 99, `00 F0 01 FD 00` 3 (L2), and Yamaha's error
tests `FF F0..` (`xClass.spf`), `00 00..` (`xType.spf`), `00 F0 FF..` (`xCode.spf`), `00 F0 00 FF 00`
(`xCopyStatus.spf`), `00 F0 00 01 00` (`CopyStatus1.spf`). Which copy-status and code-type values are errors is not
in the checker (it does not test them); the test names suggest handsets do (assumed).

Example, Yamaha's `smaf_phrase/default/Error/OK.spf` (222 bytes, measured: hex dump):

```
0000: 4d4d 4d44 0000 00de                  MMMD, 222
0008: 434e 5449 0000 0053                  CNTI, 83
0010: 00 f0 00 00 00                       class 00, type F0, code 00, copy status 00, copy count 00
0015: 5354 3a 54 65 73 74 ... 2c           "ST:Test for SMAF/Phrase L1," "CR:(C) YAMAHA 2001 All Right Reserved.," "CD:20010117,"
0063: 4d4d 4d47 0000 0079                  MMMG, 121
006b: 01 14                                version 1, time base 0x14 = 20 ms
006d: 494e 464f 0000 000e                  INFO, 14: "SMAF/Phrase " 00 00
0083: 564f 4943 0000 0009                  VOIC, 9
008b: 4445 564f 0000 0001 01               DEVO, 1: program 1
0094: 5345 5155 0000 0048                  SEQU, 72
009c: 00 00 30 00  00 00 70 00 ...         duration 0, channel 0 voice 0; duration 0, channel 1 voice 0; ...
00dc: xx xx                                CRC
```

### 2.2 OPDA (L2)

The L2 samples carry an OPDA chunk with `Dch` blocks like an MA-3/MA-5 ringtone (`ST`, `CR`, `ES`, `A0`, `A2`
records) and a 5-byte CNTI (measured: `DeadHeat.spf` hex dump). The OPDA layout is the one of [smaf-container.md](smaf-container.md); the phrase checker only notes where it is (read).

### 2.3 MMMG

| Offset | Size | Field |
| --- | --- | --- |
| 0 | 1 | version: 1 = L1, 2 = L2. The L1 checker accepts only 1 (read: `MALIB_PHRASE_VERSION 1`; a version error is reported as -16, file error) |
| 1 | 1 | time base in milliseconds: must be 20 (0x14) (read: `MALIB_PHRASE_TIMEBASE 20`; the L1 guideline 8.2: "TimeBase is fixed to 20ms") |
| 2 | ... | sub-chunks: `INFO` (optional), `VOIC` (optional), `SEQU` (required); others are skipped |

Corpus sub-chunk lists (measured): `VOIC SEQU` 228, `INFO VOIC SEQU` 13, and three tests with a misspelt chunk
(`SEQT`, `VNIC`) or none.

`INFO`: free bytes, not interpreted by the player (read: `PhrChk_InfoChunkBody` only records its position). Corpus
values: `"SMAF/Phrase "` + 2 zero bytes (10 files), `"SMAF/Phrase L1"` (4).

## 3. Voices (VOIC)

`VOIC` holds up to four voice chunks in L1; their order gives voice numbers 0..3, which the sequence selects (section 4).
The L2 samples hold more: `DeadHeat.spf` 9 (8 `EXVO`, 1 `EXWV`), `ThinkingTime.spf` 14 (12 and 2), `LevelUp.spf` 5 (4 and
1) (measured while writing core/phrase). How an L2 sequence selects a voice beyond the fourth is not known (perhaps the
long controls 1, 3, 5, 6 of section 4; assumed).
Further voice chunks and unknown IDs are skipped. A voice number without a chunk, or with a chunk the player does not
understand, plays the built-in program 0 (read: `PhrChk_VoiceChunkCheck`). A file without `VOIC` plays every channel
on program 0 (assumed from the same code; Yamaha's `NoVOIC.spf` test exists).

| Chunk | Size | Content |
| --- | --- | --- |
| `DEVO` | 1 (≥1) | "default voice": byte 0 & 0x7F = program number in the handset's built-in phrase voice set (bank 0) |
| `EXVO` | ≥ 21 | "extended voice": an exclusive message `FF F0 len 43 ...F7` with an FM voice (below) |
| `EXWV` | (L2) | a PCM wave for L2 PCM voices (below) |

`EXVO` forms accepted by the L1 player (read: `PhrChk_ExtendVoiceChunkBody`; len = byte 2 = number of bytes after
it, including the final F7):

| Bytes | len | Voice |
| --- | --- | --- |
| `FF F0 len 43 03 ...F7` | 18 or 28 | MA-2 FM voice, 2-op (18) or 4-op (28); the player converts it to MA-3 registers (`ConvertMA3Voice`) |
| `FF F0 len 43 04 01 ...F7` | 20 or 34 | MA-3 FM voice, 2-op or 4-op |

The voice parameters inside these messages are the FM voice formats of [smaf-voices.md](smaf-voices.md). Corpus (measured,
e32.py): `DEVO` 152; `EXVO` 21 bytes `FF F0 12 43 03 00..` (MA-2 2-op) 146; 23 bytes `FF F0 14 43 04 01` (MA-3) 1;
and in the L2 files `EXVO` 25 bytes `FF F0 16 43 05 02 ..` (14), 40 bytes `FF F0 25 43 05 01 ..` (10), and `EXWV` (4).

L2 voice chunks (measured on the 4 L2 files only; not covered by the L1 source):

- `EXVO` = `FF F0 len 43 05 tt pp ... F7`: device 05 (MA-5); tt = 02 with len 0x16 (22 bytes of voice data, the size of an
  MA-5 2-op FM voice) and tt = 01 with len 0x25 (37) for 4-op (assumed from the sizes). The byte after tt varies
  (`81`, `01`), the next is the voice number (00..03, 0F, 23). Their meaning belongs to the MA-5 voice format.
- `EXWV` = `FF F1`, a 2-byte length **low byte first** (`EB 05` = 1515 = chunk size 1519 - 4; the same on all 4
  waves), `43 05 00 nn`, wave data, `F7`. The little-endian length is unusual for Yamaha and is measured, not read.
  `nn` looks like a wave number (00, 01, 03, 04 seen) (assumed).

Size budget: the L2 tool warns when the voice RAM of one phrase exceeds 1792 bytes, counting 16 bytes per FM 2-op
voice, 30 per FM 4-op and 14 per PCM voice (read: L2 manual 3.5.1).

## 4. The sequence (SEQU)

The sequence is a list of events, each a duration followed by an event, without an end mark: it ends with the chunk.
Durations and gate times count 20 ms ticks and use the HandyPhone two-form length: one byte 0x00..0x7F, or two bytes
`1aaaaaaa bbbbbbbb` = 128 + (a << 7) + b (read: `MaPhr_Convert`, `PhrChk_SequenceChunkCheck`). Every event must have at
least 3 bytes left when it starts (checker). The play length is the sum of all durations × 20 ms; it must be more than
1 tick (`MALIB_MIN_PHRASE_DATA_LENGTH 1`), otherwise -22.

| First event byte | Following bytes | Meaning (read: `MaPhr_Convert`) |
| --- | --- | --- |
| `cc` = 0x01..0xFE | gate (1 or 2 bytes) | note: bits 7-6 channel 0..3, bits 5-4 octave 0..3, bits 3-0 key. Key number = (octave + octave shift + 3) × 12 + key, clamped to 0..127, velocity 127. Gate 0 = no note. The note sounds until the gate ends |
| `00` `ss` (ss & 0x30 = 0x00) | | short volume: channel = ss bits 7-6, volume = table[ss & 0x0F] = 0, 0, 31, 39, 47, 55, 63, 71, 79, 87, 95, 103, 111, 119, 127, 127 |
| `00` `ss` (0x10) | | ignored (pitch bend short form in HandyPhone scores) |
| `00` `ss` (0x20) | | short modulation: depth table[ss & 0x0F] = 0, 0, 1, 1, 2, 2, 2, 2, 3, 3, 3, 3, 4, 4, 4, 4 |
| `00` `ss vv` (0x30) | | long control, code = ss & 0x0F: 0 voice select (vv & 3 = voice 0..3), 2 octave shift (0..4 up, 0x81..0x84 down 1..4, other values 0), 4 pitch bend (vv 0..127, 64 centre, sent as vv << 7), 0x0A pan (0..127), 0x0B channel volume (0..127). Other codes are skipped |
| `FF F0 len` data | | exclusive, len bytes follow (1-byte length). The L1 player acts on two 6-byte messages: `43 03 90 Bc ll F7` / `43 03 90 Cc hh F7` (direct block/F-number note: low byte, then high byte; bit 5 of hh = key on, clear = key off; c = channel) and `43 04 02 0c rr F7` (pitch bend range rr semitones, at most 24) |
| `FF 1n` | | user event n (0..15): the application's callback is called with n |
| `FF` xx (other) | | no operation (`FF 00` in practice) |

Each channel plays one note at a time (read: L2 guidelines `ATS-MA3-SMAFP_GL_324_e.txt`/`ATS-MA5-SMAFP_GL_194_e.txt` 2.3,
"the number of sound generation for each channel is 1 tone (monophonic)"; the player keeps one key per channel).
Voice changes take effect at the next note (`bNew`). Channel state at the start of each play (read: `InitChInfo`,
`PutInitPhraseMessage`): voice 0, volume 100, modulation 0, pitch bend 64, bend range 2, octave shift 0, expression and
pan from the application (`Phrase_SetVolume`, `Phrase_SetPanpot`).

All 242 `SEQU` chunks of the corpus (L1 and L2) parse with this grammar to exactly their end (measured: e34.py).
What they use (measured): keys 1..12 only (never 0 or 13..15; the MMF web player flags 0 and 13..15 as "prohibited by
SMAF 3.05", read: `D:/GitHub/mmf_web_player/src/smaf/sequence.js` `hpsNoteValidationWarnings`); all four octaves and
channels about equally; exclusives only `43 03 90..` (2344); user events `FF 10`..`FF 1F`; play lengths 80 ms to
36.56 s. L2 files use more long-control codes: 1 (values 1, 0x81), 3, 5, 6 (651 times, values 37..71+; in L1 files
never); the L1 player skips them, their meaning is not known.

Keys 0 and 13..15 are not checked by the L1 player (they go through the formula like the others); the MMF web player
flags them and no corpus file uses them, so a reader accepts them and a writer uses 1..12 only.

The formula (octave + 3) × 12 + key gives MIDI note numbers: Yamaha's test `OK.spf` decodes to 60, 62, 64, 65, 67, 69,
71, 72 and then the chord 60, 64, 67, a C major scale and triad (measured: decode of its SEQU, worked example below). So
key 12 of octave o is the C of octave o + 1 and key 1 is C sharp (inferred from that test file; the pitch tables of
the MA-2 note command were not traced). Polyfon (`SmafSequence.kt`) and the MMF web player use the same formula (read).

Worked example, the start of `OK.spf`'s `SEQU` (measured: hex dump): `00 00 30 00` (t 0, channel 0 voice 0), `00 00 70 00`,
`00 00 B0 00` (channels 1, 2), `00 00 3B 7F`, `00 00 7B 7F`, `00 00 BB 7F` (volume 127 on channels 0..2), `00 00 3A 40` ...
(pan 64), then `00 1C 18` (t 0, note: channel 0, octave 1, key 12, gate 24 ticks = 480 ms), `19 22 18`
(+25 ticks, octave 2 key 2), `19 24 18`, `19 25 18`, `19 27 18`, `19 29 18`, `19 2B 18`, `19 2C 31`, `32 1C 64`,
`00 64 64` (channel 1), `00 A7 64` (channel 2), `65 FF 00` (NOP 101 ticks later, the end).

## 5. Playback model

From the API (read: `maphrwrp.h`, `maphrcnv.c`):

- up to 4 phrases (IDs 0..3, `MAX_PHRASE_CHANNEL 4`) are loaded and play at once; phrase n uses
  synthesizer channels 4n..4n+3, so all four together use 16 channels and at most 16 notes (L2 guidelines 2.3);
- `Phrase_Play(ch, loop)`: loop 0 = endless, 1 = once, n = n times; at the end of each pass the application gets
  `MASMW_REPEAT`, at the end `MASMW_END_OF_SEQUENCE`;
- `Phrase_SetVolume` and `Phrase_SetPanpot` set expression and pan of the phrase's four channels;
- `Phrase_SetLink(ch, slave)` binds phrases so that they start together (master/slave);
- `Phrase_Pause`, `Phrase_Restart`, `Phrase_Seek` (milliseconds), `Phrase_GetLength` (= play length);
- user events call the application with 0..15. The L1 guideline (8.5) offers them instead of ADPCM, which phrases
  cannot carry.

## 6. Limits

| Item | Limit | How known |
| --- | --- | --- |
| Channels per phrase | 4, one note each | read (guidelines, source); no phrase in the material overlaps notes on a channel (measured) |
| Voices per phrase | 4 | read (source `MAX_PHRASE_VOICES`) |
| Phrases at once | 4 | read |
| Time base | 20 ms | read; 243 of 244 corpus files |
| Duration, gate | at most 16,511 ticks (330.2 s) | read (two-byte form) |
| Play length | more than 20 ms | read (checker) |
| Voice RAM (L2 tool) | 1792 bytes per phrase | read |
| Converted size (MA-3/MA-5 authoring tools) | 256,000 bytes | read: MA-3 and MA-5 phrase guidelines 4.5/4.7 |
| SMF input (ATS-PL1) | format 0, 4 parts, no drum kit (each drum sound takes a channel), bank MSB 122 normal / 123 drum, a "channel reserve" event per channel | read: `FSG-ATSSPL1-e.txt`, `ATS-SMAFPhraseL1_Gl100-e.txt` |

## 7. How it differs from an ordinary SMAF file

- CNTI type 0xF0 and class 0x00 are mandatory; a SMAF player refuses the file (-18 from the emulators' SMAF converter,
  measured).
- No `MTR`/`ATR`/`GTR`: one `MMMG` with `INFO`, `VOIC`, `SEQU`.
- One fixed time base (20 ms) for durations and gates.
- The sequence is close to a HandyPhone Standard (MA-1/MA-2) score track (note byte with channel/octave/key, two-form
  lengths, `00 ss` controls, `FF F0` exclusives), but without the `00 00 00 00` end mark, with `FF 1n` user events,
  and with long-control code 0 meaning "voice 0..3 of this file" instead of a program number. The score-track grammar
is in [smaf-sequence.md](smaf-sequence.md), the container rules (contents type 0xF0) in [smaf-container.md](smaf-container.md).
- Voices are embedded per file (or refer to the built-in phrase set by program number); there is no Mtsu setup.
- There is no seek/phrase info chunk; the whole sequence plays.

## 8. Writer rules

Write `MMMD`, `CNTI` = 00 F0 code status count (+ options for L1), optional `OPDA` (L2), `MMMG` = version, 0x14,
optional `INFO`, `VOIC` with 1..4 voice chunks, `SEQU`, CRC. Keep every event complete, keys 1..12, gates ≥ 1, the
total length above 1 tick. For L1 voices use `DEVO` or the exact EXVO sizes above (other sizes silently fall back to
program 0). Because the reference renderer cannot load `.spf`, a writer's output can only be checked against the
middleware rules until a phrase-capable harness exists.

## 9. The .m3h files

The 71 `.m3h` files of the corpus are not phrases and not SMAF. Each sits beside an `.mmf` of the same name in Yamaha's
MA-3 middleware tests (`MA-3 middleware test audio/smaf_ma3/play/*` 41, `smaf_ma3/songs` 30; all 71 have their
`.mmf`) (measured). Layout (measured on all 71, e33.py):

| Chunk | Size | Content |
| --- | --- | --- |
| `ma3a` | whole file - 8 | container |
| . `info` | 9 | holds `tmpo` (1 byte, value 0x04 in every file) |
| . `strm` | optional (29 files, those with stream PCM) | stream wave data; starts `00 00 00 01 40 00 00 00 00 00 19 B8` then ADPCM-looking bytes (`80 08 80 ..`, the silence pattern of section 4 of `smaf-audio.md`) |
| . `init` | | initialisation data (register-like bytes) |
| . `sequ` | | sequence data (starts `80 10 81 64 64 ..` in all files) |

Lower-case IDs, big-endian sizes like SMAF. The name and the pairing suggest a pre-converted MA-3 hardware stream ("MA-3
audio"?) of the same tune, the expected output of the middleware's converter for the test (assumed). Edifon does not
need to read them; a corpus tool should skip them.

## 10. How Edifon reads and writes a phrase

Code: src/core/convert/phrase_import.h, phrase_export.h, the phrase rules in src/core/check/phrase_rules.cpp; tests in
tests/core/convert/test_phrase_convert.cpp and tests/core/check/test_phrase_check.cpp.

- A phrase is a song with Target::phrase = 1 or 2 (the project file's target.phrase, format 1.2), chip MA-3 for L1 and
  MA-5 for L2, and the file's time base. The tempo is 125 beats a minute, so one song tick is one millisecond and a
  phrase tick of 20 ms is 20 song ticks exactly.
- Keys are the player's: (octave + octave shift + 3) × 12 + key, clamped to 0..127. The shifts go into the keys; the
  writer puts shifts back where a key needs one. Every key 0..127 can be written: 37..84 need no shift, key 0 is octave 0
  key 12 with the shift 4 octaves down, key 127 octave 3 key 7 with the shift 4 up. Yamaha's own test files have keys
  that the clamp changes: 2048 of 23,841 notes in 128 files (the `Voice/122-0-n.spf` tests and others) compute below
  0 or above 127 (measured: ph.py over the corpus and the tools; the player's clamp is read, `MaPhr_Convert`).
- Voices: DEVO is the preset (bank 0, program n) of the handset's phrase set; an MA-2 FM EXVO becomes an FM voice of the
  song when core/smaf/voice_msg decodes and re-encodes it to the same bytes (it does for every one: 292 in the 335 files,
  measured by the round-trip test); the
  other EXVO and EXWV chunks are kept as raw voices with their bytes. The writer puts the voice channel 0 starts with
  in slot 0, then the song's voices, then the presets used.
- Volume (short and long forms), modulation (depth 0..4 as 0, 32, 64, 96, 127), pitch bend (vv - 64) × 128, pan and
  the bend range exclusive 43 04 02 are control lanes. User events, the direct FM note exclusives, the short pitch form
  and the long-control codes the L1 player skips are raw events, written back as they were.
- The CNTI options of L1 files: ST, AN, SW, WW, AW, CR, CA, VN, CN, MI, CD, UD are the song's text fields; the material
  has CR 193, ST 192, CD 154, and the binary M2 and the signatures A0, A2 176 each (measured: ph.py), which are not
  kept. L2 files keep their text in OPDA, which the reader does not take yet.
- Round trips (measured, tests): all 335 phrase files of the corpus and the tools that have an MMMG chunk are written
  back byte for byte when the writer is given the file the song came from and the song is unchanged; written afresh,
  every one reads back as the same song (every note, lane, voice change and raw event, the voices and the length).
  No phrase in the material plays two notes at once on one channel (measured: the phrase rules over 334 files).

The phrase rules (core/check, PhraseProfile): 4 channels of one note each; L1 4 voices; MA-2 FM, the phone's phrase
voices or kept phrase voice chunks only; volume, pan, pitch bend, its range and modulation only; no velocity; 20 ms
steps; more than 20 ms long; 256,000 bytes; L2 voice memory 1792 bytes. Yamaha's 334 phrases pass without an error
except its 4 ms time base test (measured).

How the emulator DLLs would play a phrase (their own Phrase functions, not MaSound_Create) is in
[engine-dll-api.md](engine-dll-api.md) section 13 (read, not run).

## 11. Open questions

- Phrase playback was not measured: the reference renderer refuses `.spf`, and converter 2 (masound.h
  `MASMW_CNVID_PHR`) is refused by every emulator build (engine-dll-api.md 3.1). A harness that calls the DLLs'
  Phrase functions (engine-dll-api.md section 13) would settle the questions below, and L2 support in particular.
- L2 (version 2): the MA-5 voice chunk layouts (`43 05 01/02`), `EXWV` fields, the long-control codes 1, 3, 5, 6, and
  whether L2 adds sequence features beyond L1. Only 3 real L2 files exist in the material.
- The pitch of key 1 is inferred from one test file (section 4), not measured on an engine.
- What the copy-status and code-type tests (`xCopyStatus.spf`, `xCode.spf`, `CopyStatus1.spf`) expect.
- The built-in voice set that `DEVO` program numbers select on each chip (the L1 voice list is in the ATS-PL1 manual;
  not tabulated here).
- The `.m3h` chunk contents (`init`, `sequ`).
