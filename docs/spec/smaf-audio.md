# SMAF sampled audio: audio track, stream PCM, Yamaha ADPCM

This document specifies every place where a SMAF file carries recorded sound instead of synthesis parameters:
the audio track `ATR` of MA-2 content (and of "SMAF audio only" files such as WSC-MA2 writes), the stream PCM
waves (`Mtsp`/`Mwa`) of Mobile Standard tracks (MA-3, MA-5, MA-7), the Yamaha 4-bit ADPCM codec they use, and the
StreamPCM project files (`.sm3`, `.sm5`) of the authoring tools. PCM waveforms inside voices (wavetable user waves) belong
to [smaf-voices.md](smaf-voices.md) and are not covered here. The score track layout, the CNTI/OPDA chunks and the CRC are
covered by [smaf-container.md](smaf-container.md), [smaf-sequence.md](smaf-sequence.md) and [smaf-voices.md](smaf-voices.md);
only what audio needs from them is repeated. The `.vma`, `.sm3` and `.sm5` wave lists are also described in
[voice-files.md](voice-files.md).

How each statement is known:

- **measured**: rendered with Yamaha's emulators through `D:/GitHub/edifon-ref/tools/polyfon-render/render-ma5.exe`
  (M5_EmuSmw5, called "MA-5 emulator" below) and `render-ma7.exe` ("MA-7 emulator"), or computed over the corpus. The
  scripts are in `D:/GitHub/edifon-ref/scratch/spec-audio-gfx-hv-phrase/audio/` (e1.py to e28.py, library smaflib.py).
- **read**: from a named document or source file. "Middleware source" means Yamaha's MA-3 sound middleware 1.3.x
  (`mammfcnv.c` 1.3.5.0 of 2002, `masnddrv.c`, `masound.h` 1.3.12.4), which is public in the GitHub repository
  https://github.com/wegi1/MA3_YMU762_AND_DISCOVERY_F407VG (commit c43e4d2, folder YMU762). It is the code that runs
  on MA-3 handsets; where it and the emulators disagree, the emulators win and this document says so.
- **assumed**: inferred, not checked.

Load results are written as the renderer prints them: -(stage × 1000 + |code|), so -2022 is MASMW_ERROR_SHORT_LENGTH
(-22) at the load stage, -2020 MASMW_ERROR_CHUNK (-20), -2016 MASMW_ERROR_FILE (-16, also a bad CRC), -2017 contents
class, -2018 contents type, -2019 chunk size (read: `masound.h`, `MASMW_ERROR_*`).

Corpus numbers count distinct files (by MD5) among the 939 distinct `.mmf` files of
`D:/GitHub/mmf_web_player/Yamaha SMAF demo ringtones/`, `D:/GitHub/edifon-ref/yamaha/` and `D:/GitHub/edifon-ref/installed/`.
Yamaha's own middleware test files under `.../Yamaha SMAF demo ringtones/MA-3 middleware test audio/` (folders
`smaf_audio/ma-2`, `smaf_audio/ma-3`, `smaf/Play/Audio`, `smaf/error/Audio`) were all rendered on both emulators; they are
the best evidence of what is valid (measured: e5.py).

All multi-byte numbers in SMAF are big-endian. Chunk = 4-byte ID, 4-byte size, data.

## 1. Where sampled audio lives

| Content | Container | Formats | Synth | Notes |
| --- | --- | --- | --- | --- |
| MA-2 (HandyPhone Standard), also SMAF audio only | top-level `ATR\0`, waves `Awa\x01`..`Awa\x3E` | Yamaha ADPCM, mono, 4000 or 8000 Hz | MA-2 (YMU759) | one audio channel plays |
| MA-3 Mobile Standard (CNTI type 0x32, 0x33, 0x42) | `Mtsp` inside `MTR\x05`, waves `Mwa\x01`..`Mwa\x20` | ADPCM 4-bit, PCM 8-bit two's complement or offset binary; mono | MA-3 (YMU762) | "stream PCM" |
| MA-5 Mobile Standard (0x34, 0x35, 0x44, 0x45) | `Mtsp` inside `MTR\x06` | as MA-3, plus stereo | MA-5 | "stream PCM" |
| MA-7 (0x39, 0x49) | `Mtsp` inside `MTR\x07` (track format 3) | as MA-5; documents add 16-bit PCM (not reproduced, section 6) | MA-7 | Yamaha's MA-7 documents call it "Audio" |

The track number that holds `Mtsp` follows the content type in every corpus file: 0x32/0x33/0x42 in `MTR\x05` (334
files), 0x34/0x35/0x44/0x45 in `MTR\x06` (39), 0x39/0x49 in `MTR\x07` (5) (measured: corpus scan, scan.py). The middleware
source reads stream waves only from score track 5 (read: `Stream3()`, `ScoreTrack[5].pWave`). An MA-3 stream file whose CNTI type is changed to 0x34 is refused with -2020 by both emulators, also after its track is
renamed to `MTR\x06` and its exclusives get device ID 07 (measured: e7.py, e9.py). MA-5 content also needs the OPDA
`Pro` record (see [smaf-container.md](smaf-container.md) 4.2), so the MA-5 tests here use Yamaha's `StreamPCMSample.mmf` as
the base (e11.py, e12.py). A writer puts the waves in the track whose number matches the content type.

Distinct corpus files: 89 with `ATR\0`, 210 with `Mtsp` (measured: e26.py).

## 2. The audio track ATR (MA-2 and SMAF audio only)

### 2.1 Layout

`ATR\0` is a top-level chunk after CNTI (and OPDA, when present). Only track number 0 is used: a file whose only audio
track is `ATR\x01` is refused with -2022 (no track) by both emulators (measured: e15.py, `atr1`), and the middleware
source keeps only `ATR` with number 0 (read: chunk loop in the load check, `if (wNextID == 0)`). Yamaha's test file
`smaf_audio/ma-2/04.Chunk ID/chunk03.mmf` has a score track plus `ATR\x01` and plays (the score alone sounds).

