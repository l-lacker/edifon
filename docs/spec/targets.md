# What each chip can do: limits of a SMAF file for MA-1, MA-2, MA-3, MA-5 and MA-7

This is the specification behind `src/core/target.h`. Every number in `TargetLimits` is in a table here and is pinned by
`tests/core/test_target.cpp`; change the two together. The numbers come from Yamaha's authoring tool manuals and
content guidelines, which this file cites by short name and page marker. Nothing in it was measured on the emulator.

## 1. Conventions

### 1.1 How facts are marked

| Mark | Meaning |
| --- | --- |
| (read: SHORT p.N) | stated in that document at the page marker "===== page N =====" of its text file (the marker is the PDF page, which can differ from the printed page number) |
| derived | follows from stated numbers by arithmetic; the derivation is given |
| unknown | no document states it. The code holds kUnknown (-1). Section 8 says what measurement on the emulator would settle it |
| none | the chip lacks the thing, or no guideline or tool of that chip offers it. The code holds 0 |

Where two documents disagree, both values are given. The emulator is the judge ([CONTRIBUTING.md](../../CONTRIBUTING.md)), so every disagreement
is also listed in section 8 as something to measure. Until then the code takes the value of the document that
describes the SMAF (.mmf) edition of the tool and says so in a comment.

### 1.2 Document short names

All paths are relative to `D:/GitHub/edifon-ref/text/`. Page numbers always refer to the text file named here.

| Short | File |
| --- | --- |
| Gl121, Um121 | SMF to SMAF Converter (SSC-MA1)/SSC-MA1-e/SscMA1_Gl121-e.txt, SscMA1_Um121-e.txt (MA-1 converter guideline and manual, version 1.21) |
| Gl100_e, um132_e | SMAF Authoring Tool/ATS-MA2-SMAF/ATS-MA2-SMAF-132-e/Doc/atsma2_Gl100_e.txt, atsma2_um132_e.txt (MA-2 SMAF edition guideline and manual) |
| p_Gl100_e, p_Um101_e | .../ATS-MA2-SMAF/ATS-MA2-P-131-e/Doc/atsma2p_Gl100_e.txt, atsma2p_Um101_e.txt (MA-2 P edition) |
| n_Gl, n_Um | .../ATS-MA2-SMAF/ATS-MA2-N-j/Doc/atsma2n_Gl-j.txt, atsma2n_Um-j.txt (MA-2 N edition, Japanese) |
| GL-L, UM-L | .../ATS-MA3-SMAF/ATS-MA3-L-100-e/Doc/ATS-MA3-MLD(L)_GL_100_e.txt, ATS-MA3-L_UM_100_e.txt (MA-3 L edition, writes .mld) |
| GL-N | .../ATS-MA3-SMAF/ATS-MA3-N-120-j/Doc/ATS-MA3-N_GL_135.txt (MA-3 N edition, Japanese) |
| VOLBAL | .../ATS-MA3-SMAF/ATS-MA3-N-120-j/ the file ending "-ATS.txt" whose name begins "MA" (Japanese title "MA volume balance", text in code page 932 that the extraction shows as mojibake) |
| GL3 | .../ATS-MA5-SMAF/ATS-MA5-SMAF-D140-e/Doc/ATS-MA3-SMAF_GL_160_e.txt (MA-3 SMAF content guideline) |
| GL5, UM5, INT5 | .../ATS-MA5-SMAF/ATS-MA5-SMAF-D140-e/Doc/ATS-MA5-SMAF_GL_140_HV_e.txt, ATS-MA5-SMAF_UM_140_HV_e.txt, ATS-MA5-SMAF_INT_140_e.txt (MA-5 SMAF edition) |
| STM | .../ATS-MA5-SMAF-D140-e/Doc/SimpleProcedure/StreamPCM_Assign.txt |
| UM7, GL7 | .../ATS-MA7-SMAF/ATS-MA7-SMAF-D160-e/Doc/ATS-MA7-SMAF_SMFMulti_UM_160_e.txt, ATS-MA7_SMAF_GL_160_e.txt (MA-7 SMAF edition) |

### 1.3 Units

- Keys are MIDI note numbers with A4 = 69 = 440 Hz, so C4 = 60 (read: GL5 p.10; Um121 p.13).
- A "kB/s" in the stream rules is 1000 bytes per second. Derived: GL7 p.50 gives 14 kHz 4-bit stereo as 14 kB/s, which is
  14000 bytes per second at one byte per sample frame.
- Time base is the length of one tick of the file's own sequence (SMAF stores durations in these units, not in tempo).

## 2. MA-1

The MA-1 is documented only through the converter SSC-MA1 (version 1.21, 2001). The documents describe the input
rules of that converter, not an authoring environment, so most limits of the later chips are unknown.

