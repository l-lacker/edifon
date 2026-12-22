# Fitting a song to a chip

`fitSong` (src/core/convert/fit.h) changes a song only as far as a target needs and lists every change. It runs
when a MIDI file is imported for a chip and when the user switches the chip of a tune; `edifon-cli fit` shows it on
a MIDI file. Yamaha had a converter per pair of formats (the SMF filter of each authoring tool, SSC-MA1 for MA-1,
LSC-MA7 from MA-1 and MA-2 to MA-7), and each changed or dropped things without saying
(docs/research/authoring-tools.md chapter 2, docs/research/other-tools.md). Here every alteration is a `Change` with
a code, an English message key, its arguments apart, the channel, the first tick, how many things it touched and the
number of the limit behind it.

Marks as in targets.md: **read** (from a named document), **measured** (on the emulator or the corpus), **assumed**.
Document short names are those of targets.md section 1.2. The limits themselves are core/target and targets.md.

## 1. Promises

- Nothing is changed silently: every alteration of the song is a Change. A step that alters nothing reports nothing.
- After fitting, `checkSong` reports no Error of the rules the steps answer for (`fitResponsibleFor`: timebase,
  channels, keys, the longest note, voice changes on MA-2 drum channels and while a note sounds, polyphony, the MA-2
  recorded sound channel, controllers, pitch bend range). tests/core/convert/test_fit.cpp asserts this for every
  chip and mode on songs with too many channels, a chord of 64 notes, keys 0 and 127, drums on channel 3, tempos of 2
  and 5000 beats per minute, and 10,000 notes.
- A song that already fits comes back unchanged with no changes; fitting a fitted song again changes nothing.
- Fitting is deterministic: the same song and target give the same song and the same changes.
- MA-3 to MA-5 and back gives the same song when nothing had to change.

## 2. The steps, in order

Each step is a function (`fitstep::...`) and can be switched off in `FitOptions`. Later steps see what earlier ones
did; the order matters where noted.

| # | Step | What it does | Source |
|---|---|---|---|
| 1 | target | Sets the target. A mode the chip lacks becomes its first; a timebase its files cannot hold becomes the nearest allowed one, the shorter of two equally near | read: Gl100_e p.11, GL3 p.6, GL5 p.8, UM7 p.9 |
| 2 | channels | Resizes the channel list to the target (MA-1 4, MA-7 32, the rest 16). A channel with content beyond it moves to the lowest free channel; when none is free it is left out. The channels with the most notes are placed first, so the least used are left out first. A free channel is one with nothing in any pattern | read: Gl121 p.3, Gl100_e p.4, GL5 p.8, GL7 p.10 |
| 2 | channels, MA-7 | Channels 17 to 32 are the 16 audio tracks: a recorded sound channel moves there, any other channel moves off them | read: GL7 p.10 (16 MIDI channels and 16 audio tracks); that the model's channels 17 to 32 are those tracks is **assumed** |
| 3 | roles | A recorded sound channel on a chip without streams (MA-1, MA-5 in ALL64 mode) and a speech channel on a chip without HV lose their notes. A melody channel with notes whose voice is a drum kit (bank MSB 123, 125, 127) becomes a drum channel, as the chip plays it | read: targets.md 2 to 6; UM5 p.48, GL5 p.12-13 |
| 4 | keys | Melody notes move into the playable range by whole octaves. When more than half of a channel's notes are out of range (`wholeChannelPercent`, default 50) and a shift by octaves leaves fewer notes out, the whole channel moves by the shift that leaves the fewest out (the smallest of equals, down before up). Notes still out move singly by octaves. Drum, recorded sound and speech notes outside their keys name no drum, wave or script there and are removed | read: Um121 p.10, Gl100_e p.8, GL3 p.8, GL5 p.10, GL7 p.22 |
| 5 | lengths | Notes longer than the MA-2 gate time (16511 units of the timebase) are shortened to it | read: Gl100_e p.11 |
| 6 | voices | Every voice becomes one the target has (section 3). Voice changes are removed where the chip refuses them: on MA-1 after the first voice, on MA-2 drum channels. On MA-2, MA-3 and MA-5 a note still sounding at a voice change ends at the change. Runs before polyphony because the voice decides how a note is counted (an MA-2 4 operator voice counts 4 operators) | read: Gl121 p.5, Gl100_e p.5, UM5 p.89, UM-L p.78 |
| 7 | polyphony | Notes sounding at once are brought within the limits, counted as the checks count them (section 4) | read: Gl121 p.3, Gl100_e p.4, um132_e p.56, GL3 p.6, UM5 p.7, UM7 p.8 |
| 8 | stream | The MA-2 recorded sound channel: the first sound starts at least one timebase after the start (a sound before that starts later), and two timebases lie between one sound's end and the next one's start (the earlier sound ends sooner, or goes when nothing of it would be left) | read: Gl100_e p.12, um132_e p.64 |
| 9 | controls | Controllers the chip ignores, and those that do nothing on a channel's role, are removed (`controlKept` and `controlUselessOnRole` of core/check, the same tables the checks use). Values are clamped to their ranges, the channel's pitch bend range to 24 semitones, tempos to the chip's range. On MA-1 the volume in force at a channel's first note becomes the channel's volume | read: see check.h; Gl121 p.5 (MA-1 volume), Gl100_e p.9, GL5 p.18, GL7 p.30 (bend range) |
| 10 | gaps | Volume, pan and expression changes less than 22 ms before a note (MA-3, MA-5) move to 22 ms before it; on MA-7, where the guideline only forbids the same moment, changes at a note's start move 22 ms ahead too. The same reading as the check `check.controls.too_close` and its fix | read: GL-L p.22, GL3 p.28, GL5 p.32, GL7 p.51 |
| 11 | velocity | Velocities the chip plays as silence are raised to the quietest that sounds: MA-2 velocities 1 to 3 to 4 (its volume table gives -inf dB for 0 to 3 and its quietest step for 4 to 7), MA-7 velocity 1 to 2. On request, velocities are rescaled between the curves (section 5) | read: SSD_GL_MA2 p.10 and p.13, Gl100_e p.8; GL7 p.22 |