| Offset in ATR data | Size | Field | Values |
| --- | --- | --- | --- |
| 0 | 1 | Format type | must be 0x00 (Handyphone Standard). 0x01 refused, -2020 (measured: `Er_Format_1_a.mmf`) |
| 1 | 1 | Sequence type | must be 0x00 (read: middleware `ATR_Check`; every corpus file has 0) |
| 2 | 1 | Wave type, first byte | bit 7 channels (0 mono, 1 stereo), bits 6-4 format (0 PCM, 1 ADPCM, 2 TwinVQ, 3 MP3 in the general SMAF code table), bits 3-0 rate code (0 4000 Hz, 1 8000 Hz, 2 11025, 3 22050, 4 44100). **Only 0x10 and 0x11 are accepted** (mono ADPCM 4000 / 8000 Hz) |
| 3 | 1 | Wave type, second byte | bits 7-4 base bit (0 = 4 bit, 1 = 8, 2 = 12, 3 = 16); bits 3-0 reserved. **High nibble must be 0** |
| 4 | 1 | Timebase D (durations) | 0x02 4 ms, 0x03 5 ms, 0x10 10 ms, 0x11 20 ms, 0x12 40 ms, 0x13 50 ms |
| 5 | 1 | Timebase G (gate times) | must equal D |
| 6 | ... | sub-chunks | `AspI`, `Atsu`, `Atsq`, `Awa`n in this order in all corpus files |

Acceptance, measured on both emulators with Yamaha's test files and with edited copies (e5.py, e15.py):

- wave type 0x10 0x00 and 0x11 0x00 load; 0x12 0x00 (11025 Hz), 0x00 0x00 (PCM), 0x90 0x00 (stereo), 0x10 0x10 (8-bit
  base) are refused with -2020;
- timebase codes 0x02, 0x03, 0x10, 0x11, 0x12, 0x13 load; 0x00 (1 ms), 0x01 (2 ms), 0x04 and D different from G are
  refused with -2020.

The middleware source has exactly these checks (read: `ATR_Check`, `_get_timebase`). The rate and format tables with
11025/22050/44100 Hz, TwinVQ and MP3 are what FFmpeg's demuxer and the MMF web player decode
(read: FFmpeg `libavformat/mmf.c` https://github.com/FFmpeg/FFmpeg/blob/master/libavformat/mmf.c, `mmf_rates[]`;
`D:/GitHub/mmf_web_player/src/smaf/wave-format.js`), but no Yamaha engine plays them. A reader may decode them; a writer
must write only 0x10/0x11 0x00.

When the file also has score tracks, the ATR timebase and start point must equal theirs, otherwise -20 (read: middleware
`TrackChunk_Check2`, "Time Base Error"). All 89 corpus files use 0x02 0x02 except Yamaha's timebase tests and two damaged test headers.

### 2.2 Sub-chunks

| Chunk | Required | Content |
| --- | --- | --- |
| `AspI` | no | seek and phrase info: records `st:` and `sp:`, each a 2-letter tag, ':', a 4-byte big-endian byte offset into `Atsq`, ','. Start and stop point of playback. A record with another tag ends parsing (read: middleware `AspI_Check`). A file without AspI loads and plays the same (measured: e16.py `w_noaspi`) |
| `Atsu` | no | setup data; ignored (read: middleware, case 0x0F; Yamaha test files carry a 0-byte Atsu) |
| `Atsq` | **yes** | the audio sequence (2.3). Missing: -2022 (measured: `Er_Seq_none_a.mmf`, `Min.mmf`) |
| `Awa`n | **at least one** | wave data, n = 0x01..0x3E (1..62). The data is the raw ADPCM byte stream (section 4), no header; the format comes from the ATR header. `Awa\x3F` is ignored: a file whose only wave is 63 is refused with -2022 (measured: e15.py `wavenum_63`); wave 62 plays (`wavenum_62`). A second chunk with a number already seen is ignored (read: middleware, first one wins) |
| other IDs | | an unknown chunk ID is skipped; a known ID in the wrong place is an error (read: `NextChunk` state machine). Yamaha's chunk-ID tests: `Aspi` instead of `AspI` and `AtsQ` are refused (-2020, -2022), `AtsU` is accepted, lower-case `awa` makes the file wave-less (-2022) (measured: e5.py) |

Corpus: 1 to 5 waves per audio track in the songs, 32 and 62 in Yamaha's tests; wave size 32 to 16,956 bytes.

### 2.3 The audio sequence (Atsq)

Same framing as a HandyPhone Standard score track: each event is a duration followed by an event. Durations and gate
times use the HandyPhone variable length ("flex2", read: middleware `get_flex2`; measured on the score by polyfon,
`D:/GitHub/polyfon/docs/smaf-score.md`):

- one byte 0x00..0x7F: the value;
- two bytes `1aaaaaaa 0bbbbbbb`: 128 + (a << 7) + b, so 128..16,511.

The sequence ends with `00 00 00 00` (end of sequence); playback ends at the time of the last event before it, or at the
`sp:` point.

