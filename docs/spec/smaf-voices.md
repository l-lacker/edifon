# SMAF voices: synthesis models, in-file voice definitions, parameters

This document says how instrument voices are defined and selected in SMAF files for every Yamaha chip
generation (MA-1, MA-2, MA-3, MA-5, MA-7), down to the bit, so that readers, writers and a voice editor can be
built on it. The voice library files that Yamaha's tools load and save are in `voice-files.md`; the container
(chunks, CRC, sequence events) is in the container and sequence spec.

How each statement is known is marked:

- **(measured: ...)**: tried on Yamaha's emulator through `render-ma5.exe` / `render-ma7.exe`, or counted on the
  corpus files. The emulator is the judge where it disagrees with a document.
- **(read: ...)**: taken from a named document or source file.
- **(assumed)**: inferred, not verified. Treat as a hypothesis.

## 1. Sources

| Short name | What | Path or URL |
| --- | --- | --- |
| MA-3 middleware | Yamaha's MA-3 (YMU762) sound middleware in C, as published in a hobby project | `github.com/wegi1/MA3_YMU762_AND_DISCOVERY_F407VG`, folder `YMU762/` (`mammfcnv.c`, `masnddrv.c`, `maresmgr.c`, `madefs.h`, `matable.h`). Local copy: `D:/GitHub/edifon-ref/scratch/spec-voices/ext/wegi/` |
| MA-5 UM | MA-5 Authoring Tool User's Manual 1.4.0, chapter 4.19 (voice edit), 5.1 (voice maps) | `edifon-ref/text/SMAF Authoring Tool/ATS-MA5-SMAF/ATS-MA5-SMAF-D140-e/Doc/ATS-MA5-SMAF_UM_140_HV_e.txt` (Japanese: `...-D140-j/Doc/ATS-MA5-SMAF_UM_140_HV.txt`) |
| MA-5 GL | MA-5 Contents Authoring Guideline | `.../ATS-MA5-SMAF-D140-e/Doc/ATS-MA5-SMAF_GL_140_HV_e.txt` |
| MA-3 GL | MA-3 Contents Authoring Guideline 1.6.0 | `.../ATS-MA5-SMAF-D140-e/Doc/ATS-MA3-SMAF_GL_160_e.txt` |
| MA-2 UM / GL | ATS-MA2-SMAF Users Manual 1.3.2, Ringing Melody Authoring Guidelines | `.../ATS-MA2-SMAF-132-e/Doc/atsma2_um132_e.txt`, `atsma2_Gl100_e.txt` |
| MA-7 GL | MA-7 Authoring Tool Contents Authoring Guideline (SMAF) 1.6.0 | `.../ATS-MA7-SMAF-D160-e/Doc/ATS-MA7_SMAF_GL_160_e.txt` |
| SSC-MA1 | SMF to SMAF Converter for MA-1, user manual and guideline | `edifon-ref/text/SMF to SMAF Converter (SSC-MA1)/SSC-MA1-e/` |
| YMF825 | YMF825 (SD-1) interface specification as published with Yamaha's YMF825Board (archive) | `github.com/danielrfry/ymf825board`, `manual/fbd_spec1.md`..`fbd_spec3.md`, `ws.png`, `algo.png`. Local copy: `scratch/spec-voices/ext/ymf825/` |
| go-smaf | third-party SMAF and voice library parser (Go) | `github.com/but80/go-smaf`, `voice/*.go`, `subtypes/exclusive.go` |
| libsmaf | third-party, Ghidra decompiles of MA-7 middleware and notes | `github.com/denjhang/libsmaf` |
| owner's code | mmf_web_player setup voice analysis | `D:/GitHub/mmf_web_player/src/smaf/setup-voices.js` |
| corpus | 988 MMF of the demo corpus plus 272 MMF/M3H shipped with the tools (1260 files with an `MMMD` header) | `D:/GitHub/mmf_web_player/Yamaha SMAF demo ringtones/`, `D:/GitHub/edifon-ref/yamaha/` |

Throwaway scripts used for every count below are in `D:/GitHub/edifon-ref/scratch/spec-voices/py/`
(`scan_mtsu.py` extracts all setup messages to `mtsu.json`; `an1.py`..`an6.py`, `al.py` analyse them;
`harness.py`, `exp1.py`, `exp2.py` run the emulator experiments).

## 2. Synthesis model of each chip

| | MA-1 | MA-2 | MA-3 | MA-5 | MA-7 |
| --- | --- | --- | --- | --- | --- |
| Part number | YMU757 (read: SSC-MA1 UM) | YMU759 (assumed, not named in any document here) | YMU762 (read: middleware folder name) | YMU765 (assumed: third-party fmfm.core) | not named in any source here |
| Channels / parts | 4 SMAF channels, each monophonic (read: SSC-MA1 UM 6.1, GL 4.1) | 16 MIDI channels mapped onto "MA2 channels" reserved by CC 55 (read: MA-2 GL 3.1) | 16 | 16 | 16 MIDI channels (read: MA-7 GL 5.2) |
| FM | 2 operators per voice (read: middleware `Get_Param_MA1` reads two operators) | 2-op and 4-op voices, up to 16 notes when all are 2-op, fewer with 4-op (read: MA-2 GL 2.2) | FM32 mode: 32 notes, 2-op only; FM16 mode: 16 notes, 4-op (and 2-op) (read: MA-3 GL 2.3) | FM16: 16 notes 4-op/2-op; FM32: 32 notes 2-op; ALL64: 32 FM 2-op (read: MA-5 GL 3.3) | 32 FM (read: MA-7 GL 3.2.1) |
| FM algorithms | 1 fixed (2-op serial) (read: middleware writes ALG 0) | 6 (read: MA-2 UM 3.3.1.4; measured: 31616 VMA voices use only ALG 0,1,4,5,6,7) | 8 (read: YMF825, MA-5 UM 4.19.1) | 8 | 8 (assumed: same common byte) |
| Operator waveforms | 2 (1-bit WAV) (read: middleware) | 8 (WS 0..7) (read: MA-2 UM 3.3.1.1) | 29 fixed + 3 user (WS 15, 23, 31) (read: MA-5 UM 4.19.1 item 32, YMF825) | same as MA-3 | not established |
| Wavetable (WT, "PCM voice") | none | none | 8 notes (read: MA-3 GL 2.3; `MA_MAX_WT_SLOT 8` in `madefs.h`) | 16 notes (FM16/FM32), 32 in ALL64 (read: MA-5 GL 3.3) | 32 PCM, multi-bank (up to 5 key zones), pitch EG (read: MA-7 GL 3.1.4, 3.2.1) |
| WT wave formats | | | 4-bit ADPCM; 8-bit PCM offset binary or two's complement (read: `masnddrv.c` wave_mode table) | same (UM 4.19.2: 16-bit files are converted to 4-bit ADPCM) | not established |
| Stream PCM | none | ADPCM stream voices (read: middleware `Stream2`, SVL-MA2) | 2 streams, ADPCM 4000..24000 Hz, 8-bit PCM 4000..12000 Hz (read: `mammfcnv.c` `Stream3`, `MA_MAX_STREAM_AUDIO 2`) | 2 streams, stereo stream PCM added (read: MA-5 GL 2.3, 3.3) | 2 audio (read: MA-7 GL 3.2.1) |
| Filter / AL | none | none | none | AL (analog-lite: resonant filter with its own EG and LFO, fixed operator frequency) on one channel only, monophonic (read: MA-5 UM 4.19.4, GL 3.3.2) | filter on all voices and channels, frequency fix on all FM voices (read: MA-7 GL 3.2.2, 3.2.3) |
| HV (synthesized voice) | | | | 1 (read: MA-5 GL 3.3) | 1 |
| Effects | | | | | reverb, chorus/variation, 3D (read: MA-7 GL 3.1) |
| ROM | | | 16 KB: 128 melody voices (16 bytes each, 2-op) at 0x0800, drum voices for notes 24..84 at 0x1000, 7 WT waves (read: `madefs.h`, `maresmgr.c`) | ROM voice maps in MA-5 UM 5.1 (section 4.5 here) | not established |
| RAM for voices and waves | | | 8 KB (read: `madefs.h` `MA_RAM_SIZE`) | not established | not shared with audio data (read: MA-7 GL 3.3.2) |

