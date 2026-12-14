# Humanoid Voice (HV): the Mthv chunk, HV-Script and the HV library files

HV ("Humanoid Voice") is the speech and singing synthesis of the MA-5 and MA-7 chips: a SMAF file carries short texts
(HV-Scripts) that a voice channel of the score speaks when the sequence tells it to. This document gives the chunk
layout, how scripts are started, the script language, and the file types of Yamaha's HV tools and libraries. The
container rules are in [smaf-container.md](smaf-container.md), the score track that carries the triggers in
[smaf-sequence.md](smaf-sequence.md); [voice-files.md](voice-files.md) lists the same library files among the voice files.

How each statement is known: **measured** (here, with `D:/GitHub/edifon-ref/tools/polyfon-render/render-ma5.exe` or
over the files; scripts e50.py to e53.py in `D:/GitHub/edifon-ref/scratch/spec-audio-gfx-hv-phrase/audio/`),
**measured (polyfon)** (on the same MA-5 emulator, recorded in `D:/GitHub/polyfon/docs/smaf-voice.md`), **read** (a
named document or code), **assumed**.

Documents used (all under `D:/GitHub/edifon-ref/text/`): Japanese HV-Script format
`SMAF Authoring Tool/ATS-MA5-SMAF/ATS-MA5-SMAF-D140-e/Doc/HV-Script_JP_203_e.txt` ("JP spec"), Global format
`HV-Script_GL_100_e.txt` ("GL spec"), Chinese format `HV-Script_CN_100_e.txt` ("CN spec"), the Japanese format guide
`HV-Script/HV-Script_FG_JP_v10/HV-Script_FG_JP_v10.txt`, Yamaha's HV know-how notes `HV-Script/HSK-MA5-100-j/HSK-MA5(J).txt`
(Japanese, not Korean despite the folder), `HVTool_UM_160_e.txt` (HV voice and script tool), `HV-Script Decorator/HVD-121-j/Documents/HVD_UM_v121.txt`,
and the MA-5 authoring guideline `ATS-MA5-SMAF_GL_140_HV_e.txt` ("MA-5 guideline").

**Korean.** A Korean HV-Script specification existed but is not in the material: the ATS-MA5 1.4.0 introduction says
"The support for Korean HV-Script was discontinued ... HV-Script_KR.pdf was deleted" (2005-09-22, read:
`ATS-MA5-SMAF_INT_140_e.txt`). The engines still know it: the MA-7 middleware accepts the headers `HV#J`, `HV#K` and
`HV#C` and has a Korean driver (read: Ghidra decompilation of the MA-7 Android library in
`D:/GitHub/edifon-ref/scratch/engine-api/ext/libsmaf/docs/ghidra_ma7_arm32/`, `HvChecker.c`, `MaHvDrvKR_*.c`). No `HV#K`
script exists in the corpus or the tools (measured).

## 1. Where HV lives

| Item | Value | How known |
| --- | --- | --- |
| Chips | MA-5 and MA-7 (MA-3 content has no HV) | read: MA-5 guideline 2.2, table 2 (one HV voice beside FM/WT/stream) |
| Track | the Mobile Standard track of the content: `MTR\x06` (MA-5, format 2) or `MTR\x07` (MA-7, format 3) | measured: 44 distinct corpus files with `Mthv`: 43 in `MTR\x06`, 1 in `MTR\x07` |
| Position | after `Mtsq` (and after `Mtsp` when present): `Mtsu Mtsq Mthv` 29, `Mtsu Mtsq Mtsp Mthv` 15 | measured |
| Contents types | 0x35, 0x45, 0x37 (MA-5), 0x39 (MA-7); classes 0x00, 0x01, 0x02 | measured |
| Voices at once | 1 | read: MA-5 guideline table 2 |

## 2. The Mthv chunk

```
Mthv
  Mhvs            setup: records
  HVP\0           optional: extended voice parameters (HVD only)
  Mhsc            scripts
    Msc\x00 .. Msc\x1F ...
```

Measured on the 44 files (e50.py): `Mhvs Mhsc` 25, `Mhvs HVP\0 Mhsc` 19.

### 2.1 Mhvs

