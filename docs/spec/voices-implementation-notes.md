# Voices: what the implementation found

This file lists what implementing `core/model/voice`, `core/smaf/voice_msg` and `core/voicefile` showed that
[smaf-voices.md](smaf-voices.md) and [voice-files.md](voice-files.md) do not say, or say wrongly, with the evidence,
so that the two specifications can be corrected. Marks as in those files: **measured** (on which files),
**read**, **assumed**.

The file set for every count below: all files under `D:/GitHub/edifon-ref/yamaha/`, `D:/GitHub/edifon-ref/installed/`
and `D:/GitHub/mmf_web_player/Yamaha SMAF demo ringtones/`. The checks are the tests in `tests/core/voices/`
(`EDIFON_VOICE_CORPUS=full` makes the voice file test take every file instead of a sample) and throwaway scripts.

## What holds on the whole set (measured)

| Check | Files | Result |
| --- | --- | --- |
| Every voice file read and written back | 1,418: 97 FM `.vma`, 28 ADPCM `.vma`, 655 `.vm3`, 382 `.vm5`, 231 `.sm3`, 12 `.sm5`, 13 `.m7p` | all identical byte for byte, no Error finding, 279,613 `.vm3`/`.vm5` records, none of an unknown layout |
| Every setup message of every SMAF file split, decoded and encoded again | 1,357 `.mmf`/`.m3h` (1,158 with setup data) | all voice, wave and user waveform messages identical; counts in the table below |