The AL channel takes one note from each of FM and WT: FM16 15 FM + 15 WT + 1 AL, FM32 31 + 15 + 1; ALL64 has
no AL and no stream PCM (read: MA-5 GL 3.3.2, 2.6).

### 2.1 FM operator model (MA-2, MA-3, MA-5) and the YMF825

The MA-3/MA-5 FM voice is the same register image as the YMF825 tone parameter (30 bytes: 2 common bytes and
7 bytes per operator, `fbd_spec1.md` "Tone Parameter Memory Map"), with these differences:

| Field | YMF825 | MA-3 / MA-5 |
| --- | --- | --- |
| BO byte (YMF825 T_ADR 0; MA voice data offset 1) bits 7-3 | "0" | PANPOT 0..31 (read: middleware, go-smaf; measured: section 3.2.3) |
| LFO/ALG byte (T_ADR 1; MA offset 2) bit 5 | "0" | PE, voice pan enable (measured) |
| LFO/ALG byte bit 4 | "0" | changes the pan law (measured, section 3.2.3) |
| (no YMF825 equivalent) | | MA voice data offset 0: DrumKey |
| operator byte 0 bit 1 | "0" | SUS (read: MA-5 UM 4.19.1 item 28, go-smaf) |
| WS 15, 23, 31 | empty slots in the waveform table | user waveforms loaded by message 0x0C (read: MA-5 UM item 32, middleware `BaseWave`) |
| FB on operators 2 and 4 | bits are "0" | present in the byte, ignored by the emulator (measured: BellTone.mmf, ALG 3, op 2 FB 0 to 7 changed nothing) |

Algorithms (read: YMF825 `algo.png`, which matches the go-smaf names). "FB" marks an operator with self feedback;
"→" is modulation, "+" is mixing of outputs.

| ALG | Operators | Connection |
| --- | --- | --- |
| 0 | 2 | 1(FB) → 2 |
| 1 | 2 | 1(FB) + 2 |
| 2 | 4 | 1(FB) + 2 + 3(FB) + 4 |
| 3 | 4 | (1(FB) + (2 → 3)) → 4 |
| 4 | 4 | 1(FB) → 2 → 3 → 4 |
| 5 | 4 | (1(FB) → 2) + (3(FB) → 4) |
| 6 | 4 | 1(FB) + (2 → 3 → 4) |
| 7 | 4 | 1(FB) + (2 → 3) + 4 |

Operator waveforms WS 0..31 (read: YMF825 `ws.png`; MA-5 UM 4.19.1.1 shows the same table). The names are
descriptions of the drawings:

| WS | Shape | WS | Shape | WS | Shape | WS | Shape |
| --- | --- | --- | --- | --- | --- | --- | --- |
| 0 | sine | 8 | sine with flattened peaks | 16 | triangle | 24 | sawtooth |
| 1 | half sine (positive half, silent second half) | 9 | half of 8 | 17 | half triangle | 25 | half sawtooth |
| 2 | rectified sine (two positive humps) | 10 | rectified 8 | 18 | rectified triangle | 26 | rectified sawtooth |
| 3 | quarter sine pulses | 11 | quarter pulses of 8 | 19 | quarter triangle pulses (ramps) | 27 | quarter sawtooth pulses |
| 4 | double-speed sine in the first half | 12 | double-speed 8 in first half | 20 | double-speed triangle in first half | 28 | double-speed sawtooth in first half |
| 5 | rectified double-speed sine in first half | 13 | rectified 12 | 21 | rectified 20 | 29 | rectified 28 |
| 6 | square | 14 | positive half square | 22 | two positive square pulses (quarter width) | 30 | one positive square pulse (first quarter) |
| 7 | "derived square" (exponential ramps) | 15 | user wave 15 | 23 | user wave 23 | 31 | user wave 31 |

MA-2 has only WS 0..7 and the MA-3 middleware copies the 3-bit MA-2 value unchanged into the 5-bit field
(read: `Get_Param_MA2`), so MA-2 waves 0..7 are the first eight shapes above (assumed: the MA-2 UM shows its own
pictures, not compared).

## 3. How a file defines voices

### 3.1 HandyPhone (MA-1, MA-2): exclusive messages in the setup data

A HandyPhone score track (MTR format type 0) keeps its voices in `Mtsu` as a series of exclusive events, each
`FF F0 <len> <len bytes, the last one F7>` with a one-byte length (read: middleware `Mtsu_Check2`, `Set_Voice2`;
measured: all 756 format-0 tracks of the corpus split into such events with no remainder). The data starts with
the maker ID `43` and a device byte: `02` = MA-1, `03` = MA-2. The middleware reads at most 16 voices over all
MTR chunks, in file order, and gives them RAM slots 0..15 (read: `Set_Voice2`).

**MA-2 voice** (`43 03`, event length byte `12` for a 2-op voice, `1C` for a 4-op voice; measured: 1391
messages, lengths 21 and 31 bytes including `FF F0` and the length):

| Offset after `43 03` | Size | Field | Meaning |
| --- | --- | --- | --- |
| 0 | 1 | voice number | 0..15; the high nibble must be 0, otherwise the message is not a voice (read: `Get_Param_MA2`; measured: values 0..15 only; `43 03 90 ..` messages are pitch writes, see the sequence spec) |
| 1 | 1 | bank | matched with the channel's bank select MSB (read: `Bank_Program2`) |
| 2 | 1 | program | matched with the program change, low 7 bits |
| 3 | 1 | LFO (7-6), FB (5-3), ALG (2-0) | |
| 4 | 1 | BO (1-0) | basic octave as in the MA-3 table (measured: value 1 in 1387 messages, 2 in 4) |
| 5 + 5n | 5 | operator n (n = 0..1 for ALG 0..1, 0..3 otherwise) | table below |

| Operator byte | Bits | Field |
| --- | --- | --- |
| 0 | 7-4 MULTI, 3 VIB, 2 EGT, 1 SUS, 0 KSR | |
| 1 | 7-4 RR, 3-0 DR | |
| 2 | 7-4 AR, 3-0 SL | |
| 3 | 7-2 TL, 1-0 KSL | |
| 4 | 7-6 DVB, 5-4 DAM, 3 AM, 2-0 WS | |

(read: `Get_Param_MA2`; go-smaf `vmafm.go` agrees.) Meaning (read: MA-2 UM 3.3.1): EGT set = sustained tone,
clear = decaying tone; SUS set = release rate 4 when the note ends; VIB and AM switch vibrato and amplitude
modulation on for the operator; LFO 0..3 = 1.9, 4.2, 6.1, 7.2 Hz (MA-2 UM 3.3.1.2, different from MA-3's
1.8/4.0/5.9/7.0). AR 0 on a carrier is not allowed by the editor.