What fitting does not do, and why:

- It does not quantise times to the timebase: the exporter does that, so that the song keeps its musical times and a
  later change of timebase loses nothing.
- It does not fold MA-2 velocities into Expression. The MA-2 tool converts every note's velocity into an Expression
  step through its volume table (Gl100_e p.8); the exporter does the same with velocity and Expression together
  (conversion.md 2.3a), and the song keeps both. Yamaha's guideline for MIDI files refuses controller 11
  (um132_e p.58) because its own tool would overwrite it; ours does not, so the checks and the fit keep the lane.
- MA-1 has no velocity (Gl121 p.5): the exporter writes none, and the song keeps its velocities for the next chip.
- Event density, the length of the song, the number of voices a song may use, the stream bandwidth and memory are
  left to the checks and the user: no change that a fit could make is clearly what the musician wants there.
- MA-1 tempos are clamped to 9 to 437, not moved to the nearest of the 80 tempos of the MA-1 table (Um121 p.19): the
  table is not in targets.md yet.

## 3. Voices (mapVoice)

Bank and program numbers only; the presets module will give them names.

| Taken as a preset | On | Source |
|---|---|---|
| bank 0/0 (no bank select) | every chip | **assumed**: GL-L p.11 gives 0/0 as the default of bank select; the exporter writes what the chip expects |
| a drum channel on MIDI channel 10 without a bank | every chip but MA-2 | read: GL5 p.12-13, GL7 p.24. MA-2 wants bank 123 (Gl100_e p.5) |
| every bank | MA-1 | read: Gl121 p.5 (the program is the tone of the 128 General MIDI tones built in) |
| melody 122/0, 122/1, 124/0; drums 123 or 125 with program 0 or 1 | MA-2 | read: um132_e p.65, which counts programs from 1 (PC1 a 2 operator kit, PC2 a 4 operator kit, PC3 to PC10 hold ADPCM voices); SSD maps 124 to 122 and 125 to 123 |
| melody 124/0, 122/0; drums 125 or 123 with program 0 or 1 | MA-3, MA-5 | read: GL-L p.11, GL5 p.12 (122 and 123 are read as 124 and 125; programs 2 to 9 of 125 are user kits) |
| melody 124/0, 124/1, 122/0; drums 125 or 123, any program | MA-7 | read: GL7 p.24 (124/1 is the start of a channel). That 124/0 is a preset as well, and that no drum program is out of range, is **assumed** |

