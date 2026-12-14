# SMAF container (.mmf)

This is the byte layout of a SMAF file ("Synthetic music Mobile Application Format", extension .mmf) as Yamaha's
MA-1, MA-2, MA-3, MA-5 and MA-7 software reads it: the chunk grammar, every chunk ID, the contents info, the optional
data, the track chunks at container level, the CRC, how a reader tells the generation of a file, what the libraries
refuse, and the chunk IDs found in the corpus. The score track header and everything inside the sequence data are in
[smaf-sequence.md](smaf-sequence.md). Audio tracks (ATR), graphics tracks (GTR), the master track (MSTR), the HV chunk
(Mthv), stream PCM waves (Mwa) and SMAF Phrase (MMMG) are described here only as far as the container needs; their
contents belong to the audio, graphics, HV and phrase specifications.

## How things are known

Every non-obvious statement says where it comes from:

| Tag | Source |
| --- | --- |
| measured EMU5 / EMU7 | a file was built or changed, the CRC made right, and loaded and rendered with `D:/GitHub/edifon-ref/tools/polyfon-render/render-ma5.exe` (Yamaha's M5 emulator DLLs) or `render-ma7.exe` (M7). The scripts are `D:/GitHub/edifon-ref/scratch/spec-container-sequence/e2.py` to `e12.py` (helpers `mk.py`, `smafparse.py`), the files they wrote are in `.../exp/`. The renderer prints `load=-(2000+n)` when the library's load call returns `-n`. |
| measured corpus | counted over the 941 distinct .mmf files: 911 distinct files among the 988 .mmf of `D:/GitHub/mmf_web_player/Yamaha SMAF demo ringtones/` (77 are byte-identical copies) plus 30 more found under `D:/GitHub/edifon-ref/yamaha/`. Script `.../census2.py`, `run1.py`, `tags.py`, `loads.py` in the scratch folder. |
| read MW | Yamaha's MA-3 sound middleware (MASMW) C source as published in https://github.com/wegi1/MA3_YMU762_AND_DISCOVERY_F407VG/tree/c43e4d21235c75c3ad1b33d3df6a4eb647601829/YMU762 (`mammfcnv.c` is the SMAF converter, `masound.h` the API). Local copy: `D:/GitHub/edifon-ref/scratch/spec-container-sequence/web/wegi1/YMU762/`. This build knows MA-1, MA-2 and MA-3 content only. |
| read TZ | Samsung's port of Yamaha's SMAF load checks, including the MA-5 rules: Tizen libmm-fileinfo, https://github.com/tizenorg/platform.core.multimedia.libmm-fileinfo/blob/4d05d50e6222657f0eb81e8191b0d225e55f7711/formats/ffmpeg/mm_file_format_mmf.c (functions `_mmf_MALoad`, `_mmf_CheckM5P`, `_mmf_MTRCheck`). Local copy: `.../web/extra/tizen_mmf.c`. |
| read PK / PD / WJ | the owner's code: Kotlin `D:/GitHub/polyfon/smaf/src/main/kotlin/ru/llacker/polyfon/smaf/` (PK), docs `D:/GitHub/polyfon/docs/` (PD), web player `D:/GitHub/mmf_web_player/src/` (WJ). |
| read GL | Yamaha's tool documents as text under `D:/GitHub/edifon-ref/text/` (paths are relative to that folder); the extract with line numbers is `D:/GitHub/edifon-ref/scratch/spec-container-sequence/doc-findings.md`. None of them gives byte layouts; they name chunks in error tables and give limits. |
| assumed | not established; say so when relying on it. |

The emulators are the judge: where a source and EMU5/EMU7 disagree, this document follows the emulator and says so.

## 1. Conventions

- All multi-byte numbers are big-endian (measured corpus, read MW `_get4b`).
- A chunk is a 4-byte ID, a 4-byte unsigned size, then exactly `size` bytes of data. There is no padding between
  chunks and no alignment (read MW `NextChunk`; measured corpus: every well-formed file tiles exactly).
- Several IDs carry a number in their fourth byte: `MTR` + n, `ATR` + n, `GTR` + n, `Dch` + code type, `Pro` + n,
  `Mwa` + n, `Awa` + n. The fourth byte is a binary value, not an ASCII digit: `MTR\x05` is `4D 54 52 05`.
- IDs are case-sensitive. Lower-case or otherwise misspelled IDs in the corpus (`Mspi`, `MSPI`, `AtsQ`, `MtsU`,
  `awa\x01`, `MTr\x01`, `OPBA`) occur only in Yamaha's middleware test files, which test that such chunks are
  skipped (measured corpus).

## 2. File chunk and CRC

| Offset | Size | Field | Meaning |
| --- | --- | --- | --- |
| 0 | 4 | ID | `MMMD` (4D 4D 4D 44) |
| 4 | 4 | size | bytes that follow, CRC included: the file chunk ends at `8 + size` |
| 8 | size - 2 | chunks | `CNTI` first, then the other top-level chunks |
| 6 + size | 2 | CRC | CRC-16 of bytes `0 .. 6 + size - 1`, big-endian |

**CRC.** CRC-16/GENIBUS: polynomial 0x1021, initial value 0xFFFF, no bit reflection, result inverted (xor 0xFFFF),
computed MSB-first over every byte from the `M` of `MMMD` up to and not including the two CRC bytes (read MW
`makeCRC`, TZ `_mmf_MalibMakeCRC`, PK `Crc16.kt`). Check value: the CRC of the ASCII string "123456789" with this
algorithm is 0xD64E (measured: computed with the reference code below, `chk.py`; it is the catalogue check value of CRC-16/GENIBUS). Reference code:

    crc = 0xFFFF
    for b in bytes[0 : end-2]:
        crc ^= b << 8
        repeat 8: crc = ((crc << 1) ^ 0x1021) if (crc & 0x8000) else (crc << 1);  crc &= 0xFFFF
    stored = crc ^ 0xFFFF            # written as two bytes, high byte first

Measured EMU5 and EMU7: a wrong CRC, a CRC of 00 00, and a file cut shorter than `8 + size` are all refused at load
with -16 (`MASMW_ERROR_FILE`). The MA-3 middleware has a load mode that skips the CRC check (read MW `Ma_Load`,
`mode == 0`, used when the host checks a file without registering it); the emulators' normal load checks it.

**Bytes after the file chunk** are ignored: 13 corpus files have trailing bytes, and a file with 8 junk bytes appended
plays identically (measured corpus, EMU5).

**Size.** The library reads `size` and requires `8 + size <= length of the buffer` (read MW `NextChunk`: a chunk
size larger than what remains is an error). Limits on the total are in section 9.

### 2.1 The LZSS-packed variant

Some handset firmware stores its built-in tones LZSS-compressed (seen in NEC i-mode handset dumps, read WJ
`src/smaf/unpack.js`, PK `SmafUnpack.kt`). No file of the corpus is packed (measured corpus: 0 of 941). Layout:

- Bytes 0..7 are the plain `MMMD` header with the size of the unpacked file chunk.
- Everything from byte 8 on is an LZSS stream: 1024-byte ring buffer filled with zeros, write position starting at
  1024 - 18; each group starts with a flag byte read LSB first, flag 1 = one literal byte, flag 0 = a two-byte match
  `b0 b1`: ring position `b0 | (b1 & 0xF0) << 4`, length `(b1 & 0x0F) + 3` (3..18). The eight header bytes are put
  through the ring as well before the stream starts (read WJ `inflate`).
- Detection used by the owner's code: `MMMD` at 0, bytes 8..11 are not four ASCII letters, and inflating the first 12
  bytes yields `CNTI` at offset 8.
- Dumping tools copied `size + 8` bytes of the packed stream, so incompressible tones (mostly ADPCM) lose their tail;
  the owner's code pads them with zeros and leaves the CRC wrong (read WJ comment).

This is the Okumura LZSS layout (assumed from the parameters). It is a dump format, not something Yamaha's loaders
accept: a writer never produces it.

## 3. Chunk grammar

Indentation is nesting; `?` optional, `*` repeatable; "header" is fixed data before the sub-chunks.

    MMMD
      CNTI                     contents info, must be the first chunk
      OPDA?                    optional data (MA-3 and later: must follow CNTI directly to be seen)
        Dch<code>*             text and binary tags in one code type
        Pro<n>?                play range (Pro\x05, required by MA-5 and MA-7 content)
      MTR<n>*                  score track: header, then
        MspI?                  seek and phrase info
        Mtsu?                  setup data (exclusive messages)
        Mtsq                   sequence data
        Mtsp?                  stream PCM waves (Mobile Standard only)
          Mwa<n>*
        Mthv?                  HV (voice synthesis) data, MA-5 and MA-7
          Mhvs                 HV setup
          HVP<n>?              HV voice (HVP\x00 contains HVD\x00 in the corpus)
          Mhsc                 HV scripts (Msc<n>* in the corpus)
      ATR<n>*                  audio track: 6-byte header, then AspI?, Atsu?, Atsq, Awa<n>*
      GTR<n>*                  graphics track (see the graphics specification)
      MSTR?                    master track: header, then Mssq
    MMMG                       SMAF Phrase content in a file chunk (contents type 0xF0), see the phrase specification

**How the library walks chunks** (read MW `NextChunk`, TZ `_mmf_MalibNextChunk`; measured EMU5):

- Each known ID is allowed in one place only: `MMMD` at the start, `CNTI` right after it, `OPDA`, `MTR`, `ATR`,
  `GTR` (MW), `MSTR` (MW) at top level, `MspI` `Mtsu` `Mtsq` `Mtsp` `Mthv` inside `MTR`, `Dch` `Pro` inside
  `OPDA`, `Mwa` inside `Mtsp`, `AspI` `Atsu` `Atsq` `Awa` inside `ATR`, `Mhvs` `HVP` `Mhsc` inside `Mthv`. A known
  ID in the wrong place is an error: a top-level `Mtsq` and an `OPDA` before `CNTI` are refused with -16 (measured
  EMU5).
- Any other ID is skipped, at every level: an unknown top-level chunk, also one between `CNTI` and the track chunks,
  and an unknown chunk inside `OPDA` play normally (measured EMU5, EMU7). Exception: for MA-5 and MA-7 content
  `OPDA` must come directly after `CNTI` (an unknown chunk between them makes the `Pro` record invisible and the file
  is refused with -20, measured EMU5, EMU7; read TZ `_mmf_MALoad`).
- A chunk whose size runs past its parent is an error (-16 or -19 depending on where; measured corpus test files
  `06.Chunk Size`).
- If an ID occurs twice (two `MTR\x05`, two `Mtsq`), the later one replaces the earlier one (read MW: the pointer is
  overwritten; measured EMU5: a file with two `MTR\x05` plays the second).
- The library does not parse the contents of `OPDA` sub-chunks at load: a `Dch` record running past its chunk still
  loads (measured corpus: `smaf_audio/ma-3/06.Chunk Size/size09.mmf` plays on both engines).

## 4. CNTI: contents info

| Offset | Size | Field | Values |
| --- | --- | --- | --- |
| 0 | 1 | contents class | 0x00 Yamaha / any carrier; others carrier specific (4.1) |
| 1 | 1 | contents type | generation and kind (4.2) |
| 2 | 1 | code type | character code of the text (4.3) |
| 3 | 1 | copy status | (4.4) |
| 4 | 1 | copy counts | (4.4) |
| 5 | n | option data | MA-1 and MA-2 only: tag records (4.5); empty for MA-3 and later in Yamaha's own files |

The chunk is at least 5 bytes: a shorter CNTI is refused with -16 (measured EMU5; read MW `Ma_Load`). In the corpus
CNTI is 5 bytes in 678 files and longer in 248 (measured corpus).

### 4.1 Contents class

| Value | Meaning | Who plays it |
| --- | --- | --- |
| 0x00 | Yamaha, any carrier (read TZ `AVMALIB_CNTI_CLASS_YAMAHA`; GL `SMAF Authoring Tool/ATS-MA2-SMAF/ATS-MA2-SMAF-132-e/Doc/atsma2_um132_e.txt` L929: fixed 0 "YAMAHA") | every loader |
| 0x02 | a carrier's class | EMU5 accepts it (measured) |
| 0x10 | a carrier's class | TZ accepts it (read) |
| 0x20 | a carrier's class; on Yamaha's own samples with a graphics track | MW and TZ accept it (read) |
| others | carrier specific | |

What each loader accepts (measured EMU5, EMU7 by sweeping all 256 values on an MA-2, an MA-3 and an MA-7 file):
EMU5 loads 0x00 and 0x02 and answers every other class with -17 (`MASMW_ERROR_CONTENTS_CLASS`); EMU7 loads all 256.
MW accepts 0x00 and 0x20 (read `CNTI_Check2`, `CNTI_Check3`), TZ 0x00, 0x10, 0x20 (read). The sources disagree
because each build was made for a carrier; a player that is not a handset should load any class (PD `engine.md`,
"Tones made for another carrier", rewrites the class for EMU5). Corpus: 0x00 871 files, 0x02 24, 0x20 25, 0x01 5,
0x05 1 (measured corpus).

### 4.2 Contents type and the generation of a file

The library decides the generation from the contents type alone, then requires the track chunks of that generation
(read MW `Ma_Load`, TZ `_mmf_MALoad`; measured EMU5, EMU7 by sweeping all 256 values with an MA-2, an MA-3, an MA-5
and an MA-7 file). Let `hi = type & 0xF0`, `lo = type & 0x0F`:

| Type | Generation | Track the loader requires | EMU5 | EMU7 |
| --- | --- | --- | --- | --- |
| hi 0x00, 0x10, 0x20 (any lo) | MA-1 / MA-2 (HandyPhone Standard) | MTR0 (MA-1) or MTR1..MTR4 / ATR0 (MA-2), format 0 | loads | loads |
| hi 0x30..0x50, lo 0..1 | MA-1 / MA-2 | same | loads | loads |
| hi 0x30..0x50, lo 2..3 | MA-3 | MTR5, format 1 or 2 | loads | loads |
| hi 0x30..0x50, lo 4..8 | MA-5 | MTR6, format 2, and OPDA/Pro\x05 | loads | loads |
| hi 0x30..0x50, lo 9..A | MA-7 | MTR7, format 3, and OPDA/Pro\x05 | -18 | loads |
| hi 0x30..0x50, lo B..F | none | | -18 | -18 |
| hi 0x60..0xF0 | none (0xF0 is SMAF Phrase) | | -18 | -18 |

When the type names a generation but the file lacks its track, the load fails with -22 (`MASMW_ERROR_SHORT_LENGTH`:
"no sequence"); when the track is there but malformed, -20 (`MASMW_ERROR_CHUNK`) (measured EMU5, EMU7: an MA-3 type
with only MTR1 gives -22, an MA-5 type with MTR6 but no Pro gives -20). An MA-5 type with an MTR5 track is -22: the
generations do not mix.

Sources disagree on the edges: MW (MA-3 era) takes 0x0_, 0x1_, 0x30, 0x31, 0x40, 0x41 as MA-1/2 and 0x32, 0x33,
0x42, 0x43 as MA-3, and refuses the rest (read `Ma_Load`, `CNTI_Check2`, `CNTI_Check3`; its `CONTENTS_TYPE_*` defines
look mistyped, `mammfcnv.h` L50-55); TZ accepts hi 0x00..0x50 and maps lo as
in the table up to MA-5 and refuses lo 9..F. The emulators accept 0x2_ and 0x5_ as well.

Meaning of the digits beyond the generation (partly known):

| Value | Meaning | Source |
| --- | --- | --- |
| 0x00 | written by MA-1 tools, and also on MA-2 and audio-only files: 65 files, of which only the 21 with MTR0 alone are MA-1 by the library's rule | measured corpus |
| 0x01 | MA-2 ringing melody; ATS-MA2 writes 1 | measured corpus (186 files); GL `atsma2_um132_e.txt` L933 |
| 0x2_ (0x23 in the corpus) | HandyPhone content with a graphics track | measured corpus: all 3 files have GTR; assumed |
| 0x32 / 0x33 | MA-3: lo 2 = FM 4-operator mode, 16 voices; lo 3 = 2-operator mode, 32 voices (4-op voices are skipped) | read MW `CNTI_Check3` (returns 16 or 32), `Set_Voice3` L3800, comment "Mode 4op 16/ 2op 32" L5528 |
| 0x34..0x38 | MA-5; TZ skips the HV data when lo is 8 | read TZ `_mmf_GetHvData` |
| 0x39 | MA-7 | measured corpus (4 files), EMU7 |
| 0x3A | loads on EMU7 but rendered silence for a simple note | measured EMU7; meaning unknown |
| 0x4_ | Mobile Standard content with a graphics track | measured corpus: all 0x42, 0x44, 0x45, 0x48, 0x49 files (37) have GTR; assumed |
| 0xF0 | SMAF Phrase (MMMG) | read TZ `AVMALIB_CNTI_TYPE_PHRASE`; GL `SMAF Phrase Authoring Tool/ATS-SMAFPhraseL1-120-e/Doc/ATS-SMAFPhraseL1_um120-e.txt` L753 (fixed 240); EMU5/EMU7 refuse it in the song player (-18) |

Corpus distribution (measured corpus, distinct files): 0x00 65, 0x01 186, 0x23 3, 0x32 345, 0x33 149, 0x34 67, 0x35
22, 0x37 2, 0x38 1, 0x39 4, 0x42 13, 0x44 10, 0x45 20, 0x48 1, 0x49 2, 0x60 1 (an error test), 0xF0 35.

**MA-1 versus MA-2.** Both are HandyPhone types; the library calls the file MA-2 if any of MTR1..MTR4 or ATR0 exists,
else MA-1, which must then have MTR0 (read MW `TrackChunk_Check2`, TZ `_mmf_TrackChunkCheck2`). The two differ in
which Mtsu voice messages they need and in how the length is counted (smaf-sequence.md).

**A reader's rule** (what the owner's player uses, read WJ `src/inspect/describe.js` `detectChip`): MA-7 if a score
track has format 3 or the type is 0x39..0x3F; MA-5 if the type is 0x34..0x38; MA-3 if a track has format 1 or 2;
format 0 is MA-2 when there is more than one score track or `type & 0x0F != 0`, else MA-1; ATR-only files are MA-1
for type 0 else MA-2. Edifon should follow the library's table above for loading and use the track formats only to
classify damaged files.

