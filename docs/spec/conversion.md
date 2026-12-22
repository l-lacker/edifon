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
  the source snapshot is taken; the workstation runs `detectTempo` and `applyTempo` there. An unchanged song
  still saves byte for byte: the exporter compares in the track's time grid, not in ticks (markers, the starting
  state's times in real milliseconds, MA-1 by `sameInRealTime`), and applyTempo keeps two control points that land
  on one tick (section 5.1).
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

### 1.5 Voices and recorded sound

Every message of the setup data (`Mtsu`) is split (`smaf::splitSetup`). Voice messages become Song::voices
(`smaf::decodeVoiceMessage`; one it cannot read becomes a Voice of kind Raw holding its bytes). The other messages
(stream reserve, master volume, FM base waves, unknown) are kept in the source file in their place in the list.
A block is split into at most 4096 messages (`smaf::kMaxSetupMessages`); the rest is one entry of bytes, kept as it
is (`convert.smaf.setup_many`, a Note). No file needs more (MA-5: ten user banks of 128 voices and 128 waves); a
message can be 10 bytes long, so a large block made millions of entries before (review 6).

Recorded sound is decoded to be heard and edited up to `audio::kMaxDecodedValues` (8 M 16-bit values, 16 MB) a
sound and `kMaxSongDecodedValues` (24 M) for the song; a longer sound keeps only its bytes, is played and saved as
it was, and cannot be edited (`convert.smaf.sound_not_decoded`, a Warning). Measured: a 64 MB MA-5 ringtone with
one stream wave of 64 MB (GuitarMan.mmf grown) took 858 MB at its peak in `edifon-cli song-info` before, 492 MB now
(the file's bytes are held a few times over: as read, as a chunk tree, in the sample, and in a write).

Recorded sound becomes Song::samples, each keeping the bytes the file had (`Sample::fileWave`, `fileHeader`,
`fileDescription`) and its sound decoded to 16-bit PCM:

- **Stream waves** (`Mtsp` of the score track, MA-3, MA-5, MA-7): one sample per `Mwa` (the first of a number,
  smaf-audio.md 3.3), use StreamWave, wave number = the chunk number, coding, rate and channels from its 3-byte
  header. A wave whose header no engine plays keeps its bytes and has no sound. The notes that start them stay notes
  of their channel (keys 0..12 and 92..110, smaf-audio.md 3.2); a drum-bank channel whose every note starts a wave
  gets the role Audio.
- **The audio track** (`ATR` number 0, MA-1 and MA-2, smaf-audio.md 2): one sample per `Awa`, use AudioTrackWave.
  Its wave events become notes of one channel with the role Audio (channel 10 when the score leaves it free, else
  the last free channel; none free: `convert.smaf.audio_no_channel`, a Note, and the wave events are written back as
  the file had them), the key of wave n being
  `keyForWave(AudioTrackWave, n)` (core/model/sample.h: the stream keys for waves 1..32, keys 13..42 for 33..62),
  velocity 127, length the gate. Its volume events give the channel's volume (default 99, the track's own) and a
  volume lane. An audio-only file (no score track) takes its time base and play range from the audio track. A track
  the engines refuse (no sequence, two time bases, a wave type no engine plays) is
  `convert.smaf.audio_no_sequence`, `audio_timebase`, `audio_unplayable` (Warning).
- **Waves of wavetable voices** (message 03, MA-7 23): use VoiceWave, wave number = the wave ID; the coding and rate
  are those of the first voice that plays it (MODE, Fs), else 4-bit ADPCM at 8000 Hz, and its loop the voice's LP to
  EP (EP held to the last frame: Yamaha's files end a wave at EP up to its length, read with edifon-cli voice-info on
  BusinessBounce, J-Walk, Fields, GuitarMan). A wave ID holds one wave: of several messages for one ID the last
  counts, as the chip loads them in turn, and only it becomes a sample; the others stay bytes of the setup
  (`convert.smaf.wave_repeated`, a Note).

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
- Lanes become controllers (HandyPhone: volume, pan, expression, modulation, and pitch bend as exclusives, 2.3a; the
  rest is `convert.smaf.dropped`), bend range and tunings RPN sequences, voice changes bank select and program change.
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

### 2.3a Channels of an MA-2 file

