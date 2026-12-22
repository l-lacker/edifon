# SMAF score tracks and sequence data

The score track chunk (`MTR<n>`) of every generation: its header, its sub-chunks, the timing model and the complete
event encoding of the sequence data for HandyPhone Standard (format type 0, MA-1 and MA-2), Mobile Standard
(format types 1 and 2, MA-3 and MA-5; type 1 is Huffman-compressed) and the MA-7 format (type 3). The container
around it (file chunk, CRC, CNTI, OPDA, Pro, track numbering, generation rules) is in
[smaf-container.md](smaf-container.md). Voice parameters inside `Mtsu`, stream PCM wave data, audio track sequences
(`Atsq`), the HV chunk and SMAF Phrase are specified elsewhere; this document says only how they meet the sequence.

Source tags are those of smaf-container.md: **measured EMU5 / EMU7** (synthetic or edited files rendered with
`render-ma5.exe` / `render-ma7.exe`; scripts `e2.py`..`e12.py` in `D:/GitHub/edifon-ref/scratch/spec-container-sequence/`,
the output of each run is reproduced by running the script), **measured corpus** (941 distinct files), **read MW**
(Yamaha's MA-3 middleware C source, `mammfcnv.c`, https://github.com/wegi1/MA3_YMU762_AND_DISCOVERY_F407VG/blob/c43e4d21235c75c3ad1b33d3df6a4eb647601829/YMU762/mammfcnv.c),
**read TZ** (Samsung's Tizen port of the load checks, `mm_file_format_mmf.c`, URL in smaf-container.md), **read PK /
PD / WJ** (the owner's Kotlin reader `SmafSequence.kt`, `SmafScore.kt`, docs `D:/GitHub/polyfon/docs/`, web player
`src/smaf/sequence.js`), **read GL** (Yamaha tool documents under `D:/GitHub/edifon-ref/text/`), **assumed**.

## 1. Score track chunk header

| Offset | Size | Field | Values |
| --- | --- | --- | --- |
| 0 | 1 | format type | 0 HandyPhone Standard, 1 Mobile Standard compressed, 2 Mobile Standard, 3 MA-7 |
| 1 | 1 | sequence type | 0. Any other value is refused with -20 (read MW `MTR_Check`, TZ `_mmf_MTRCheck`); all 1,189 corpus tracks whose header could be read have 0 (measured corpus) |
| 2 | 1 | time base D | unit of durations (1.1) |
| 3 | 1 | time base G | unit of gate times; must equal D (1.1) |
| 4 | 2, 16 or 32 | channel status | format 0: 2 bytes; 1 and 2: 16; 3: 32 (1.2) |
| 6, 20 or 36 | rest | sub-chunks | `MspI`, `Mtsu`, `Mtsq`, `Mtsp`, `Mthv` in any order (section 2) |

Which format types each generation accepts is in smaf-container.md section 7 (MA-1/MA-2: 0; MA-3: 1, 2; MA-5: 2;
MA-7: 3). The track must be larger than its fixed header (read TZ: more than 6 bytes for format 0, more than 20 for
formats 1 and 2) and must contain a non-empty `Mtsq`, else -22 (read MW, TZ).

### 1.1 Time base

| Code | ms | Accepted by the loaders |
| --- | --- | --- |
| 0x00 | 1 | no (-20) |
| 0x01 | 2 | no (-20) |
| 0x02 | 4 | yes |
| 0x03 | 5 | yes |
| 0x10 | 10 | yes |
| 0x11 | 20 | yes |
| 0x12 | 40 | yes |
| 0x13 | 50 | yes |
| 0x14..0x18 | 60, 70, 80, 90, 100 | no (-20) |
| others | | no (-20) |

The full code-to-milliseconds table is read PK `SmafParser.timebaseCodeToMs` / WJ `timebaseCodeToMs`; the accepted
subset and the rule D == G are read MW `_get_timebase`, `MTR_Check` and TZ `_mmf_GetTimebase`, and measured EMU5 for
formats 0 and 2 (every code from the table and 0x04, 0x19, 0x20 tried; D=2/G=3, D=3/G=2, D=2/G=0x10 all refused with
-20). EMU7 loads format 3 with 0x03 and 0x10 (measured); the MA-7 tool writes 4 ms only (read GL
`SMAF Authoring Tool/ATS-MA7-SMAF/ATS-MA7-SMAF-D160-e/Doc/ATS-MA7_SMAF_GL_160_e.txt`, "time base fixed 4 ms", see
doc-findings.md section 3). The MA-3 middleware's own test files with 1 ms and 2 ms (`smaf/Play/Score/Tb_01ms.mmf`,
`Tb_02ms.mmf`) are refused by both emulators (measured corpus), so the codes 0x00 and 0x01 exist in the format but no
library here plays them.

Corpus (tracks, measured): format 0 with D=G=0x02 504, 0x11 23, and 4 each of 0x00, 0x01, 0x03, 0x10, 0x12, 0x13 (the
middleware's time base tests), one 0x04 and one D=0x02/G=0x03 (error tests); format 1: 0x02 92, 0x03 40; format 2:
0x02 454, 0x03 40, 0x11 4; format 3: 0x02 6.

Several MA-2 tracks must all use the same time base and start at the same tick, else -20 (read MW
`TrackChunk_Check2`, TZ).

### 1.2 Channel status

**Format 0** (2 bytes, 4 channels of 4 bits): byte 4 high nibble = channel 0, low nibble = channel 1, byte 5 high
nibble = channel 2, low nibble = channel 3.

| Bit of the nibble | Meaning | Source |
| --- | --- | --- |
| 3 | key control on: the player's key shift applies to this channel | read MW `GetKCS` (mask 0x88); meaning read GL `ATS-MA3-SMAF_GL_160_e.txt` L2060-2075 (key control off for drum and stream channels) |
| 2 | vibration: the motor runs while a note of this channel sounds | read MW `Get_LM_Status1/2` (masks 0x40, 0x04); measured EMU5 (status 0x40 0x00 gives motor blocks for a note on channel 0, 0x04 0x00 none) |
| 1-0 | channel type 0 no care, 1 melody, 2 no melody, 3 rhythm | read PK, WJ; not used by MW (assumed meaning) |

The lamp of a HandyPhone file is not in the channel status but in the `L2` option of CNTI (smaf-container.md 4.5).

**Formats 1 and 2** (16 bytes, one per channel 0..15):

| Bits | Meaning | Source |
| --- | --- | --- |
| 7-6 | key control: 0 not specified, 1 off, 2 on, 3 reserved; MW treats every value except 1 as on | read WJ, MW `GetKCS` (`(b & 0xC0) != 0x40`) |
| 5 | vibration (motor follows the channel's notes) | read MW `GetVIB`; measured EMU5 (status 0x20 gives motor blocks) |
| 4 | LED (lamp follows the channel's notes) | read MW `GetLED`; measured EMU5 (status 0x10 gives lamp blocks) |
| 3-2 | reserved | read WJ; set on 6 channel bytes of format 1 tracks (values 0x08, 0x44, 0x48, 0x4C, 0x88) |
| 1-0 | channel type 0 no care, 1 melody, 2 no melody, 3 rhythm | read PK, WJ; no effect on the sound of a note measured on EMU5 (type 3 on channel 0) |

Corpus (status bytes of format 1 and 2 tracks, measured): bits 7-6 = 01 on 475 channels, 10 on 11, 00 on the rest.
The lamp and motor timeline that EMU5 produces from these bits is measured in PD `smaf-score.md`.

**Format 3** (32 bytes, channels 0..31). The MA-7 guideline defines a channel status meta-event in the SMF input with
32 values, bit 0x20 vibration, 0x10 LED blue, 0x08 LED green, 0x04 LED red (read GL `ATS-MA7_SMAF_GL_160_e.txt`
L3015-3125); that the track header uses the same bits is assumed. Corpus values: 0x00, 0x04, 0x10, 0x40, 0x80
(measured corpus). The EMU7 harness reports no lamp or motor for any status value (measured EMU7: 0x04, 0x08, 0x10,
0x1C, 0x20 all give none), so this could not be measured.

## 2. Sub-chunks of a score track

### 2.1 MspI: seek and phrase info

A list of records `tag ':' value ','` with fixed-size values (read MW `MspI_Check`, TZ `_mmf_MspICheck`):

| Tag | Bytes | Value |
| --- | --- | --- |
| `st` | 3 + 4 + 1 = 8 | start point: byte offset into the (decoded) sequence data, u32 |
| `sp` | 8 | stop point: byte offset, u32 |
| `PA` `PB` `PE` `PI` `PK` `PR` `PS` | 3 + 8 + 1 = 12 | phrase A, B, ending, intro, interlude ("Kanso" in MW), refrain, bridge ("Sabi"): start offset u32, stop offset u32 |

- The parser takes the value at a fixed position and skips one byte for the comma without checking it; an unknown tag
  ends the list (read MW). A value byte may therefore be 0x2C (the stop point of `Stupidiss.mmf` is `00 00 41 2C`,
  read PD `smaf-score.md`). The owner's reader also accepts shorter values written by other tools up to the next comma
  (read PK `SmafScoreRead.seekRecords`); Yamaha's parser would misread such a file.
- Offsets count bytes of the sequence data as decoded (for format 1 after Huffman decoding; read MW
  `TrackChunk_Check3` uses the decoded size for the check).
- Rules (read MW `ST_SP_Check`, TZ `_mmf_STSPCheck`; measured EMU5 on a 14-byte sequence): missing `st` = 0, missing
  `sp` = end of data; `st >= sp` or either beyond the data size is refused (-20); `sp` equal to the data size is
  accepted. A point is the offset of an event's first byte, which is its duration: the song stops (or starts) before
  that duration elapses (measured: `sp` at the offset of the duration in front of `FF 2F 00` stops at the tick of the
  event before it). A start or stop offset that does not fall on an event boundary is never met while
  scanning: MW and TZ then refuse the file, EMU5 played the whole sequence (measured: `sp` = 3 inside the first
  event, length 400 ms = no stop point). Writers must put both on event boundaries.
- Playing: events before `st` are executed with no time passing (state only), the song ends at `sp` (read MW
  `SetPreEvent3`; PD `smaf-score.md`: ignoring them gives the wrong notes in 28 of 91 tones). The pass length is the
  tick at `sp` minus the tick at `st`.
- MA-5 and MA-7 content take the play range from `Pro\x05` instead (smaf-container.md 5.2); MspI st/sp do not change
  it (measured EMU5, EMU7).
- The phrase records are returned to the host for phrase playback; the engines play a song the same without them (PD
  `smaf-score.md`).
- Corpus (measured): 739 tracks have both `st` and `sp`, all values 4 bytes (one test file has an empty `st`); `sp` equals "data size - 4" (the position of
  `00 00 00 00`) in 500 of 520 format 0 tracks; phrase records only in format 2 (PA, PE, PI 58 each; PB, PC, PK, PR, PS 1
  each; `PC` is not in MW's list and ends the parse there).

### 2.2 Mtsu: setup data

A sequence of exclusive messages that the loader executes before the song (voices, waves, resources). No time, no
other events.

**Format 0:** each message is `FF F0 len body` with a one-byte `len` counting the body, which ends with `F7` (read
MW `Mtsu_Check2`, `Set_Voice2`; measured corpus). Yamaha bodies start `43 02` (MA-1) or `43 03` (MA-2):

| Body | Meaning | Corpus |
| --- | --- | --- |
| `43 02 nn bb pp ...F7`, 19 bytes, nn 00..07 | MA-1 voice: nn voice number (< 8), bb bank, pp program, then 2-operator parameters | 101 |
| `43 02 80 ...`, 5 bytes | MA-1 control data (not interpreted by MW; meaning unknown) | 21 |
| `43 03 nn bb pp ...F7`, nn 00..0F | MA-2 voice: nn voice number (< 16), bb bank, pp program (low 7 bits), then 2- or 4-operator parameters | 920 |

(read MW `Get_Param_MA1/MA2`: `Voice_Info.bBank = pBuf[1]`, `bProg = pBuf[2] & 0x7F`.) The parameter layouts belong to
the voice specification.

Requirements (read MW, TZ `_mmf_MtsuCheck2`; measured EMU5): an MA-1 file needs, in the Mtsu of MTR0, a message
`FF F0 xx 43 02` at a position with more than 20 bytes left in the chunk; an MA-2 file needs such a `43 03` message
in the Mtsu of at least one of its tracks. Without it the load fails with -20: an empty Mtsu, a missing Mtsu and an
MA-1 message in an MA-2 file were all refused, the same sequence with one MA-2 voice message loads.

**Formats 1, 2, 3:** each message is `F0 len body` with `len` a variable-length number (section 5.1) counting the
body, which ends with `F7` (read MW `Exclusive_Check`). Yamaha bodies are `43 79 gg 7F id data F7` with `gg` 06 for
MA-3, 07 for MA-5, 08 for MA-7. Messages with another header are skipped. Message ids seen (measured corpus, counts
of messages):

| Generation | id | Meaning | Count |
| --- | --- | --- | --- |
| MA-3 (06) | 01 | voice parameters: bank MSB, bank LSB, program, note, flag, then the voice (read MW `Set_Voice3`) | 6919 |
| MA-3 | 03 | wave data of a wavetable voice: wave id, then data (read MW `Setup_WtData`) | 329 |
| MA-3 | 07 | stream PCM reserve: number of stream channels 0..2 (read MW `Stream_Reserve`) | 407 |
| MA-3 | 0C | FM basic waveform registration (read MW `BaseWave`) | 19 |
| MA-3 | 7F | reset (`F0 06 43 79 06 7F 7F F7`; GL calls it "MA-3 Native reset") | 490 |
| MA-5 (07) | 01, 03, 07 | as MA-3 (assumed from the same ids) | 1733, 314, 123 |
| MA-5 | 0D | unknown | 46 |
| MA-7 (08) | 21, 22, 23, 26, 27, 28 | unknown at byte level (voice data, effects and 3D settings per GL; see the voice specification) | 78, 6, 10, 6, 6, 3 |

Mtsu is optional for MA-3, MA-5 and MA-7: without it the file loads and plays with ROM voices (measured EMU5, EMU7:
removing it changes the sound, not the length).

### 2.3 Mtsq: sequence data

The event stream (sections 3 to 7). For format 1 the chunk holds the compressed form (section 6). An empty or
missing Mtsq is refused with -22 (read MW, TZ).

### 2.4 Mtsp: stream PCM

Formats 1, 2 and 3 only (corpus: 203 chunks). A container of `Mwa<n>` chunks, n = wave id; each `Mwa` starts with a
3-byte wave header (format and channel bits, then the sampling rate as u16) followed by the samples (read WJ
`parseStreamWaveType`). The waves are played by notes on a drum-bank channel (5.4). Encoding: audio specification.

### 2.5 Mthv: HV data

MA-5 and MA-7 voice synthesis: `Mhvs` (setup records `tag u16 len value`; tag `CH` with one byte names the HV
channel), `HVP\x00` (voice), `Mhsc` (scripts). The HV channel's notes and channel pressure events start scripts (read TZ
`_mmf_GetHvData`; PD `channels.md`). Details: HV specification.

## 3. Timing model common to all formats

- The sequence is a list of events, each preceded by a **duration**: the number of D ticks since the previous event.
  The first event's duration counts from the start.
- A note carries a **gate time** in G ticks (G = D). There is no note-off event: the note ends gate ticks after it
  starts (read MW `Note_ON2`, `Note_ON3`: a note-off is scheduled at time + gate).
- A note with gate 0 is not played (read MW: replaced by a NOP; measured EMU5: a format 2 file whose only note has
  gate 0 renders silence). A format 0 track whose last event before the end mark is a note of gate 0 is refused at
  load (measured on 888 tones, PD `engine.md` "A track that ends on a note of gate 0").
- **Length of one pass** (read MW, TZ `SeqDataCheck2/3`; measured EMU5):

| Generation | Pass ends at |
| --- | --- |
| MA-1 | the tick of the end mark plus the rest of the longest gate still running (measured: a note of gate 100 then 10 ticks to the end gives 100 ticks) |
| MA-2 | the tick of the end mark; notes still sounding are cut (measured: same sequence gives 10 ticks) |
| MA-3 | the tick of `FF 2F 00`; without it, the last tick plus the rest of the longest gate |
| MA-5, MA-7 | the stop tick of `Pro\x05` |
| any, with MspI `sp` | the tick at `sp` |

  The owner's reader takes "the end of the last note or event" (read PD `smaf-score.md`, exact on 112 tones): the two
  rules agree whenever the end mark comes after the last note ends, which is how the tools write files. A writer
  should place the end mark at or after the end of the last gate.
- Several MA-2 tracks play in parallel from tick 0; the pass is the longest track (read MW `TrackChunk_Check2`).
- The pass must be longer than 20 ms; a sequence of 0 ticks is refused with -22 (measured EMU5).
- Events are applied per 10 ms block of the synthesizer (read PD `loop.md`, `smaf-score.md`), so times below 10 ms
  are not heard exactly.
- What else changes the rendered sound, though the events mean the same (measured EMU5, 2026-12-14, on corpus files
  edited byte for byte and rendered for 15 s; conversion.md section 5 has the cases). A register write sent as an
  exclusive message (`43 03 90 ...`) before or after a program change on the same tick also renders differently
  (`LMI-MA2.mmf`, tick 1966), as one would expect:
  - A level change (expression) on the tick of a channel's first note, after the start point, sounds different from
    the same change made earlier (`Vib_11.mmf`, MA-2): the engine does not treat a set-up made while playing as
    instantaneous.
  - In a file without a start point, moving the bank select from tick 192 to the program change at tick 200, or
    removing an expression event at tick 385 that sets the default 127, changes the sound of notes at tick 769
    (`28.mmf` of the MA-3 load test). Replacing that expression event by a control the engine ignores (control 12)
    at the same tick leaves the sound unchanged. Our reading (assumed): the engine's timing depends on which ticks
    carry events, so an event that changes nothing still counts.
  - Before a start point, the times of the set-up events make no difference (all moved to tick 0: same render, MA-2
    `Vib_11.mmf` and MA-3 `Bi-BluesyPosition.mmf`).
  - The order of notes that start on the same tick matters when the chip runs out of voices (`Bi-BluesyPosition.mmf`
    at tick 1563, with long notes held on channel 5); without that pressure (its tick 313, two notes of channel 10 at
    tick 314) reordering makes no difference.
  - A `9n` note with velocity 64 and the same note as `8n` where the channel's last velocity is 64 render
    differently (MA-5 `MyLoveDog_ma5.mmf`, channel 3 at tick 3206 and channel 16 at tick 847, each changed alone;
    the cause is not known: a different velocity, or the byte form itself). A writer that wants a known sound
    writes `9n`.
  - The short (2-byte) and long (3-byte) forms of the same expression value sound the same; so do octave 1 key 12 and
    octave 2 key 0, and an octave shift to 0 where it is 0 sounds as one to the value 05 that changes nothing
    (format 0, `Vib_11.mmf`).

## 4. HandyPhone Standard (format 0): MA-1 and MA-2

### 4.1 Numbers (durations and gate times)

One or two bytes:

    b0 < 0x80:   value = b0                                            (0..127)
    b0 >= 0x80:  value = ((b0 & 0x7F) << 7 | (b1 & 0x7F)) + 128        (128..16511)

The high bit of `b1` is ignored (read MW `get_flex2`, TZ `_mmf_GetFlex2L`; measured EMU5: duration `80 FF` = 255
ticks, `81 C0` = 320 ticks; a gate `80 FF` sounds identical to `80 7F`). The largest value is 16511 ticks, 66.044 s at
4 ms, the limit the MA-2 documents give for a gate (read GL `atsma2_Gl100_e.txt`; doc-findings.md 1.5). Writer:

    v < 128:          one byte v
    128 <= v <= 16511: b0 = 0x80 | ((v - 128) >> 7),  b1 = (v - 128) & 0x7F

The owner's web player computes `((b0 & 0x7F) << 7) + 0x80 | b1`, which differs when `b1 >= 0x80` (read WJ
`readVariableInt`); no corpus file has such a byte (measured corpus), the Kotlin reader follows the library.

A number is invalid where the four bytes at its position are `00 00 00 00`: that is the end mark (read MW `get_flex2`).

### 4.2 Events

After the duration, the first byte decides the event:

| First byte | Event | Length |
| --- | --- | --- |
| `00` followed by four zero bytes counted from the duration | end of sequence: the four bytes `00 00 00 00` at an event start | 4 including the duration |
| `00` | control: a second byte `s`; 2 bytes in all, or 3 when `(s & 0x30) == 0x30` | 2 or 3 |
| `FF 00` | NOP | 2 |
| `FF F0 len body` | exclusive; `len` one byte, body ends with `F7` | 3 + len |
| `FF` anything else | refused at load (-20) | |
| any other byte | note | 1 + gate number |

(read MW `SeqData_Check2`, `NextEvent2_PlayS`; TZ; measured EMU5: `FF 01` and `FF 2F` refused.)

**Note.** Byte `cc oo kkkk`: bits 7-6 channel `c` (0..3), bits 5-4 octave block `o` (0..3), bits 3-0 key `k`
(0..15); then the gate number. Velocity is not coded: the library plays velocity 127 (read MW `Note_ON2`). The
channel across tracks is `(track - 1) * 4 + c` for MTR1..MTR4 (16 channels), `c` for MTR0 (read MW `NextEvent2_PlayS`).
The MIDI key number is

    n = (o + s + 4) * 12 + k        s = the channel's octave shift (0 by default)
    key = 0 if n < 12;  127 if n > 139;  else n - 12      (that is (o + s + 3) * 12 + k)

(read MW `Note_ON2`; `ChInfo.bType` holds s + 4.) Measured EMU5: octave 1 key 12 sounds identical to octave 2 key 0,
octave 1 key 13 to octave 2 key 1, octave 1 key 15 to octave 2 key 3, so keys 0 and 13..15 follow the formula; the
owner's web player warns that keys 0 and 13..15 are "prohibited by SMAF 3.05" (read WJ `hpsNoteValidationWarnings`,
no copy of that specification is at hand). Each channel plays one note at a time: a note on a channel whose previous
note still sounds takes that note's place (read MW `Search_OffList2`; GL `MA-1-2 to MA-7 converter (LSC-MA7)/LSC-MA7-j/doc/LSC-MA7-UM100.txt`
L493-556: MA-1 and MA-2 are monophonic per channel). The sound of a note is the Mtsu voice selected by bank and
program on that channel (4.3); on the MA-5 and MA-7 engines MA-1 and MA-2 content goes through the library's own
converter (read PD `loop.md`).

**Control, 3 bytes** (`00 s v` with `(s & 0x30) == 0x30`): bits 7-6 of `s` channel, bits 3-0 the control code, `v`
the value:

| Code | Control | What the library does (read MW `NextEvent2_PlayS`; measured EMU5 where marked) |
| --- | --- | --- |
| 0 | program change | selects the Mtsu voice whose bank and program match the channel's bank and `v`; if none matches, bank 0 program 0 (read MW `Bank_Program2`) |
| 1 | bank select | stores `v` as the bank for the next program change (the raw byte: LMI-MA2.mmf uses 0x80) |
| 2 | octave shift | `v` 0..4: up 0..4 octaves; 0x81..0x84: down 1..4; any other value leaves the shift unchanged (measured: +1, -1, +2 shift exactly; 0x05 and 0x85 have no effect) |
| 3 | modulation | `v` 0 = depth 0, 1..16 = 1, 17..48 = 2, 49..80 = 3, 81..127 = 4; `v >= 0x80` ignored (measured: 0x60 and 0x7F sound identical) |
| 4 | pitch bend | ignored by the library (measured: values 0x00 and 0x7F leave the sound unchanged) |
| 7 | channel volume | `v` 0..127; `v >= 0x80` ignored |
| 10 | panpot | `v` 0..127 (64 centre); `v >= 0x80` ignored |
| 11 | expression | `v` 0..127; `v >= 0x80` ignored (measured: 0 silences, 127 restores) |
| 5, 6, 8, 9, 12..15 | none | ignored (measured: codes 5, 6, 8, 15 have no effect) |

**Control, 2 bytes** (`00 s` with `(s & 0x30) != 0x30`): bits 7-6 channel, bits 5-4 kind, bits 3-0 a step `n`:

| Kind (bits 5-4) | Control | Step to value (n = 0..15) |
| --- | --- | --- |
| 0 | expression | n 1..14: 0x00, 0x1F, 0x27, 0x2F, 0x37, 0x3F, 0x47, 0x4F, 0x57, 0x5F, 0x67, 0x6F, 0x77, 0x7F; n 0 and 15: no change |
| 2 | modulation | n 1..14: 0x00, 0x08, 0x10, 0x18, 0x20, 0x28, 0x30, 0x38, 0x40, 0x48, 0x50, 0x60, 0x70, 0x7F (then quantized as code 3); n 0 and 15: no change |
| 1 | pitch bend | ignored |

(read MW tables `_exp2`, `_mod2`, where 0x80 marks "no change"; measured EMU5: after expression 0, step 15 leaves the
channel silent, step 14 restores full level, step 1 equals expression 0; modulation step 15 changes nothing, step 14
equals modulation 0x7F.) The owner's readers map step 0 to 0 and step 15 to 127 (read PK `SHORT_EXP`, WJ
`SHORT_EXP_TABLE`) and turn the 2- and 3-byte pitch bends into MIDI bends (read PK `SmafSequence.decode`); the library
and EMU5 do neither. The step `00 00` (channel 0, expression step 0) followed by a duration of 0 cannot be written:
the four zero bytes are read as the end mark.