| Event bytes | Meaning |
| --- | --- |
| `cc gate` with cc != 0x00, != 0xFF | wave on: bits 7-6 audio channel, bits 5-0 wave number (1..62). Gate (flex2, ticks of timebase G) = how long the wave sounds; a shorter wave stops at its end, a longer one is cut at the gate (read: middleware `Stream_ON2`, off list). Gate 0 or a wave number without an `Awa` chunk is a no-op. **Only channel 0 sounds**: the same file with the event changed to channel 1 (0x41) or 2 (0x81) renders silence on both emulators (measured: e15.py) and the middleware turns it into a NOP (read) |
| `00 cc` with (cc & 0x30) != 0x30 | 2-byte control (short forms, as in HandyPhone scores). Ignored |
| `00 cc vv` with (cc & 0x30) == 0x30 | 3-byte control: bits 7-6 channel, bits 3-0 code: 0x7 volume, 0xA pan, 0xB expression, 0x4 pitch bend. Only volume has an effect (below) |
| `FF 00` | no operation |
| `FF F0 len data...` | exclusive, len bytes follow, last must be 0xF7 (read: `SeqData_Check2`). Ignored for sound |
| `00 00 00 00` | end of sequence |

Volume: the wave plays at the volume of the last `00 37 vv` (channel 0) event; without one the default is 99 (read:
middleware `bAudio_Vel = 0x63`; measured: a file without the event renders at exactly the level of one with
`00 37 63`, e16.py). MA-5 emulator, RMS of the same wave (measured: e15.py):

| vv | 127 | 100 | 99 (default) | 64 | 32 | 16 | 0 |
| --- | --- | --- | --- | --- | --- | --- | --- |
| MA-5 RMS | 11415 | 7629 | 6810 | 3217 | 856 | 255 | 6 |
| dB re 127 | 0 | -3.5 | -4.5 | -11.0 | -22.5 | -33.0 | |
| MA-7 RMS | 11414 | 11414 | 11432 | 11414 | 3193 | 867 | 0 |

The MA-5 curve is close to 40 log(vv/127) (-4.2, -11.9, -24.0, -36.0 dB at 100, 64, 32, 16): a little flatter. The
MA-7 emulator clips the value at about 64 and is 6 dB louder below it. Pan (`00 3A vv`), expression (`00 3B vv` and the
short form), pitch bend (`00 34 vv`) and exclusives change nothing on either emulator: left and right stay equal
(measured: e28.py). An MA-2 audio wave is always centred ("pan off": read, `masnddrv.c` sets `panoff` for format 0, the
"MA-2 ADPCM" stream format). One odd result: a volume event with channel bits 01 (`00 77 10`) lowered the MA-5 output to
RMS 6800 (the default level), while the MA-7 ignored it (measured, e15.py `vol10_ch1`). A writer uses channel 0 only.

Length rules (measured: e17.py): the play time must be longer than 20 ms. A sequence whose end lies 5 ticks of 4 ms
after the start (20 ms) is refused with -2022, 6 ticks (24 ms) load. This is the middleware's `PLAY_TIME_MIN 20`
(read: `mammfcnv.h`). Waves themselves have no minimum, but waves of 80 bytes or less at 8000 Hz (20 ms) do not play
consistently on the MA-5 emulator (output RMS 2062 to 5429 for 40..80-byte waves where the MA-7 gives 322..545; from 81
bytes both agree). A writer keeps every wave longer than Fs/100 bytes (20 ms).

Duration and gate are at most 16,511 ticks. At the 4 ms timebase that is 66.04 s, close to the maximum length
that WSC-MA2 accepts ("up to 66 seconds", read: `wscma2_um210_e.txt` p.6). The link is assumed; it fits. A writer
that needs a longer wave chooses a longer timebase: a 70 s, 280,000-byte wave at timebase 10 ms plays to the end on both
emulators (measured: e16.py `w_70s`).

### 2.4 SMAF audio only files (WSC-MA2)

WSC-MA2 (Wave to SMAF Converter, `D:/GitHub/edifon-ref/text/Wave to SMAF Converter/WSC-MA2-SMAF-210-u/Doc/wscma2_um210_e.txt`)
writes a file with CNTI and one `ATR\0`, no score track and no OPDA. What its manual requires (read):

- input WAV or AIFF, PCM, 4 kHz to 48 kHz, 8 or 16 bit, mono or stereo; at least 20 ms; at most 66 s (longer input is
  cut at about 66 s);
- the user chooses the output sampling frequency (radio buttons; the two samples are 8000 Hz and 4000 Hz:
  `CoolGuitar.mmf` 0x11, `young-a-live.mmf` 0x10);
- title, copyright, and two copy-status check boxes ("save", "trans.") go into the contents info.

What it writes, from `D:/GitHub/edifon-ref/yamaha/Wave to SMAF Converter/WSC-MA2-SMAF-210-u/Sample/CoolGuitar.mmf`
(measured: hex dump):

```
00000000: 4d4d 4d44 0000 423e                       MMMD, size 0x423E
00000008: 434e 5449 0000 004e                       CNTI, 78 bytes
00000010: 00 01 00 00 00                            class 00, type 01, code type 00, copy status 00, copy count 00
00000015: 4d32 3a00 2c 5354 3a43 6f6f ... 2c         "M2:" 00 "," "ST:CoolGuitar," "CR:YAMAHA CORPORATION,"
          ... 4344 3a32 3030 3430 3533 312c         "CD:20040531," "A0:YW2008," "A2:YW20D0,"  (options inside CNTI)
0000005e: 4154 5200 0000 41de                       ATR\0, 16862 bytes
00000066: 00 00 11 00 02 02                         format 0, sequence 0, mono ADPCM 8000 Hz, 4 bit, D = G = 4 ms
0000006c: 4173 7049 0000 0010                       AspI, 16 bytes
00000074: 7374 3a 0000 0000 2c 7370 3a 0000 000c 2c  st: 0, sp: 12
00000084: 4174 7371 0000 0010                       Atsq, 16 bytes
0000008c: 01 00377f                                 +1 tick: volume 127 (channel 0)
00000090: 01 01 871a                                +1 tick: wave 1, gate 128+(7<<7)+0x1A = 1050 ticks = 4200 ms
00000094: 871b ff00                                 +1051 ticks: NOP
00000098: 0000 0000                                 end of sequence (offset 12 = sp)
0000009c: 4177 6101 0000 41a0                       Awa\x01, 16800 bytes = 33600 ADPCM samples = 4.2 s at 8 kHz
000000a4: 0083 a9cc 9c93 ...                        ADPCM data
00004244: c863                                      CRC-16
```