A channel of a HandyPhone sequence plays one note at a time, holds one voice and its notes carry no velocity
(smaf-sequence.md 4.2). Written channel for channel, a chord sounded as its last note only and every note at full
level (measured EMU5 on a three note chord: 217 / 428 / 20,326 at the three pitches; laid out as below 14,374 /
14,686 / 14,766). `core/convert/ma2_channels` therefore does what Yamaha's tool does (measured on LMI-MA2 and
Funky_DEMO with their MIDI files):

- Every note takes a channel of the file: one that already plays this voice for this channel of the song, else an
  unused one (its own number first, then one no channel of the song plays on), else the one silent for longest. When
  more than 16 sound at once the one that would end first is cut (`convert.smaf.channels`, a Warning; the polyphony
  fit leaves nothing to cut).
- A drum has a voice for each key, at the pitch of the voice's drum key (voice-files.md 3, byte 25), and so a channel.
- Velocity times expression, through the levels of the chip's volume table, becomes one of the fourteen short
  expression steps, written before the note where it changes.
- Volume, pan and modulation are written only while something sounds under them.
- A pitch bend becomes the two exclusives that set the block and F-number of the channel, in steps of 5 cents or
  more, after the note of the same tick (measured on file channels 7 and 14: 439.45 to 465.82 Hz for one semitone).

A file that was opened as MA-2 keeps its own channels: they are already one note each, and the check
`check.polyphony.channel` says where notes added to it start together.

Against Yamaha's files after this (measured): Funky_DEMO 120 of 120 notes with the same keys and gates, expression
within one step, voices the same bytes; LMI-MA2 242 notes against 236, none missing.

### 2.4 Setup data and voices

The source file's setup messages in their order (where a track has two `Mtsu`, `Mtsq` or `MspI`, the later one,
as the libraries use it, smaf-container.md 3; also of two tracks of one number), voice messages re-encoded from the
song's voices where these changed; new song voices appended; a wave message kept while its sample is unedited,
encoded again where it was edited, left out where the sample was removed; new wavetable samples appended. A message
is written from its own bytes only for the very sample it gave; another sample given its wave ID is written from
its own file bytes or encoded again (review 6). The voices that play a wave encoded again take what the encoding made
of it: Fs scaled as the wave was resampled, MODE from its coding, and LP and EP from the sample's loop where the
loop was edited or the voice's points were the loop import read, else the voice's own points scaled and kept inside
the wave (a wave cut shorter must not leave EP past its end, where the chip plays whatever memory follows).

Default voices (section 7): `SmafExportOptions::defaultVoices`, the chip's default set from core/voicelib.h, read by
the caller from the voices folder (the workstation and edifon-cli do it when `needsDefaultVoices` says so; it writes
the song once with a callback that notes the question, so it is the exporter's rule exactly).

- MA-2 has no voices in ROM: every built-in voice a channel plays needs a definition. A MIDI file for Yamaha's MA-2
  tools selects the user banks with MSB 122 (melody, LSB = bank) and 123 (drums, LSB 0, the program the kit: program 0
  the 2 operator kit, 1 the 4 operator kit; read: um132_e 3.4.2.2 and p.65); they map to the MA-2 banks 0..9 and
  128 + kit. A MIDI file that names another chip's standard banks (124/0, kits 125) is moved to these by the fit
  (fit.md section 3). A drum channel (bank 123, bank 128 and above, or the role Drums) selects the kit's voice
  of each key (program = key, as fm_temp.vma numbers them) before every note of another key. A drum the song defines
  itself, in kits 0 and 1 or in kits 2..9, is written in place of the preset; a kit 2..9 plays kit 0's preset on the
  keys the song does not define (kits 2..9 without any drum of the song are kit 0). The kits of fm_temp.vma
  have voices for keys 24 to 84 only (`kMa2DrumKeyLow`; the other places hold a silent placeholder): a drum note on
  another key is left out (`convert.smaf.dropped`), and `check.voices.drum_key` says so before saving, with a fix
  that removes such notes. Without a definition: one `convert.smaf.no_voice` Error naming the channels; the
  workstation replaces it by one sentence that names the missing file and tools\fetch-voices.cmd when the voices
  folder lacks it.
- MA-3 and MA-5: a channel that plays the file's own banks (melody 7C/00, drum kits 7D/00 programs 0 and 1) without
  a song voice there gets the default set's voice; the chip's built-in banks need nothing. Only for a song that
  does not come from a file of the same chip.
- MA-7: Edifon has no default set (core/voicelib.h), so nothing is added.

More than 16 voices on the MA-2: `convert.smaf.too_many_voices`.

### 2.4a Recorded sound

- **Stream waves** (MA-3, MA-5, MA-7): the `Mtsp` chunk is made from the StreamWave samples, one `Mwa` per wave
  number 1..32 in number order, as the last sub-chunk of the track. An unedited sample (the very sample import made,
  or one whose file bytes still decode to its sound) is written with its file bytes, where these fit: made for the
  use the sample has now (the header import kept: 3 bytes for an `Mwa`, 2 for the audio track, 1 for a wavetable
  wave), of a coding, channel count, rate and size the target plays, and what the sample still asks for (review 6:
  an MA-5 stereo wave saved for MA-3, a wave moved from a voice to a stream, a rate the chip does not play). A new,
  edited or unfitting one is encoded by `audio::fitSound` with the sample's coding, rate (0: chosen) and stereo flag
  for the chip's stream limits.
- **The audio track** (MA-2): made from the AudioTrackWave samples and the notes of the first channel with the role
  Audio: wave-on events on audio channel 0 (the only one that sounds) with the note's length as gate, the channel's
  volume (when not 99) and its volume lane, the start and stop points as in the score tracks (the loaders want them
  equal). One wave type for all waves: the file's where every wave is as it was, else 8000 Hz unless every sample
  asks for 4000. A song whose only notes are the sound channel's is written as an audio-only file (no score track,
  as WSC-MA2 writes). The audio track is written where the source file had it, as it was while it encodes the same.