Records of a 2-letter ASCII tag, a 16-bit big-endian length and the value (read (polyfon); measured: every one of the 44
`Mhvs` is exactly one record).

| Tag | Length | Value |
| --- | --- | --- |
| `CH` | 1 | the HV channel, 0..15 (values 15, 11, 10, 1, 13, 0 in the corpus) |

Example (`TheWholeEnchilada.mmf`, measured): `4D 68 76 73 00 00 00 05 43 48 00 01 0F` = `Mhvs`, 5 bytes, `CH`, 1, channel 15.
In the authoring tool the channel comes from the SMF meta event `FF 7F 06 43 02 01 02 cc 01` "MA-5 HV voice channel
designation" (read: MA-5 guideline table 4 and 4.6.8), or from the tool's preferences.

### 2.2 HVP\0

The extended voices X0..X15 of the script (section 4.4), as an `HVP\0` chunk that holds only its `HVD\0` sub-chunk (the
`.hvp` file of section 6 carries `HVD\0` and the names `HVN\0`; the SMAF copy drops the names). Measured on Yamaha's
sample: `SMAFHVSample.mmf`'s `HVP\0` (104 bytes) is `HVD\0`, 96 bytes, starting with the same bytes as the `HVD\0` of
`SMAFHVSample.hvp` beside it (e52.py). `HVD\0` = records of 48 bytes: voice number (1 byte), 47 parameter bytes. The
meaning of the parameters is not documented in the material; HVTool edits them (pitch shift, fixed pitch and
dictionary per voice, by analogy with the default voice map, assumed).

### 2.3 Mhsc

Sub-chunks `Msc`n, n = script ID. Each holds one script, starting with its header (`HV#J` ...), in the bytes of its
encoding, no terminator; line ends CR LF as written by the tools (measured). Corpus: 1 to 32 scripts per file, IDs from 0,
sizes 14 to 983 bytes, headers `HV#J` 338, `HV#C` 9 (measured). The scripts are byte-identical to those of the project's
`.hs5` script set (measured: all 7 scripts of `SMAFHVSample`, e52.py).

## 3. Starting a script

| Rule | How known |
| --- | --- |
| A **channel pressure** event `Dn vv` on the HV channel n starts script vv (= `Msc` number) | measured (polyfon) on 39 files; measured here: in `SMAFHVSample.mmf` the 15 events `DF 00`..`DF 05` (channel 15, its CH record) start the voice (voice RMS 3535 = render minus render with `Mthv` renamed); moved to channel 14 (`DE`) the render is identical to the one without voice (same checksum) (e53.py) |
| A new trigger ends the current script at once; the new one starts 20 ms later on the MA-5 emulator, at once on the MA-7 | measured (polyfon) |
| A value with no script only ends the current one; the same script can be started again | measured (polyfon) |
| Notes on the HV channel do not start scripts in SMAF; no other trigger exists | measured (polyfon) |
| In the authoring tool's **SMF input**, note-on keys 0..63 on the HV channel are the script IDs; note-off, program change and bank select are ignored on that channel | read: MA-5 guideline 4.1, 4.2, 4.3, 4.4.1. The tool turns them into channel pressure (assumed from the corpus: no file has notes on its HV channel that start a voice) |
| Different HV note-ons must be at least 100 ms apart (the tool refuses to save otherwise) | read: MA-5 guideline 7.1 |
| On the HV channel channel volume, panpot, expression and the pitch bend range apply to the voice; modulation, hold, resonance, brightness, all note off and mono mode do not | read: MA-5 guideline 4.4.x; volume and pan measured (polyfon) |

The script ID range is 0..63 at the SMF level (read); the corpus uses 0..31 (measured).

## 4. HV-Script language

### 4.1 Header

The first 4 bytes, ASCII: `HV#` and a language letter (read: JP/GL/CN spec 3.1).

| Header | Language | Body encoding | Accepted by the engines |
| --- | --- | --- | --- |
| `HV#J` | Japanese | Shift-JIS, hiragana | yes |
| `HV#C` | Chinese (Mandarin) | ASCII pinyin with tone digits; comments may use GB2312, Big5 | yes |
| `HV#K` | Korean | (specification withdrawn) | yes (MA-7 code) |
| `HV#G` | "Global": ASCII romaji | ASCII | **no**: tool-only; the tool converts it to `HV#J` hiragana when it plays or saves (GL spec 2, 3.1). No `.mmf` contains one (measured) |