**Exclusive in the sequence** (`FF F0 len body`): the library acts only on bodies `43 02 ...` or `43 03 ...` with
`90` as their third byte, 6 bytes long, and ignores every other exclusive (read MW `NextEvent2_PlayS`,
`Direct_PitchBend2`):

    43 03 90 Bc ll F7    F-number low 8 bits of channel c (0..15)
    43 03 90 Cc hh F7    bits 4-0: block and F-number high bits of channel c; bit 5: key on

These write the frequency registers of a voice directly ("direct pitch bend" in MW; the MA-2 tool's "SysEx Pitch Bend
MSB/LSB", read GL LSC-MA7-UM100.txt L511-528). A `Bc` and a `Cc` message for the same channel at the same time are
merged; with the key-on bit clear the note is keyed off. Layout of `hh`: bit 5 key on, bits 4-2 block, bits 1-0
F-number high. The frequency is F-number x 2^block x 0.04738 Hz (measured EMU5, close to 49,716 Hz / 2^20), so that
A in block 4 is 580: Yamaha's files write A2 as 580 in block 2 and G2 as 516. Corpus (measured): `43 03 90` 9,279 messages, `43 03 91` 302
(not handled by MW; meaning unknown), `43 01 80` 22 (MA-1 files; not handled by MW). PD `channels.md` describes how
such writes sound without notes.

**NOP** (`FF 00`) does nothing; it carries a duration, which is how a track waits or extends its length.

**End of sequence**: four zero bytes at the start of an event, that is duration 0 and `00 00 00` (read MW
`SeqData_Check2`: the sum of the four bytes is zero). Everything after it is ignored (measured EMU5: notes after the
mark change nothing). A track may also simply end at the end of its data (20 corpus tracks; measured EMU5: loads).
A sequence that begins with `00 00 00 00` has length 0 and is refused (measured EMU5, -22).

### 4.3 Bank, program and voices in format 0

Up to 16 voices are defined by the Mtsu messages of all tracks together (read MW `Set_Voice2`). Program change looks
for a defined voice with the channel's current bank and the program number; when none matches the channel plays
bank 0 program 0 (read MW `Bank_Program2`). MA-1 uses the `43 02` voices, MA-2 the `43 03` voices; MA-2 files may
also mix in MA-1 voice messages (MW reads both kinds).

### 4.4 Worked example: LMI-MA2.mmf (MA-2)

From `D:/GitHub/edifon-ref/yamaha/SMAF Authoring Tool/ATS-MA2-SMAF/ATS-MA2-SMAF-132-e/Sample/Sample2/LMI-MA2.mmf`
(measured corpus, decoded with `dis.py`):

    MTR\x01 header   00 00 02 02 33 33       format 0, sequence type 0, D=G=4 ms, status nibble 0x3 on all 4 channels
    MspI             73 74 3A 00 00 00 3D 2C  "st:" 61 ","
                     73 70 3A 00 00 02 0E 2C  "sp:" 526 ","
    Mtsq
      45 00 31 80          dur 69, control 3-byte: ch0 code 1 bank select 0x80
      00 00 30 2A          dur 0, ch0 program change 42
      00 00 71 80          dur 0, ch1 bank select 0x80
      00 FF F0 06 43 03 91 19 32 F7   dur 0, exclusive (43 03 91: not interpreted)
      16 00 37 5A          dur 22, ch0 volume 90
      5C FF 00             dur 92, NOP
      00 00 32 00          dur 0, ch0 octave shift 0
      00 00 0A             dur 0, control 2-byte: ch0 expression step 10 = 0x5F
      00 22 29             dur 0, note ch0 octave 2 key 2 gate 41  -> key (2+0+3)*12+2 = 62
      00 00 72 02          dur 0, ch1 octave shift +2
      00 7B 29             dur 0, note ch1 octave 3 key 11 gate 41 -> key (3+2+3)*12+11 = 107
      00 00 B2 81          dur 0, ch2 octave shift -1
      00 89 29             dur 0, note ch2 octave 0 key 9 gate 41  -> key (0-1+3)*12+9 = 33
      2D 00 0A             dur 45, ch0 expression step 10
      ...
      ... 29 2E FF 00 00 00 00 00      last NOP, then the end mark 00 00 00 00

The status nibble 0x3 is "channel type 3" by the owner's reading; key control and vibration bits are 0. The
start point 61 lies after the initial bank, program and volume events, which therefore run as set-up before the
first pass and are not repeated on looping.

## 5. Mobile Standard (format 2): MA-3 and MA-5

### 5.1 Numbers

Durations, gate times and exclusive lengths are variable-length numbers of one to four bytes, seven bits per byte,
most significant group first, the high bit set on every byte but the last (MIDI style):

    v = 0; repeat: b = next byte; v = (v << 7) | (b & 0x7F); until (b & 0x80) == 0   (at most 4 bytes)

A fifth byte is an error; a value of 0x200000 or more is an error (read MW `get_flex3`, TZ `_mmf_GetFlex3L`;
measured EMU5: 3- and 4-byte durations play with the expected length, a 5-byte one is refused with -20). There is no
"+128" offset here. Corpus (formats 1 to 3): durations of 1 byte 631,316, of 2 bytes 2,090, never longer (measured
corpus).

### 5.2 Events

| Status | Bytes after the status | Event | What the library does (read MW `NextEvent3_Play`; measured EMU5 where marked) |
| --- | --- | --- | --- |
| `8n` | key, gate | note, velocity not coded | uses the channel's last velocity; initial 64, reset to 64 by control 121 (measured: a `8n` after `9n` with velocity 127 sounds as velocity 127; a `8n` on a fresh channel or after `Bn 79 00` sounds as velocity 64; the memory is per channel) |
| `9n` | key, velocity, gate | note with velocity | stores the velocity for later `8n` notes |
| `An` | key, value | polyphonic key pressure | ignored (measured: accepted, no audible effect) |
| `Bn` | control, value | control change | table 5.3 |
| `Cn` | program | program change | selects the voice by the channel's bank (5.4) |
| `Dn` | value | channel pressure | ignored by MW (measured: accepted); on the HV channel of MA-5 and MA-7 content it starts HV scripts (read PD `channels.md`) |
| `En` | LSB, MSB | pitch bend | 14-bit value `LSB | MSB << 7`, 8192 = centre; ignored while the channel's bend range is 0 |
| `F0` | length, body | exclusive | 5.5 |
| `FF 00` | | NOP | |
| `FF 2F 00` | | end of sequence | everything after it is ignored (measured) |
| `FF 2F` other, `FF` other | | | refused at load, -20 (measured `FF 2F 01`, `FF 01`) |
| `F1`..`FE` | | | refused, -20 (measured `F1`) |
| `00`..`7F` | | (no running status) | refused, -20 (measured: a note without a status byte) |

`n` is the channel, 0..15. Data bytes are taken modulo 0x80 (read MW `Decode_byte7bit`; measured: key 0xBC sounds as
key 0x3C). The load check of MA-3 content refuses `FF` with anything but `00` and `2F 00` although the playback code
would treat it as a NOP (read MW `SeqData_Check3` against `NextEvent3_Play`).

The library converts the velocity through a table before the synthesizer (read MW `VelocityTable`, MA-3; MA-5 content
uses 40 log, MA-3 content 20 log, read GL `ATS-MA5-SMAF_GL_140_HV_e.txt` L619-625).

A file without `FF 2F 00` plays to the end of its data (measured; 12 corpus tracks). Four zero bytes are not an end
mark in this format: `00 00 00 00` is duration 0 plus an invalid status and the file is refused (measured, -20).

### 5.3 Control changes

| Control | Meaning | Library behaviour (read MW `NextEvent3_Play`) |
| --- | --- | --- |
| 0 | bank select MSB | stored for the next program change |
| 1 | modulation | quantized: 0 = 0, 1..31 = 1, 32..63 = 2, 64..95 = 3, 96..127 = 4 |
| 6 | data entry MSB | only for RPN 0/0 (pitch bend sensitivity): 1..24 semitones; 0 disables pitch bend on the channel; above 24 ignored |
| 7 | channel volume | default 100 |
| 10 | panpot | default 64 |
| 11 | expression | default 127 |
| 32 | bank select LSB | stored |
| 64 | hold 1 (damper) | on at 64 and above |
| 100, 101 | RPN LSB, MSB | stored (default 0x7F 0x7F, no parameter selected) |
| 120 | all sound off | value 0 only |
| 121 | reset all controllers | value 0 only; also resets the velocity of `8n` notes to 64 |
| 123 | all note off | value 0 only |
| 126 | mono mode on | value 1 only, and only before the first note of the sequence |
| 127 | poly mode on | value 0; mono mode is not accepted on the channel afterwards |
| others | | ignored |

Defaults (read MW `mammfcnv.h` `MMF_*`): bank 0/0, program 0, modulation 0, volume 100, pan 64, expression 127, hold
off, bend sensitivity 2, bend 8192, poly mode. MA-5 and MA-7 content uses more controllers (the corpus has 15, 40, 71,
74 in format 2 tracks and 90, 91, 93 for MA-7 effect sends); how EMU5 treats them was not measured. Corpus counts
(format 1 and 2 tracks): 11 expression 26,696, 1 modulation 19,546, 10 pan 7,809, 7 volume 5,345, 0 bank MSB 3,597, 32
bank LSB 3,585, 64 hold 2,163, 121 reset 297, 6 data entry 352, 100 and 101 116 each, 126 49, 74 274, 71 90, 15 75, 120 12, 123 12, 40 6.

### 5.4 Banks, drums and stream PCM

Program change picks the voice from bank MSB/LSB and program (read MW `Bank_Program3`, `Note_ON3`):

- MSB 124 (0x7C): melody; LSB 0..9 select the voice banks of the file (bank LSB+1), other LSB the ROM bank.
- MSB 125 (0x7D): drum; LSB 0 with program 0..9 selects drum set program+1 of the file, else the ROM drums.
- Any other MSB: channel 9 (the tenth) is drums, every other channel melody (channel 9 is a drum channel by default).
- On a drum channel, keys 0..12 play stream PCM waves 1..13 and keys 92..110 waves 14..32 (key - 79); keys 13..91 play
  drum voices (read MW `Note_ON3`; read GL `ATS-MA3-SMAF_GL_160_e.txt` L850-897). The waves are the `Mwa` chunks of
  `Mtsp` with that number.

The voices themselves come from `Mtsu` (2.2). MA-2 uses bank MSB 122/123 where MA-3 and later use 124/125 (read GL
`ATS-MA3-SMAF_GL_160_e.txt` L781-782).

### 5.5 Exclusive messages in the sequence

`F0 len body`, `len` a variable-length number counting the body, which must end with `F7` (measured EMU5: a body not
ending in `F7` is refused with -20). The library interprets only Yamaha bodies `43 79 gg 7F id ... F7` of the content's
generation (`gg` 06 MA-3, 07 MA-5, 08 MA-7) and skips the rest; MW also skips bodies shorter than 6 bytes. Ids:

| Generation | id | Data | Meaning | Source |
| --- | --- | --- | --- | --- |
| MA-3, MA-5 | 00 | vv | master volume of the sequence (MA-3 default 45, MA-2 content 127) | read MW; corpus 790 + 126 messages |
| MA-3 | 08 | cl id1 id2 | stream PCM pair (cl 0 pair two wave ids 1..32 as stereo, else cancel) | read MW; GL |
| MA-3, MA-5 | 0B | id cl pp | stream PCM wave panpot (cl 1 clear, 2 pan off) | read MW; GL |
| MA-3 | 10 | n | user event 0..15 reported to the host | read MW |
| MA-7 | 20 | vv | master volume (assumed: same layout as id 00 and written at time 0 by the MA-7 tool) | measured corpus: 6 messages `43 79 08 7F 20 vv` |
| MA-7 | 29 | id d0..d3 azm elv t0..t3 | 3D movement | read GL `ATS-MA7_SMAF_GL_160_e.txt`; corpus: 503 messages, all 17 bytes long, as GL gives |
| MA-7 | 2A | id | effect (SFX) setting change | read GL |
| MA-7 | 0B | id cl data | audio panpot | read GL |
| MA-7 | 2D | 1 byte | unknown (1 message) | measured corpus |

The owner's player reads `43 79 07 7F 00 vv` and `43 79 08 7F 00 vv` as master volume (read PK
`SmafSequence.exclusive` checks `43 79 0x 7F 00 vv` with x = 7 or 8); the corpus has no MA-7 message with id 00.

