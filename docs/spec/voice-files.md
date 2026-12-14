# Voice library files

This document gives the byte layout of every voice-related file type that Yamaha's SMAF tools read and write, how
Yamaha's voice libraries are organised, and how a library voice maps onto the voice message inside an MMF file. The
voice data itself (every parameter and bit) is specified in `smaf-voices.md`; this document refers to it.

Marking as in `smaf-voices.md`: (measured: ...), (read: ...), (assumed). All multi-byte numbers are big-endian.

Every layout here was checked by parsing **all** files of that type with throwaway scripts in
`D:/GitHub/edifon-ref/scratch/spec-voices/py/` (`vfp.py` for the libraries, `final_checks.py`, `hvf.py`, `m7p.py`,
`vmamatch.py`). The file set: everything under `D:/GitHub/edifon-ref/yamaha/` and the voice files of the corpus
`D:/GitHub/mmf_web_player/Yamaha SMAF demo ringtones/` (the `installed/` tree only adds the five `default.m7p`).

## 1. Summary

| Extension | Signature | Chip | Contents | Files parsed | Result |
| --- | --- | --- | --- | --- | --- |
| `.vma` | `FM  ` | MA-2 | FM voice bank | 87 | 87 parsed, 31,616 voices |
| `.vma` | `ADP ` | MA-2 | ADPCM stream voice set | 28 | 28 parsed, 215 waves |
| `.vm3` | `FMM3` | MA-3 (and MA-5 tools) | FM and WT voices, optional waves and FM user waveforms | 623 | 623 parsed, 107,777 voices, 5,776 waves, 6 user waveforms |
| `.vm5` | `VOM5` | MA-5 | FM, PCM, AL voices, optional waves and HV voices | 350 | 350 parsed, 98,242 voices, 1,474 waves |
| `.sm3` | `SPM3` | MA-3 | stream PCM wave list | 231 | 231 parsed, 1,078 waves |
| `.sm5` | `SPM5` | MA-5 | stream PCM wave list (mono and stereo) | 12 | 12 parsed, 36 waves |
| `.hv5` | `HVM5` | MA-5 | HV (synthesized voice) voice list | 12 | size and 64-byte records consistent in 12 |
| `.hvp` | `HVP\0` | MA-5 | HV voice parameters (with names) | 10 | 10 parsed (sub-chunks `HVD\0`, `HVN\0`) |
| `.hs5` | `HSM5` | MA-5 | HV-Script list (texts, not voice parameters) | 4 | 4 parsed |
| `.m7p` | none (`00 00 00 00`) | MA-7 | ATS-MA7 project / voice set, tagged tree | 13 | 13: root and top level parse; one file walked to the leaves |
| `.act` | none | | Adobe colour table (palette) of the SCAS graphics samples: not a voice file | 7 | not parsed |
| `.m3h` | `MMMD` | MA-3 | ordinary SMAF files of the MA-3 middleware test set: not a voice file | 71 | parsed as MMF in `smaf-voices.md` |

No `.vm7`, `.sm7` or other MA-7 voice list was found: ATS-MA7 keeps voices in `.m7p`.

## 2. How the libraries are organised

| Library | What it is for (read: its document) | Files | Where |
| --- | --- | --- | --- |
| VLF-MA2 | FM voices for the MA-2 Authoring Tool, by bank: a GM bank set, a category bank set and an ethnic bank set. Every `.vma` is one bank and can be loaded into any bank of the voice list | `Timbre/GMBankSet/*.vma`, `CategoryBankSet/*.vma`, `EthnicBankSet/*.vma` | `SMAF Voice Libraries/VLF-MA2-*`, inside ATS-MA2 |
| SVL-MA2 | "Stream voice library": ADPCM recordings of ethnic instruments for the MA-2 tool, by country | `Timbre/ChineseSet`, `JapaneseSet` (`ADP ` `.vma`) | `SMAF Voice Libraries/SVL-MA2-*` |
| VLD-MA2 | voices of the SMAF Sound Decorator's MA-2 mode, in GM order, bank units | `Timbre/*.vma` | `VLD-MA2-101-*` |
| VLF-MA3 | FM voices for MA-3, all 4-operator (use FM16 mode); "All" files hold every voice, "Bank" files one bank | `GMBankSet/BankSet`, `GMBankSet/FullSet`, `CategoryBankSet/...` | `VLF-MA3*`, inside ATS-MA3/MA-5/Phrase tools |
| VLP-MA3 | PCM (WT) voices for MA-3: a GM set, normal voices, 2-op and 4-op drum kits; waves included | `GMSetLibrary`, `NormalVoiceLibrary`, `DrumVoiceLibrary/2op_DrumsKit`, `4op_DrumsKit` | `VLP-MA3*` |
| VLW-MA3 | ethnic instrument WT voices (Chinese, Indian, Japanese sets) with sample SMF files and stream wave lists (`.sm3`) | `Timbre/*Set/*.vm3`, `Sample/SMF/SM3/*.sm3` | `VLW-MA3*` |
| VLD-MA3 | voices of the Sound Decorator's MA-3/MA-5 modes, GM order, bank units | `Timbre/*.vm3` | `VLD-MA3*` |
| VLP-MA5 | PCM drum kits for MA-5 (2-op and 4-op kits, "All" banks) | `DrumVoiceLibrary/...` `.vm5` | `VLP-MA5*` |
| VLA-MA5 | AL voices for MA-5 (leads, basses, pads...), 2-op and 4-op banks | `Timbre/2op_Bank`, `4op_Bank` `.vm5` | `VLA-MA5*` |
| VLH-MA5 | HV voices (Japanese) for MA-5 | `Timbre/*.hv5` | `VLH-MA5*` |
| HSL-MA5 | HV-Script library (animal sounds) with HV voice parameter files | `.hvp` | `HV-Script/HSL-MA5-200-j`, inside ATS-MA5-N |
| PLF-L1 | SMAF Phrase sound-effect library (FM); `.spf` phrase files, not voice lists | `.spf` | `SMAF Voice Libraries/PLF-L1-*` |