The emulators report 4212 ms (1053 ticks) for it (measured). The source `CoolGuitar.wav` beside it is 8000 Hz mono 16 bit,
33,600 frames: one ADPCM nibble per input sample, no resampling. Contents types that load with an audio track and no
score track: 0x00 to 0x31 (tested 0x00, 0x01, 0x02, 0x0F, 0x10, 0x11, 0x1F, 0x20, 0x21, 0x2F, 0x30, 0x31), 0x40, 0x41, 0x50, 0x51 (types whose low nibble is 0 or 1 count as MA-1/MA-2 content);
0x32 and 0x33 are taken as MA-3 content and refused with -2022 (no Mobile track), 0x34 with -2020, 0x60 with -2018
(measured: e15.py; read: middleware load check, `(type <= 0x2F) || ((type & 0x0F) <= 1)` selects MA-1/MA-2 rules).
Contents class: the MA-5 emulator accepts 0x00 and 0x02 and refuses 0x01, 0x10, 0x20, 0x30 with -2017; the MA-7
emulator accepted all of them (measured: e15.py).

A file written by FFmpeg's `mmf` muxer has no CRC (read: `mmf_write_trailer` writes none). Both emulators refuse a file
whose last two bytes are not the CRC with -2016 (measured: e15.py `nocrc_ffmpeg`), so such files do not play on Yamaha's
engines.

A minimal writer that was verified to load and play on both emulators (measured: e16.py, `build()`):
`MMMD`, `CNTI` = 00 01 00 00 00 (options may follow), `ATR\0` = 00 00 11 00 02 02, optional `AspI` (st 0, sp at the end
mark), `Atsq` = [00 00 37 7F] [00 01 gate] [gate FF 00] [00 00 00 00], `Awa\x01` = ADPCM bytes, CRC.

Related tools, for what they accept (read):

| Tool | Output | Audio rules from its manual |
| --- | --- | --- |
| WSC-MA2 2.1.0 | SMAF audio (ATR) | above |
| WSD 1.1.0 (Wave Sound Decorator), `WSD_UM_Ver110_e.txt`, `WSD_SampleTypeSpecSheet_110.txt` | SMAF for MA-2, MA-3, MA-5, MA-7 | input WAV/AIFF 8/16 bit, mono/stereo, 4-48 kHz. Output: MA-2 mono 4 or 8 kHz; MA-3 mono 4-16 kHz; MA-5 mono 4-24 kHz, stereo 4-12 kHz; MA-7 mono 4-48 kHz, stereo 4-24 kHz. No mono to stereo conversion. Its installer ships the MA-7 emulator DLLs |
| WMC-MA2, WMC-MA3 (Wave to MLD Converter), `wmcma2_um100-j.txt`, `wmcma3_N_um100_j.txt` | MLD (i-mode), not SMAF | WMC-MA2: output 8 or 4 kHz, 16-bit input, about 16 s at 8 kHz or 32 s at 4 kHz; WMC-MA3: 4-16 kHz input, about 250 kB WAV at most. Both refuse waves of 20 ms or less |
| SSD (SMAF Sound Decorator) | SMAF from MIDI | its guidelines only repeat the drum/stream PCM channel rules of the ATS guidelines (`SSD_GL_MA3_MA5_121_e.txt`); no audio conversion |
| ATS-MA2 | SMAF/MA-2 with audio track | samples `Sample1/0funky.wav` etc. with `Funky_DEMO.mmf` (3 waves) |

## 3. Stream PCM in Mobile Standard tracks

### 3.1 Layout

`Mtsp` (stream PCM wave data) is the last sub-chunk of the Mobile Standard score track (after `MspI`, `Mtsu`, `Mtsq`). It
contains only `Mwa`n chunks, n = wave ID 0x01..0x20 (1..32). Each `Mwa` starts with a 3-byte wave header:

| Offset in Mwa data | Size | Field | Values |
| --- | --- | --- | --- |
| 0 | 1 | wave type | bit 7 channels (0 mono, 1 stereo); bits 6-4 format: 0 = PCM two's complement, 1 = PCM offset binary, 2 = Yamaha ADPCM; bits 3-0 base bit: 0 = 4 bit, 1 = 8 bit (2 = 12, 3 = 16 by the general code table) |
| 1 | 2 | sampling frequency | Hz, big-endian (0x1F40 = 8000) |
| 3 | ... | wave data | mono: samples in time order; stereo: interleaved (section 3.4) |

The format codes are named in the middleware header (read: `mammfcnv.h` `MMF_WAVE_BIN_2S_COMP 0x00`, `MMF_WAVE_BIN_OFFSET 0x01`, `MMF_WAVE_ADPCM 0x02`, `MMF_WAVE_4BIT 0x00`, `MMF_WAVE_8BIT 0x01`)
and were measured: a payload of 0x40 bytes then 0xC0 bytes plays positive then negative with type 0x01 and negative then
positive with type 0x11 (e6.py, e11.py, both emulators). Note that the format code of ADPCM is 2 here but 1 in the ATR
wave type.

Valid combinations and what the engines do with them (measured: e6.py, e11.py, e12.py; read: middleware `Stream3`):