Measured anomaly: a malformed Yamaha exclusive `F0 03 43 79 F7` at time 0 made EMU5 render the following note as
silence (MW would skip it). Writers must not emit short Yamaha exclusives.

### 5.6 Worked example: LED_Motor.mmf (MA-3)

From the corpus file `MA-3 middleware test audio/smaf_ma3/play/Ma3_Other/LED_Motor.mmf` (measured corpus):

    CNTI       00 32 01 05 00                class 0, type 0x32 (MA-3, 4-op), Latin-1, copy status 05, counts 0
    OPDA/Dch\xFF  45 53 00 01 05             tag "ES", length 1, value 05
               41 30 00 06 59 33 31 31 31 35  tag "A0", length 6, "Y31115"
    MTR\x05    02 00 02 02                   format 2, sequence type 0, D=G=4 ms
               20 10 20 10 ... 20 30         16 status bytes: even channels 0x20 (vibration), odd 0x10 (LED), channel 15 0x30
    Mtsu       F0 06 43 79 06 7F 7F F7       reset
               F0 07 43 79 06 7F 07 02 F7    stream PCM reserve: 2
    Mtsq       00 F0 07 43 79 06 7F 00 2D F7 dur 0, master volume 45
               00 80 3C 3E                   dur 0, note ch0 key 60, last velocity (64), gate 62
               7C 90 3C 48 3F                dur 124, note ch0 key 60 velocity 72 gate 63
               7D 91 3C 48 3F                dur 125, note ch1 key 60 velocity 72 gate 63
               7D 81 3C 3E                   dur 125, note ch1 key 60, last velocity (72), gate 62
               ...
               3F FF 2F 00                   dur 63, end of sequence