How the MA-3/MA-5 middleware converts an MA-2 voice (read: `Get_Param_MA2`): SR = RR when EGT = 0, SR = 0 when
EGT = 1; RR = 4 when SUS = 1; FB only on operator 1; DT = 0; XOF = 0; panpot byte `0x80 | BO` (pan 16, centre);
PE = 0; EAM = AM, EVB = VIB.

**MA-1 voice** (`43 02`, event length `13`, 22 bytes in all; measured: 110 messages):

| Offset after `43 02` | Size | Field |
| --- | --- | --- |
| 0 | 1 | voice number 0..7 (bits 7-3 must be 0; read: `Get_Param_MA1`) |
| 1 | 1 | bank |
| 2 | 1 | program |
| 3 | 1 | BO in bits 1-0 (measured: `F1` in 95 of 110, also `F0 F2 70 72`; bits 7-2 unknown) |
| 4 | 4 | operator 1, bit-packed, table below |
| 8 | 4 | operator 2 |
| 12 | 4 | unknown, not read by the middleware (measured: `00 00 22 44` in 55, `00 11 22 44` in 21) |

| Operator bits (32, MSB first) | Field |
| --- | --- |
| 31-29 | ML (multiplier, 3 bits) |
| 28 | VIB |
| 27 | EGT |
| 26 | SUS |
| 25-22 | RR |
| 21-18 | DR |
| 17-14 | AR |
| 13-10 | SL |
| 9-4 | TL |
| 3 | WAV (2 waveforms) |
| 2-0 | FL (feedback, operator 1 only) |

The MA-1 rates are on a different scale: the middleware maps AR through `TableA = {0,1,1,1,1,1,2,3,4,5,6,7,8,9,10,15}`
and DR, RR through `TableD = {0,1,1,2,3,4,5,6,7,8,9,10,11,12,13,14}`; for EGT = 0, SR = TableD[RR] and RR = 8 (SUS
clear) or TableD[RR]; for EGT = 1, SR = 0 and RR = TableD[RR] (SUS clear) or 5. ALG is 0, LFO 2 (read:
`Get_Param_MA1`).

Other `43 02` setup messages: `43 02 80 xx` (8 bytes, 23 files, xx from 0E to 3D) are not voices and are skipped by
the middleware (length below 0x12); their meaning is not established.

**Selection.** A channel plays the voice whose bank and program equal its bank select and program change; without a
match the MA-3 middleware sends program 0 of its internal bank 0, which is ROM program 0 (read: `Bank_Program2`,
`GetVoiceInfo`). MA-2 normal banks are MSB 122
(`7A`) LSB 0..9, drum kit MSB 123 (`7B`) LSB 0, program 0..9 = kit; defaults are 7A/0 for channels 1..9 and 11..16
and 7B/0 for channel 10; a program change while the channel sounds is ignored, and 2-op and 4-op voices cannot
replace one another during a song (read: MA-2 GL 3.2..3.4). A HandyPhone file carries every voice it plays in its
setup (SSC-MA1 writes "tone parameters ... with Exclusive Message", read: SSC-MA1 UM); whether the MA-1 and MA-2 chips
themselves have ROM voices is not documented in the reference set.

### 3.2 Mobile Standard (MA-3, MA-5): exclusive messages in Mtsu

A Mobile Standard track (MTR format type 1 or 2) keeps a series of system exclusive messages in `Mtsu`:
`F0 <length> <data> F7`, where the length is a big-endian variable-length number (7 bits per byte, bit 7 set on all
but the last byte, at most 4 bytes) counting the data and the closing `F7` (read: `Exclusive_Check`; measured:
the Mtsu chunks of all 876 format 1/2/3 tracks that have one split into such messages; in two of them the chunk
ends with bytes that do not start a message).

Yamaha's native messages have the form

| Offset | Size | Field |
| --- | --- | --- |
| 0 | 1 | `43` maker ID (Yamaha) |
| 1 | 1 | `79` SMAF |
| 2 | 1 | device: `06` MA-3, `07` MA-5, `08` MA-7 |
| 3 | 1 | `7F` |
| 4 | 1 | message number |
| 5 | n | message data |

The MA-3 middleware accepts only `43 79 06 7F` in the setup (read: `Exclusive_Check`). The MA-5 emulator plays MA-3
files (measured: all experiments in 3.2.8 on MA-3 files). Messages of MA-3 (`06`) carry their voice and wave data
**7-bit packed**; MA-5 (`07`) and MA-7 (`08`) carry it **raw** (measured: 2264 MA-5 voice messages and 451 MA-5 wave
messages contain bytes 80..FF; none of the 10,800 MA-3 messages does; the MA-3 middleware unpacks with `Decode_7bitData`).

7-bit packing (read: `Decode_7bitData`): every group of up to 7 data bytes is preceded by one byte holding their
bit 7s, the first byte's bit 7 in bit 6 of the prefix, the second's in bit 5, and so on; the prefix and all data
bytes are 0..7F. A group of k bytes takes k + 1 bytes, so n bytes take n + ceil(n/7). (go-smaf's description of the
MA-3 FM voice as "36 interleaved bytes" is the same packing applied to 31 bytes.)

#### 3.2.1 Message table and corpus coverage

Measured on the 1260 corpus files: 899 Mobile Standard / MA-7 tracks, 876 of them with Mtsu, 13,862 setup messages,
15 distinct kinds by (device, number), every one a `43 79` message. All are listed here; for those marked "meaning
not established" only the framing is known.

| No. | Devices seen | Data | Meaning | Count | Source |
| --- | --- | --- | --- | --- | --- |
| 00 | (sequence only) | vv | MA-3 master volume | 0 in setup | read: `NextEvent3_Play` |
| 01 | 06, 07 | voice header + voice data | voice definition, section 3.2.2 | 8,603 + 2,279 | read + measured |
| 03 | 06, 07 | wave ID, 1 byte, wave data | WT wave registration, section 3.2.6 | 896 + 451 | read + measured |
| 07 | 06, 07 | 00/01/02 | stream PCM reserve: number of streams reserved (0..2) | 569 + 154 | read: `Stream_Reserve` |
| 08 | (sequence) | flag, wave ID, wave ID | stream PCM pair (stereo pair of two waves) | | read: `NextEvent3_Play`; MA-3 GL 3.8.1 |
| 0B | (sequence) | wave ID, CL, data | stream PCM wave panpot | | read: MA-5 GL 4.8.1, middleware |
| 0C | 06 | WS (15, 23 or 31), 7-bit packed 2048 bytes | FM user waveform, section 3.2.7 | 19 | read: `BaseWave`; measured |
| 0D | 07 | channel 0..15 | AL channel designation | 47 | measured: present in all 46 MA-5 files that define AL voices and in one more (value 0) |
| 10 | (sequence) | vv | user event | | read: MA-5 GL |
| 7F | 06 | none | meaning not established; written after the voices by Yamaha's MA-3 tools | 713 | measured |
| 21, 22, 23, 26, 27, 28 | 08 | | MA-7 messages, section 3.3 | 92, 8, 10, 8, 8, 5 | measured |