- **A sound channel** of a new Mobile Standard song selects the drum and stream bank (MSB 125, LSB 0, program 0)
  unless it is channel 10 with no voice (which is the drum channel by default).
- What cannot be written (a sound of the other kind, without a wave number or with a taken one, notes that start no
  sound) is `convert.smaf.dropped`; the checks say the same before saving (section 8).

### 2.4b Master volume

A song made here or from a MIDI file starts with the master volume event that Yamaha's tools write first in every
Mobile Standard file: `43 79 dd 7F 00 vv` (MA-7: message 20), vv = Song::masterVolume. Without it the MA-3 plays at
its default of 45: 12 dB below Yamaha's ringtone of the same tune (section 7). A song from a SMAF keeps what its file
had.

### 2.4c Options and report for the Export dialog

| Option | Default | What it does |
| --- | --- | --- |
| `codeType` | -1 | the code type of the contents information; -1: the source file's, unless it cannot hold a new text, then the first of Latin-1, Shift-JIS and UTF-8 that holds every text. A code type given that cannot hold a text: `convert.smaf.text_code` (Error) |
| `compress` | -1 | MA-3: 1 writes the sequence Huffman-coded, 0 plain; -1 as Target::compress says. Other chips: `convert.smaf.not_compressed` (Note) |
| `silenced` | Write | Write: every channel as it is. LeaveOut: muted channels, and all but the soloed ones when one is soloed, lose their notes (the channels stay, so numbers do not move). The default is Write because a file has no mute or solo: they are for listening, and a ringtone missing a part because it was muted while editing would be a surprise |
| `defaultVoices` | null | section 2.4 |
| `reencode` | false | tests: encode every modelled part from the song |