## 6. Format 1: Huffman-compressed Mobile Standard (MA-3 only)

Format 1 is format 2 with the whole `Mtsq` data compressed; the events are the same once decoded (read MW, TZ).
Only MA-3 content may use it (MA-5 refuses it with -20, measured EMU5; read MW, TZ).

### 6.1 Layout

| Offset | Size | Field |
| --- | --- | --- |
| 0 | 4 | decoded size in bytes, u32 big-endian |
| 4 | rest | bit stream, most significant bit of each byte first |

The bit stream holds the code tree in pre-order, then one code per decoded byte, then zero bits up to the byte
boundary:

- Tree: `1` = an internal node, followed by its left subtree, then its right subtree; `0` = a leaf, followed by 8 bits,
  the byte value, most significant bit first. The root must be an internal node (the first bit must be 1); a tree has
  at most 256 leaves (read MW `Decode_tree`, TZ `_mmf_DecodeTree`).
- Data: for each of the "decoded size" bytes, start at the root and read bits, 0 = left, 1 = right, until a leaf.

(read MW `Decode_init`, `Decode_byte`; TZ; PK `SmafScoreRead.huffman`; WJ `huffman.js`.) Corpus: all 131 format 1
tracks decode, with fewer than 8 bits left over (measured corpus). The bits after the last code are zeros and nothing
follows them: every one of the 133 compressed tracks of the demo set and Yamaha's samples (duplicates included) is
written again bit for bit by encoding its decoded data with its own tree, as `core/smaf/huffman.cpp` does
(measured corpus, `tests/core/smaf/test_smaf_corpus.cpp`).

