# Converting between SMAF files and songs

How `core/convert/smaf_import` turns a SMAF file (.mmf) into a Song and `core/convert/smaf_export` turns a Song
into a SMAF file; what the Song keeps of the file through `Song::source`; what is lost on the way; and what the
emulator said about the result. The container and sequence formats are in [smaf-container.md](smaf-container.md)
and [smaf-sequence.md](smaf-sequence.md), the voices in [smaf-voices.md](smaf-voices.md). Status of statements:
**designed** (our own rule), **read** (from the documents named there), **measured** (by the tests named, with the
emulator where it says EMU5 or EMU7: Yamaha's MA-5 and MA-7 engines driven by `engine/`).

## 1. Import: a SMAF file becomes a Song

### 1.1 Which files

Every generation that `smaf::generation` recognises: MA-1 and MA-2 (HandyPhone Standard, format type 0), MA-3
(Mobile Standard, format type 2, or 1 when Huffman-compressed), MA-5 (format 2) and MA-7 (format 3). A file that is
not SMAF is `convert.smaf.not_smaf` (Error); a SMAF Phrase file or one whose generation cannot be told is
`convert.smaf.unsupported` (Error). A file without a score track of its generation (audio or graphics only, or a
damaged track without sequence) imports as an empty song, `convert.smaf.no_score` (Warning), and keeps everything
through the source file (section 3).

### 1.2 Target, time

- `Target::chip` is the generation as Yamaha's libraries tell it (smaf-container.md section 6). `fmMode` is 1
  (32 two-operator voices) for MA-3 contents types with last digit 3, else 0. `compress` is set when the score
  track is format type 1. `timebaseMs` is the D time base of the first score track (4, 5, 10, 20 ms).
- One song tick is one millisecond: the TimeMap's default (480 ticks a quarter at 125 bpm). Every event of the file
  sits exactly on its time; the export divides by the time base again, so nothing moves on a round trip (designed).
  A caller that wants beats applies a tempo after import through `SmafImportOptions::afterImport`, which runs after
  the source snapshot is taken (the place for `detectTempo`/`applyTempo` of `core/convert/tempo_detect.h`).
- One pattern, named after the title (else "Tune"), as long as one pass of the file (smaf-sequence.md section 3),
  played once from the start of the song.

### 1.3 Channels

- MA-1 and MA-2: 16 channels, MTR1..MTR4 holding four each (MA-1: MTR0's four); MA-3 and MA-5: 16; MA-7: 32.
- Starting state (designed, measured): the voice, volume, pan, expression and bend range a channel has before its
  first note become the Channel's `voice`, `volume`, `pan`, `expression`, `bendRange`. That takes events before
  the start point (the engine runs them as set-up, smaf-sequence.md 2.1), events at tick 0 and events at earlier
  ticks than the channel's first note. A change on the same tick as the first note, once playing, stays a lane
  point or voice change: EMU5 sounds it differently from the same change made earlier (section 5.2).
- Voice: bank and program select a song voice where the setup data defines one for them (HandyPhone: bank and
  program of an MA-1/MA-2 voice; Mobile Standard: bank MSB 0x7C, LSB and program), else the preset
  `VoiceRef::preset(msb, lsb, program)` (smaf-voices.md 3.1, 3.4). Without a program change: bank 0, program 0.
- Role: Drums for HandyPhone channels whose voice is a drum voice, Mobile Standard channels on bank MSB 0x7D, and
  channel 10 of a group of 16 unless it plays a song voice or bank 0x7C (smaf-sequence.md 5.4); Speech for the HV
  channel of an `Mthv` chunk; Audio for MA-7 channels 17..32; else Melody.
- Lamp, motor, key control: from the channel status of the track header (Mobile Standard bits LED, vibration, key
  control; HandyPhone bits vibration and key control, the lamp from the contents information option `L2`,
  smaf-sequence.md 1.2).

### 1.4 Events

- Notes: start = tick x D ms, length = gate x G ms. HandyPhone keys from block, key and the channel's octave shift
  (smaf-sequence.md 4.2), velocity 127 (the library's); Mobile Standard velocity as written or the channel's last
  (8n), at least 1. Not imported: notes with gate 0 (not played; `convert.smaf.zero_gate`), notes before the start
  point (`convert.smaf.preroll_notes`), events after the stop point (`convert.smaf.after_stop`); each finding a
  Note with a count.
- HandyPhone channels are monophonic: a note still sounding when the next of its channel starts sounds only until
  then. The notes keep the gate times of the file all the same, so that written back the file is as it was (with the
  notes cut and the octave shifts recomputed, `China1.mmf` rendered differently; with both kept, the same; which of
  the two mattered was not isolated), and the overlaps are counted (`convert.smaf.mono_overlap`, Note).
- Controllers after the starting state become lanes with their MIDI number (volume, pan, expression, modulation and
  any other); RPN 0 (bend range), 1 (fine tune) and 2 (coarse tune) become the lanes 130, 131, 132; pitch bend lane
  128 (Mobile Standard only: HandyPhone bends are ignored by the library and dropped), channel pressure lane 129. Key
  pressure and data entry for other parameters: dropped with `convert.smaf.ignored_events`.
- Program changes after the starting state become voice changes; bank select alone changes nothing.
- Exclusive messages (`F0`, `FF F0`) become RawEvents `F0 body` on the track's first channel, in file order;
  HandyPhone controls the model has no field for and MA-7 `An` events become RawEvents of their own bytes.
- Octave shift and NOP are not events of the Song (the keys already include the shift); the source file keeps them
  (section 3).

### 1.5 Voices and waves

Every message of the setup data (`Mtsu`) is split (`smaf::splitSetup`). Voice messages become Song::voices
(`smaf::decodeVoiceMessage`; one it cannot read becomes a Voice of kind Raw holding its bytes). Every other
message (wave data of wavetable voices, stream reserve, master volume, FM base waves, unknown) is kept in the source
file in its place in the list. Stream waves (`Mtsp`), HV data (`Mthv`) and the audio track stay with their chunks
in the source file (section 3): the Sample type that will hold them belongs to another module.

### 1.6 Contents information

Song::info takes the texts as UTF-8 (title ST, artist AN, composer SW, lyricist WW, arranger AW, copyright CR,
genre CA, vendor VN, carrier CN, management MI, created CD, revised UD): from the text data channel (Mobile
Standard, `OPDA`/`Dch`) first, else the CNTI options. The code type of the text is kept in the source file and used
again on export. HandyPhone copy status sets `copyAllowed` and `saveAllowed`.

### 1.7 Play range

`Song::markers.start` is the start point (HandyPhone and MA-3: MspI `st`; MA-5 and MA-7: `Pro` start tick);
`markers.stop` the stop point (`sp`, also when it is the end of the pass; `Pro` stop when it lies before the end),
else -1. The pattern is as long as the pass; where a note still sounds at its end, or an event sits on its last tick
(the end of a pattern is exclusive), the pattern runs on to the note's end (or one tick past) and `markers.stop` is
the end of the pass.

## 2. Export: a Song becomes a SMAF file

### 2.1 Targets

MA-2, MA-3, MA-5, MA-7 from any song. MA-1 only as the unchanged file a song came from (`convert.smaf.ma1_not_written`,
Error, otherwise). `Target::compress` gives format type 1 on the MA-3 (`convert.smaf.not_compressed` elsewhere).
Contents type: MA-2 0x01, MA-3 0x32 (0x33 when `fmMode` 1), MA-5 0x34, MA-7 0x39. Score tracks: MA-2 MTR1..MTR4
(those with notes; MTR1 always), MA-3 MTR5, MA-5 MTR6, MA-7 MTR7. MA-5 and MA-7 get an `OPDA` with a `Pro`.

### 2.2 Time

The song is flattened (`flatten`); every time goes through the TimeMap to microseconds and to the nearest step of
the time base (`timebaseMs`; one the loaders do not accept becomes 4 ms with `convert.smaf.timebase`). The largest
move is in the report (`largestMoveMicros`) and a Note (`convert.smaf.time_moved`). The end of the pass is the
song's length, at least the last event and more than 20 ms (smaf-sequence.md section 3).

### 2.3 Events

- Starting state: bank and program, volume, pan, expression, bend range at time 0 where they differ from the
  defaults (bank 0 program 0, 100, 64, 127, 2). While a channel's value is the one import found, the events that
  set it in the source file are written instead, each at its time and with its value, also where that is the
  default (`SourceStateEvent`; section 5.2: the times of events count).
- Lanes become controllers (HandyPhone: volume, pan, expression, modulation only; the rest is
  `convert.smaf.dropped`), bend range and tunings RPN sequences, voice changes bank select and program change.
- Notes: Mobile Standard `9n` with velocity. A note of the source file keeps its form: `8n` where it had it and
  the velocity is still the channel's last one (starting at 64, MA-7 100, reset by control 121); EMU5 renders the
  two forms differently in places (section 5.2), so new notes never use `8n`. HandyPhone: block and key in block
  1..12 (keys 0 and 13..15 are "prohibited", read WJ; block 0 key 0 on channel 0 would be the byte 00, which reads
  as a control), with an octave shift event where a key is out of reach of the current shift; gates above 16511 are
  clamped
  (`convert.smaf.gate_clamped`). For the same time base, the source track's octave shifts are written again at
  their ticks and the blocks of the notes fitted to them, and so are its NOPs (a precaution: one NOP removed from
  `China1.mmf` rendered the same, but other events that change nothing do count, section 5.2).
- Order on one tick: raw events, resets, bank and program, RPN, controllers, bend and pressure, notes. Events the
  source file had are then put in its order among the places such events take (`SourceFile::order`, matched by
  tick, channel, kind and values); new events keep the order above (section 5.2: the order counts).
- Markers: a NOP at the start and stop points with the MspI `st`/`sp` pointing at the event after it (HandyPhone,
  MA-3), or the `Pro` start and stop ticks (MA-5, MA-7). While the markers are as imported, `st` and `sp` point
  at the events the source file's points pointed at instead, and the phrase records (`PA`, `PI`, ...) and unknown
  MspI records of the source track are written again, their offsets moved to the same events (a phrase whose event
  is gone is left out with `convert.smaf.dropped`). An offset names the time before its event's duration; where
  events before it are gone, a NOP in front of the event keeps that time. The end: HandyPhone NOPs and the end
  mark; Mobile Standard `FF 2F 00` at the end of the pass.

### 2.4 Setup data and voices

The source file's setup messages in their order (where a track has two `Mtsu`, `Mtsq` or `MspI`, the later one,
as the libraries use it, smaf-container.md 3; also of two tracks of one number), voice messages re-encoded from the
song's voices where these changed; new song voices appended. MA-2 needs a definition for every preset a channel
plays (the chip has no ROM): from `SmafExportOptions::defaultVoice` (the place for `defaultVoices(chip)` of
`core/presets.h`), which is asked per preset; none is `convert.smaf.no_voice` (Error) naming the channel. More
than 16 voices on the MA-2: `convert.smaf.too_many_voices`.

### 2.5 Contents information

In the code type of `SmafExportOptions::codeType`, else the source file's, else the first of Latin-1, Shift-JIS and
UTF-8 that holds every text. A text the code type cannot hold is `convert.smaf.text_code` (Error) and is left out;
nothing is written as garbage. HandyPhone: CNTI options with the lamp option `L2` from the lamp flags. Mobile
Standard: the `Dch` of the code type in `OPDA`. Copy status: HandyPhone from `copyAllowed`/`saveAllowed`; Mobile
Standard 0 ("allowed"), others are `convert.smaf.copy_status` (Note) until the rules are known.

### 2.6 CRC

Every written file ends with the CRC of the bytes before it (smaf-container.md section 8). An unchanged file is
written as it was, CRC included.

## 3. What the source file keeps

`Song::source` (`core/convert/smaf_source.h`) holds the file's bytes and chunk tree, its score tracks (status
bytes, setup messages and which song voice each became, NOP ticks, HandyPhone octave shifts, the events its start,
stop and phrase points name), the code type of its text, the order of all events of the score tracks and the form of
each note (with or without velocity), the events that made each channel's starting state, and the Song import made
of it before any hook ran. All of it serves one purpose: a song that is written again sounds as the file did, also
where it was edited elsewhere.

- **Not edited, written as it was.** For each part (the contents information, OPDA, each score track) export
  encodes what the song would give and what the imported song would give. Equal: the part's original bytes are
  written. Nothing edited: the file itself. No "edited" flag exists; an afterImport hook that changes the tempo but
  not the times of events changes nothing written.
- **Always from the source:** graphics track (GTR), audio track (ATR), master track (MSTR), unknown chunks, the
  sub-chunks of a score track the song does not model (`Mtsp` stream waves, `Mthv` HV), the setup messages that are
  not voices (wave data, stream reserve, master volume), option records without a Song field. They are written
  where they were, also when the song was edited, while the target is the source file's generation. To another
  generation they are left out with `convert.smaf.part_dropped`.
- The project file keeps the source as its bytes (piece `source/smaf`) and imports them again when loading
  (`core/project/project_ext.cpp`), so a project saved and opened still saves unedited parts byte for byte.

Measured (`tests/core/convert/test_smaf_convert.cpp`): opening a file and saving it unchanged gives the identical
file; changing the title changes only the contents information (OPDA for Mobile Standard), the sizes and the CRC;
a song saved to a project and loaded saves the identical file.

## 4. What is lost between formats

- **SMAF to Song:** the byte form of events (long or short HandyPhone controls, number sizes), events after the
  stop point and notes before the start, HandyPhone pitch bend and key pressure (the library ignores them), notes of
  gate 0. Kept in the source file but not editable: NOPs, octave shifts, the order of events on one tick, the note
  forms, and everything in section 3's "always from the source" list. A song edited so that these no longer match
  (other times, another time base, another generation) is written in the exporter's own order and forms.
- **Song to HandyPhone (MA-2):** velocity (the chip plays 127), polyphony per channel (one note), pitch bend,
  pressure, bend range, tunings and controllers other than volume, pan, expression, modulation; voices of other
  chips unless fitted; more than 16 voices.
- **Song to Mobile Standard / MA-7:** patterns and the playlist (flattened), mute and solo, channel names and
  colours, the tempo map (only the times survive), copy rules other than "allowed".
- **Between SMAF and MIDI** (smaf-to-midi, midi-to-smaf): MIDI has no song voices
  (`convert.smf.song_voice_not_written`), no lamp, motor or key control flags and no start and stop points; see
  `smf_export.h` and `smf_import.h`.

## 5. Emulator results

Measured 2026-12-14 with `tests/core/convert/test_smaf_convert_corpus.cpp` (EDIFON_LONG_TESTS=1 for every file) on
the 1,262 corpus files (941 distinct) of the demo collection and Yamaha's tools, with the MA-5 engine first and the
MA-7 engine for what the MA-5 engine refuses, as `edifon-cli render` does. "Renders the same" means the same line as
the reference renderer's for the first 15 seconds: blocks, end, engine length, FNV and weighted sums of the PCM,
lamp and motor block counts (tests/engine/engine_test_support.h `renderLine`).

### 5.1 Results

| Check | Result |
| --- | --- |
| Opened as songs | 1,221 of 1,262; 41 not: 35 SMAF Phrase files, 4 of no known generation, 2 not SMAF |
| Saved unchanged: identical bytes | MA-1 23/23, MA-2 296/296, MA-3 740/740, MA-5 154/154, MA-7 8/8 |
| Saved re-encoded (`reencode`), opened again: the same song | MA-2 294/296, MA-3 737/740, MA-5 154/154, MA-7 8/8 (MA-1 is not re-encoded) |
| Re-encoded, rendered for 15 s: the same as the original | 808 of the 809 distinct files the engines play; 0 refused |
| A MIDI tune (4 s, three channels) converted for MA-2, MA-3, MA-3 compressed, MA-5, MA-7 | all load; engine length 4,000 ms = the song's; 300 of 300 blocks (3 s) not silent |

The misses, each a damaged or invalid test file of Yamaha's MA-3 middleware set (the corpus test counts files with a
Warning on import or re-encoding apart for this reason):