`SmafExportReport`: file, sequence, voice and wave bytes; parts kept and encoded and one line per part ("MTR\x05:
written from the song", "CNTI: as it was"); whether the file is the source file byte for byte; voices written and
how many from the default set; waves; channels with notes; channels left out; compressed; the code type; the largest
move to the time grid; the chip's guideline size (`limitBytes`, 256,000 for MA-3 and MA-5): a file above it plays
on the emulators (section 6) but may not on a handset.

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
- **Samples** keep the bytes their file had (`Sample::fileWave`); an unedited sample (the one import made, or one
  whose bytes still decode to its sound) is written with them.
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
- **Song to HandyPhone (MA-2):** velocity (kept in fourteen steps of expression), pressure, tunings and controllers other than volume, pan, expression, modulation; voices of other
  chips unless fitted; more than 16 voices.
- **Song to Mobile Standard / MA-7:** patterns and the playlist (flattened), mute and solo, channel names and
  colours, the tempo map (only the times survive), copy rules other than "allowed".
- **Between SMAF and MIDI** (smaf-to-midi, midi-to-smaf): MIDI has no song voices
  (`convert.smf.song_voice_not_written`), no lamp, motor or key control flags and no start and stop points; see
  `smf_export.h` and `smf_import.h`.

## 5. Emulator results

Measured 2026-12-14 with `tests/core/convert/test_smaf_convert_corpus.cpp` (EDIFON_LONG_TESTS=1 for every file; the second
round, with samples, default voices and the tempo found, measured again the same day with the same results) on
the 1,262 corpus files (941 distinct) of the demo collection and Yamaha's tools, with the MA-5 engine first and the
MA-7 engine for what the MA-5 engine refuses, as `edifon-cli render` does. "Renders the same" means the same line as
the reference renderer's for the first 15 seconds: blocks, end, engine length, FNV and weighted sums of the PCM,
lamp and motor block counts (tests/engine/engine_test_support.h `renderLine`).

### 5.1 Results

| Check | Result |
| --- | --- |
| Opened as songs | 1,221 of 1,262; 41 not: 35 SMAF Phrase files, 4 of no known generation, 2 not SMAF |
| Saved unchanged: identical bytes | MA-1 23/23, MA-2 296/296, MA-3 740/740, MA-5 154/154, MA-7 8/8 |
| Opened with the tempo found (as the workstation opens a ringtone) and saved unchanged: identical bytes | all 1,221 (803 of them got a tempo: MA-1 16, MA-2 231, MA-3 396, MA-5 152, MA-7 8) |
| Saved re-encoded (`reencode`), opened again: the same song | MA-2 279/296, MA-3 733/740, MA-5 154/154, MA-7 8/8 (MA-1 is not re-encoded); every miss is a file with a Warning on import (24, Yamaha's error and chunk-size tests) |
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
- With recorded sound read into the song (round two): the files of Yamaha's ADPCM, chunk-size and time-base tests
  whose audio track the engines refuse (`size00` to `size06`, `Min.mmf`, `4k-adpcm-1.mmf`, ...): their audio
  track is written afresh in a form the engines accept. They are marked by the import's Warnings
  (`convert.smaf.audio_no_sequence`, `audio_timebase`, `audio_unplayable`).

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

## 6. Recorded sound on the emulator

Measured 2026-12-14 with `tests/core/convert/test_smaf_sound.cpp`: the tune "Ringtone from a sound" makes (one sample as
wave 1, channel 10 with the role Audio, one note on the key of wave 1 as long as the sound, velocity 100; MA-2: an
audio-track wave) is written for each chip and rendered on the MA-5 engine (MA-2, MA-3, MA-5 content) or the MA-7
engine. The sound is a tone of 1000 Hz (left) and 1500 Hz (right, for stereo), 3 s, at 44100 Hz; the exporter fits
it to the rate asked for. "Heard" is the time from the first to the last block that is not silent; the pitch is
counted by zero crossings in the middle of the sound, so a wrong rate would show as a wrong pitch.

| Chip, rate | File bytes | Heard | Pitch left / right | RMS |
| --- | --- | --- | --- | --- |
| MA-2 mono 4000 Hz | 6,083 | 3,010 ms | 999 / 999 Hz | 6,185 |
| MA-2 mono 8000 Hz | 12,083 | 3,010 ms | 999 / 999 Hz | 7,231 |
| MA-3 mono 4000 Hz | 6,124 | 3,010 ms | 999 / 999 Hz | 6,552 |
| MA-3 mono 8000 Hz | 12,124 | 3,010 ms | 999 / 999 Hz | 7,660 |
| MA-3 stereo asked, 8000 Hz | 12,124 | 3,010 ms | mixed to mono (same both sides) | 5,236 |
| MA-3 mono 16000 Hz | 24,124 | 3,010 ms | 999 / 999 Hz | 7,910 |
| MA-3 mono 24000 Hz | 36,124 | 3,010 ms | 999 / 999 Hz | 7,997 |
| MA-5 mono 8000 Hz | 12,144 | 3,010 ms | 999 / 999 Hz | 12,919 |
| MA-5 mono 24000 Hz | 36,144 | 3,010 ms | 999 / 999 Hz | 13,489 |
| MA-5 stereo 12000 Hz | 36,144 | 3,010 ms | 1000 / 1500 Hz | 13,153 / 12,958 |
| MA-5 stereo 24000 Hz | 72,144 | 3,010 ms | 999 / 1500 Hz | 13,489 / 13,385 |
| MA-7 mono 8000 Hz | 12,160 | 3,000 ms | 999 / 999 Hz | 13,107 |
| MA-7 mono 48000 Hz | 72,160 | 3,000 ms | 1000 / 1000 Hz | 13,747 |
| MA-7 stereo 24000 Hz | 72,160 | 3,000 ms | 999 / 1500 Hz | 13,685 / 13,579 |
| MA-7 stereo 48000 Hz | 144,160 | 3,000 ms | 1000 / 1500 Hz | 13,747 / 13,695 |

So the top rates smafwave.h claims hold on the emulators (MA-3 content up to 24 kHz, MA-5 24 kHz mono and stereo,
MA-7 48 kHz mono and stereo), the sound lasts exactly as long as it is (a note as long as the sound is the right
gate on every chip), and a file read back holds the sample with its channels. Before the master volume event was
written (2.4b), the MA-3 rows had an RMS of 2,762 to 3,372: the MA-3 default master volume.

**Size.** The emulators load and play files far above the 256,000 bytes of Yamaha's guidelines (GL3 p.31, UM5
p.89): MA-3 content of 200, 248, 260, 300 and 500 KB, MA-5 of 252, 300 and 492 KB, MA-7 of 264 and 504 KB, and an
MA-2 audio track of 60 s (240 KB) all played to their end (test "the size limit", EDIFON_LONG_TESTS=1). The limit is
the handsets' and the tools', not the engines': the check `check.size.file` is therefore a Warning, and the export
report gives the limit (`limitBytes`) beside the size.

## 7. Default voices: our conversions against Yamaha's

The corpus holds MIDI files together with the ringtone Yamaha's authoring tool made of each
(`tests/core/convert/test_smaf_yamaha_pairs.cpp`, EDIFON_LONG_TESTS=1 with the voices folder and the engines). Each
MIDI file is converted for the chip of Yamaha's file with the default set, then both files are compared: the voices
of the setup data (Yamaha's voices found among ours by content), the time base, what comes before the first note,
the engine's length and the RMS of the first 15 s. Measured 2026-12-14:

| Pair (chip) | Yamaha: voices, waves, RMS | Ours: voices (the same as Yamaha's), RMS | Same | Different, and why |
| --- | --- | --- | --- | --- |
| Music_sample (MA-3) | 14, 0, 9,586 | 14 (14), 9,578 | voices, length, time base, loudness | the order of the set-up events |
| LMI-MA2 (MA-2) | 10, 2, 7,101 | 10 (10), 9,978 | melody voices | channel 9 plays the ADPCM keys of Yamaha's 2 waves, which the MIDI file does not carry (no voice: Error); measured before 2.3a, when we played every note at velocity 127 |
| Funky_DEMO (MA-2) | 5, 3, 4,702 | 5 (5), 9,440 | the drum voices (kick 36, snare 40, hat 42 from kit 0) and the melody voices | as LMI; since 2.3a the drums lie on channels of their own as Yamaha's do, RMS 3,299 (the rest is Yamaha's 3 waves) |
| Erhu (MA-3) | 5, 5, 3,604 | 1 (1), 2,219 | the default melody voice | 4 of Yamaha's voices are wave voices of the VLW-MA3 library with their waves, which the MIDI file only names |
| MusicSample (MA-5) | 18, 6, 13,223 | 2 (2), 9,450 | the two voices of bank 7C/00 | Yamaha's other voices are from bank 7C/01 and wave drum kits of the tool's project, not the default set |
| Wavetable_sample, StreamPCM_sample, ChineseDrum1 (MA-3); StreamPCMSample (MA-5) | 1 / 0 / 7 voices, 1 / 3 / 16 / 4 waves | 0 voices | length, time base | the waves are in the tool's project, not the MIDI file: ours is silent where only waves play |
| MA7_Sample (MA-7) | 7, 3, 7,803 | 0, 3,597 | time base | no default set is known for the MA-7; Yamaha's file also runs 2.2 s longer than the MIDI file's end |
| BigBoy, J-Walk (MA-3, by Dave Bristow) | 1 / 20 voices | 0 | length, the master volume (the MIDI file's own, 70) | his voices are his own, not the default set (below) |

BigBoy in detail (measured 2026-12-14, 14 s on the MA-5 engine). Converted on main before this round, ours was
6.3 dB quieter than Yamaha's: the MIDI file sets master volume 70 by a system exclusive, which became
Song::masterVolume and was not written, so the MA-3 played at its default. With the master volume written (2.4b)
ours is 1.8 dB louder (RMS 5183 against 4201) and its loudness follows Yamaha's only loosely (correlation 0.62 of
the 100 ms envelopes). Putting Yamaha's setup data (`Mtsu`: Dave Bristow's voice 7C/01/52, a stream reserve and an
unknown message 7F) into our file makes it render exactly as Yamaha's (the same checksum), so nothing else of the
other differences found (channel 10 status 0x43 against 0x40, copy status 0xFD, the options CA, ES, A0, A2, the
times of the set-up events) changes the sound. The voice is in no library of the voices folder, and the MIDI file
cannot carry it: the check `check.voices.undefined` now says that a channel plays a voice of the tune's own banks
that the tune does not define, with a fix to the built-in voice of the same number.

What we do as Yamaha's tools did: the master volume first (2.4b; it was the whole difference in loudness for
Music_sample), the default voices of the file banks, the same time base (4 ms) and length. Where theirs is the
better ringtone and we do not follow yet: the voices and waves that only the tool's project held.