| Item | Value | Source |
| --- | --- | --- |
| MIDI channels | 4 (the converter takes four chosen channels of the SMF and ignores others) | (read: Gl121 p.3; Um121 p.10) |
| Notes at once | 4 tones, monophonic per channel | (read: Gl121 p.3) |
| Voice types | unknown (the documents speak of "tones" with parameters per tone and GM numbers 0 to 127) | unknown |
| Keys | each tone sounds a fixed three octave window: C#2-C5, C#3-C6, C#4-C7 or C#5-C8; overall C#2 to C8, which is keys 37 to 108 with A4 = 69 | (read: Um121 p.10, p.13; Gl121 p.3); the key numbers are derived |
| Out of range notes | Um121 p.10: the SMAF is made and a warning shown. Gl121 p.3: they are replaced by rests. Not reconciled | disagreement |
| Drum keys, stream | unknown | unknown |
| Time base | SMAF allows 1, 2, 4 or 5 ms; the converter writes 4 ms after quantising the SMF to 24 ticks per quarter note | (read: Gl121 p.4) |
| Tempo | no tempo in the file; a tempo register value 4 to 242 stands for 80 tempi from 437 down to 9 quarter notes per minute, and the converter picks the nearest | (read: Um121 p.19; Gl121 p.4) |
| Velocity | none: note on with velocity 1 or more is a note on; recommended 127 | (read: Um121 p.10; Gl121 p.5) |
| Channel volume | one value per channel, taken from CC 7 before the first note through a 0.75 dB table (127..125 is 0 dB, down to the lowest row of Um121 p.17-18); 127 when absent; it cannot change during the song | (read: Gl121 p.5; Um121 p.17-18) |
| Modulation | CC 1: 0 to 63 vibrato off, 64 to 127 on | (read: Gl121 p.5) |
| Program change | only the first per channel, moved to tick 0 | (read: Gl121 p.5) |
| Pan, expression, pitch bend, aftertouch | not converted | (read: Um121 p.12) |
| File size | the guideline says the SMAF is about half the SMF; no limit is stated | unknown |
| Voice memory, wave memory | unknown | unknown |
| Effects, 3D, HV, AL | none | none |

## 3. MA-2

Documents: the SMAF edition (version 1.3.2), and the P and N handset editions that write .mld. The numbers below are
the SMAF edition's; Section 7 lists where P and N differ.

### 3.1 Capacity

| Item | Value | Source |
| --- | --- | --- |
| MIDI channels | 16, each needs a Channel Reserve (CC 55) | (read: Gl100_e p.4) |
| FM notes at once | 16 (all 2 operator); fewer with 4 operator voices | (read: Gl100_e p.4) |
| Operators | 4 operator and 2 operator notes together use at most 32 operators; at most 8 notes of 4 operators | (read: um132_e p.56) |
| Voice types | FM of 2 and 4 operators; ADPCM voices on the drum channel | (read: um132_e p.65-66) |
| ADPCM | one ADPCM sound at once (notes of different ADPCM voices must not overlap); 4-bit mono; 4 kHz or 8 kHz, never both in one file; at most 32 voices | (read: um132_e p.64-66; Gl100_e p.12) |
| Voice memory, ADPCM memory | unknown. Only SVL_e p.5 warns that the sum of ADPCM sizes may exceed the "storage capacity of MA-2AS" with no number | unknown |
| Stream bandwidth | unknown | unknown |

### 3.2 Keys, time, size

| Item | Value | Source |
| --- | --- | --- |
| Melody keys | 13 to 108 | (read: Gl100_e p.8) |
| FM drum keys | 13 to 91 | (read: Gl100_e p.8) |
| ADPCM keys | 0 to 12 and 92 to 127 | (read: Gl100_e p.8) |
| Time base | 4, 5, 10 or 20 ms, default 4 | (read: Gl100_e p.11) |
| Gate time | 1 to 16511 time base units (66.044 s at 4 ms). The ADPCM edit dialog says 16510 | (read: Gl100_e p.11; um132_e p.54, p.60) |
| Tempo | tempo changes are supported; no range is stated | unknown |
| Total length, file size | not stated for the SMAF edition (the P edition gives "about 10 KB as a rough standard", p_Gl100_e p.6) | unknown |
| Event density | no rule | unknown |

### 3.3 MIDI events honoured (Gl100_e)