Setup messages by kind (1,357 files; the specification's counts are on 1,260 files without the `installed/` tree):

| Kind | MA-1 | MA-2 | MA-3 | MA-5 | MA-7 |
| --- | --- | --- | --- | --- | --- |
| voice | 110 | 1,481 | 8,839 | 2,279 | 92 (kept raw) |
| wave | | | 910 | 451 | 10 |
| user waveform (0C) | | | 19 | | |
| stream reserve (07) | | | 569 | 154 | |
| AL channel (0D) | | | | 47 | |
| other (`43 02 80 xx`, 06/7F, MA-7 22/26/27/28) | 23 | | 721 | | 29 |
| bytes that form no message | 2 (see below) | | | | |

## smaf-voices.md

1. **MA-2 bank byte, drum voices (measured, 1,391 `43 03` voice messages of `mtsu.json`).** The bank byte is 00..09
   for normal voices and 80, 81 or 82 for drum voices (282, 1 and 166 messages). In the drum voices the program byte
   is a General MIDI drum key (29..84; 36 in 102 messages, 42 in 77, 40 in 67). Section 3.1 says only "bank, matched
   with the channel's bank select MSB". The implementation treats bit 7 of the bank as "drum voice" (`Voice::isDrum`);
   how the chip selects these voices was not measured (assumed).
2. **7-bit packing is canonical and lengths are shortest (measured, every MA-3 message of the set).** For every MA-3
   voice, wave and user waveform message, packing the unpacked data again gives the stored bytes, and every Mobile
   Standard length is written in the fewest bytes. So decoding can be lossless. The decoder therefore rejects a
   padded length (`F0 80 ..`) as bad framing, and keeps data that is not canonical packing as a raw voice.
3. **Wavetable voice, byte 8 bit 3, and byte 4 bit 0 (measured: 0 in all 3,662 corpus WT messages and all 12,125
   `.vm3` WT records).** Section 3.2.4 names bits 6-5, 4, 2-1, 0 of byte 8 and calls bit 7 ignored; bit 3 is not
   mentioned. It is kept as a reserved bit. Byte 4 bit 0 ("assumed KSR") is also kept as a reserved bit, not as a
   named parameter, because nothing shows it is KSR.
4. **Unframed setup bytes.** The two files whose Mtsu ends with bytes that do not form a message are the
   `size15.mmf` files of the MA-3 middleware test audio (`smaf_audio/ma-3/06.Chunk Size/` and
   `smaf_ma3/error/Ma3_Chunk_Size/`): one byte at Mtsu offset 754. They are deliberately broken test files.
5. **MA-2 algorithms.** Section 5 says MA-2 has 6 algorithms, the measured values are 0, 1, 4, 5, 6, 7. The voice
   table keeps the range 0..7 and says which six the library uses; clamping does not change 2 or 3, because which
   algorithm the chip plays for them is not known.

## voice-files.md

1. **The "record kind" of `.vm3` and `.vm5` records is a length (measured, all 279,613 records).** It is the number
   of bytes that follow it in the record: `.vm3` 0x34 = 52 = 5 header bytes + 16 name + 31 FM data, 0x25 = 37 =
   5 + 16 + 16 WT; `.vm5` 0x24 = 36 = 5 + 31, 0x15 = 21 = 5 + 16, 0x3F = 63 = 5 + 58, 0x30 = 48 = 5 + 43. The reader
   uses it as the record length; every file reads with it and writes back identical.
2. **WVM3 header (measured, 5,968 waves).** The first of the 17 bytes is the flags byte that message 03 carries after
   the wave ID: 00 in 5,858 waves, 03 in 110. The other 16 bytes are zero in every wave (assumed: an empty name, as
   WVM5 has a name in the same place). Section 5 says "zero in 5,666 of 5,776, assumed name and a flags byte".
3. **An empty WVM5 wave (measured).** The 16 `DefMA5_16.vm5` and `DefMA5_32.vm5` files under `installed/` (ATS-MA5-L,
   -N, -S, ATS-MA5-SMAF, ATS-SMAFPhraseL2) end with a 20-byte WVM5 chunk: wave ID 00, 16 NUL bytes, size 0000, and one
   byte 00. The flags byte is there although the size is 0; with size 0 a reader must take one more byte. With the
   rule "size counts the flags byte" (section 6) the chunk would not parse.
4. **The `installed/` tree has more voice files than the five `default.m7p` (section 1 says it adds only those):**
   32 `.vm3` (`DefMA3_16.vm3` ...), 32 `.vm5` (`DefMA5_16.vm5`, `DefMA5_32.vm5` ...) and 10 FM `.vma`
   (`fm_temp_n.vma` ...). All read and write back identical.
5. **`.vma` FM record byte 0 (measured, 52,316 records in 97 files).** It is non-zero in 136 records, all in
   128-voice category banks (for example `VLF-MA2/.../CategoryBankSet/01_Pno-Bell-OrgBank.vma` record 22:
   `06 07 16 40 01 ...`), and zero in every drum bank. Section 3 says "05..0E in some drum banks".
6. **`.vma` FM drum records (measured).** In the 18 drum banks (79 records) bytes 1 and 2 are the same in every
   record of a file and byte 1 = byte 2 + 10: (0C, 02), (0D, 03), (0E, 04), (0F, 05), (10, 06). The 2,070-voice "ALL"
   files have (0A, 00) to (13, 09) for their drum part and bank 0..9 with program 0..127 for the rest. So in drum
   records byte 1 is not a bank in the sense of the message (assumed: byte 1 = 10 + kit, byte 2 = kit). Byte 25 is
   non-zero only in records with byte 1 of 10 or more (values such as 14, 24, 36, 60), which fits the "drum key"
   assumption.
   The reader keeps bytes 1 and 2 as bank and program and byte 25 as it is.
7. **ADPCM wave IDs (measured).** `SVL-MA2/Timbre/ChineseSet/ChineseSet_1.vma` numbers its waves 98..109; the IDs of
   the library are not limited to the 1..62 of the `Awa` chunks in SMAF files (smaf-voices.md section 4).
8. **`.m7p` tree (measured, all 13 files read to the leaves and written back identical).** The record grammar is
   simpler than section 10 puts it: a record with tag 0 is a list (count, then that many records); the root is such a
   list; a "container" is a record whose payload is exactly one tag-0 list record. `default.m7p` has 2,560 voice
   records (tag 898): 20 banks (tag A28) of 130 records, two small headers (7D0, 7D1) and 128 voices each, not one
   set of 128.

9. **`.m7p` voice header, record 4B0 (measured, `default.m7p`).** Bytes 3, 4, 5, 6 are bank MSB, bank LSB, program and
   drum key: over the 2,560 voice records they count through banks 7C/00..09 (programs 0..127) and drum kits 7D/00
   programs 0..9 (keys 0..127). Bytes 0-1 are a number that repeats where a bank repeats a voice (banks 7C/00..06 all
   count 0..127; "GrandPno2" of bank 7C/07 has 00 CF; drum records have 0..60): assumed the voice's index in a table of
   the tool. Section 10's
   "program, 7C, ..." read byte 1 as the program, which only matches the first bank. The drum records are named
   "Drum_125_<kit>_<key>", so `default.m7p` has no drum names.

## Choices the specification leaves open (what the code does)

| Question | What the code does | Why |
| --- | --- | --- |
| Meaning of the AL block bytes | kept as 27 bytes; the voice table offers the assumed fields of section 3.2.5 (source, resonance, Fc0..Fc4, five rates, four modulation values, switches, four fixed frequencies, bits of bytes 25 and 26), each marked not established; writing one changes only its own bits | an editor can work on them without the bytes being guessed |
| AL block of a new voice | the most frequent block of the VLA-MA5 library (19 voices); source 3 for AL over a wave | every library AL+PCM voice has source 3 |
| MA-1 bytes 12..15 of a new voice | 00 00 22 44 | the most frequent value (55 of 110 messages) |
| MA-1 drum voices | none; `isDrum` is false | not documented |
| MA-7 voices | kind Raw: the header fields (bank, program, key or zone low, zone high, type) and the data as bytes | layout not established |
| `.m7p` voices | listed (name, category, the 4B0, 578 and 640 records); program from byte 1 and bank MSB from byte 3 of 4B0 | assumed, as section 10 |
| MA-3 voice data in a library record but not a known layout | kind Raw, unpacked; packed when written into an MA-3 message | library files do not pack |
| Moving a voice to another chip | `clampVoice` brings values into range, clears reserved bits unless the move is between MA-3 and MA-5, drops the AL block on chips without AL; it does not convert the sound (MA-2 EGT, MA-1 rate scales) | a conversion belongs in a converter, with the middleware's rules of section 3.1 |
| FB of an MA-2 voice | one value, kept in operator 1 | the message has one FB; the middleware gives it to operator 1 |