## 8. One truth with the checks

Everything the exporter leaves out or changes with a Warning is also a problem of `checkSong` before saving:

| Exporter | Check |
| --- | --- |
| `convert.smaf.timebase` | `check.timebase.not_allowed` |
| `convert.smaf.gate_clamped` | `check.timing.long_note` |
| `convert.smaf.too_many_voices` | `check.voices.count` |
| `convert.smaf.channels`: more than 16 notes at once in an MA-2 file | `check.polyphony.total` |
| `convert.smaf.dropped`: controls the format has no message for, HandyPhone pressure | `check.controls.unsupported` |
| `convert.smaf.dropped`: sounds of the other kind, without a wave number or with a taken one, empty sounds, notes of the sound channel that start no sound | `check.samples.kind`, `check.samples.number`, `check.samples.empty`, `check.samples.missing` (new, src/core/check/sample_rules.cpp, each with a fix) |
| a sample rate the chip does not take (fitSound: `smafwave.fit.rate_clamped`) | `check.samples.rate` (new) |
| `convert.smaf.part_dropped` | `check.source.parts` (new; fix: save for the chip the file came from) |
| a file above the guideline size | `check.size.file` (now a Warning, section 6) |

Not told before saving: `convert.smaf.no_voice` (whether the default set is there is known only when saving; the
sentence says what to fetch) and `convert.smaf.text_code` (only with a code type the dialog forces).