| Event | Rule | Source |
| --- | --- | --- |
| Channel Reserve CC 55 | required at the start of each used channel; normal channel: MA-2 channels reserved (1 is mono with slur); drum channel: number of different notes used | (read: Gl100_e p.4-5) |
| Bank select | MSB 122 normal (LSB 0 to 9), MSB 123 drum (LSB 0) | (read: Gl100_e p.5) |
| Program change | normal 0 to 127, drum 0 to 9; none while the channel sounds; the operator count must not change | (read: Gl100_e p.5) |
| Channel volume CC 7 | 0 to 127 in 32 steps of four, default 99 (-4.34 dB); 124 to 127 is 0 dB | (read: Gl100_e p.6) |
| Modulation CC 1 | five levels (0 off; 1-31 voice setting; 32-63, 64-95, 96-127 add 1, 2, 3 to the vibrato depth) | (read: Gl100_e p.6) |
| Pan CC 10 | 0 to 127, default 64 | (read: Gl100_e p.7) |
| Note on | velocity becomes Expression steps through the volume table; ignored on ADPCM | (read: Gl100_e p.8-9) |
| Pitch bend, RPN 0/0 | not on drum channels; sensitivity 0 to 24 semitones, default 2 | (read: Gl100_e p.9) |
| Tempo, text (XF), cue points START and STOP | honoured | (read: Gl100_e p.9-10) |
| Other controllers, aftertouch | refused as errors | (read: um132_e p.58-59) |

### 3.4 Timing rules

| Rule | Value | Source |
| --- | --- | --- |
| Between ADPCM events | at least 1 time base unit | (read: Gl100_e p.12) |
| ADPCM note off to the next note on | at least 2 time base units | (read: Gl100_e p.12) |
| START and the next ADPCM event | 2 units in the SMAF guideline, 1 unit in the P and N guidelines | (read: Gl100_e p.13; p_Gl100_e p.20; n_Gl p.18) |
| Volume to note gap in ms | none stated | unknown |

### 3.5 Lamp and motor

LED and vibration follow one chosen MA-2 channel (vibration 1 to 12, LED 1 to 12 or the ADPCM channel); notes with
pitch bend on that channel give no effect (read: Gl100_e p.14; um132_e p.15). Which MIDI channel lands on which chip
channel depends on the Channel Reserve values (read: p_Gl100_e p.17-18). Effects, 3D, HV, AL: none.

## 4. MA-3

SMAF numbers come from the MA-3 SMAF guideline GL3 and from the MA-5 authoring tool's MA-3 mode (UM5). The L edition
(.mld) documents are cited where GL3 is silent and marked.

### 4.1 Capacity by mode

| Mode | FM | Sampled | Stream | Total (UM5) | 4 operator notes | Source |
| --- | --- | --- | --- | --- | --- | --- |
| FM16 (mode 0) | 16, of 2 or 4 operators | 8 | 2 | 26 | up to 16 | (read: UM5 p.7; GL3 p.6) |
| FM32 (mode 1) | 32, of 2 operators | 8 | 2 | 42 | none | (read: UM5 p.7; GL3 p.6) |

GL3 p.6 counts 24 (FM16) and 40 (FM32) because it leaves out the streams. MIDI channels: 16 (read: GL-L p.6). The .mld
editions pack them into 4 tracks of 4 channels without gaps (read: GL-L p.6). Overflow silences the earlier notes in
favour of later ones (read: GL5 p.7).

### 4.2 Memory and voices

| Item | Value | Source |
| --- | --- | --- |
| Voice memory | 8176 bytes (error and blinking bar above it) | (read: UM5 p.21; UM-L p.24) |
| FM 2 operator voice | 16 bytes | (read: UM5 p.21) |
| FM 4 operator voice | 30 bytes | (read: UM5 p.21) |
| PCM voice | 14 bytes | (read: UM5 p.21) |
| PCM wave | data bytes, plus 1 if odd, once per wave | (read: UM5 p.21) |
| User FM waveform | 2048 bytes per waveform | (read: UM5 p.21) |
| Stream reserve | 0, 1024 or 2048 bytes for 0, 1 or 2 streams reserved | (read: UM5 p.21) |
| Voices in one song | 128 | (read: UM5 p.47) |
| PCM waves in a voice list | 128 | (read: UM5 p.91) |
| PCM waves in the voice assign map | 32 (L edition) | (read: UM-L p.79) |

### 4.3 Streams

| Item | Value | Source |
| --- | --- | --- |
| Waves registered | 32 | (read: UM5 p.50) |
| At once | 2 (the reserve 0, 1 or 2 sets how many may sound) | (read: UM5 p.7, p.21) |
| Bandwidth of all sounding waves | 8 kB/s (8000 bytes per second) | (read: GL3 p.27; GL3 p.4) |
| Formats | mono 4-bit ADPCM (4 to 16 kHz) and mono 8-bit PCM (4 to 8 kHz); no stereo | (read: UM5 p.51; GL5 p.6) |
| Disagreement | the L edition refuses 8-bit PCM streams when saving ("8bit PCM stream Audio exist"), while GL3 p.27 allows them with the advice to check by ear | (read: UM-L p.78; GL3 p.27) |
| Lowest rate | 4000 Hz | (read: UM5 p.51; UM-L p.79) |
| Highest rate | derived from the bandwidth: ADPCM 16000, PCM8 8000; agrees with the documents | derived |