| Header byte | Meaning | MA-3 middleware | MA-5 emulator | MA-7 emulator |
| --- | --- | --- | --- | --- |
| 0x20 | ADPCM mono | 4000-24000 Hz | 4000-24000 Hz | 4000-48000 Hz |
| 0xA0 | ADPCM stereo | not supported | 4000-24000 Hz (MA-5 content) | 4000-48000 Hz |
| 0x01 | PCM 8-bit two's complement mono | 4000-12000 Hz | 4000-12000 Hz | 4000-48000 Hz |
| 0x11 | PCM 8-bit offset binary mono | 4000-12000 Hz | 4000-12000 Hz | 4000-48000 Hz |
| 0x81, 0x91 | PCM 8-bit stereo | not supported | 4000-12000 Hz | 4000-48000 Hz |
| 0x03, 0x13, 0x83 (16 bit), 0x00, 0x10 (4-bit PCM), 0x21 (8-bit ADPCM), 0x02 | | skipped | skipped (silence) | skipped (silence) |

A wave outside these limits is skipped: it never sounds, but the file loads and the rest plays (no error code). This
holds for 3999 Hz, for 24001 Hz ADPCM and 12001 Hz PCM on the MA-5, and for 48001 Hz on the MA-7. Durations scale with
the given rate on both emulators (measured: e12.py, 4000 to 48000 Hz). Yamaha's `08.WaveTypeError` test files (4-bit
two's complement and offset, 8-bit ADPCM, stereo in an MA-3 file) are such cases: they load with rc 0 on both
emulators.

The documents give tighter rates for authoring than the engines accept:

| Source | Rule (read) |
| --- | --- |
| StreamPCM assignment procedure (`ATS-MA5-SMAF-D140-e/Doc/SimpleProcedure/StreamPCM_Assign.txt`) | mono 8-bit PCM 4-8 kHz (12 kHz in MA-5 mode), mono 4-bit ADPCM 4-16 kHz (24 kHz); stereo 8-bit PCM 4 kHz (6 kHz), stereo ADPCM 4-8 kHz (12 kHz). At most 32 waves in the assign map |
| MA-3 guideline (`ATS-MA3-SMAF_GL_160_e.txt` 4.3) | total "unit bytes" of all sounding streams at most 8 kByte/s: ADPCM Fs/2, 8-bit PCM Fs (kHz) |
| MA-5 guideline (`ATS-MA5-SMAF_GL_140_HV_e.txt` 5.3) | at most 12 kByte/s: ADPCM mono Fs/2, PCM mono Fs, ADPCM stereo Fs, PCM stereo 2 Fs |
| MA-7 guideline (`ATS-MA7_SMAF_GL_160_e.txt` 9.9.2) | at most 24 kByte/s, adding 16-bit PCM 2 Fs (mono) and 4 Fs (stereo) |
| WSD spec sheet | see 2.4 |
| middleware `Stream3` | a wave must hold more than Fs/100 bytes (ADPCM) or Fs/50 bytes (8-bit), that is, more than 20 ms, otherwise it is skipped |

The emulators do not enforce the byte-rate budget; Yamaha's tools refuse to save content over it (read). A writer for
real handsets keeps to the guideline budget; a player accepts what the emulator accepts.

Distinct corpus waves by header (measured: e26.py): ADPCM mono 413 (at 4000, 6000, 8000, 9000-25000 Hz, 11025, 22050
Hz), PCM 8-bit two's complement mono 8, offset binary mono 4, ADPCM stereo 5, plus Yamaha's error tests and one MA-7
wave with header 0xA8 (section 6). Five corpus waves fall outside the MA-5 limits (two test waves at 25000 Hz, the error
tests, the 0xA8 wave). `Mwa` payloads range from 0 to 49,600 bytes; 1 to 16 waves per file.

### 3.2 How the sequence starts a wave

A stream wave sounds when a note-on of the score track hits a key mapped to it on a channel that plays the drum/stream
bank (read: ATS guidelines MA-3 3.x, MA-5 4.1 and 4.4.1, MA-7 8.2; middleware `Note_ON3`):

- the channel selects bank MSB 125 (drum/stream PCM), LSB 0, and a program; MA-3/MA-5 tools replace MSB 123 by 125. A
  Mobile Standard or MA-7 track's channel 10 that selects no bank also counts as the drum bank (measured by polyfon,
  `D:/GitHub/polyfon/docs/channels.md`). Yamaha's test file `4bit_adpcm.mmf` plays its wave with a note on channel 10 and no
  bank select;
- keys 0..12 start wave IDs 1..13 (ID = key + 1); keys 92..110 start IDs 14..32 (ID = key - 78); keys 13..91 are drum
  instruments (read: MA-5 guideline table 7; middleware `if (key >= 0x5C) key -= 79` gives the 0-based index);
- the gate time of the note is how long the wave may sound; a wave shorter than the gate ends by itself, a longer one is
  cut at the note-off. The MA-7 guideline warns that the note-off of an "Audio" may act late (9.9.3). Polyfon measured
  that a stream note lasts until its wave ends plus about 14 ms when the wave is shorter (`D:/GitHub/polyfon/docs/smaf-score.md`);
- gate 0 is a no-op (read: `Note_ON3`); a key whose wave is missing or was skipped is silent;
- velocity sets the level of the wave ("For the volume of individual waveforms that are assigned to Stream PCM, use
  velocity", MA-3 guideline 3.4.4); MA-3 content uses 20 log(vel/127), MA-5 and MA-7 40 log(vel/127) (MA-5 guideline 2.5,
  4.1; MA-7 guideline 8.2: velocity 1 mutes);
- channel volume, expression, hold, modulation and pitch bend do not apply to the stream keys; channel panpot does
  (guidelines 3.4.x). Polyfon measured that stream waves do not follow channel volume or expression on the MA-5 and
  MA-7 emulators (`D:/GitHub/polyfon/docs/channels.md`, StreamStreeeo.mmf channel 16);
- at most 2 streams sound at once (MA-3 "reserve setting", MA-5 table 2, MA-7 9.9.1: beyond that, a new start stops an
  earlier one). Each stream uses 1024 bytes of the MA-3's 8176-byte RAM (MA-3 guideline 4.1).