### 6.2 Decoding

    size = u32(data[0..3]);  bits = reader over data[4..] (MSB first)
    tree = read_node()  where read_node(): if bit()==1: return (read_node(), read_node()) else: return byte8()
    if tree is a leaf: error
    out = []; repeat size times: n = tree; while n is a node: n = n.right if bit() else n.left; out += n
    then parse out as format 2

Guard a reader: at most 511 nodes, the size against a sane limit (the owner uses 8 MiB), and every bit read against the
end of the chunk. The Yamaha decoder also refuses a chunk of 5 bytes or less and a tree that does not end before the
last byte of the chunk (read TZ `_mmf_DecodeInit`, `_mmf_DecodeTree`).

### 6.3 Encoding

Any prefix code in this tree form decodes; a Huffman code is the natural choice:

    count the byte frequencies of the format 2 data
    build a Huffman tree (two least frequent nodes merged until one is left)
    if only one distinct byte value exists: add a second leaf with any other value, so the root is a node
    write size (u32), then the tree in pre-order (1 node / 0 + 8-bit leaf), then the codes, then pad with 0 bits

Measured EMU5: sequences encoded this way (`huffenc.py` in the scratch folder) load as format 1 and render
byte-identical audio to the same data stored as format 2 (two test sequences, 9 and 184 bytes; the second
compressed to 155 bytes). Seek points (MspI) refer to offsets in the decoded data (2.1).