Coverage: all 15 kinds have their framing explained; the data of 06/01, 07/01, 06/03, 07/03, 06/07, 07/07, 06/0C,
07/0D is explained (AL bytes partly), MA-7 21 and 23 in part; 06/7F and MA-7 22, 26, 27, 28 are unexplained in
content, and the second byte of 03 is unknown.

Unexplained: message 7F (no data), the second byte of message 03, and the MA-7 messages 22, 26, 27, 28.

#### 3.2.2 Voice definition (message 01)

| Offset in message data | Size | Field | Meaning |
| --- | --- | --- | --- |
| 0 | 1 | bank MSB | `7C` normal voice, `7D` drum voice (measured: no other value in 10,882 messages) |
| 1 | 1 | bank LSB | normal: 0..9; drum: 0 (read: `Set_Voice3` ignores other values on MA-3) |
| 2 | 1 | program | normal: program number; drum: drum kit number 0..9 |
| 3 | 1 | note | drum: the key the voice is played on (0..127); normal: 0 (measured: 18 normal voices carry a non-zero value, ignored) |
| 4 | 1 | type | MA-3: bit 0: 0 FM, 1 WT. MA-5: 0 FM, 1 PCM (WT), 2 AL with FM, 3 AL with PCM (measured: counts below) |
| 5 | n | voice data | MA-3: 7-bit packed; MA-5: raw. Decoded layout by type below |

The minimum message is 32 bytes on MA-3 (read: `Set_Voice3` skips shorter ones).

| Type | MA-3 count | MA-5 count | Decoded data size | Layout |
| --- | --- | --- | --- | --- |
| 0 FM | 6,460 | 650 | 17 (2-op) or 31 (4-op layout) | FM voice data, 3.2.3 |
| 1 WT/PCM | 2,143 | 1,519 | 16 | WT voice data, 3.2.4 |
| 2 AL + FM | | 66 | 27 + 17 or 27 + 31 | AL block, 3.2.5, then FM voice data |
| 3 AL + PCM | | 44 | 27 + 16 | AL block, then WT voice data |

On MA-3, 4,386 of the 6,460 FM voices use a 2-op algorithm but carry 31 bytes (all four operators); MA-5 stores 17
bytes for 2-op voices (measured). A reader takes the operator count from ALG and ignores trailing operators. On
MA-3 in FM32 mode the middleware skips FM voices whose ALG is above 2 (read: `Set_Voice3`, `(bBuf[2] & 7) > 2`;
note that ALG 2 is a 4-op algorithm and passes this test).

#### 3.2.3 FM voice data

| Offset | Bits | Field | Range | Meaning and how known |
| --- | --- | --- | --- | --- |
| 0 | 7-0 | DrumKey | 0..127 | key a drum voice sounds at (read: `Set_Voice3` passes `bBuf[0] & 7F` as the key for drum voices); ignored for normal voices (measured: BellTone.mmf) |
| 1 | 7-3 | PANPOT | 0..31 | voice pan, 0 left, 15 and 16 centre, 31 right; used only when PE = 1 (measured: pan 0 + PE = left channel only, pan 31 = right only, pan 15 and 16 = centre) |
| 1 | 2 | - | 0 | ignored (measured) |
| 1 | 1-0 | BO | 0..3 | basic octave: 0 = up one octave, 1 = normal, 2 = down one, 3 = down two (read: YMF825; measured: 1 to 2 changes the sound; all 2,790 corpus FM voices whose length fits their ALG use 1) |
| 2 | 7-6 | LFO | 0..3 | LFO rate for vibrato and AM: 1.8, 4.0, 5.9, 7.0 Hz (read: MA-5 UM, YMF825) |
| 2 | 5 | PE | 0/1 | 1: the voice's PANPOT is used and channel pan is ignored (read: MA-5 UM item 6; measured) |
| 2 | 4 | (pan law) | 0 | set: the voice plays 3 dB louder at centre, as loud as a hard-panned voice (measured: RMS 3090 to 4366 on BellTone.mmf; no corpus voice sets it). Name assumed after the stream PCM "pan off" bit |
| 2 | 3 | - | 0 | ignored (measured) |
| 2 | 2-0 | ALG | 0..7 | algorithm, 0 and 1 are 2-op (section 2.1) |
| 3 + 7k | | operator k (k = 0..1 or 0..3) | | 7 bytes each, table below |

| Operator byte | Bits | Field | Range | Meaning and how known |
| --- | --- | --- | --- | --- |
| 0 | 7-4 | SR | 0..15 | sustain rate, decay speed after SL is reached; 0 keeps the level (read: MA-5 UM 18) |
| 0 | 3 | XOF | 0/1 | ignore key-off (read: UM 27; measured: changes the sound) |
| 0 | 2 | - | 0 | ignored (measured); set in 233 corpus operators |
| 0 | 1 | SUS | 0/1 | with Hold 1 (damper) on, SR continues after key-off instead of RR (read: UM 28) |
| 0 | 0 | KSR | 0/1 | key scaling of rates: higher notes have faster EG (read: UM 29, YMF825) |
| 1 | 7-4 | RR | 0..15 | release rate (read: UM 19) |
| 1 | 3-0 | DR | 0..15 | decay rate from 0 dB to SL (read: UM 17) |
| 2 | 7-4 | AR | 0..15 | attack rate from -96 dB to 0 dB (read: UM 16) |
| 2 | 3-0 | SL | 0..15 | sustain level (read: UM 20) |
| 3 | 7-2 | TL | 0..63 | total level, attenuation of the operator; 63 silences it (measured: TL 63 on all operators mutes the voice, on MA-3 and MA-5 files). Step size not established (assumed 0.75 dB as in OPL chips) |
| 3 | 1-0 | KSL | 0..3 | level key scaling: 0 none, 1 3.0 dB/oct, 2 1.5 dB/oct, 3 6.0 dB/oct (read: UM 22, YMF825) |
| 4 | 7 | - | 0 | ignored (measured) |
| 4 | 6-5 | DAM | 0..3 | AM depth 1.3, 2.8, 5.8, 11.8 dB (read: UM 23) |
| 4 | 4 | EAM | 0/1 | AM on (read: UM 30) |
| 4 | 3 | - | 0 | ignored (measured) |
| 4 | 2-1 | DVB | 0..3 | vibrato depth 3.4, 6.7, 13.5, 26.8 cent (read: UM 24) |
| 4 | 0 | EVB | 0/1 | vibrato on; must be on for MIDI modulation to act (read: UM 31) |
| 5 | 7-4 | MULTI | 0..15 | frequency multiplier: 0 = 1/2, 1..9 = 1..9, 10 and 11 = 10, 12 and 13 = 12, 14 and 15 = 15 (read: UM 14, YMF825; measured: changes the sound) |
| 5 | 3 | - | 0 | ignored (measured) |
| 5 | 2-0 | DT | 0..7 | detune: 0 and 4 none, 1..3 up, 5..7 the other way in growing steps, scaled by MULTI (read: UM 15; the English UM says "upwards" for both groups; measured: DT 3 changes the sound) |
| 6 | 7-3 | WS | 0..31 | operator waveform (section 2.1) |
| 6 | 2-0 | FB | 0..7 | self-feedback 0, π/16, π/8, π/4, π/2, π, 2π, 4π; acts on operator 1, and operator 3 in ALG 2 and 5 (read: UM 25, YMF825; measured: op 2 FB ignored) |