- `size21.mmf` renders differently: its `Mwa` chunk declares one byte more than the file holds
  (`smaf.chunk_overrun`); written afresh the chunk is whole, and the file then renders exactly like its undamaged
  sibling `multi07.mmf`.
- `Tb_01ms.mmf`, `Tb_02ms.mmf`: time bases of 1 and 2 ms, which the loaders refuse; re-encoded with 4 ms
  (`convert.smaf.timebase`).
- `size16.mmf` (two copies): an empty `Mtsq`; a written track needs a sequence, so it gets a minimal one.
- `multi12.mmf`: its later `Mtsq` (the one the libraries use) is 8 bytes of no events; the engines refuse the
  original.

132 distinct files are not in the render comparison: neither engine plays them (SMAF Phrase, error test files) or
they are MA-1, which is saved only unchanged.

### 5.2 What the emulator showed on the way

The first re-encoding rendered 759 of 809 files the same. Each difference was traced to one cause by editing the
original file byte for byte and rendering again; the facts about the engines are in smaf-sequence.md section 3.
What they made the converter keep:

- Changes on the tick of a channel's first note stay events, not starting state (`Vib_11.mmf`, MA-2).
- The events that make a channel's starting state, each at its time, also where they set the default
  (`28.mmf`: the bank select at tick 192 and an expression of 127 at tick 385 count; `China1.mmf`: a program
  change before the start point and again after it).