### 4.4 Notes, time, size

| Item | Value | Source |
| --- | --- | --- |
| Melody keys | 0 to 114; 115 to 127 are dropped (the L edition plays 21 to 114 and ignores 0 to 20) | (read: GL3 p.8; GL-L p.9) |
| Drum keys | 13 to 91 | (read: UM-L p.49) |
| Stream keys | 0 to 12 and 92 to 110 on a drum channel (bank MSB 125) | (read: GL3 p.8) |
| Time base | 4, 5, 10 or 20 ms at conversion; the .mld editions fix 48 ticks per quarter note | (read: GL3 p.6; GL-L p.7) |
| Tempo | 10 to 1000 quarter notes per minute, default 120 (the L edition: 20 to 255). The tool cannot change the tempo after the import | (read: GL3 p.6; GL-L p.7) |
| Total length | more than 20 ms; the upper limit is not stated for MA-3 | (read: GL3 p.31); upper unknown |
| File size | 256000 bytes | (read: GL3 p.31) |
| Event density | average 500 bytes/s, instantaneous 1000 bytes/s; the tool refuses to save above them | (read: GL-L p.25; UM-L p.77) |
| Cost of an event | note on plus note off 6, control change 3, program change 2, pitch bend 3, system exclusive data bytes plus 2 | (read: UM-L p.27) |
| Density window | unknown for MA-3 (the MA-5 tool offers 0.1 to 2.0 s) | unknown |

### 4.5 MIDI events honoured (GL-L, the .mld guideline; GL3 lists the same events, not compared one by one)

| Event | Range and default | Rule | Source |
| --- | --- | --- | --- |
| Note on, off | keys as 4.4; velocity 1 to 127; note off velocity ignored | notes of about 10 ms or less may not sound; same note overlapping in a channel is tied | (read: GL-L p.9-10) |
| Program change | 0 to 127, default 0 | not while the channel sounds | (read: GL-L p.10) |
| Bank select | MSB 124 normal, 125 drum or stream; LSB 0 to 127; default 0/0 | 124 LSB 0 is the preset, LSB 1 to 9 user voices | (read: GL-L p.11) |
| Modulation | 0 off; 1-31 x1; 32-63 x2; 64-95 x4; 96-127 x8 of the voice's vibrato depth; default 0 | invalid on stream and drum notes | (read: GL-L p.12) |
| Channel volume | default 100; gain 20 log(v^2/127^2) | invalid on drum and stream notes | (read: GL-L p.13) |
| Pan | default 64; L = 20 log cos(pi/2 v/127), R = 20 log sin(pi/2 v/127) | valid for streams | (read: GL-L p.13) |
| Expression | default 127; same formula as volume | | (read: GL-L p.14) |
| Hold 1 | 0 to 63 off, 64 to 127 on; default 0 | the voice needs SUS; hold on at least 10 ms before the note off | (read: GL-L p.14) |
| Pitch bend sensitivity | RPN 0/0, 0 to 24 semitones, default 2 | | (read: GL-L p.15) |
| Mono mode on | CC 126 | notes within 1.5 ms of each other count as simultaneous | (read: GL-L p.16) |
| Tempo | 20 to 255 in the L edition, default 120 | | (read: GL-L p.7, p.17) |
| Cue points START, STOP; markers Q00, Q0F | one pair | data after STOP is ignored | (read: GL-L p.17-18) |
| Master volume | SysEx 7F 7F 04 01, default 100 | raise it to the loudest level that does not clip | (read: GL-L p.19) |
| Stream wave pan, stream count | SysEx; pronunciation number 0 to 2 | | (read: GL-L p.20) |
| Everything else | ignored | | (read: GL-L p.8) |

### 4.6 Level and timing rules

| Rule | Value | Source |
| --- | --- | --- |
| Velocity curve (FM and sampled) | 20 log(v/127) dB | (read: VOLBAL p.4, p.7; GL5 p.6) |
| Stream velocity curve | 20 log (SMAF/MA-3) | (read: VOLBAL p.7) |
| Sampled and stream voices | sound 12 dB louder than FM; done in software, so master volume plus velocity above -12 dB saturates | (read: VOLBAL p.4) |
| Master volume, channel volume, expression, pan defaults | 100, 100, 127, 64 | (read: GL-L p.13-14, p.19) |
| Volume, pan or expression before a note | no change within 22 ms before a note | (read: GL3 p.28; GL-L p.22) |
| Damper | hold on at least 10 ms before the note off | (read: GL-L p.14) |
| Mono simultaneity | 1.5 ms | (read: GL-L p.16) |

### 4.7 Lamp and motor, effects