Another chip's standard bank, though the table accepts it, becomes the target's own (`fit.voices.bank`, listed like
every change): on MA-2, melody 124/0 becomes 122/0 and drum kits 125 become 123; on MA-3, MA-5 and MA-7, melody 122/0
and 122/1 become 124/0 and drum kits 123 become 125 (programs 0 and 1 of the kits; other programs and other banks are
not standard banks and are left to the rules above). The tools read the other number the same way (SSD, GL5 p.12),
but the voice sets and the SMAF exporter know each chip by its own: an MA-2 file needs a definition from the MA-2
standard set (fm_temp.vma, banks 0 and 1, kits 128 and 129), and before this rule a MIDI file made for MA-3
(BluesyPosition.mid, 124/0 program 59) could not be written for MA-2. Measured 2026-12-14
(tests/core/convert/test_fit_banks.cpp): BluesyPosition.mid fitted to MA-2 moves 14 channel voices, is written with 16
voices of the standard set and sounds for all 15 s rendered; EarnestLight.mid (MA-2 banks) on MA-3, MA-5 and MA-7
moves 7 and sounds; MA7_Sample.mid on each chip is written and sounds.

A preset the target lacks becomes the same program of bank 0/0, which every chip fills in General MIDI order. A drum
channel whose voice is no drum kit of the target gets the chip's first kit (123/0 program 0 on MA-2, 125/0 program 0
elsewhere). A voice the song defines stays when the target can play it: a voice of the same chip; MA-3 and MA-5 voices
on each other (same parameter layout, smaf-voices.md), an AL voice only on MA-5 outside ALL64 mode, a wavetable voice
only where the mode has sampled voices, a 4 operator voice only where the mode has them. Otherwise it becomes the
preset at the program it sits at, and the change says so.

## 4. Polyphony

Counting is the checks': a note sounds from its start up to its end; a note that ends where another starts does not
sound with it; the kind of a note is `voiceClassOf` its channel. The limits, in the order they are tried: one note per
channel (MA-1 only, Gl121 p.3), 4 operator notes, operators (MA-2), FM, sampled, recorded sound, speech, the total.
The sweep walks the notes as they sound (clips resolved) in time; whenever a new note would break a limit, one note of
the kind that limit counts gives way, again until nothing is broken. A note that gives way ends where the new one
starts, or is removed if it starts there itself. The decision is carried back to the pattern note; a pattern note that
several clips play takes the strictest decision, so it never sounds more than before.

Policies (`FitOptions::polyphonyPolicy`):

| Policy | Who gives way | Default |
|---|---|---|
| ShortenOldest | the oldest sounding note; of notes that started together the quietest, then the lowest key. What the chips do themselves when they run out of voices (GL5 p.7), done in advance so that it can be seen | yes |
| DropQuietest | the quietest sounding note; of equally quiet notes the oldest | |
| ThinChannels | a note of the least important channel, the oldest of that channel. Most important is the melody channel: a melody channel with at least 8 notes, at least four in five of them sounding alone in their channel, whose average key is the highest. The others rank by the sum of their notes' velocities (their number of notes times their average velocity); the lower channel number wins a tie | |
| KeepMelody | the note missed least: the highest and the lowest note of what sounds and the drums stay, doubled notes and the inner notes of chords go first, a note in its release before one that starts. What the optimiser uses (section 7) | |

With KeepMelody a note cut before 40 ms goes altogether, and so does one cut before a sixteenth (125 ms at most) that
would have lasted more than four times as long: what is left of it is heard as a blip. On the test tune of section 7
that took the blips from 21 to 7 on MA-2 and cost 14 notes of 1,437 (measured).

`FitOptions::maxNotes` sets a total below the chip's own.

A chip without Hold (MA-1, MA-2; `controlKept`) gets the pedal in the notes: before the notes are counted, one whose key
goes up while the pedal is down lasts until the pedal goes up, its key is struck again or its pattern ends
(`fit.pedal.longer`). A pedal that goes down in the tick the key goes up does not hold the note.

## 5. Velocity curves