### 6.4 Worked example

The corpus file `MA-3 middleware test audio/smaf_ma3/load_test/note/compress/01.mmf`: header `01 00 02 02` (format 1),
Mtsq begins `00 00 00 9B E4 0C 09 80 DF F4 00 83`:

    00 00 00 9B         decoded size 155
    E4 0C ...           bits 1 1 1 0 01000000 1 1 0 00000100 1 ...
                        node, node, node, leaf 0x40, node, node, leaf 0x04, node, ...

and decodes to `00 F0 07 43 79 06 7F 00 7F F7 81 40 B0 00 7D ...`: master volume 127, then after 192 ticks bank MSB 125
on channel 0 (measured corpus, `tr.py` and `dis.py`).

## 7. Format 3: MA-7

Format 3 is Mobile Standard with 32 channels and a different status byte layout (measured EMU7 on synthetic files;
read PK `SmafSequence.decode`; only 6 corpus tracks):

| Status | Event | Channel |
| --- | --- | --- |
| `0n` key gate | note, last velocity of the channel | n |
| `1n` key velocity gate | note with velocity | n |
| `3n` control value | control change | n |
| `4n` program | program change | n |
| `5n` value | channel pressure | n |
| `6n` LSB MSB | pitch bend | n |
| `8n`, `9n`, `Bn`, `Cn`, `Dn`, `En` | as `0n`, `1n`, `3n`, `4n`, `5n`, `6n` | 16 + n |
| `An` value value | accepted, two data bytes, effect unknown | |
| `2n`, `7n` | refused at load (-20) | |
| `F0`, `FF 00`, `FF 2F 00` | as format 2 | |