The engine checks only the header and a minimum length of 5 bytes (read: decompiled `HvChecker`).

### 4.2 Body (Japanese, JP spec 3.2; the Chinese and Global specs follow the same structure)

Letters are case-insensitive and full-width and half-width forms are equal in `HV#J` (JP spec 3.2); in `HV#G` lower case is
text and upper case are marks (GL spec 3.2).

| Element | Syntax | Meaning |
| --- | --- | --- |
| Reading mark | full-width hiragana (one syllable each; a kana with a following small ゃゅょぁぃぅぇぉ forms one syllable) | spoken as written (write the sound: わたしわ, not わたしは). ゔ is written う゛ and read as ば/び/ぶ/べ/ぼ (JP table 1) |
| Long vowel | `ー` (level), `～` (vibrato) | extends the previous syllable; repeatable |
| Silent | space | a fixed pause; repeatable |
| Clause end | `、 ， 。 ． ？ ＊` | ends a clause: 、， one pause, 。． two. `？` raises and `＊` lowers pitch and volume of the last syllable (question / falling tone) with two pauses; an optional 1..99 after them sets the amount |
| Height accent | `'` raise at the onset, `^` raise during, `_` lower at the onset, `$` lower during; optional 1..99 or repetition = amount | before a syllable or long vowel; accumulates until a clause end or a clear |
| Strength accent | `<` louder, `>` softer during the sound | as above |
| Clear | `/` pitch, `=` volume, `&` both | resets accumulated accents |
| Clause rhythm | `@ ! ; : +` at a clause start | @ up at the 2nd syllable and down at the end; ! the reverse; ; up; : down; + random pitch |
| Volume | `V1`..`V5` (default V4) | -24, -18, -12, -6, 0 dB |
| Pitch | note `C`..`B` with `#`, octave 1..3 (default 2 = the voice's own register) | sets the pitch for singing |
| Speed | `S0`..`S99` (default 50) | higher = shorter syllables |
| Length unification | `L0` (own lengths, default) / `L1` (all equal) | |
| Voice | `K0`..`K15` default voices (table below), `X0`..`X15` extended voices from `HVP` | |
| User event | `U0`..`U9` | message to the playing application |
| Rhythm degree | `W1`..`W5` (default 3) | scales accents and clause rhythm: 1/6, 1/2, 1, 2, 5 |
| Comment | `[ ... ]` | ignored; no nesting, not inside a command |

Default voices K0..K15 (JP spec 6, read): 0 Normal Man, 1 Normal Woman, 2 Onih-san, 3 Oneh-san (+300 cent), 4 Boy (+700),
5 Girl (+1200), 6 Radio Voice Man (+100), 7 Radio Voice Woman (+300), 8 Hard-boiled (-1200), 9 Witch, 10 Hanazumari (stuffy
nose), 11 Shitatarazu (lisp, +200), 12 Water, 13 Martian, 14 Robot (fixed pitch, no intonation), 15 Synth (+1200).

Chinese (CN spec 3.2.1, read): a reading mark is a pinyin syllable in lower case followed by a tone digit 0..4 (0 = light
tone), e.g. `ni2hao3ma0`; third-tone sandhi and light-tone pitch follow the syllable before.

### 4.3 Limits

- At most 100 bytes per clause (between clause ends; `?` and `*` count as clause ends; long-vowel and silent marks count
  as 2 bytes; the header counts only if the script has no clause end); the tool refuses 101 bytes and more. Script data
  above 0x7FFFFFFF bytes cannot play (read: MA-5 guideline 7.2; MA-7 guideline 9.x has the same text).
- Do not use `S`, `L`, `W` inside a run of long vowels (read: JP spec 3.2.3).
- Yamaha's own workaround for the 100-byte limit: `S70,Sxx` (a shortest pause) (read: HSK-MA5(J) know-how notes).

### 4.4 Timing (Japanese, MA-5 emulator)

Measured (polyfon), summarised: a syllable lasts its own length + 20 × (50 - S) ms, at least 20 ms; own lengths at S50
are 100..260 ms per kana (table in `smaf-voice.md`); with `L1` every syllable is 160 ms at S50; a long vowel lasts what
the syllable before it would; a pause (、，space) 20 × (60 - S) ms, a stop (。．？＊) 40 × (60 - S) ms, at least 20 ms; the
first syllable starts 20 ms after the trigger; katakana, kanji, digits and letters are not spoken and take no time;
accent, voice, volume and pitch marks change no length. The voice's clock steps in 20 ms.

## 5. Reader and writer rules

- Read `Mthv` from any Mobile Standard track; ignore unknown `Mhvs` records and sub-chunks.
- A script is text with a 4-byte header; decode by header (J: Shift-JIS, C: ASCII/GB2312 in comments). Never rely on a
  terminator.
- To find when a script plays, scan the track for `Dn vv` with n = CH.
- A writer emits `Mhvs` = `CH 00 01 cc`, optional `HVP\0` = `HVD\0` records, `Mhsc` with `Msc`n, channel pressure events on the HV
  channel at least 100 ms apart, and keeps clauses at 100 bytes or less. It converts `HV#G` to `HV#J` itself (the engines
  refuse G). Output is checked on the MA-5 emulator by the render-difference method (section 3).

## 6. Library and tool files

| Extension | Magic | Layout (measured on all files) | What it is |
| --- | --- | --- | --- |
| `.hvs` | `HV#J` (text) | one HV-Script as plain text, Shift-JIS, CR LF line ends (1885 of 1913 distinct have CR LF), 16 to 651 bytes | a single script: the unit of the HV-Script libraries, of HVTool and of HV-Script Decorator (HVD saves `.hvs`, `.mmf`, `.mld`). Same bytes as an `Msc` payload |
| `.hs5` | `HSM5` | u32 size of the rest; records: script ID (1), name (16 bytes, NUL padded, e.g. "Check,Check"), u32 length, script | the script set of an MA-5 project (scripts 0..n with names); 3 files, headers `HV#J`, `HV#C`, `HV#G` |
| `.hvp` | `HVP\0` | u32 size; `HVD\0` (n × 48-byte voice records: number + 47 parameter bytes) and `HVN\0` (n × 17 bytes: number + 16-byte name) | "HV extension voice file": the X voices of a project (HVTool 4.x) |
| `.hv5` | `HVM5` | u32 size; n × 64-byte records: number (1), name (16, NUL padded), 47 parameter bytes | "HV Extend Voice File" / user voice library, up to 128 voices (HVTool); VLH-MA5 timbres: 41, 26, 20, 23 voices |

All sizes are big-endian; the four binary formats parse to their exact end in every file (e51.py). The `.ihvs` and
`.hhvs` extensions named in the task do not occur in the material (no file, no mention in any document; measured
with find and rg); possibly variants of `.hvs` in tools not collected (assumed).

The 5,759 `.hvs` files are 1,913 distinct scripts (measured): 1,831 from the HV-Script library HSL-MA5 2.0.0 (the same
library is copied into ATS-MA5-SMAF V140-j and N-V230-j, hence three copies), whose folders are numbered categories
(e.g. "0001 subject pronouns", "0464 10s-20s", "0914 unique words", "1448 animals"; folder names in Shift-JIS), 78 sample
scripts of the VLH-MA5 voice library and the ATS samples, and 4 HVD samples. Every one is `HV#J`. Example
(`HSL-MA5-200-j/0001.../0001わたし.hvs`, 45 bytes): `HV#JL0W3V4` CR LF `S52` CR LF `$2>4わS60 S52<^6た S51$>12し.`

## 7. Open questions

- The 47 voice parameter bytes of `HVD`/`.hv5` records.
- Korean scripts: no specification and no sample; the MA-7 code has a Korean driver.
- Chinese timing and the pinyin syllable table were not measured (9 Chinese scripts exist, in Yamaha's samples).
- Whether the authoring tool's SMF note-on 0..63 is always converted to channel pressure, and what an engine does with a
  note on the HV channel in SMAF (polyfon found none in the corpus).
- Script IDs above 31 (allowed 0..63 at the SMF level) were not tested.
- `.ihvs`, `.hhvs`: not found.