Rates: larger = faster (read: MA-2 UM 3.3.1.1). The time scales of AR/DR/SR/RR are not given in any document
here (open question).

#### 3.2.4 WT (PCM) voice data, 16 bytes

Bytes 2..14 are the 13-byte register image that the middleware writes to chip RAM, with bytes 9..10 replaced by the
wave's address (read: `Set_Voice3`); the same 13-byte image is built for stream PCM notes in `masnddrv.c`, which
names its fields.

| Offset | Bits | Field | Range | Meaning and how known |
| --- | --- | --- | --- | --- |
| 0-1 | | Fs | 1..48000 | sampling frequency in Hz at which the wave plays on key 60 (read: MA-5 UM 4.19.2 item 19; `Set_Voice3` rejects values above 48000; measured: doubling it changes the sound). Big-endian 16 bit |
| 2 | 7-3 | PANPOT | 0..31 | voice pan, used when PE = 1 (measured) |
| 2 | 2-1 | - | 0 | ignored (measured); `masnddrv.c` sets bit 1 ("STM") for stream notes |
| 2 | 0 | PE | 0/1 | voice pan enable (measured: pan 0 + PE = left only; pan 0 without PE = unchanged). Note: here PE is bit 0 of this byte, in FM voices bit 5 of the next |
| 3 | 7-6 | LFO | 0..3 | as FM (read: UM) |
| 3 | 5-3 | - | 0 | ignored (measured) |
| 3 | 2 | (pan law) | 0 | set: 3 dB louder at centre (measured: RMS 848 to 1198); `masnddrv.c` calls the bit "panoff" |
| 3 | 1-0 | MODE | 0, 2, 3 | wave format: 0 = 4-bit ADPCM, 2 = 8-bit PCM offset binary, 3 = 8-bit PCM two's complement (read: `masnddrv.c` `wave_mode[] = {0,0,2,3}`; measured: 3 on an ADPCM wave changes the sound). Corpus: 0 in all but 9 voices |
| 4 | 7-4 SR, 3 XOF, 1 SUS | | | as FM; bit 2 ignored (measured); bit 0 no audible effect (measured; assumed KSR) |
| 5 | 7-4 RR, 3-0 DR | | | |
| 6 | 7-4 AR, 3-0 SL | | | |
| 7 | 7-2 TL, 1-0 - | | | TL as FM (measured: TL 63 mutes); bits 1-0 ignored (measured) |
| 8 | 6-5 DAM, 4 EAM, 2-1 DVB, 0 EVB | | | as FM; bit 7 ignored (measured) |
| 9-10 | | address | 0 | wave start address in chip RAM, filled in by the driver; write 0 (measured: 0 in all 3,706 corpus voices; other values ignored) |
| 11-12 | | LP | | loop point, sample index, big-endian |
| 13-14 | | EP | | end point, sample index. LP = EP means one-shot. For 4-bit ADPCM EP is the last sample (EP + 1 = samples in 1006 of 1610 corpus RAM voices, EP = samples in 457); the UM's rounding rules: ADPCM LP, EP at most samples - 1; 8-bit at most samples - 2 (read: UM 4.19.3) |
| 15 | 7 | RM | 0/1 | 1: ROM wave, 0: RAM wave defined by message 03 (read: `Set_Voice3`; measured: switching a RAM voice to ROM wave 0 changes the sound) |
| 15 | 6-0 | wave ID | ROM 0..6, RAM 0..127 | ROM: one of 7 built-in waves (read: `MA_MAX_ROM_WAVE 7`, MA-5 UM item 17); RAM: the wave ID of a message 03 (measured: ROM IDs 0..6 only in 1,949 ROM voices) |

#### 3.2.5 AL block (MA-5 types 2 and 3), 27 bytes

The editor shows these AL parameters (read: MA-5 UM 4.19.4 and the Japanese UM): Group (one AL setting for all
programs of the AL channel), Enable AL, Source (FM, PCM or Noise), Resonance, the filter EG Fc0 (cutoff at key-on),
FAR (attack rate), Fc1 (cutoff at end of attack), FDR, Fc2 (end of decay), FSR, Fc3 (cutoff at key-off), FRR,
Fc4 (release cutoff), Key Follow, LFO Enable, LFO Reset, LFO Mode (one of them "S&H"), LFO Freq, LFO Depth, and per
operator Freq.FIX Enable, Key and Fine. The UM gives no ranges.

The byte layout below is what the data shows (measured: value ranges over 6,451 AL entries of the VLA-MA5, VLP-MA5
libraries and 110 corpus messages; emulator tests on HVALTelephone2_SMAFHV.mmf). Only the structure and the "changes
the sound" findings are established; the field names are **assumed** from the UM order unless marked.

| Offset | Values seen | Field (assumed unless stated) | Measured on the emulator |
| --- | --- | --- | --- |
| 0 | 10, 12 (AL+FM), 18, 1A (AL+PCM) | bits 4-3: a 2-bit field, 2 in all 5,684 AL+FM and 3 in all 767 AL+PCM library entries: probably Source (FM / PCM; where Noise is coded is not known). Bit 1: set in 14 AL+FM and 331 AL+PCM entries, meaning unknown. Bits 7-5, 2, 0 always 0 | any value of bits 4-3 other than 2 changes the sound strongly (same result for 0, 1, 3); bits 0, 1, 2, 5 no change |
| 1 | 0..31 | Resonance | 0 and 31 both change the sound |
| 2, 4, 6, 8, 10 | 0..63 each | Fc0, Fc1, Fc2, Fc3, Fc4 (cutoff levels) | all five 0 = silent voice; 63 = small change; Fc0 and Fc1 alone change the sound, Fc2..Fc4 no change in a 6 s render |
| 3, 5, 7, 9, 11 | 0..127 each | rates after each level: FAR, FDR, FSR, FRR and a fifth rate not shown by the editor; the default of an unused segment is 34 | bytes 3 and 5 change the sound, 7, 9, 11 not in a 6 s render |
| 12..15 | 0..31 each | four LFO / key follow values | byte 13 changes the sound strongly, 12 and 15 slightly, 14 not |
| 16 | 0..7F | 7 flags (bits 6..0 all used in the libraries); probably Key Follow, LFO Enable/Reset and Freq.FIX Enable ×4 | each bit changes the sound slightly |
| 17..24 | pairs, default `1D 4A` | four 14-bit values (high 7 bits, low 7 bits), one per operator: probably the fixed frequency | changing them, with any one of the bits of byte 16 or bytes 25/26 set, changed nothing on a 2-op voice |
| 25 | 00 or 40 | bit 6: probably Enable AL or Group | small change |
| 26 | 00 or 01 | bit 0: probably Group or Enable AL | small change |

In 23 of the 44 AL+PCM corpus voices the WT part has Fs below 4000 Hz, which no plain PCM voice has; the PCM part
of an AL voice may be used differently (e.g. by the Noise source). Open question.

#### 3.2.6 WT wave registration (message 03)

| Offset in message data | Size | Field |
| --- | --- | --- |
| 0 | 1 | wave ID (the ID a WT voice names in byte 15) |
| 1 | 1 | unknown: 00 or 03 (measured: 00 in 1,200, 03 in 147); not read by the MA-3 middleware; not the wave format (ADPCM waves carry both values) |
| 2 | n | wave samples: MA-3 7-bit packed, MA-5 raw. The format is the voice's MODE field |