Vibration and LED are flags per MIDI channel (the channel status event, "FF 7F 14 43 02 00 04" followed by 16 values
0 to 3: bit 0 LED, bit 1 vibration), one LED (read: GL-N p.23; GL5 p.23). Effects, 3D, HV, AL: none.

## 5. MA-5

SMAF numbers come from the MA-5 SMAF edition (UM5, GL5). The L, S and N editions write .mld; Section 7 lists their
differences.

### 5.1 Capacity by mode

| Mode | FM | Sampled | Stream | HV | Total | With one AL note: FM, sampled | 4 operator | Source |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| FM16 (mode 0) | 16 | 16 | 2 | 1 | 35 | 15, 15 (total 34) | up to 16 | (read: UM5 p.7; GL5 p.7-8) |
| FM32 (mode 1) | 32 | 16 | 2 | 1 | 51 | 31, 15 (total 50) | none | (read: UM5 p.7; GL5 p.7-8) |
| ALL64 (mode 2) | 32 | 32 | 0 | 0 | 64 | AL not usable | none | (read: UM5 p.7; GL5 p.6) |

AL voices (analog-style filter): at most one sounding, at most 16 defined per song, mono channel only (read: GL5 p.11,
p.29). In ALL64 mode streams, AL, HV and All Note Off are not usable (read: GL5 p.6, p.36). HV and AL channels act as mono
(read: GL5 p.24). 16 MIDI channels (read: GL5 p.8).

### 5.2 Memory and voices

| Item | Value | Source |
| --- | --- | --- |
| Voice memory | 8192 bytes | (read: UM5 p.21) |
| Voice parameters | FM 2 operator 16, FM 4 operator 30, PCM 14; AL plus FM 2 operator 16, plus FM 4 operator 30, plus PCM 14, plus noise 14 | (read: UM5 p.21) |
| PCM wave, user FM waveform, stream reserve | as MA-3: data bytes plus 1 if odd; 2048; 0, 1024, 2048 | (read: UM5 p.21) |
| Voices in one song | 128 (more cannot be read) | (read: UM5 p.47) |
| PCM waves in a voice list | 128; wave ID 127 is refused | (read: UM5 p.91) |
| HV scripts per song | 64 (IDs 0 to 63) | (read: UM5 p.54) |
| HV extend voices | 16; HV voice list 10 banks of 128 | (read: UM5 p.53, p.43) |
| HV clause | 100 bytes | (read: UM5 p.92; HV script limit 2147483647 bytes in GL5 p.30) |
| Karaoke | 16 scoring sections; option data 65533 bytes (UM5 p.40 says 64 KB; the error text says 65533) | (read: UM5 p.31, p.92) |

### 5.3 Streams

| Item | Value | Source |
| --- | --- | --- |
| Waves | 32; two at once; stereo wave counts as one (UM5 p.51), but an error message suggests two ID slots (UM5 p.91): unresolved | (read: UM5 p.50-51, p.91) |
| Bandwidth | 12 kB/s (12000 bytes per second); the error text on UM5 p.89 says 8 kB/s | (read: GL5 p.29; UM5 p.26; UM5 p.89) |
| Formats | mono and stereo, stored as 4-bit ADPCM (from 16-bit sources) or 8-bit PCM | (read: UM5 p.51) |
| Rates | UM5 p.51: mono 8-bit 4 to 8 (12 in MA-5 mode) kHz, mono 16-bit source 4 to 16 (24) kHz, stereo 8-bit 4 to 8 (STM p.1: 6) kHz, stereo 16-bit 4 to 8 (12) kHz; the error list says stereo 8-bit must be exactly 4 kHz. Derived from 12000 B/s: PCM8 mono 12000, ADPCM mono 24000, ADPCM stereo 12000, PCM8 stereo 6000 | (read: UM5 p.51, p.91; STM p.1); derived |
| Cost per wave | 4-bit mono Fs/2, 8-bit mono Fs, 4-bit stereo Fs, 8-bit stereo 2 Fs bytes per second; overlapping waves are summed | (read: GL5 p.29) |

### 5.4 Notes, time, size

| Item | Value | Source |
| --- | --- | --- |
| Melody keys | 0 to 114; 115 to 127 dropped with a warning (the L edition: 21 to 114) | (read: GL5 p.10; UM5 p.93) |
| Drum keys | 13 to 91 (bank MSB 125, program 0 and 1 are the presets) | (read: UM5 p.94) |
| Stream keys | 0 to 12 and 92 to 110 | (read: GL5 p.10) |
| HV keys | 0 to 63, the key is the script ID | (read: GL5 p.10) |
| Time base | 4, 5, 10 or 20 ms in the guideline; the manual shows no field to choose it | (read: GL5 p.8; UM5 p.19) |
| Tempo | 10 to 1000 quarter notes per minute, default 120 | (read: GL5 p.8) |
| Total length | 20 ms or less is an error; at most 2,000,000 ms | (read: UM5 p.89; GL5 p.35) |
| File size | 256000 bytes | (read: UM5 p.89) |
| Event density | average 500, instantaneous 1000 bytes/s; no saving above | (read: GL5 p.32; UM5 p.89) |
| Density window | 0.1, 0.2, 0.5, 1.0, 1.5 or 2.0 s | (read: UM5 p.63) |
| Path, name | 260 bytes, 59 bytes without extension | (read: UM5 p.89) |