Measured EMU7: `3n` volume 0 silences a `1n` note of channel n, `Bn` volume 0 does not (so `Bn` addresses another
channel); `6n` bends channel n, `En` does not; `4n` changes its program. Channels 16..31 are the MA-7's audio channels
(read GL `ATS-MA7_SMAF_GL_160_e.txt`: "16 normal + 16 audio tracks"); a `9n` note with the default program sounded
the same as the same note on channel 0 (measured). The velocity of a `0n` note before any `1n` on the channel is 100,
not 64 as in format 2 (measured EMU7: identical to `1n` with velocity 100); after a `1n` it is that velocity.

The 32 channel status bytes are in 1.2. MA-7 exclusives use the `43 79 08 7F` header (5.5). Controls seen in the
corpus: 0, 1, 7, 10, 11, 15, 32, 74, and 90, 91, 93 (the effect sends of the MA-7, read GL). A file without
`FF 2F 00` loads (measured EMU7).

Worked example, the corpus file `Software/Ringtone Settings (MA-7 Android app)/AB00221GM7.MMF`: CNTI `00 39 01 FD 00`,
OPDA with `Pro\x05 00000000 0000003F 00002B83` (play ticks 63..11139), header `03 00 02 02` + 16 bytes 0x10/0x00 + 16
bytes 0x40, Mtsq:

    00 F0 07 43 79 08 7F 20 6B F7    dur 0, MA-7 exclusive id 20, value 0x6B
    00 30 5B 28                      dur 0, channel 0 control 91 (effect send) = 40
    00 31 5B 28                      dur 0, channel 1 control 91 = 40
    ...
    00 3A 5B 10                      dur 0, channel 10 control 91 = 16