The middleware copies the unpacked wave into chip RAM at an even address when a voice refers to its ID and has no
other way to know the size than the message length (read: `Setup_WtData`). The MA-3 chip has 8 KB of RAM for all
user voices, waves and user waveforms (read: `madefs.h`); the MA-5 UM's "Report bar / RAM size" (3.6.1) limits
the total for MA-5 (not quantified here).

#### 3.2.7 FM user waveform (message 0C)

| Offset | Size | Field |
| --- | --- | --- |
| 0 | 1 | WS number: 15, 23 or 31 (read: `BaseWave`) |
| 1 | 2341 | 7-bit packed 2048 bytes: 1024 samples of 16-bit audio (read: UM item 32 "reads 1024 samples from a 16 bit monaural file"; measured: data length 2342 in all 19 messages). Byte order not established |

The middleware stores the waveform in a 2048-byte RAM block and every FM voice using that WS number plays it (read:
`BaseWave`, `MaSndDrv_SetFmExtWave`; UM: clearing it removes it from all voices).

#### 3.2.8 Emulator experiments (measured)

Each line: file, voice, change, result (RMS left/right of a 6 s render, and RMS of the difference to the original;
"no change" = difference 0). Files written with the CRC fixed, rendered with `render-ma5.exe --seconds 6`.

| File (corpus) | Change | Result |
| --- | --- | --- |
| Dave Bristow/BellTone.mmf (MA-3), FM voice 7C/01/02 | TL 63 on all operators | voice silent (3090 to 14) |
| same | common byte 1 bit 2; byte 2 bit 3; operator byte 0 bit 2, byte 4 bits 7 and 3, byte 5 bit 3; op 2 FB; DrumKey | no change each |
| same | byte 2 bit 4 | 3090 to 4366 on both channels |
| same | PANPOT 0 + PE; PANPOT 31 + PE; PANPOT 0 without PE; PANPOT 15 or 16 + PE | left only 4366/0; right only 0/4366; no change; no change |
| same | BO 1 to 2; ALG xor 1; op 1 FB; op 2 WS, MULTI, DT, XOF; op 3 TL 63 | sound changes each |
| Software/ATS-MA3/Wavetable_sample.mmf (MA-3), WT voice 7C/01/00 | TL 63 | silent (848 to 4) |
| same | byte 2 bit 0 + PANPOT 0; PANPOT 31 + bit 0; PANPOT 0 without bit 0 | left only; right only; no change |
| same | byte 2 bits 1, 2; byte 3 bits 5-3; bytes 9-10; byte 4 bits 2, 0; byte 7 bits 1-0; byte 8 bit 7 | no change each |
| same | byte 3 bit 2 | 848 to 1198 |
| same | MODE 3; Fs doubled; ROM wave 0; LP 0 | sound changes each |
| SMAF Entertainment/HVALTelephone2_SMAFHV.mmf (MA-5), AL+FM voice 7C/01/09 | TL 63 on the FM part (offset 27 on) | voice silent |
| same | AL block bytes: see 3.2.5 | see 3.2.5 |

### 3.3 MA-7: messages of device 08

MA-7 files (MTR format type 3, 32 channel status bytes) use the same framing with device `08` and raw data
(measured: 8 corpus files). Message 21 defines a voice:

| Offset | Size | Field | Meaning |
| --- | --- | --- | --- |
| 0 | 1 | bank MSB | 7C normal, 7D drum (measured) |
| 1 | 1 | bank LSB | |
| 2 | 1 | program | |
| 3 | 1 | note / zone low | drum: key; normal: 0; multi-bank zone: bit 7 set + lowest key of the zone (measured: `80 34`, `B5 39`, `BA 4D`, `CE 5D`, `DE 7F` for one program = zones 0-52, 53-57, 58-77, 78-93, 94-127; read: MA-7 GL 3.1.4.1 "up to five blocks") |
| 4 | 1 | zone high | highest key of the zone; 0 or 7F otherwise |
| 5 | 1 | type | 00, 01, 02, 03, 07 seen (measured, 92 messages in 8 files) |
| 6 | n | voice data | sizes and layout below |

| Type | Count | Data size | What the data looks like (measured; layout beyond this not established) |
| --- | --- | --- | --- |
| 00 | 10 | 23 (2-op), 43 (4-op) | FM: 3 common bytes as MA-5 (DrumKey, PANPOT/BO, LFO/PE/ALG), then 10 bytes per operator (period marked by `0E CA` or `41 00` at operator offset 8-9) |
| 02 | 23 | 39 (2-op), 59 (4-op) | the same FM data followed by a 16-byte block ending in five `1F F8` pairs when unused (assumed: the filter, which MA-7 has on every voice). 15 of the 23 FM parts occur byte for byte inside ATS-MA7's `.m7p` files |
| 01 | 4 | 17 | PCM: Fs (2 bytes), pan, LFO/mode, SR, RR/DR, AR/SL, TL, AM/VB as in the MA-5 WT voice, then 8 bytes; assumed a 3-byte address, LP (2), EP (2), wave ID (bit 7 = ROM) |
| 03 | 53 | 33 | the same 17 bytes plus the 16-byte block |
| 07 | 2 | 42 | the 17 bytes plus a 25-byte block (assumed: filter plus pitch EG, MA-7 GL 3.1.4.2) |

The type values fit "bit 0 = PCM, bit 1 = filter block present, bit 2 = pitch EG block present" (assumed; no type 04,
05 or 06 in the corpus).

Other MA-7 messages: 23 (wave data, 10 messages, raw, first byte the wave ID, second 00), 22 (1 byte: 00, 08, 18),
26, 27, 28 (32 bytes each; 27 can hold several 32-byte records), 0B audio panpot, 10 user event, 29 3D movement,
2A SFX setting change (read: MA-7 GL 7.6, 8.9 for the last four). Meanings of 22, 26, 27, 28 are not established
(assumed: effect and 3D setup, the MA-7 features that have no other message).

### 3.4 How bank select and program change pick a voice (MA-3, MA-5, MA-7)

The MA-3 middleware (read: `Bank_Program3`, `GetVoiceInfo`, `Set_Voice3`):

| Bank select MSB / LSB, program | Channel becomes | Voice used |
| --- | --- | --- |
| 7C / 0..9, p | normal | RAM voice registered by message 01 with 7C / LSB / p; internal bank LSB + 1. If none, the ROM voice p |
| 7C / 10..127, p | normal | ROM voice p (internal bank 0) |
| 7D / 0, p with p 0..9 | drum | RAM drum voices registered with 7D / 0 / p, looked up by note; internal bank p + 129 |
| 7D / other | drum | ROM drum voice of the note (internal bank 128); notes outside 24..84 have none |
| none (channel 10) | drum | ROM drums |
| none (other channels) | normal | ROM voice p |

On a drum channel keys 0..12 and 92..127 play stream PCM waves instead of drum voices (read: `Note_ON3`
`(key <= 0x0C) || (key >= 0x5C)`; MA-5 UM 4.5.1 "Note Number 0 to 12, 92 to 110").

The MA-5 GL (4.4.1, table 5) says the same in tool terms: MSB 124 (122 is replaced by 124), LSB 0 = preset (ROM)
voices, LSB 1..9 = user voices, any other LSB is replaced by 1; MSB 125 (123 replaced by 125) = drum / stream PCM,
LSB 0; channels without a bank select become 125/0 program 2 (channel 10) or 124/1. The UM voice map (5.1.1) labels
LSB 0 "Default" and LSB 1..9 "User Assignable". **Disagreement:** the middleware treats LSB 0 as a RAM bank (internal
bank 1) and only LSB 10 and above as ROM; the GL treats LSB 0 as the preset. The MA-7 GL table 4 agrees with the
middleware (LSB 0..9 RAM, 10 ROM). Not yet measured on the emulator.