Exclusive messages in `Mtsq` that address stream waves (read: guidelines; middleware decoder). In SMAF they are written as
`F0`, a variable-length size, then the bytes from 0x43 to 0xF7. Device ID dd is 06 in MA-3 content, 07 in MA-5 and
08 in MA-7 content (measured: corpus files `4bit_adpcm.mmf`, `StreamPCMSample.mmf`, `TheWholeEnchilada.mmf`):

| Message | Meaning |
| --- | --- |
| `43 79 dd 7F 00 vv F7` | master volume (read: middleware "MA-3 Master Volume"); Yamaha's stream tests start with vv = 0x7F |
| `43 79 06 7F 08 cl id1 id2 F7` | stream pair (MA-3): cl 0 pairs wave IDs id1 and id2 so that a note of either starts both at the same instant, cl 1 cancels. Ignored unless both IDs are 1..32 and different |
| `43 79 dd 7F 0B id cl pp F7` | wave panpot: cl 0 sets pan pp (0 left .. 127 right) for wave id, overriding the channel panpot; cl 1 returns all waves to the channel panpot; cl 2 pan off (0 dB, centred). Must not change while the wave sounds (MA-5 guideline 5.2) |
| `43 79 dd 7F 10 n F7` | user event (not stream-specific) |

Worked example, MA-3 (Yamaha test `smaf_audio/ma-3/01.WaveformType/4bit_adpcm.mmf`, measured: hex dump):

```
0010: 00 32 01 fc 00                 CNTI: class 00, type 0x32 (MA-3), code type 01, status FC, count 00
005e: 4d54 5205 0000 1360            MTR\x05, 4960 bytes
0066: 02 00 02 02                    format 2 (Mobile Standard), sequence type 0, D = G = 4 ms
006a: 00.. 10 ..00                   16 channel status bytes (channel 10: 0x10)
007a: 4d74 7371 0000 0018            Mtsq, 24 bytes
0082: 00 f0 07 43 79 06 7f 00 7f f7  t+0: MA-3 master volume 127
008c: 00 99 00 7f 83 74              t+0: note on channel 10, key 0 (wave 1), velocity 127, gate 500 ticks (2 s)
0092: 83 74 ff 00                    t+500: NOP
0096: 00 ff 2f 00                    end of track
009a: 4d74 7370 0000 1324            Mtsp, 4900 bytes
00a2: 4d77 6101 0000 131c            Mwa\x01, 4892 bytes
00aa: 20 1f 40                       ADPCM, mono, 4 bit, 8000 Hz
00ad: 80 80 80 ...                   4889 ADPCM bytes = 9778 samples = 1.22 s
```

Worked example, MA-5 stereo (`D:/GitHub/edifon-ref/yamaha/SMAF Authoring Tool/ATS-MA5-SMAF/ATS-MA5-SMAF-V140-e/Sample/StreamPCM/StreamPCMSample.mmf`):
CNTI type 0x34; `MTR\x06` with `Mtsu`, `Mtsq` and `Mtsp` holding `Mwa\x01` header `a0 17 70` (stereo ADPCM, 6000 Hz, 10,048
data bytes = 1.67 s) and `Mwa\x02..04` header `20 1f 40`. Its `Mtsq` sets bank `B0 00 7D`, `B0 20 00`, program `C0 00`,
volume, wave panpots `F0 09 43 79 07 7F 0B 01 02 40 F7` (wave 1 pan off), `... 0B 02 00 00 F7` (wave 2 hard left),
`... 0B 03 00 7F F7` (wave 3 hard right), then notes `90 01 73 5E` (key 1 = wave 2, velocity 0x73, gate 0x5E) and, at
the end, `90 00 7F 82 7D` (wave 1, gate 381 ticks).

### 3.3 Reader rules

- Read `Mtsp` from any Mobile Standard track; report a track number that does not match the content type.
- Ignore `Mwa` chunks with ID 0 or above 32, and chunks shorter than the 3-byte header. Of two chunks of one ID the
  later one plays, unless it is 20 ms or shorter, which the engines skip (then the earlier one plays). Measured EMU5,
  2026-12-14, on Yamaha's tests `07.ChunkOverlap` and `Ma3_Multi_Chunk`: `multi09` (77 data bytes, then the full
  wave) and `multi15` (80, then the full wave) play the full wave; `multi10` (the full wave, then 85 bytes, 21 ms)
  plays the short one; `multi16` (the full wave, then 80 bytes, 20 ms) plays the full one. This corrects "keep the
  first", which was assumed.
- Keep a wave whose header is unknown or out of range, but mark it as not playable; never reject the file for it.
- PCM payload length must be a multiple of the frame size (1 byte mono, 2 bytes stereo); ignore a trailing odd byte
  (assumed: the engines' handling of it was not measured).

### 3.4 Sample layout

| Format | Mono | Stereo |
| --- | --- | --- |
| ADPCM | each byte two samples: low nibble first, then high nibble | each byte one frame: low nibble left, high nibble right; each channel has its own decoder state |
| PCM 8-bit | one byte per sample | bytes alternate left, right |

Measured: stereo ADPCM bytes 0x80 (low nibble 0 = positive step, high nibble 8 = negative step) give +32144 on the left
and -32145 on the right, bytes 0x08 the opposite; stereo PCM bytes 0x40 0xC0 give left +32766, right -32767 (e11.py,
both emulators). A stereo ADPCM wave of N bytes has N frames; a stereo PCM wave of N bytes has N/2 frames (durations
measured: e12.py).

PCM to 16-bit: two's complement s8 gives s8 << 8; offset binary u8 gives (u8 - 128) << 8 (the level at full velocity is
the same for both, measured: e6.py).