## 3. MA-2 FM voice bank (`.vma`, `FM  `)

| Offset | Size | Field |
| --- | --- | --- |
| 0 | 4 | `46 4D 20 20` "FM  " |
| 4 | 4 | size of the rest = 42 × N (measured: 3318, 5376, 86940 in all 87 files; N = 79, 128, 2070) |
| 8 | 16 × N | voice names, ASCII, NUL padded |
| 8 + 16N | 26 × N | voice records |

The number of voices N is not stored; it is size / 42 (measured: this is the only split under which every record
parses in all 87 files; a normal bank has 128, a drum bank 79).

Voice record (26 bytes):

| Offset | Size | Field | Notes |
| --- | --- | --- | --- |
| 0 | 1 | unknown | 00 in 31,480 of 31,616 records; 05..0E in some drum banks (measured) |
| 1 | 1 | bank | as in the MA-2 voice message |
| 2 | 1 | program | |
| 3 | 1 | LFO (7-6), FB (5-3), ALG (2-0) | ALG 0, 1, 4, 5, 6, 7 seen (measured) |
| 4 | 1 | BO (1-0) | |
| 5 | 20 | 4 operators × 5 bytes | MA-2 operator layout (`smaf-voices.md` 3.1); 2-op voices still have 4 operators stored (read: go-smaf `ReadUnusedRest`; measured: sizes fixed) |
| 25 | 1 | unknown | 00 in normal banks; 23, 24, 3C seen in drum banks (assumed: drum key) |

**Mapping to the file.** The MA-2 voice message is `FF F0 <len> 43 03 <voice number> <record bytes 1..4+5n> F7`,
where n is the operator count of ALG and the voice number (0..15) is chosen by the tool when it writes the file
(measured: in 1,216 of the 1,391 MA-2 voice messages of the corpus the bytes from LFO/FB/ALG on are identical to a
record of a VLF/VLD-MA2 bank).

## 4. MA-2 ADPCM stream voice set (`.vma`, `ADP `)

| Offset | Size | Field |
| --- | --- | --- |
| 0 | 4 | "ADP " |
| 4 | 4 | size of the rest (measured: = file size - 8 in all 28) |
| 8 | 4 + 4 | "FMT " and its size, a multiple of 24 |
| 16 | 24 × n | wave records |
| ... | | n chunks "WA" + 2-byte wave ID + 4-byte size + ADPCM data |

Wave record (24 bytes, measured on 215):

| Offset | Size | Field |
| --- | --- | --- |
| 0 | 1 | 00 |
| 1 | 1 | wave ID (matches the "WA" chunk) |
| 2 | 16 | name |
| 18 | 1 | 02, 03 or 05 (unknown; assumed a group number) |
| 19 | 1 | index within the group, from 0 |
| 20 | 1 | 04 (assumed: 4 bits per sample) |
| 21 | 1 | 00 |
| 22 | 2 | sampling rate (4000 or 8000) |

## 5. MA-3 voice list (`.vm3`, `FMM3`)

| Offset | Size | Field |
| --- | --- | --- |
| 0 | 4 | "FMM3" |
| 4 | 4 | size of the voice records (not of the whole file) |
| 8 | ... | voice records |
| 8 + size | | optional chunks, each tag (4) + size (4) + data: `WVM3` (waves), `FWM3` (FM user waveforms) |

Voice record:

| Offset | Size | Field | Values (measured on 107,777 records) |
| --- | --- | --- | --- |
| 0 | 2 | serial number | increases by one per record; the first is 0 or any number (493 in the "All" sets) |
| 2 | 1 | record kind | 34 for FM, 25 for WT (no other value) |
| 3 | 1 | bank MSB | 7C or 7D |
| 4 | 1 | bank LSB | |
| 5 | 1 | program | |
| 6 | 1 | note | drum key for 7D records |
| 7 | 1 | type | 0 FM, 1 WT |
| 8 | 16 | name | ASCII, NUL padded |
| 24 | 31 or 16 | voice data | FM: 31 bytes, always the 4-operator layout (`smaf-voices.md` 3.2.3); WT: 16 bytes (3.2.4) |

`WVM3` chunk: a sequence of waves, each

| Offset | Size | Field |
| --- | --- | --- |
| 0 | 1 | wave ID (what WT voices name in their byte 15) |
| 1 | 2 | size of the following data |
| 3 | 17 | header: zero in 5,666 of 5,776 waves (assumed: name and a flags byte, as in `WVM5`) |
| 20 | size - 17 | samples |

(measured: for 4,981 RAM WT voices EP + 1 or EP equals (size - 17) × 2 for ADPCM.)

`FWM3` chunk: up to three FM user waveforms, each WS number (15, 23, 31) + 2-byte size (0800) + 2048 bytes (1024
16-bit samples) (measured: 2 files, 6 waveforms).

## 6. MA-5 voice list (`.vm5`, `VOM5`)

Same framing as `.vm3` with these differences:

| Offset in record | Size | Field | Values (measured on 98,242 records) |
| --- | --- | --- | --- |
| 0 | 2 | serial number | |
| 2 | 16 | name | |
| 18 | 1 | record kind | 24 FM, 15 PCM, 3F AL with FM, 30 AL with PCM (no other value) |
| 19 | 1 | bank MSB | 7C, 7D |
| 20 | 1 | bank LSB | |
| 21 | 1 | program | |
| 22 | 1 | note | |
| 23 | 1 | type | 0 FM, 1 PCM, 2 AL+FM, 3 AL+PCM |
| 24 | 31, 16, 58, 43 | voice data | FM 31 (4-operator layout); PCM 16; AL+FM = 27-byte AL block + 31; AL+PCM = 27 + 16 (`smaf-voices.md` 3.2.5) |

269 normal (7C) records carry a non-zero note byte (measured); the file message ignores it.

Optional chunks after the records: `WVM5` (182 files, 1,474 waves) and `HVM5` (30 files, HV voices, same layout as
`.hv5`). `WVM5` wave:

| Offset | Size | Field |
| --- | --- | --- |
| 0 | 1 | wave ID |
| 1 | 16 | name |
| 17 | 2 | size of the following data |
| 19 | 1 | flags byte (00 in the waves inspected; assumed the byte that message 03 carries after the wave ID) |
| 20 | size - 1 | samples |

(measured: for 3,256 ADPCM voices EP + 1 or EP = (size - 1) × 2; for 28 8-bit voices EP + 1 or EP = size - 1.)

## 7. Mapping a `.vm3`/`.vm5` record onto the in-file message

The record's bank MSB, bank LSB, program, note and type bytes (vm3 offsets 3..7, vm5 offsets 19..23) are the first
five data bytes of message 01, in the same order (`smaf-voices.md` 3.2.2). The voice data follows:

| Target | Voice data in the message |
| --- | --- |
| MA-3 file (`F0 len 43 79 06 7F 01 ...`) | the record's voice data, 7-bit packed: FM 31 bytes → 36, or the 2-op prefix of 17 bytes → 20; WT 16 → 19 |
| MA-5 file (`43 79 07 7F 01`) | raw: FM 17 (2-op) or 31 (4-op), PCM 16, AL 27 + FM 17/31, AL 27 + PCM 16 |

Example (measured): `VLP-MA3/.../4op_NormalBank2.vm3` record 0 "GrandPno" and a message of the corpus file
`BusinessBounce.mmf`:

```
record   00 00 | 34 | 7C 01 00 00 00 | "GrandPno" + NULs |
         00 79 43 02 67 FF 9D | 00 10 40 23 33 E2 73 | 00 50 00 12 41 D3 58 | 01 10 00 23 63 D4 02 | 01 10 00
message  F0 2F 43 79 06 7F 01 | 7C 02 65 00 00 |
         03 00 79 43 02 67 7F 1D | 02 00 10 40 23 33 62 73 | 02 00 50 00 12 41 53 58 | 02 01 10 00 23 63 54 02 | 00 01 10 00 | F7
```