- The order of events on one tick: notes when voices run out (`Bi-BluesyPosition.mmf` tick 1563), FM register
  writes (`43 03 90 ...`) against a program change (`LMI-MA2.mmf` tick 1966).
- Two values of one control on one tick (`lg04772au2.mmf`: pitch bend 0 then -200 at tick 0).
- The form of each Mobile Standard note, `9n` or `8n` (`MyLoveDog_ma5.mmf`).
- HandyPhone octave shifts and the gate times of overlapping notes (`China1.mmf`; not isolated which).
- Phrase records and a stop point at the end of the pass (`multi07.mmf` rendered 9 s of silence without them;
  not isolated which).

The song comparison (re-encode, open again) found the rest: events on the stop tick belong before the stop point
(`5minutes10.mmf`); notes that run past the end of the pass and events on its last tick (`Cafe.mmf`,
`Sensitivity.mmf`); the later of two chunks or tracks with one ID (`multi11.mmf`); octave shifts on a note's tick
(`11_MarsMine.mmf`); points whose events lost the events before them (`event01.mmf`).

Changes that made no difference: the times of set-up events before the start point; a NOP removed; short and long
forms of one HandyPhone control value; octave 1 key 12 against octave 2 key 0.

### 5.3 Cost

The default test run takes a sample (60 files for the byte and song checks, 12 for rendering) and needs about 20 s;
the full run took 3 to 5 minutes for the byte and song checks and about 45 minutes for rendering (debug build, two engine
hosts). On a busy machine an engine host now and then does not answer in time and is stopped by the client
(`kTimeout`); the test then starts it again and tries the file once more (one full run lost 155 files to this before
it did).