For drum kits the MA-5 UM drum map (5.1.5) heads its columns "125/2", "125/0", "125/1 ... User Assignable", "125/9
Default"; the exact program-to-kit assignment is not clear from the extracted text (open question).

Program change only takes effect at the next program change after a bank select (read: MA-5 GL 4.4.1). A drum bank
channel does not accept key control (same).

### 3.5 ROM voice sets

**MA-3** (read: `maresmgr.c`, `madefs.h`): 128 melody voices of 16 bytes (a 2-op FM image) at ROM 0x0800 + 16 ×
program; drum voices for notes 24..84 at 0x1000 + 16 × (note - 24). Drum notes 31, 33, 35, 36, 38, 40..52, 55, 57,
59 are WT voices (bitmap `ma_rom_drum_type`), the others FM; this matches exactly the "P" drums of the MA-5 UM map
below. Seven ROM waves at 0x1400, 0x15D6, 0x1BA4, 0x2288, 0x24F4, 0x2B72, 0x34D2. The ROM voice parameters themselves
are not in any source here (they are inside the emulator DLLs). The MA-3 GL (2.3) says the default voices are 4-op in
FM16 mode and 2-op in FM32 mode; the middleware has a 4-op GM set (`FM_4op_Voice` in `mamidcnv.c`) that it loads into
RAM for SMF playback (read: libsmaf notes on `mamidcnv.c`, not checked here).