### 5.5 MIDI events honoured (GL5 p.9-28)

| Event | Range and default | Rule | Source |
| --- | --- | --- | --- |
| Note on, off | keys as 5.4; velocity 0 is note off; same note overlapping is not guaranteed; simultaneous notes are staggered by about 115 microseconds | HV channel: key = script ID, note off ignored | (read: GL5 p.10-11) |
| Program change | 0 to 127, default 0 | ignored on HV channels; not while sounding | (read: GL5 p.11) |
| Bank select | MSB 124 (LSB 0 preset, 1 to 9 user; 10 to 127 becomes 1), MSB 125 (program 0 and 1 preset, 2 to 9 user, 10 and up becomes 2); 122 and 123 are mapped to 124 and 125; channel 10 without bank select is drum | | (read: GL5 p.12-13) |
| Modulation | as MA-3 | invalid on stream and HV | (read: GL5 p.14) |
| Channel volume | default 100; 20 log(v^2/127^2) | valid on HV | (read: GL5 p.14) |
| Pan | default 64; cos and sin law | valid on stream and HV | (read: GL5 p.15) |
| Expression | default 127 | | (read: GL5 p.15) |
| Hold 1 | 0 to 63 off, 64 to 127 on | not on stream, AL filter or HV; not on the tick of a note off | (read: GL5 p.16) |
| Filter resonance CC 71, brightness CC 74 | default 64, relative | AL voices | (read: GL5 p.16-17) |
| RPN 0/0 pitch bend sensitivity | 0 to 24, default 2 | | (read: GL5 p.18) |
| All sound off, reset all controllers, all note off | | reset before START; all note off unreliable in ALL64 | (read: GL5 p.18-19, p.36) |
| Mono mode on | only before the first note | | (read: GL5 p.20) |
| Pitch bend | centre 0/64 | invalid on stream | (read: GL5 p.20) |
| Tempo | 10 to 1000, default 120 | cannot be changed after the import | (read: GL5 p.8, p.21) |
| Text (XF), copyright, cue points START and STOP | | one START and STOP pair | (read: GL5 p.21-22) |
| Channel status (lamp, motor), AL channel, HV channel, karaoke channels and sections, rehearsal marks | meta events | AL and HV at tick 0 | (read: GL5 p.23-25) |
| Master volume | default 100 | | (read: GL5 p.26) |
| Stream wave pan, user event | stream wave 1 to 32; user event 0 to 15 | user events at least 100 ms apart | (read: GL5 p.27-28) |

### 5.6 Level and timing rules

| Rule | Value | Source |
| --- | --- | --- |
| Velocity curve | 40 log(v/127) dB for FM, sampled and stream | (read: GL5 p.6, p.10; VOLBAL p.7) |
| Sampled and stream voices | 12 dB louder than FM, done in the chip, no limit on velocity | (read: VOLBAL p.4) |
| Volume, pan or expression before a note | no change within 22 ms before a note | (read: GL5 p.32) |
| HV notes | at least 100 ms apart | (read: GL5 p.30; UM5 p.89) |
| User events | at least 100 ms apart | (read: GL5 p.27) |

Lamp and motor: flags per channel; LED blink 4 to 18 Hz and motor blink as set in the tool are preview settings and are
not saved (read: UM5 p.23). Effects, 3D: none.

## 6. MA-7

SMAF edition, version 1.6 (UM7, GL7).

### 6.1 Capacity

| Item | Value | Source |
| --- | --- | --- |
| MIDI channels | 16, plus 16 audio tracks of which at most 2 sound at once | (read: GL7 p.10) |
| Notes at once | FM 32 plus sampled 32 plus audio 2 plus HV 1; no total is printed | (read: UM7 p.8) |
| Voice types | FM of 2 and 4 operators (algorithms 0 to 7), PCM with up to 5 multibank blocks (at most 8 multibank voices), HV; a filter in every voice; no AL voices | (read: UM7 p.7-8; GL7 p.8) |
| Voices in one song | 128 as shown in the tool | (read: UM7 p.46) |
| Wave IDs | 0 to 127 | (read: UM7 p.32) |
| Voice memory | 16,382 bytes; a wave used by several voices counts once; playback and saving stop above it | (read: UM7 p.22) |
| Voice parameter bytes | the table prints 22 and 38 (2 operator FM), 42 and 58 (4 operator FM), 14, 40, 30, 40 (PCM; "without PEG", "with PEG", "without PEG", "with PEG") with the second column otherwise empty in the PDF. Which row applies to which voice is not stated; the code gives min and max | (read: UM7 p.22, checked on the PDF image) |
| User FM waveform | 2048 bytes | (read: UM7 p.22) |
| Stream reserve | none: audio memory is no longer shared with voice parameters | (read: GL7 p.9) |