## 8. Corpus parse results

A reader written from this specification (`smafparse.py` and `run1.py` in the scratch folder; strict: any syntax
error stops the file) over the 941 distinct files (measured corpus; the track table counts both sets):

| | Files | Parse completely | Do not |
| --- | --- | --- | --- |
| demo set (911 distinct of 988) | 911 | 883 | 28 |
| other Yamaha samples | 30 | 30 | 0 |

| Format | Score tracks parsed | End mark |
| --- | --- | --- |
| 0 HandyPhone | 552 | `00 00 00 00` at the very end in 532, none in 20 |
| 1 compressed | 131 | all decode; `FF 2F 00` at the very end in all |
| 2 Mobile | 488 | `FF 2F 00` in 476, none in 12 |
| 3 MA-7 | 6 | `FF 2F 00` in all |

No track ends its sequence with data left after the end mark. Every one of the 28 files that do not parse is in a
folder of Yamaha's middleware error tests (`error`, `Chunk Size`, `ChunkOverlap`, `Chunk ID`, `CRC`): CNTI
missing or not first (3), not `MMMD` (2: an empty file and a wrong file ID), chunk sizes past their parent (14),
a track without Mtsq (6), a file chunk larger than the file (2), a sequence starting with an invalid status (1). Two of them load on both emulators anyway, which
shows two places where the library is more lenient than a strict reader: a `Dch` record running past its chunk (the
library does not parse OPDA contents at load) and a file with two `MTR\x05` of which only the second is complete (the
later chunk wins). Conversely 86 files that parse are refused by both emulators, each for a rule of smaf-container.md
section 7 (error tests, 1 and 2 ms time bases, missing voices, wave type errors in ATR, SMAF Phrase files).

The reader and writer in `src/core/smaf` (lossless: bytes that form no event are kept) decode and encode every
score sequence of the 1,262 corpus files (duplicates included) back to the same bytes: 1,640 sequences, formats
0/1/2/3 in 756/134/757/8 tracks. Written by `edifon-cli rewrite` (every view and sequence decoded and encoded, the
file written afresh) 241 playable files, 131 of them compressed, render identically to the originals on EMU5 or EMU7,
also with every compressed sequence coded afresh with a new Huffman tree (`--recompress`) (measured EMU5/EMU7,
first 4 s of each, `D:/GitHub/edifon-ref/scratch/spec-container-sequence/emu_rewrite.py`).

## 9. Where the sources disagree

| Topic | Sources | Resolution |
| --- | --- | --- |
| Two-byte HandyPhone numbers with `b1 >= 0x80` | WJ: `((b0&0x7F)<<7)+0x80 OR b1`; PK, MW, TZ: `((b0&0x7F)<<7 OR (b1&0x7F)) + 128` | MW/PK; measured EMU5 |
| HandyPhone pitch bend (long code 4, short kind 1) | PK, WJ: MIDI pitch bend | ignored: read MW; measured EMU5 |
| Short expression and modulation steps 0 and 15 | PK, WJ, go-smaf (https://github.com/but80/go-smaf): 0 = 0x00, 15 = 0x7F | no change: read MW `_exp2`, `_mod2`; measured EMU5 for step 15 |
| Length of a pass | PD: end of the last note or event | end mark (MA-2, MA-3 with `FF 2F`), end mark plus remaining gate (MA-1, MA-3 without `FF 2F`), Pro (MA-5/7): read MW, TZ; measured EMU5 |
| Where an HPS end mark can stand | PK, WJ: only as the last 4 bytes | at any event start: read MW; measured EMU5 |
| Seek point inside an event | MW, TZ: load error | EMU5: ignored, whole sequence played (measured) |
| Velocity of `0n` notes in format 3 | PK: 64 like format 2 | 100: measured EMU7 |
| Format 3 statuses `An` | PK: refused | accepted with two data bytes: measured EMU7 |
| Contents of the MA-3/MA-5 channel-status meta-event header | GL MA3GL L1338 `43 7B 02 00 04`, GL MA5GL L832 `43 02 00 04` | SMF input only; the SMAF track header holds the bits directly (1.2) |

## Open questions

| Question | Experiment that would settle it |
| --- | --- |
| MA-7 channel status bits (LED colours, vibration, key control) | the EMU7 harness does not report lamp or motor; add the MA-7 flag output to the renderer (as was done for MA-5 in PD `smaf-score.md`) and sweep the bits |
| Format 3 `An` event, and whether `8n`..`En` follow every rule of channels 0..15 on the audio channels | render with an `Mtsp` wave and notes 0..12 on channels 16..31; compare with format 2 drum-bank stream notes |
| How EMU5/EMU7 treat controllers that MW ignores (15, 40, 71, 74 for MA-5; 90, 91, 93 for MA-7) | one-note files with each controller at extreme values, compare audio |
| MA-5 Mtsu id 0D, MA-7 Mtsu ids 21..28, MA-7 sequence ids 20 and 2D | decompiled MA-5/MA-7 converters (`libsmaf/docs/ghidra_ma7_*`, MA-5 DLL); render with the message removed or changed |
| HandyPhone exclusives `43 03 91` and `43 01 80` (MA-1), and Mtsu `43 02 80` | remove them from corpus files and compare EMU5 renders; read the MA-2 converter in the M5 DLL |
| Pitch bend range and RPN behaviour on EMU5/EMU7 (MW: RPN 0/0, max 24) | a note with full bend at sensitivities 2, 12, 24, 25 and a measured pitch |
| Absolute pitch of HandyPhone notes (the formula is read MW; only relative pitches were measured) | render one long note per octave with a sine-like Mtsu voice and measure the frequency |
| Whether a seek point on a non-boundary byte has a defined meaning anywhere | render on the MA-3 middleware build (`ma3smwemu.dll`, PD `engine.md`) |
| Mobile Standard maximum gate and polyphony per format (MA-3 16/32 voices by contents type) | dense synthetic files on EMU5 with types 0x32 and 0x33 |