**MA-5** (read: MA-5 UM 5.1): the preset normal bank (124/0) has the 128 General MIDI programs. In FM16 mode all are
4-op FM except program 2 (E.GrandP), which is PCM; in FM32 mode programs 0..63 are 2-op FM except program 2 (PCM);
the FM32 map for 64..127 was not extracted. Names (the same in ATS-MA7's `default.m7p`):

| Prog | +0 | +1 | +2 | +3 | +4 | +5 | +6 | +7 |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| 0 | GrandPno | BritePno | E.GrandP | HnkyTonk | E.Piano1 | E.Piano2 | Harpsi. | Clavi. |
| 8 | Celesta | Glocken | MusicBox | Vibes | Marimba | Xylophon | TubulBel | Dulcimer |
| 16 | DrawOrgn | PercOrgn | RockOrgn | ChrchOrg | ReedOrgn | Acordion | Harmnica | TangoAcd |
| 24 | NylonGtr | SteelGtr | Jazz Gtr | CleanGtr | Mute.Gtr | Ovrdrive | Dist.Gtr | GtrHarmo |
| 32 | Aco.Bass | FngrBass | PickBass | Fretless | SlapBas1 | SlapBas2 | SynBass1 | SynBass2 |
| 40 | Violin | Viola | Cello | ContraBs | Trem.Str | Pizz.Str | Harp | Timpani |
| 48 | Strings1 | Strings2 | Syn.Str1 | Syn.Str2 | ChoirAah | VoiceOoh | SynVoice | Orch.Hit |
| 56 | Trumpet | Trombone | Tuba | Mute.Trp | Fr.Horn | BrasSect | SynBras1 | SynBras2 |
| 64 | SprnoSax | Alto Sax | TenorSax | Bari.Sax | Oboe | Eng.Horn | Bassoon | Clarinet |
| 72 | Piccolo | Flute | Recorder | PanFlute | Bottle | Shakhchi | Whistle | Ocarina |
| 80 | SquareLd | Saw.Lead | CaliopLd | ChiffLd | CharanLd | Voice Ld | Fifth Ld | Bass &Ld |
| 88 | NewAgePd | Warm Pad | PolySyPd | ChoirPad | BowedPad | MetalPad | Halo Pad | SweepPad |
| 96 | Rain | SoundTrk | Crystal | Atmosphr | Bright | Goblins | Echoes | Sci-Fi |
| 104 | Sitar | Banjo | Shamisen | Koto | Kalimba | Bagpipe | Fiddle | Shanai |
| 112 | TnklBell | Agogo | SteelDrm | WoodBlok | TaikoDrm | MelodTom | Syn.Drum | RevCymbl |
| 120 | FretNoiz | BrthNoiz | Seashore | Tweet | Telphone | Helicptr | Applause | Gunshot |

MA-5 preset drum kit, notes 24..84 (read: UM 5.1.5, 5.1.6; F4/F2 = 4-op/2-op FM, P = PCM; "@" = reacts to key-off).
Exclusive groups: 42/44/46, 71/72, 73/74, 78/79, 80/81 (UM: "Exclusion allotment").

| Note | Name | FM16 kit | FM32 kit | Note | Name | FM16 kit | FM32 kit |
| --- | --- | --- | --- | --- | --- | --- | --- |
| 24 | Seq Click H | F4 | F2 | 55 | Splash Cymbal | P | P |
| 25 | Brush Tap | F4 | F2 | 56 | Cowbell | F4 | F2 |
| 26 | @ Brush Swirl | F4 | F2 | 57 | Crash Cymbal 2 | P | P |
| 27 | Brush Slap | F4 | F2 | 58 | Vibraslap | F4 | F2 |
| 28 | @ Brush Tap Swirl | F4 | F2 | 59 | Ride Cymbal 2 | P | P |
| 29 | @ Snare Roll | F4 | F2 | 60 | Bongo H | F4 | F2 |
| 30 | Castanet | F4 | F2 | 61 | Bongo L | F4 | F2 |
| 31 | Snare L | P | P | 62 | Conga H Mute | F4 | F2 |
| 32 | Sticks | F4 | F2 | 63 | Conga H Open | F4 | F2 |
| 33 | Bass Drum L | P | P | 64 | Conga L | F4 | F2 |
| 34 | Open Rim Shot | F4 | F2 | 65 | Timbale H | F4 | F2 |
| 35 | Bass Drum M | P | P | 66 | Timbale L | F4 | F2 |
| 36 | Bass Drum H | P | P | 67 | Agogo H | F4 | F2 |
| 37 | Closed Rim | F4 | F2 | 68 | Agogo L | F4 | F2 |
| 38 | Snare M | P | P | 69 | Cabasa | F4 | F2 |
| 39 | Hand Clap | F4 | F2 | 70 | Maracas | F4 | F2 |
| 40 | Snare H | P | P | 71 | @ Samba Whistle | F4 | F2 |
| 41 | Floor Tom L | P | P | 72 | @ Samba Whistle | F4 | F2 |
| 42 | Hi-Hat Closed | P | P | 73 | Guiro Short | F4 | F2 |
| 43 | Floor Tom H | P | P | 74 | Guiro Long | F4 | F2 |
| 44 | Hi-Hat Pedal | P | P | 75 | Claves | F4 | F2 |
| 45 | Low Tom | P | P | 76 | Wood Block H | F4 | F2 |
| 46 | Hi-Hat Open | P | P | 77 | Wood Block L | F4 | F2 |
| 47 | Mid Tom L | P | P | 78 | Cuica Mute | F4 | F2 |
| 48 | Mid Tom H | P | P | 79 | Cuica Open | F4 | F2 |
| 49 | Crash Cymbal 1 | P | P | 80 | Triangle Mute | F4 | F2 |
| 50 | High Tom | P | P | 81 | Triangle Open | F4 | F2 |
| 51 | Ride Cymbal 1 | P | P | 82 | Shaker | F4 | F2 |
| 52 | Chinese Cymbal | P | P | 83 | Jingle Bells | F4 | F2 |
| 53 | Ride Cymbal | F4 | F2 | 84 | Bell Tree | F4 | F2 |
| 54 | Tambourine | F4 | F2 | | | | |

MA-1, MA-2: no ROM voice set is documented; files carry their voices (section 3.1). MA-7: not established; ATS-MA7's `default.m7p` holds a
default set of 128 programs plus drums (voice-files.md).

## 4. Wave data inside the file

| Chip | Where | Header | Formats | Rates |
| --- | --- | --- | --- | --- |
| MA-2 | stream ADPCM waves in the audio track: `Awa` + wave number 1..62, sampling rate from the ATR header (read: `ATR_Check`, `Stream2` registers at most 32) | see container spec | MA-2 ADPCM | 4000, 8000 Hz in the SVL-MA2 library (measured: 215 waves) |
| MA-3, MA-5 WT | message 03 in `Mtsu` | wave ID, unknown byte | per voice MODE: 4-bit ADPCM, 8-bit offset, 8-bit two's complement | voice Fs up to 48000 Hz (read: `Set_Voice3`); key 60 plays at Fs (read: UM) |
| MA-3, MA-5 stream PCM | `Mtsp` / `Mwa` + wave ID (1..32) | byte 0: format in bits 6-4 (0 two's complement 8 bit, 1 offset binary 8 bit, 2 ADPCM), bits 3-0 base bits (0 = 4 bit, 1 = 8 bit); bytes 1-2 Fs (read: `Stream3`, `mammfcnv.h`) | ADPCM 4000..24000 Hz, 8-bit 4000..12000 Hz (read: `Stream3`); bit 7 set = stereo on MA-5 (measured: `A0`/`A8` headers; SPM5 library files mark stereo waves the same way) |
| MA-7 | message 23 in `Mtsu` | wave ID, 00 | not established | |

Loop and end points belong to the WT voice (bytes 11..14), not to the wave; stream PCM plays the whole wave (assumed).
The MA-3 middleware skips a stream wave of 20 ms or less (read: `Stream3`: the data must be longer than Fs/100 bytes
for ADPCM, two samples a byte, and Fs/50 bytes for 8-bit PCM; both are 20 ms).

## 5. Voice editor parameter tables

Ranges are the bit widths above; meanings from the MA-5 UM 4.19 unless marked.

**FM common** (MA-3, MA-5): Bank MSB, Bank LSB, Program (header, not part of the voice data); LFO 0..3 (1.8 / 4.0 / 5.9
/ 7.0 Hz); Panpot 0..31 (0 left, 15-16 centre, 31 right); PE on/off ("use the voice's pan, ignore channel pan");
DrumKey 0..127 (drum voices only); ALG 0..7; BO 0..3 (octave +1, 0, -1, -2); user waveforms WS 15/23/31 (shared by all
voices of the file). The MA-5 editor also has "Op OFF" buttons per operator, a listening aid (assumed: not stored).

**FM operator**: MULTI 0..15 (½, 1..9, 10, 10, 12, 12, 15, 15); DT 0..7 (0/4 none, 1..3 and 5..7 two directions,
growing); AR, DR, SR, RR 0..15 (larger = faster, SR 0 = hold, RR ignored when SUS is on and the damper is held); SL
0..15; TL 0..63 (attenuation, 63 = off); KSL 0..3 (0, 3.0, 1.5, 6.0 dB/oct); DAM 0..3 (1.3, 2.8, 5.8, 11.8 dB) with
EAM on/off; DVB 0..3 (3.4, 6.7, 13.5, 26.8 cent) with EVB on/off; FB 0..7 (0 .. 4π, operators 1 and 3 only); WS
0..31; XOF on/off (ignore key-off); SUS on/off (sustain with damper); KSR on/off.

**WT (PCM) voice**: Bank MSB/LSB, Program; LFO 0..3; Panpot 0..31; PE; AR, DR, SR, RR, SL, TL as FM; DAM/EAM,
DVB/EVB; XOF, SUS; RM (ROM/RAM wave); Wave ID; Fs (pitch at key 60); LP and EP (loop and end sample); MODE (wave
format, set from the loaded file, not shown as a control). Loading a file: mono WAVE/AIFF up to 48 kHz, 8 or 16 bit;
16 bit is converted to 4-bit ADPCM (UM 4.19.2).

**AL voice** (MA-5 only, one channel set by message 0D): Group, Enable, Source (FM/PCM/Noise), Resonance, Fc0..Fc4,
FAR, FDR, FSR, FRR, Key Follow, LFO Enable/Reset/Mode/Freq/Depth, Freq.FIX Enable/Key/Fine × 4; plus the FM or PCM
voice. Byte positions: section 3.2.5 (partly assumed).

**MA-2 voice**: ALG (6 kinds), LFO 0..3 (1.9 / 4.2 / 6.1 / 7.2 Hz), FB 0..7, BO; per operator MULTI 0..15, KSL 0..3,
TL 0..63, AR, DR, SL, RR 0..15, WS 0..7, DVB 0..3, DAM 0..3, VIB, EGT, SUS, KSR, AM; drum voices have a Drum Key
(MA-2 UM 3.3.1). The editor cannot change the operator count of a voice in a song (UM 3.3.1.4).

**MA-1 voice**: per operator ML 0..7, VIB, EGT, SUS, RR, DR, AR, SL 0..15, TL 0..63, WAV 0..1, FL 0..7 (operator 1);
BO. Each MA-1 tone sounds only within a three-octave range (SSC-MA1 UM 6.2, appendix A).

**HV voice** (MA-5): basic voice 0/1 (male/female), pitch shift -8192..8191 cent, fixed pitch 0..48000 Hz, prosodic
volume enable (UM 4.19.5). Stored in `HVP`/`HVM5` structures, see voice-files.md and the HV spec.

## 6. Open questions

1. AL block: the meaning of each byte beyond "changes the sound" (3.2.5), the fifth rate, the Noise source, the
   frequency-fix encoding, and why changing the fix values had no effect. Needs a longer render per parameter or the
   ATS-MA5 editor code.
2. MA-7 message 21: the 10-byte operator layout and the 16-byte filter/pitch block; types 01 and 07; messages 22,
   26, 27, 28.
3. Message 7F (no data, 713 MA-3 files) and the second byte of message 03 (00/03).
4. ROM bank selection: does LSB 0 of bank 124 select ROM (GL, UM) or a RAM bank (middleware, MA-7 GL)? Measure by a
   file that registers a voice at 7C/00 and plays it.
5. MA-5 drum kit program assignment (UM 5.1.5 column heads garbled in the text extraction); FM32 map for programs
   64..127.
6. Time scales of AR/DR/SR/RR and the TL step in dB; the exact DT values.
7. MA-1: bytes 12..15 of the voice message, bits 7-2 of byte 3, and the `43 02 80 xx` message.
8. Byte order of the 16-bit FM user waveform samples (message 0C).
9. Whether the MA-3 chip (not the MA-5 emulator) treats the reserved bits the same way; all measurements here are
   on the MA-5 emulator playing MA-3 files.