## 4. Yamaha 4-bit ADPCM

### 4.1 Decoder

The same codec is used by the ATR waves (MA-2) and by stream ADPCM (MA-3 and later); the middleware sends both to the
same hardware mode (read: `masnddrv.c` `wave_mode[4] = {0, 0, 2, 3}`: "MA-2 ADPCM" and "ADPCM" both mode 0). It is the
codec FFmpeg calls `adpcm_yamaha` (read: `libavcodec/adpcm.c`, `adpcm_yamaha_expand_nibble`, and `adpcm_data.c`
https://github.com/FFmpeg/FFmpeg/blob/master/libavcodec/adpcm.c) and that the MMF web player and polyfon implement
(read: `D:/GitHub/mmf_web_player/src/audio/adpcm-yamaha.js`, `D:/GitHub/polyfon/smaf/src/main/kotlin/ru/llacker/polyfon/smaf/SmafWaves.kt`).

State per channel: predictor p (signed 16-bit range) and step s. At the start of each wave: p = 0, s = 127.

```
SCALE[8] = { 230, 230, 230, 230, 307, 409, 512, 614 }

decode_nibble(n):              // n = 0..15
    m     = n & 7
    delta = ((2*m + 1) * s) / 8          // integer division of non-negative numbers (truncation)
    if (n & 8) p = p - delta else p = p + delta
    p     = clamp(p, -32768, 32767)
    s     = clamp((s * SCALE[m]) >> 8, 127, 24576)
    output p
```

The negative branch subtracts the truncated positive delta, which equals C's `(s * -(2m+1)) / 8` (truncation toward zero)
as FFmpeg writes it, and differs from an arithmetic shift `>> 3` of a negative product.

Byte order: a mono byte gives the low nibble's sample first, then the high nibble's. One byte = 2 samples; N bytes =
2N samples; the last byte's high nibble is a real sample. A writer with an odd sample count fills it: `core/audio`
encodes the last sample a second time, which moves the output towards where the signal already is by at most s * 15/8
(a nibble 0 or 8 would move it by s/8 in a fixed direction; either is valid).

The same codec is WAVE format tag 0x0020 (`WAVE_FORMAT_YAMAHA_ADPCM`, the tag of Yamaha's ADPCM ACM driver of 2005;
read: FFmpeg `libavformat/riff.c` maps 0x0020 to `AV_CODEC_ID_ADPCM_YAMAHA`, and the ACM driver's manual lists 4-bit
mono and stereo output at 8 to 48 kHz, `D:/GitHub/edifon-ref/text/ADPCM ACM Driver/Yamaha-ADPCM-ACM-Driver-100-j/Doc/ADPCM_ACM_Driver_Ver1.0.0.txt`).
That the driver's own files use the same nibble order and one continuous state is assumed, as FFmpeg does; no such
file was at hand.

Verification (measured):

| Test | Result |
| --- | --- |
| WSC-MA2 `CoolGuitar.mmf` decoded against its source `CoolGuitar.wav` (same 8000 Hz, 33,600 samples) | correlation 0.9916, gain 1.001, SNR 18.0 dB (e1.py, e3.py) |
| same, high nibble first | correlation 0.63: wrong |
| same, start step 508 or 24576 | correlation 0.986 / 0.958: the start step is 127 |
| decoded CoolGuitar, upsampled to 48 kHz, against the MA-5 emulator's render of the file (a file that plays one wave alone) | correlation 0.998 to 1.000 in 100 ms windows across the wave; the emulator's output is 433 samples (9.0 ms) later than the wave, the MA-7 emulator's 385 samples (8.0 ms), of which 8 ms is the file's own sequence (two ticks of 4 ms before the wave starts); a wave started at tick 0 comes out 49 to 51 samples (about 1 ms) late (measured later by `tests/core/audio/test_smafwave.cpp`); gain 0.999 at volume 127 (e14.py) |
| crafted ATR waves, all bytes 0x80 (+15, -15 alternately at s = 127) | emulator stays at 0..13, decoder 0..15, no drift: truncation, not flooring (a floor would drift by -1 per byte) (e2.py) |
| all bytes 0x08 | emulator -15..0, decoder -15..0 |
| all bytes 0x7F (step grows to the 24576 clamp) | emulator min -31976 max 14102, decoder -31977 / 14103 |
| all bytes 0x00 / 0x88 | emulator saturates at +32765 / -32767 within 0.5 s like the decoder (the emulator output never reaches -32768) |
| stream ADPCM (MA-5 content) of an encoded chirp against the decoder | correlation 0.996 to 1.000 on both emulators (e13.py) |

The emulator's output also shows the level: an ATR wave at volume 127 comes out at the decoded level (gain 0.999, no
DC blocking: the 0x00 pattern holds +32765). A mono stream wave at velocity 127 in MA-3 content comes out at 0.708 of
the decoded level on each output channel (16384 -> 11596, centre pan -3 dB; e6.py); in MA-5 content the same wave was
louder and clipped (the MA-5 +12 dB stream gain, read: `masnddrv.c` `CalcVoiceVolume(..., 12 << 1)`; not measured in
detail).

### 4.2 Encoder

Any nibble stream is valid; the decoder above defines the result. The reference encoder (FFmpeg's
`adpcm_yamaha_compress_sample`, read: `libavcodec/adpcmenc.c`) is a greedy quantiser run with the decoder's own state:

```
encode_sample(x):              // x = 16-bit input sample; state p = 0, s = 127 at the start of the wave
    d = x - p
    m = min(7, |d| * 4 / s)              // integer division
    n = m | (d < 0 ? 8 : 0)
    decode_nibble(n)                     // update p and s exactly as the decoder does
    return n
```

Pack two nibbles per byte, first sample in the low nibble. Stereo: left sample in the low nibble, right in the high
nibble of the same byte, each channel with its own state.