| Chip | Curve | Source |
|---|---|---|
| MA-3 | 20 log(v/127) dB | read: VOLBAL p.4, GL5 p.6 |
| MA-5, MA-7 | 40 log(v/127) dB | read: GL5 p.6, GL7 p.22 |

With `rescaleVelocity` (off by default; the interface offers it) a note keeps its loudness between them:
from MA-3 to MA-5 or MA-7, new = 127 x sqrt(old / 127); back, new = 127 x (old / 127)^2, rounded to the nearest whole
number and kept within 1 to 127. Both formulas follow from the documented curves and are not yet measured. The
round trip is not exact in whole numbers (64 becomes 90 and comes back as 64, but 100 becomes 113 and comes back as
101), which is why it is not the default. The SCP-MA3-N plug-in offers the same conversion as "Velocity Curve 20log ->
40log" without a formula (other-tools.md).

## 6. To measure on the emulator

| What | How |
|---|---|
| The two velocity curves and the rescale formulas | render one note at velocities 1 to 127 on MA-3 and on MA-5, compare the levels |
| MA-2 velocities 1 to 3 silent, 4 to 7 the quietest step | render notes of those velocities through an MA-2 file written with Expression steps |
| MA-7 velocity 1 mute | render a note at velocities 1 and 2 |
| Bank 0/0 as the default preset bank on every chip, 124/0 on MA-7, drum programs above 1 on MA-7 | load files with those bank selects and listen for the expected voice |
| Channels 17 to 32 of an MA-7 song as its audio tracks | write a file with audio on track 1 and compare with what ATS-MA7 writes |
| Which notes the chips drop when they run out of voices (to make ShortenOldest exact) | render a chord one note larger than the limit, see which note is missing |
| The 22 ms gap on MA-7 | render volume changes 0 to 50 ms before a note and compare the attack (targets.md section 8) |

## 7. Optimising (core/convert/optimize)

The fit makes a tune legal; optimising makes a heavy one play well: a MIDI file written for a synthesizer of 64
voices has chords, doubled parts and thousands of controller points that a phone reads late or drops. PsmPlayer did
this with options for each chip (docs/research/psmplay.md 5.3 and 6.7); here every step measures the tune and goes only
as far as a limit asks. The steps, each listed as a Change:

| # | Step | What it does |
|---|---|---|
| 1 | rests | whole bars without a note before the first and after the last note go; not in a tune with patterns placed by hand, with pictures or words, or with a start marker |
| 2 | overlaps | a note that starts while its own key still sounds ends the earlier one, which the chip would tie (`check.timing`) |
| 3 | fit | sections 2 to 5 with KeepMelody. On MA-3 and MA-5 in FM16, when the notes removed and half of those shortened are 8 % of the tune or more, and FM32 loses less than half of that and none of the song's own voices: in FM32 (`OptimizeOptions::twoOperators`) |
| 4 | voices | MA-2: beyond 16 voices the least used play the nearest one of the same family |
| 5 | controls | points that repeat a value, sound under no note (300 ms of release counted in) or are a step below the table go. A second of the tune over the chip's peak density takes coarser steps by itself; the average density and the size of the file raise the step everywhere |
| 6 | size | notes doubled by another channel with the same voice go, then, if asked, the tune is cut at a bar line found by halving |

A point goes when it differs from the last one kept by less than this, or comes sooner after it:

| Level | Volume, expression, pan | Modulation | Bend (cents) | Time (ms) |
|---|---|---|---|---|
| 1 | 2 | 6 | 6 | 8 |
| 2 | 4 | 12 | 12 | 20 |
| 3 | 8 | 24 | 25 | 40 |
| 4 | 12 | all go | 50 | 80 |

(designed: level 1 cannot be told from the original by ear.) MA-2 starts at level 2: a bend takes ten to twenty bytes there.

Measured on a synthetic heavy file (11 channels, 2,376 notes, 18,430 control points, 68 notes at once, 1,192 bytes
a second): MA-3 1,809 notes, 2,310 points, 19 at once, 324 bytes a second, 19 KB; MA-2 1,737 notes, 2,139 points, 16
at once, 37 KB. No check has an error or a warning afterwards. The table compares PsmPlayer 5.5
with Edifon on a second file (docs/research/psmplay.md 6.8). Eight and a half minutes of it (22,275 notes) take 0.4 s.