### 6.2 Audio waves

| Item | Value | Source |
| --- | --- | --- |
| Waves | 32 audio IDs; note keys 0 to 12 and 92 to 110 | (read: UM7 p.49; GL7 p.22) |
| Bandwidth | 24 kB/s in total for overlapping waves (24000 bytes per second) | (read: UM7 p.50; GL7 p.50) |
| Rates, bytes per second | ADPCM mono 4000 to 48000 (Fs/2); PCM8 mono 4000 to 24000 (Fs); PCM16 mono 4000 to 12000 (2 Fs); ADPCM stereo 4000 to 24000 (Fs); PCM8 stereo 4000 to 12000 (2 Fs); PCM16 stereo 4000 to 6000 (4 Fs) | (read: GL7 p.50) |
| Example | 14 kHz ADPCM stereo (14 kB/s) with 12 kHz PCM8 mono (12 kB/s) is 26 kB/s and cannot be saved | (read: GL7 p.50) |

### 6.3 Notes, time, size

| Item | Value | Source |
| --- | --- | --- |
| Melody keys | 0 to 114; 115 and up deleted | (read: GL7 p.22) |
| Drum keys | 13 to 91 | (read: GL7 p.22) |
| HV keys | 0 to 63 | (read: GL7 p.22) |
| Time base | fixed 4 ms | (read: UM7 p.9) |
| Tempo | UM7 p.9 gives the range 5B 8D 80 (10 quarter notes per minute, computed) to 00 EA 60 (1000); GL7 p.10 says "quarter notes of 4". The code takes 10; default 120 | (read: UM7 p.9; GL7 p.10) |
| Total length | 20 ms to 2000 s; outside it the tool refuses to convert (whether 20 ms itself is inside is not said) | (read: GL7 p.52) |
| File size | "up to 2 Bytes" is a misprint for 2 MBytes; above 2 MBytes a file may not play; the unit of MB is not defined | (read: GL7 p.52); the code holds unknown |
| Event density | average 500, instantaneous 1000 bytes/s; no saving above; window 0.1, 0.2, 0.5, 1.0, 1.5 or 2.0 s | (read: UM7 p.23, p.79; GL7 p.52) |
| Cost of an event | note on 3 plus note off 3, control change 3, program change 2, pitch bend 3, system exclusive data bytes plus 2 | (read: GL7 p.52) |

### 6.4 MIDI events (GL7 p.21-41)

| Event | Range, default, formula | Source |
| --- | --- | --- |
| Velocity | 40 log(v/127) dB; 1 is mute | (read: GL7 p.22) |
| Bank select | channel 10 starts as MSB 125 LSB 0, other channels MSB 124 LSB 1 | (read: GL7 p.24) |
| Modulation | 0 off; 1-31 x1; 32-63 x2; 64-95 x4; 96-127 x8; not on audio or HV | (read: GL7 p.26) |
| Channel volume | default 100; 40 log(v/127); not on audio | (read: GL7 p.26) |
| Pan | default 64; cos and sin law | (read: GL7 p.27) |
| Expression | default 127; 40 log(v/127) | (read: GL7 p.27) |
| Reverb, chorus, dry send | dry 127, reverb 40, chorus 0; percent is v/127 | (read: GL7 p.29) |
| RPN 0/0, 0/1, 0/2 | bend sensitivity 0 to 24 (default 2), fine tune, coarse tune (-64 to +63 semitones); sum with master tune and bend limited to +-3 octaves | (read: GL7 p.30-31) |
| Mono mode on | only before the first note | (read: GL7 p.33) |
| Master volume | default 100; 40 log10(hh/127) | (read: GL7 p.40) |

### 6.5 Timing rules

| Rule | Value | Source |
| --- | --- | --- |
| Volume event on the time of a note | forbidden; no number is given | (read: GL7 p.51); unknown |
| HV notes | at least 100 ms apart | (read: GL7 p.49) |
| Effect change | send level 0, change after 50 ms, no sound for 50 ms after it; changes of one effect at least 20 ms apart | (read: GL7 p.46) |
| 3D | position update every 20 ms; changes of one image at least 20 ms apart | (read: GL7 p.47) |

### 6.6 Lamp, effects, 3D