### 4.3 Code type

The character code of all text in CNTI option data and of a `Dch` chunk (whose fourth ID byte repeats it).

| Value | Encoding | Source |
| --- | --- | --- |
| 0x00 | Shift-JIS | read MW `CONTENTS_CODE_SJIS`, WJ `text.js` |
| 0x01 | Latin-1 (ISO 8859-1; the owner decodes windows-1252) | read MW, WJ |
| 0x02 | EUC-KR | read WJ |
| 0x03 | GB 2312 (HZ-GB-2312 in the MA-2 manual's list) | read WJ; GL `atsma2_um132_e.txt` L937-960 |
| 0x04 | Big5 | read WJ |
| 0x05 | KOI8-R | read WJ |
| 0x06 | TCVN-5773:1993 | read WJ, GL |
| 0x20 | UCS-2 | read WJ |
| 0x21 | UCS-4 | read WJ |
| 0x22 | UTF-7 | read WJ |
| 0x23 | UTF-8 | read MW `CONTENTS_CODE_UTF8`, WJ |
| 0x24 | UTF-16 | read WJ |
| 0x25 | UTF-32 | read WJ |
| 0x80 | vendor value; the text is Shift-JIS in the corpus (4 Dch chunks) | read WJ comment ("Sharp, NEC and Toshiba handsets"); measured corpus |
| 0xFF | binary: a `Dch\xFF` chunk holds binary tags | read MW `CONTENTS_CODE_BINARY` |

The CNTI byte is a hint only: authoring tools set it carelessly (Japanese titles marked Latin-1 and so on), and the
owner's reader decides by the bytes (read WJ `text.js` header comment). Corpus CNTI values: 0x00 329, 0x01 594, 0x23 3.

### 4.4 Copy status and copy counts

What is known:

- MA-1/MA-2 tools offer three states. SSC-MA1 writes 0x00 = save allowed, transfer allowed; 0x01 = save allowed,
  transfer not; 0x03 = neither (read GL `SMF to SMAF Converter (SSC-MA1)/SSC-MA1-e/SscMA1_Um121-e.txt` L512-530).
- MA-3 and later tools have two triplets, "Copy Status" and "Edit Status", each with Edit, Save and Transfer flags
  (read GL `SMAF Authoring Tool/ATS-MA5-SMAF/ATS-MA5-SMAF-D140-e/Doc/ATS-MA5-SMAF_UM_140_HV_e.txt` L4912-4934). The bit
  assignment is not documented anywhere available.
- The middleware only returns the two bytes to the host (tags `C2`, `C3`) and does not act on them (read MW
  `GetContentsData`).
- Corpus values of copy status: 0xFD 454, 0x00 292, 0x01 60, 0x05 43, 0xFF 40, 0xF9 20, 0xFC 13, 0xF8 4; of copy
  counts: 0x00 853, 0xFF 72, 0x4F 1 (measured corpus).

A writer should copy both bytes from the source or write 0x00 0x00 (no restriction, as SSC-MA1's "save OK, transfer
OK"; assumed safe: 292 corpus files do so and play).

### 4.5 Option data in CNTI (HandyPhone files)

For contents types below 0x30 (and, per MW, every type the library treats as MA-1/2), the "optional data" is not an
OPDA chunk but the bytes after offset 5 of CNTI (read MW `Ma_Load` L5041-5051: `pOPDA = CNTI + 5` when
`type <= 0x2F`). It is a list of records:

    tag(2 bytes ASCII) ':' value ','

- Text values are in the code type of CNTI; inside a value a backslash escapes the next byte when that byte is a backslash (0x5C)
  or a comma (0x2C) (read MW `GetContentsData2` L2682-2685). Lead bytes of two-byte Shift-JIS characters (0x81..0x9F,
  0xE0..0xFC) and of UTF-8 sequences protect their trail bytes from being taken as a comma or a backslash (read MW L2687-2697).
  No corpus value uses an escape (measured corpus).
- Two tags are binary, one byte, read without looking for the comma: `L2` and `M2` (read MW L2660-2664).

| Tag | Meaning | Source |
| --- | --- | --- |
| ST | song title | read GL SscMA1_Um121-e L413-490; PK, WJ |
| AN | artist | same |
| SW | composer ("song writer") | same |
| WW | lyricist ("word writer") | same |
| AW | arranger | same |
| CR | copyright | same |
| GR | management group | read GL SCP manuals (`SCP-MAX (MMF to MLD)/SCP-MA5-S-110-e/Doc/SCP-MA5-S_Plugin_UM110_e.txt` L454-476) |
| MI | management information | same |
| VN | vendor name | read GL SscMA1_Um121-e |
| CN | carrier name | same |
| CA | category | same |
| CD | creation date (free text, e.g. `2002.6.20`) | same; measured corpus |
| UD | update date | same |
| L2 | lamp sync (binary, 1 byte): low nibble 0..11 = one channel counted over the tracks, `(track-1)*4 + channel` (MA-1: 0..4 = channel of MTR0); 0x0C, 0x0D, 0x0E = channels 0-3, 4-7, 8-11; 0x0F = the audio track | read MW `Get_LM_Status1`, `Get_LM_Status2`; measured EMU5 (L2=0 and L2=0x0C light the lamp for a note on channel 0, L2=1 does not) |
| M2 | binary, 1 byte: the highest score track number used, 0 for an ATR-only file | measured corpus (174 of 193 files with M2 agree; 13 of the others are SMAF Phrase files with M2 = 1 and no track, 6 are test files); the MA-2 tool's "Type 0..4" (GL `atsma2_um132_e.txt` L778-789); meaning otherwise assumed |
| A0, A1, A2 | "ATSig": 6 bytes of authoring-tool signature (e.g. `59 4D 32 36 36 31` "YM2661") | read GL (MVC error -27/-28, `Master Volume Converter (MVC)/MVC-MA7-SMAF-110-e/Doc/MVC-MA7-SMAF_UM_110_e.txt` L1395-1400); layout beyond "6 bytes" unknown |

Corpus counts of CNTI tags (files with type < 0x30): M2 180, A0 97, L2 66, CR 65, A2 62, ST 61, CD 28, CA 25, AN 23,
SW 12, AW 6, A1 3, VN, CN, WW, GR, MI, UD 1 each. Files with type >= 0x30 carry CD 21, M2 13, CR 9, ST 2 in CNTI
(35 files); the libraries never read CNTI options for those types (measured corpus; read MW).

## 5. OPDA: optional data (MA-3 and later)

For types 0x30 and up the optional data is an `OPDA` chunk that must directly follow `CNTI` (read MW `Ma_Load`,
TZ `_mmf_MALoad`; measured EMU5, EMU7 for the Pro record). MW and TZ only register it when its size is at least 12.
Its contents are sub-chunks:

### 5.1 Dch<code>: data channel

The fourth ID byte is the code type (4.3) of the text in the chunk. The data is a list of records without separators:

| Offset | Size | Field |
| --- | --- | --- |
| 0 | 2 | tag, two ASCII letters |
| 2 | 2 | length n, big-endian |
| 4 | n | value |

(read MW `GetContentsData3`, WJ `parseDataChannelDetails`). A host asks for a tag in a given code type; several
`Dch` chunks (one per language) may coexist (read MW: it selects the Dch whose code matches the request). Text tags
are those of 4.5. `Dch\xFF` holds binary tags:

| Tag | Length in corpus | Meaning | Source |
| --- | --- | --- | --- |
| A0, A1, A2 | 6 (one A1 of 7) | ATSig, authoring-tool signature | read GL MVC errors -27/-28; MA-7 requires ATSig in CNTI per GL `SCP-MAX (MMF to MLD)/SCP-MA-N-210-j/Doc/SCP-MA7-N_Plugin_UM101.txt` L892-893, which contradicts every MA-7 corpus file (ATSig in `Dch\xFF`); unresolved |
| ES | 1 | assumed: edit status (MA-3 and later tools have an "Edit Status" triplet) | assumed |
| RF | 3 (one of 4) | unknown | |
| MD | 2 | karaoke guide channels, a 16-bit mask | read GL `SMAF Authoring Tool/ATS-MA5-SMAF/ATS-MA5-SMAF-D140-e/Doc/ATS-MA3-SMAF_GL_160_e.txt` L1367-1414 |
| HV | 1 | HV related (see the HV specification) | measured corpus: 19 files, all with Mthv |
| KD | 1 | unknown (19 files, the same that carry HV) | |
| AS | 3 or 5 | unknown | |
| LC | 2 | assumed: language code; only in the 22 UTF-8 (`Dch\x23`) files, and the MA-5/7 tools ask for a language only for UTF-8 | read GL `ATS-MA5-SMAF_UM_140_HV_e.txt` L4715 |

Corpus Dch chunks: `Dch\xFF` 516, `Dch\x00` 177, `Dch\x01` 152, `Dch\x23` 22, `Dch\x80` 4. Text tags seen in Dch:
ST, CR, CA, MI, SW, AN, GR, CD, VN, CN, AW, WW, UD, and `ON` and `FN` in test files (measured corpus).

### 5.2 Pro<n>: play range and phrases

`Pro\x05` ("M5P" in TZ) is the MA-5 profile: where the song starts and stops, in ticks of the score track's duration
time base, and optional phrase ranges (read TZ `_mmf_CheckM5P`):

| Offset | Size | Field |
| --- | --- | --- |
| 0 | 4 | phrase flags: bit `31 - i` set = phrase i follows (i: 0 A, 1 B, 2 E ending, 3 I intro, 4 K interlude, 5 R refrain, 6 S bridge) |
| 4 | 4 | start tick |
| 8 | 4 | stop tick |
| 12 | 8 each | for every flagged phrase, in order of i: start tick, stop tick |

Rules (measured EMU5, EMU7 unless marked):

- Required for MA-5 and MA-7 content: without OPDA, without a `Pro` sub-chunk, with `Pro\x00` or `Pro\x06` instead
  of `Pro\x05`, or with fewer than 12 bytes the load fails with -20. Extra bytes after 12 are accepted.
- `start < stop` and `stop <=` the tick of the end of the sequence; otherwise -20. The first word may be nonzero (7
  was accepted).
- The song plays `[start, stop)`: with start 0 and stop 25 of a 50-tick sequence the length is 25 ticks; with start
  10, stop 50 it is 40 ticks, and events before the start tick only set up state (PD `smaf-score.md`: 11 of 11 tones
  exact). For MA-5 content the MspI start and stop points do not change the range (an MspI with st/sp inside the
  range left the length at the Pro value).
- MA-3 content ignores `Pro` (a Pro with start 10 had no effect on an MA-3 file).
- Corpus: 129 `Pro\x05` chunks, all 12 bytes, phrase flags always 0 (measured corpus).

## 6. Track chunks at container level

| ID | Generation | Header (data before the sub-chunks) | Where specified |
| --- | --- | --- | --- |
| `MTR\x00` | MA-1 | 4 + 2 bytes | smaf-sequence.md |
| `MTR\x01`..`MTR\x04` | MA-2 | 4 + 2 bytes | smaf-sequence.md |
| `MTR\x05` | MA-3 | 4 + 16 bytes | smaf-sequence.md |
| `MTR\x06` | MA-5 | 4 + 16 bytes | smaf-sequence.md |
| `MTR\x07` | MA-7 | 4 + 32 bytes | smaf-sequence.md |
| `ATR\x00` | MA-2 (2 corpus MA-3 files also carry one; whether MA-3 content plays it was not checked) | 6 bytes: format type, sequence type, wave type (2 bytes), time base D, G | audio specification |
| `GTR\x00` | with graphics content types | 6 bytes + option area | graphics specification |
| `MSTR` | MA-3 and later (62 files) | 4 bytes: format type, sequence type, time base D, option size; then the option area | read WJ `parseMasterTrackDetails`; the libraries skip it (read MW `Ma_Load`, code 0x07) |

Notes on numbering:

- The library uses only the track number that belongs to the generation: MA-1 MTR0, MA-2 MTR1..MTR4, MA-3 MTR5,
  MA-5 MTR6, MA-7 MTR7 (read MW, TZ; measured EMU5, EMU7: an MA-5 type with MTR5 is refused, an MA-7 type with MTR6
  is refused). Other MTR chunks of the file are ignored: TZ drops MTR5 and MTR6 when the file is MA-1/2, MW ignores
  `MTR` numbers above 5 and TZ above 6.
- Only `ATR\x00` is used; an `ATR\x01` is ignored (read MW). For MA-2 an ATR needs at least one `Awa` numbered
  0x01..0x3E (read TZ `_mmf_ATRCheck`).
- The Yamaha tool documents state the same numbering as error messages: "MTR chunk No is not 1-4" for MA-2, "not 5"
  for MA-3, "not 7" for MA-7 (read GL `SCP-MAX (MMF to MLD)/SCP-MA2-P-110-e/Doc/SCP-MA2-P_Plugin_UM110_e.txt` L712-713,
  `SCP-MA-N-210-j/Doc/SCP-MA3-N_Plugin_UM1101.txt` L929, `SCP-MA7-N_Plugin_UM101.txt` L886-887).
- Corpus: MTR0 22, MTR1 187, MTR2 127, MTR3 126, MTR4 102, MTR5 512, MTR6 123, MTR7 6, MTR8 1 (an error test);
  ATR0 91, ATR1 1; GTR0 53; MSTR 62 (measured corpus, chunks over distinct files).

`Mtsp` (stream PCM, inside a Mobile Standard MTR) contains `Mwa<n>` chunks; each starts with a 3-byte wave header
(format and channels byte, sampling rate u16) followed by the wave data (read WJ `parseStreamWaveType`). Stream wave
numbers 1..32 are addressed by notes of a drum-bank channel (smaf-sequence.md 6.4). The encoding of the wave data is
in the audio specification.

## 7. Legal combinations and what the loader checks

The load sequence of the library (read MW `Ma_Load`, TZ `_mmf_MALoad`), with the error each failure gives on EMU5
and EMU7 (measured unless marked):

| Step | Check | Error |
| --- | --- | --- |
| 1 | `MMMD` at 0, `8 + size` within the buffer | -16 |
| 2 | CRC | -16 |
| 3 | `CNTI` is the first chunk, size >= 5 | -16 |
| 4 | contents class (4.1) | -17 (EMU5 only) |
| 5 | contents type names a generation (4.2) | -18 |
| 6 | type >= 0x30: `OPDA` directly after CNTI is taken as the optional data (not an error if absent) | |
| 7 | walk the top-level chunks; a known ID in the wrong place or a size overrun | -16 / -19 |
| 8 | MA-5, MA-7: `OPDA` contains `Pro\x05` of >= 12 bytes with start < stop | -20 |
| 9 | the generation's track exists (and for MA-1/2 at least one Mtsu with a voice, see smaf-sequence.md 3.2) | -22 (track missing), -20 (voice missing) |
| 10 | track header: format type allowed for the generation, sequence type 0, D == G, D in the time base table | -20 |
| 11 | MspI start/stop offsets inside the sequence and start < stop | -20 |
| 12 | sequence data syntax up to the end or the stop point | -20 |
| 13 | MA-2: every score track has the same time base and the same start tick | -20 (read MW, TZ) |
| 14 | play time > 20 ms | -22 |
| 15 | play time < 0x200000 ticks and < 0x200000 ms | -23 (read MW, TZ) |

Format types allowed per generation (read MW `MTR_Check`, TZ `_mmf_MTRCheck`; measured EMU5 for MA-5 format 1):
MA-1/MA-2 format 0 only; MA-3 format 1 or 2; MA-5 format 2 only (format 1 refused with -20); MA-7 format 3 (EMU7
refuses format 2 in an MA-7 type).

Content of the corpus by generation and load result (measured corpus and EMU5/EMU7, `loads.py`): of the 941
distinct files 794 load on EMU5 and 829 on EMU7 (every file EMU5 loads, EMU7 loads too). Every refusal is explained by the table: Yamaha's middleware error
tests (the `error`, `Chunk Size`, `Chunk ID`, `WaveTypeError` folders), MA-3 middleware tests with 1 ms and 2 ms
time bases, the 35 SMAF Phrase files (type 0xF0, -18), 31 files of classes 0x01, 0x05 and 0x20 on EMU5 (-17), and
MA-7 files on EMU5 (-18).

## 8. Writing a file

What a writer must do for every generation (measured EMU5/EMU7 on synthetic files unless marked):

1. `MMMD`, size = everything after the size field including the CRC; CRC as in section 2 over all bytes before it.
2. `CNTI` first: class 0x00, the contents type of the generation (0x00 MA-1, 0x01 MA-2, 0x32 or 0x33 MA-3, 0x34 MA-5,
   0x39 MA-7), a code type that matches the text, copy status and counts.
3. MA-1/MA-2: option data inside CNTI (4.5), no OPDA needed. MA-3 and later: `OPDA` directly after CNTI with `Dch`
   chunks for text; MA-5 and MA-7 also `Pro\x05` (12 bytes: 0, start tick, stop tick; stop = the tick of the
   end-of-sequence event for a whole song).
4. Exactly one score track with the generation's number (MA-2: one to four of MTR1..MTR4), plus ATR0 for MA-2 audio.
5. The minimum files that loaded: MA-3 `CNTI(00 32 01 00 00)` + `MTR\x05` (format 2, 16 zero status bytes, only an
   `Mtsq`); MA-5 the same with type 0x34, `MTR\x06` and `OPDA(Pro\x05 = 0,0,end)`; MA-7 type 0x39, `MTR\x07` format 3
   with 32 status bytes and the same OPDA; MA-2 needs an `Mtsu` with an MA-2 voice message (smaf-sequence.md 3.2).
6. FFmpeg's SMAF muxer (`libavformat/mmf.c`) writes an `OPDA` with a bare `VN:...,` text for type 0x01 and no CRC
   (read, https://github.com/FFmpeg/FFmpeg/blob/master/libavformat/mmf.c `mmf_write_header`, `mmf_write_trailer`);
   by the CRC rule above Yamaha's loaders refuse such a file (assumed, not rendered). Edifon's writer must not copy it.

## 9. Size and time limits

| Limit | Value | Source |
| --- | --- | --- |
| play time minimum | more than 20 ms | read MW `PLAY_TIME_MIN`, TZ; measured EMU5 (a 0-tick sequence: -22) |
| play time maximum | below 0x200000 ticks of durations and below 0x200000 ms (34.9 min) | read MW, TZ `AV_MMF_PLAY_TIME_MAX` |
| MA-3 file | 256000 bytes (tool limit) | read GL `ATS-MA3-SMAF_GL_160_e.txt` L2057-2058 |
| MA-5 file | 256000 bytes; 20 ms .. 2,000,000 ms | read GL `ATS-MA5-SMAF_UM_140_HV_e.txt` L8883-8931 |
| MA-7 file | 2 MB; 20 ms .. 2000 s | read GL `SMAF Authoring Tool/ATS-MA7-SMAF/ATS-MA7-SMAF-D160-e/Doc/ATS-MA7_SMAF_GL_160_e.txt` L4371-4380 |
| MA-2 file | "about 10 KB" as a guide, handset dependent | read GL `SMAF Authoring Tool/ATS-MA2-SMAF/ATS-MA2-P-131-e/Doc/atsma2p_Gl100_e.txt` L244-247 |
| text tag value | 1024 characters (SSC-MA1) | read GL SscMA1_Um121-e L241-271 |
| event density MA-5, MA-7 | average 500, peak 1000 bytes/s | read GL `ATS-MA5-SMAF_GL_140_HV_e.txt` L2085-2099 |
| largest corpus file | 150,702 bytes (an MA-7 SCAS sample with graphics) | measured corpus |

The emulators were not probed for a byte-size limit (see Open questions).

## 10. Chunk IDs found

Counts over the distinct files (measured corpus, `census2.py`; a generic walk that descends into any chunk whose
data parses as a chunk list after its known header). "#" stands for the number byte; the last column lists the
numbers seen.

| Path | Chunks (demo set) | Files (demo set) | Chunks (other Yamaha samples) | Files | Numbers |
| --- | --- | --- | --- | --- | --- |
| MMMD/CNTI | 907 | 906 | 30 | 30 | |
| MMMD/OPDA | 576 | 575 | 28 | 28 | |
| MMMD/OPDA/Dch# | 825 | 572 | 53 | 28 | 0x00, 0x01, 0x23, 0x80, 0xFF |
| MMMD/OPDA/Pro# | 114 | 114 | 15 | 15 | 0x05 |
| MMMD/MTR# | 1178 | 820 | 28 | 28 | 0x00-0x08 |
| MMMD/MTR#/MspI | 750 | 397 | 13 | 13 | |
| MMMD/MTR#/Mtsu | 805 | 802 | 28 | 28 | |
| MMMD/MTR#/Mtsq | 1169 | 813 | 28 | 28 | |
| MMMD/MTR#/Mtsp | 203 | 201 | 6 | 6 | |
| MMMD/MTR#/Mtsp/Mwa# | 427 | 199 | 12 | 6 | 0x01-0x10 |
| MMMD/MTR#/Mthv | 39 | 39 | 5 | 5 | |
| MMMD/MTR#/Mthv/Mhvs | 39 | 39 | 5 | 5 | |
| MMMD/MTR#/Mthv/Mhsc | 39 | 39 | 5 | 5 | |
| MMMD/MTR#/Mthv/Mhsc/Msc# | 322 | 39 | 25 | 5 | 0x00-0x1F |
| MMMD/MTR#/Mthv/HVP# | 16 | 16 | 3 | 3 | 0x00 |
| MMMD/MTR#/Mthv/HVP#/HVD# | 16 | 16 | 3 | 3 | 0x00 |
| MMMD/ATR# | 90 | 90 | 2 | 2 | 0x00, 0x01 |
| MMMD/ATR#/AspI | 70 | 70 | 2 | 2 | |
| MMMD/ATR#/Atsu | 10 | 10 | 0 | 0 | |
| MMMD/ATR#/Atsq | 79 | 79 | 2 | 2 | |
| MMMD/ATR#/Awa# | 287 | 81 | 2 | 2 | 0x01-0x3F |
| MMMD/GTR# | 51 | 51 | 2 | 2 | 0x00 |
| MMMD/GTR#/Gtsu | 47 | 47 | 2 | 2 | |
| MMMD/GTR#/Gtsu/Gdpd | 47 | 47 | 2 | 2 | |
| MMMD/GTR#/Gimd | 47 | 47 | 2 | 2 | |
| MMMD/GTR#/Gimd/Gig# | 1328 | 47 | 12 | 2 | 0x00-0x55 |
| MMMD/GTR#/Gimd/Gbm# | 19 | 1 | 0 | 0 | 0x14-0x26 |
| MMMD/GTR#/Gsq# | 120 | 47 | 2 | 2 | 0x00, 0x10, 0x20 |
| MMMD/GTR#/Gttc | 1 | 1 | 0 | 0 | |
| MMMD/MSTR | 48 | 48 | 14 | 14 | |
| MMMD/MSTR/Mssq | 48 | 48 | 14 | 14 | |
| MMMD/MMMG | 35 | 35 | 0 | 0 | |
| MMMD/MMMG/VOIC | 35 | 35 | 0 | 0 | |
| MMMD/MMMG/VOIC/EXVO | 53 | 35 | 0 | 0 | |
| MMMD/MMMG/SEQU | 35 | 35 | 0 | 0 | |
| MMMD/MMMG/INFO | 1 | 1 | 0 | 0 | |

Deliberately damaged IDs, all in Yamaha's middleware test folders and all skipped by the library: `MTR#/MSPI`,
`MTR#/Mspi`, `MTR#/MtsP` (with an Mwa inside), `MTR#/MtsU`, `MTR#/Mttt`, `MTR#/Mtsp/mwa\x02`, `ATR#/Aspi`,
`ATR#/AtsQ`, `ATR#/AtsU`, `ATR#/awa\x01`, `ATr\x00`, `MTr\x01`, `MRTR`, `MSTT` (with `Mssq`), `OPBA` (with a
Dch), `OPDA/DCH\x00`, a whole `MTR\x05` nested inside `OPDA`, and two chunks whose IDs are binary garbage (one each).
MA-1 `MTR\x00` files have no `Mtsp`, `Mthv` or `MspI` variants beyond the table.

## Open questions

| Question | Experiment that would settle it |
| --- | --- |
| Meaning of the contents type digits other than the generation (0x2_, 0x4_ = graphics is assumed; MA-5 lo 4..8; MA-7 0x3A silent) | build the same song with each type on EMU5/EMU7 and compare audio, graphics handling and the library's `MaSound_Control` contents answers; look for the type table in the decompiled MA-5/MA-7 converters (`libsmaf/docs/ghidra_ma7_*`) |
| Bit layout of copy status (Edit/Save/Transfer, copy and edit triplets) | read the copy-status dialog of ATS-MA5/MA-7 against files it writes with each checkbox combination (run the tool on XP, save, diff) |
| Binary Dch tags RF, KD, AS, ES, LC; the ATSig layout | write files from the authoring tools with known settings and diff; search the decompiled tools for the tag constants |
| Where MA-7 content must carry ATSig (SCP-MA7 says CNTI, the corpus says Dch\xFF) | MA-7 tool output inspection; EMU7 does not check it (all corpus MA-7 files load) |
| Byte-size limits of the emulators | load synthetic files of growing size (padding chunks) until the load fails |
| Whether handsets of a carrier check CRC, class and type exactly as EMU5 | not testable here without hardware |
| The LZSS variant | only the owner's description; a real firmware dump would confirm the ring start position and flag order |