Yamaha's own encoder (WSC-MA2) is not bit-identical to this one: on CoolGuitar 11,641 of 16,800 bytes match, the first
difference is at byte 65, the differences are at decision boundaries (|d|*4/s close to an integer) and around zero, and
both reach the same SNR (18.03 against 18.02 dB) (measured: e3.py, e4.py). WSC probably encodes a processed signal
(assumed). Bit-exact reproduction of Yamaha's files is not needed: an encoder with look-ahead or a trellis search may do
better, as long as it emits this nibble format.

Encoder input: resample to the target rate first (4000 or 8000 Hz for ATR; per section 3.1 for streams), mix to mono
unless the target is a stereo stream. A writer verified this encoder end to end: CoolGuitar.wav encoded, written as an
ATR file, rendered on both emulators at the expected level (RMS 11,433 against 11,415 for Yamaha's file) (e16.py).

## 5. Limits for writers (summary)

| Item | Limit | How known |
| --- | --- | --- |
| ATR waves | IDs 1..62, ADPCM mono, 4000 or 8000 Hz | read (middleware), measured |
| ATR wave and gate length | gate at most 16,511 ticks; keep the wave longer than 20 ms | read, measured |
| ATR play time | longer than 20 ms | measured |
| ATR volume | `00 37 vv`, channel 0; default 99 | read, measured |
| Stream wave IDs | 1..32 | read, measured |
| Stream formats | ADPCM 4-bit, PCM 8-bit (two's complement, offset); stereo from MA-5 | measured |
| Stream rates | MA-3/MA-5: ADPCM 4000-24000 Hz, PCM 4000-12000 Hz; MA-7: 4000-48000 Hz | measured (emulators), read (middleware) |
| Stream wave length | more than 20 ms (Fs/100 bytes ADPCM mono, Fs/50 bytes PCM mono) | read (middleware) |
| Simultaneous streams | 2 | read (guidelines) |
| Stream byte rate | MA-3 8, MA-5 12, MA-7 24 kByte/s over all sounding streams | read (guidelines), not enforced by emulators |
| CRC | required | measured (-2016) |

## 6. StreamPCM project files (.sm3, .sm5)

The MA-3/MA-5 authoring tools export the "StreamPCM Assign Map" as a StreamPCM file, `.sm3` in MA-3 mode and `.sm5` in
MA-5 mode (read: `StreamPCM_Assign.txt` p.3). They are tool files, not SMAF; Edifon can import them as a wave list.
Layout (measured: e19.py on 6 distinct `.sm5`, e21.py on all 21 distinct `.sm3`, all parse to the exact end):

| Offset | Size | Field |
| --- | --- | --- |
| 0 | 4 | magic `SPM3` or `SPM5` |
| 4 | 4 | size of the rest of the file, big-endian |
| 8 | ... | records until the end |

Record in `.sm5`: wave ID (1 byte, 1..32), file name (16 bytes, Shift-JIS, NUL padded, a Windows short name such as
`01_Jet_Ster~.wav`), payload size (4 bytes, big-endian, without the header), 3-byte wave header as in `Mwa`, payload.
Example `StreamPCMSample.sm5`: one record, ID 1, `01_Jet_Ster~.wav`, 10,048 bytes, header `a0 17 70`; the same bytes are
`Mwa\x01` of `StreamPCMSample.mmf`.

Record in `.sm3`: wave ID (1 byte), payload size (4 bytes), 3-byte header, payload; no name. All 21 files (VLW-MA3
samples) have header `10 1f 40`. Read as an `Mwa` header, 0x10 would be 4-bit offset binary, which no engine plays; the
payload decodes as plausible ADPCM (zero-crossing rate 0.15 at 8 kHz, no clipping; as 8-bit PCM it would be noise with
rate 0.43) (measured: e23.py). So `.sm3` probably uses the ATR format code (1 = ADPCM) in that byte (assumed). An importer
treats `.sm3` type 0x10 as mono ADPCM and converts it to header 0x20 when writing `Mwa`.

## 7. Open questions

- MA-7 16-bit PCM: the MA-7 guideline counts "16 bit PCM" in its byte budget (9.9.2), but header codes 0x03, 0x13 and
  0x83 are silent on the MA-7 emulator in MA-3 and MA-5 content. Whether an MA-7 track (format 3, `MTR\x07`) plays 16-bit
  waves, and in which byte order, was not tested: building a valid format-3 test file is still to do.
- `TheWholeEnchilada.mmf` (MA-7, by Dave Bristow) has one wave with header `A8 56 22` (stereo, format 2, bit 3 set, 22050 Hz).
  The MA-7 emulator plays it: replacing the header by `A0` changes the render only a little (difference RMS 1192 against a
  signal RMS 5824, e27.py), so it is probably stereo ADPCM with a flag in bit 3. The meaning of bit 3 is unknown.
- The audio track volume curve was measured at six points on the MA-5 only; the exact table (and why the MA-7 ignores
  values above about 64) is not known. Polyfon saw the MA-7 follow audio-track volume "not, or only in part"
  (`D:/GitHub/polyfon/docs/channels.md`).
- A volume event on audio channel 1 changed the MA-5's level (section 2.3). Not understood; writers avoid it.
- Waves of 20 ms or less behave differently on the MA-5 and MA-7 emulators (section 2.3); what a handset does is unknown.
- Stream velocity curves (20 log for MA-3 content, 40 log for MA-5/MA-7) and the +12 dB stream gain are read, not measured.
- The meaning of CNTI option `M2:` that WSC-MA2 and ATS-MA2 write (value 0x00 or 0x02) belongs to [smaf-container.md](smaf-container.md) and is not explained here.
- SPM3 type byte 0x10 (section 6): probably the ATR format code; not confirmed.