The tool stored the voice under its own bank LSB and program (02 / 65 instead of 01 / 00); the 31 data bytes are the
record's, 7-bit packed in groups of 7 with a prefix byte (`03`: bytes 6 and 7 of the group, FF and 9D, had bit 7
set). In the corpus 2,421 of the 8,603 MA-3 voice messages decode to data identical to a `.vm3` library record.

A WT/PCM voice with a RAM wave (byte 15 bit 7 clear) also needs message 03 with that wave ID: wave ID, the flags byte,
the samples (7-bit packed on MA-3). FM voices using WS 15/23/31 need message 0C from the `FWM3` data. (read: `Set_Voice3`,
`Setup_WtData`, `BaseWave`.)

## 8. Stream PCM wave lists (`.sm3` `SPM3`, `.sm5` `SPM5`)

| Offset | Size | SPM3 entry | SPM5 entry |
| --- | --- | --- | --- |
| 0 | 1 | wave ID (1, 2, ...) | wave ID |
| 1 | 16 | | name (source file name) |
| 1 / 17 | 4 | size of the samples | size of the samples |
| 5 / 21 | 1 | format: 10 in all 1,078 waves | format: 20 (mono ADPCM, 31 waves) or A0 (stereo, 5 waves) |
| 6 / 22 | 2 | sampling rate (8000 in all) | sampling rate (4000..16000) |
| 8 / 24 | size | samples | samples |

Both files: signature (4), size of the rest (4), entries until the end (measured: brute-force over header lengths gives
only this split for all 231 and 12 files). SPM5's format byte uses the same coding as the `Mwa` stream wave header of
MMF files (bits 6-4 format, 2 = ADPCM; bit 7 stereo, assumed); SPM3's `10` does not follow that coding (open question).

## 9. HV files (`.hv5`, `.hvp`, `.hs5`)

These hold HV (synthesized voice) data, specified in the HV spec; only the framing is given here.

| File | Layout (measured) |
| --- | --- |
| `.hv5` | "HVM5", size (4), then 64-byte records: index (1), name (16), parameters (12 files; contents not decoded here) |
| `.hvp` | "HVP\0", size (4), sub-chunks "HVD\0" (voice data records) and "HVN\0" (names), each tag + size + data (10 files). The `Mthv` chunk of MMF files carries an "HVP\0" record of the same kind (read: polyfon `docs/smaf-voice.md`) |
| `.hs5` | "HSM5", size (4), entries: ID (1), name (16, e.g. "fg00.hvs"), size (4), script text ("JHV#..."), 4 files |

## 10. ATS-MA7 project and voice set (`.m7p`)

No signature. The file is a tree of records `tag (4) + length (4) + payload`. A container payload is
`00000000`, the payload length again, then a count (4) and that many child records (measured: the root record has
tag 0 and length = file size - 8 in all 13 files; its children (2 or 3) end exactly at the end of the file in all
13; `default.m7p` walked down to the leaves).

Tags seen in `default.m7p` (meanings assumed from contents):

| Tag | Contents |
| --- | --- |
| 0 | root |
| 259 | voice data container (9 children) |
| 1F4 | voice bank container |
| A28 | bank of 130 records |
| 7D0, 7D1 | small headers (bank MSB 7C ...) |
| 898 | one voice (9 children) |
| C8 | name (8 characters, NUL, then a category such as "Tune", "FEG") |
| 3E8 / 4B0 | voice header (24 bytes: program, 7C, ...) |
| 3E9 / 578 | FM parameter block, 59 bytes: the same layout as MA-7 message 21 type 02 data (measured: 15 of the 23 corpus FM blocks occur in `.m7p` files) |
| 3EA / 640 | PCM / multi-bank block, 174 bytes, beginning with the five zone key ranges |
| 3EB (×5) / 708, 709, 70A | per zone: wave reference and PCM parameters |
| 258 | second top-level record (5,849 bytes) |

The default set has 128 programs whose names match the MA-5 GM names (`smaf-voices.md` 3.5). How the blocks map
onto messages 21 type 01/03/07 and 23 is not established.

## 11. Open questions

1. `.vma` FM records: byte 0 (non-zero in drum banks) and byte 25 (drum key?); ADPCM record byte 18.
2. The 17-byte wave header in `WVM3` and the flags byte in `WVM5` / message 03 (00 or 03 in MMF files).
3. SPM3 format byte 10 versus the `Mwa` coding.
4. `.hv5` record contents, `.hvp` HVD/HVN records (HV spec).
5. `.m7p`: meaning of all tags, the PCM and zone blocks, the second top-level record, and whether ATS-MA7 has any
   other voice list format (none found in the reference set).
6. FWM5 (an MA-5 user waveform chunk) was not seen; `.vm5` files with WS 15/23/31 voices would show whether it exists.