| Item | Value | Source |
| --- | --- | --- |
| Lamp and motor | track status per track: KS, VS (motor), LED with three colour bits | (read: UM7 p.53; GL7 p.37) |
| Effects | two blocks, SFX1 (reverb type) and SFX2 (chorus type), 32 parameters each | (read: GL7 p.42) |
| 3D | 4 virtual sources, 64 library patterns, at most 256 points per pattern | (read: UM7 p.7, p.36, p.68) |
| Karaoke | 16 scoring sections; option data 1 to 65533 bytes | (read: GL7 p.39; UM7 p.54) |
| HV | 64 scripts per song, 640 in the library; clause 100 bytes | (read: UM7 p.52; GL7 p.49) |

## 7. Edition differences (.mld files)

| Edition | Difference | Source |
| --- | --- | --- |
| MA-2 P | melody keys 21 to 108, FM drum keys 24 to 84, master volume SysEx default 127, about 10 KB as a rough size | (read: p_Gl100_e p.5-6, p.12-13) |
| MA-2 N | 2 operator voices only, 31 ADPCM voices, ADPCM sequence data about 150 bytes, drum keys 24 to 84 (85 to 91 unusable) | (read: n_Um p.44-46; n_Gl p.10) |
| MA-3 L and N | .mld: 48 ticks per quarter note, 4 tracks of 4 channels, melody keys 21 to 114, tempo 20 to 255; the N edition adds channel status, stream pairs and user events | (read: GL-L p.6-9, p.17; GL-N p.9-26) |
| MA-5 L and S | .mld; stream rate table 4 to 24 kHz mono against error texts of 16 kHz; Code Type UTF-8 only in S | (read: ATS-MA5-L_UM_230_e p.37, p.73; ATS-MA5-S_UM_231_e p.42) |
| MA-5 N | adds HV for N900 (the manual) or N900 and N506 (the guideline) | (read: ATS-MA5-N_UM_230 p.56; ATS-MA5-N_Gl_230 p.7) |

The handset editions' numbers are not used by the code; a future exporter for .mld needs its own table.

## 8. What is not known and how to settle it

| Unknown or disputed | Settled by |
| --- | --- |
| MA-1: voice types, drum and stream keys, file size, memory | render MA-1 files through the MA-1 to MA-5 emulator: notes outside the windows, files of growing size |
| MA-2: voice memory, ADPCM memory, stream bandwidth | load ever more and larger ADPCM voices into a file and render until the emulator refuses or goes silent |
| MA-2: tempo range, file size, density | render files near the edge; compare with the length reported by the emulator |
| MA-3: upper total length | convert and render a file longer than 2,000,000 ms |
| MA-3: 8-bit streams (UM5 allows, UM-L refuses) | render a SMAF with an 8-bit stream |
| MA-5: stereo 8-bit stream rate (8, 6 or 4 kHz), stream bandwidth 12 or 8 kB/s | render streams at and above the candidate limits |
| MA-7: voice parameter bytes (which of two rows per kind) | add one voice of each kind and read the emulator's memory use, or load a file that is exactly at the limit |
| MA-7: gap between a volume event and a note; stream velocity curve | render with gaps of 5 to 50 ms and compare the attack; render a stream at several velocities |
| MA-7: minimum tempo (10 or 4), file size, whether 20 ms length is allowed | render with the extreme tempo bytes; build files of 2,000,000 and 2,097,152 bytes |
| MA-7: voices per song (128) | load 129 voices |
| Time base in the MA-5 tool (documented, no field) | write a SMAF with 5, 10, 20 ms and render it |
| Everything flagged "disagreement" above | as in the row of the chip |

## 9. How the code maps to the tables

| Field group | Section |
| --- | --- |
| midiChannels, audioTracks, mldTracks, fmVoices ... totalVoices, alVoices, fourOpVoicesMax, operatorsMax, voiceTypes | capacity tables of sections 2 to 6 |
| voiceMemoryBytes, fmBasicWaveformBytes, voiceParameterBytes, waveformBytes, streamReserveBytes | 4.2, 5.2, 6.1 |
| streamWaves, streamBandwidth, streamRateMin, streamFormats, streamBytesPerSecond, streamMaxRate | 3.1, 4.3, 5.3, 6.2 |
| hv..., karaoke... | 5.2, 6.6 |
| melodyKey..., drumKey..., streamKey..., hvKeyMax, keyPlayable | key rows of 2 to 6 |
| timebaseMask, tempo..., totalLength..., fileSizeMax, gateMaxTicks | time rows |
| density..., eventDensityBytes | density rows |
| velocityCurve ... wtStreamBoostDb | level rules |
| controlToNoteGapMs ... sfxEventSpacingMs | timing rules |
| ledControl, vibrationControl, ledColors, effectUnits, send..., threeD... | lamp, effects and 3D rows |

The channel count the song model uses (core/model/song.cpp, channelCount) equals midiChannels plus audioTracks; a test checks it.