## 9. Speech and pictures

The speech scripts (`Mthv`, MA-5 and MA-7) and the graphics track (`GTR`) come from core/convert/smaf_media.h:

1. importSmaf calls `importSmafMedia` before the snapshot, so that SourceFile::imported holds the scripts and the
   pictures too (Song::scripts, Song::graphics).
2. Each MA-5 or MA-7 score track gets `TrackOut::hv = hvChunkData(song, first channel, channel count, the source
   track's Mthv data or null)`; it takes part in the track comparison, so a track whose only change is a script is
   written again, and its Mthv goes where the source track had one (none when the song has no script there).
3. The graphics track is written as it was while `graphicsChunkData(song) == graphicsChunkData(imported)`, else from
   the song (empty: none). A song made here, or from a file of another chip, gets the song's pictures after the
   tracks: pictures are no longer lost when the chip changes.

Both functions return the chunk's data without its 8-byte header, the source bytes for an unchanged song, and
nothing when there is none. A speech channel can move only within one track on a Mobile Standard chip (one track
holds every channel), so the media module's note about chunks in two tracks does not arise here.

Measured: every corpus file with speech or pictures is still saved byte for byte (the corpus check, section 5.1);
a tune made here with one script (started by a channel pressure event on its speech channel) and one picture reads
back with both, saves again as the same file, and the MA-5 engine speaks it for 830 ms where the same tune without
the script is silent (`tests/core/convert/test_smaf_sound.cpp`).
