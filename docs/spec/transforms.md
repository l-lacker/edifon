# Transforms of a whole tune, and the batch runner

Code: src/core/convert/transform.h/.cpp (and transform_voices.cpp), src/core/batch.h/.cpp, src/cli/cmd_batch.cpp. Tests: tests/core/convert/test_transform*.cpp,
tests/core/test_batch.cpp. The sources of the rules are Yamaha's Master Volume Converter (MVC-MA7) and SMAF Time Controller (STC-MA7), as read in
docs/research/other-tools.md (the page numbers below are the ones of that document's tags). Status of each statement: **read** (from a manual),
**designed** (our own rule, written so that it can be argued with), **assumed**, and for each transform a note whether it was compared with the old
tool's output. None of them was: the old tools were not run (they are Windows 2000 and XP console and GUI programs that need SMAF files with the
chunk layout of their time; nothing here has been run through them). Every number that came out of a manual and not out of the code is marked.

All transforms are functions from a Song to a Song and return a list of Change (the type of the fit): a stable code, an English message with {0} {1}
for arguments, the channel, the first tick, how many things, the limit. A transform with nothing to do returns the song as it was.

## Loudness (changeLoudness)

**Read (MVC-MA7 UM p.5, 14-16, 23-25).** Two kinds of control: relative, in dB from -60 to 60, and absolute, a value. The carrier is a function of the chip:
MA-2 changes the channel volumes ("all channel volumes change uniformly, balance kept"); MA-3 and MA-5 change the master volumes; MA-7 changes MaxGain
(0 to -12 dB, in steps of 0.5) first and the master volumes after. In absolute mode MA-2 replaces all volumes of a channel by the value, MA-3/MA-5 replace the
master volumes, MA-7 replaces MaxGain and does not touch the master volume. A volume missing before the first note: MA-2 inserts a channel volume at the head
(default 99 for the relative base). "The tables and the formula are NOT given in the manual"; the log shows pairs at -12 dB (value, after): 127 to 64, 125 to
62, 123 to 62, 113 to 57, 95 to 48, 80 to 40, 64 to 32, 100 to 51 (MA-3, MA-5), 99 to 51 (MA-2) and others, "about the value times 0.5".

**Designed.**

- The scale is 40 log10 of the value: after = round(value x 10^(dB / 40)), clamped to 0 to 127, 0 stays 0. -12 dB gives 0.501 x the value, which fits all the
  pairs of the manual within 1 (the test has them); it does not reproduce the tables exactly (125 to 62 and 99 to 51 are 1 and 2 away) because the real tables are
  not known (**assumed**, and not compared with the converter's output).
- Carrier: MA-1 and MA-2 the channel volumes, MA-3, MA-5 and MA-7 the master volume (Song::masterVolume). The song has no MaxGain, so on an MA-7 only the master
  volume changes (**gap**: MaxGain is not in the model; the converter's -12 dB first step is not done).
  MaxGain was looked at in the cleaning round and left out because the specification is not firm enough to write it. Missing: (1) the MA-7 setup message that
  carries it (smaf-sequence.md 2.2 lists MA-7 ids 20, 29, 2A, 0B, 2D and the corpus has no id 00 of generation 08; engine-dll-api.md names `43 79 06 7F 00 vv` as
  the maximum gain of the MA-3 emulator, and the GL manual speaks of "MaxGain 76 (-9 dB)" after a GM reset), (2) the mapping between the stored value and dB (the
  MVC log shows 0 to 24 for 0 to -12 dB in 0.5 steps, which is inferred, while "76 = -9 dB" does not fit it), (3) how the converter combines it with the master
  volume. A measurement of an MA-7 file with a MaxGain, rendered at several values, would settle (1) and (2); then Song gets a maxGain field next to masterVolume,
  the project file a "maxGain" key beside "masterVolume", and changeLoudness an MA-7 carrier.
- The channel carrier changes the starting volume of every channel that plays at least one note and every point of its volume lane. A channel that plays nothing is left
  alone (the converter changes the volumes that exist in the file; an unused channel has none).
- Absolute mode: masterValue sets the master volume (master-volume chips only); channelValue sets every playing channel, channelValues single ones, as the converter's
  -ca and -c1 to -c16 do; every point of the lane gets the value (the converter's "if several volumes exist in the same channel, all are replaced").
- On a master-volume chip the recorded sound (audio) channels follow the change by their own volume (option audioChannels, on by default). The manual does not mention them
  (**assumed**: without it a tune with a recorded sound would not get quieter as a whole).
- Nothing changed (the master volume was at 127 and the change was up): one change loudness.none; a change that was cut by the limit says so (loudness.limit) when
  something else changed.
- Not done: the effect-volume adjustment (Regulate Chorus: send and return levels of the effects), the result log file of the converter, the error codes.

## Time (trimSong, addSilence, fadeOut, changeSpeed)

**Read (STC-MA7 UM p.6-8).** -t sets the playback time (cut, default 5000 ms, error -11 when longer than the tune); -p adds a time gap (default 5000 ms; "the
manual does not define where this gap is added"); -f is a fade out of the last 5 seconds in a number of steps (default 12): "channel volume is used: events are
inserted per channel, dividing the 5 seconds into the specified number of steps; all existing channel volumes in the fade-out period are deleted"; ignored when the
playback time is under 5 seconds. Not stated: the curve of the steps, how notes held at the cut are ended, loops, start and stop points, tempo.

**trimSong. Designed.** The range is in milliseconds, ticks or bars (counted from 1, both included). The tune becomes one pattern (what flatten gives) with one clip
of the length of the range; so the patterns are not kept. Notes that cross a cut are shortened to it (count: trim.cut), notes outside are dropped. Control
points and voice changes: the one in force at the start of the range is carried to its first tick (count: trim.carried), as flatten does for a clip's offset; what
lies before and is not the last is gone. Raw events inside are kept. The tempo map and the meter map are those of the range (the tempo and the meter at its start become the
first entries). The markers move by the cut and are clamped. Properties tested: the length of the result is exactly the range; no note leaves it.
STC cuts only the end, in milliseconds, and its default of 5000 ms is not carried over. Not compared with STC (what it does to a note that is sounding at the
cut is not stated).

**addSilence. Designed (placement assumed).** The gap goes at the start (the manual's -p does not say where; the task asked for the start). Everything that has a tick
after the start moves later: clip starts, the tempo and meter entries after tick 0, the markers; the first tempo and meter cover the silence and the channels'
starting state is what is in force in it. Milliseconds become ticks at the tempo of the start. Not compared with STC.

**fadeOut. Designed.** The last N ms of the tune (default 5000, as STC) are divided into S equal steps (default 12, 1 to 127). The volume of a channel that has a note
ending after the start of the fade goes, at the start of step k (k from 0), to start x (S - k - 1) / S, rounded: so the last step is 0 and the first is already below the
starting value. The start value is the volume in force at the start of the fade. Differences from STC, deliberate: (1) the old volume points inside the period are not deleted but
kept as a limit: the result is the lower of the old volume and the step, so a fade never makes anything louder (a tested property); STC deletes them. (2) A tune shorter than the
fade is faded whole; STC ignores the fade under 5 seconds. (3) The curve (linear in the volume value) is ours; STC's is not stated. The tune becomes one pattern, as with trim. Channels
that play nothing in the period are not touched. Not compared with STC.

**changeSpeed. Designed.** Every tempo entry is multiplied by 100 / percent (10 to 1000 percent), clamped to 1 to 16777215 (counted as speed.limit); ticks stay, so bars and notes
keep their places. The converters of Yamaha have no function for it (STC does not change tempo: p.7 "not stated"); this one is new.

## Transposing (transposeSong). Designed.

Notes of melody channels move by the semitones; drum, recorded sound and speech channels stay (their keys name sounds, not pitches). A key that leaves 0 to 127 moves by whole
octaves into it (transpose.folded counts them); the range of a chip is the fit's business, not this. Transposing by n and then by -n gives the same notes when nothing was folded
(tested). No old tool to compare with (the handset's key control, +12 to -12, in the authoring tools is a playback setting, not a file change).

## Tidying (tidySong). Designed.

- **Notes with no length** are dropped.
- **Controller points that change nothing:** a point with the value of the point before it in the same lane of the same part is removed. The first point of a lane is kept (what it
  repeats is the channel's starting value, and a pattern that is placed twice starts from whatever came before it).
- **Duplicate voices:** voices of the song with the same parameters (the voice's own comparison, name excluded) and place become one, the first; every reference in channels and voice changes is
  renumbered.
- **Channels that play nothing:** a channel that has no note in any pattern loses its parts and goes back to the default channel; its role and "follows the key" setting stay (the
  list of channels has the length the chip gives it, so a channel is emptied, not removed).
Each is listed with its count. Doing it twice changes nothing more (tested).

## The order in the batch runner

read, tidy, trim, silence, speed, transpose, loudness, fade out, fit, write. Fit is last so that what a transform added or moved (a transposed key, the volume steps of a fade) is
fitted too; the loudness change takes its carrier from the chip the file is fitted to (a master volume for MA-3, MA-5 and MA-7, channel volumes for MA-1 and MA-2), not from the
chip the file was read for. Trim and fade out join the patterns of a tune into one long pattern with one clip; they say so in a change of their own (trim.flattened, fade.flattened)
and core::recipeFlattensPatterns tells a dialog before the run. Loudness, speed, transposing, tidying and silence keep the patterns, the clips and the names as they are
(tested).

## The batch runner (core/batch.h)

A Recipe is kept as INI text (sections Read, Fit, Tidy, Trim, Silence, Speed, Transpose, Loudness, Fade, Write; docs in batch.h; reading is forgiving and says what it did not
understand). A run takes the paths, walks the folders (files of known kinds, sorted), and for each file does the steps in the order above, with every file operation through functions the
caller supplies, so that core uses nothing of Windows. The result of each file is done (the changes made, what the reader and the writer said), skipped (the output exists and the
recipe says skip; the extension is not of a known kind; the run was stopped) or failed (cannot be read, is not a usable file of its kind, a SMAF reader or writer is not registered, cannot be
written, the folder cannot be made), with a stable code, an English message and its arguments. One failing file never stops the run; a run can be stopped between files.
The command line's exit code is 0 when no file failed, 1 when one did, 2 for a usage error, as the old console tools reported their results.

What Yamaha's tools did that is not here: MVC writes its results to a log file and keeps "ATSig" tags up to date; both belong to the SMAF writer. MVC's GUI asks once before overwriting and its console
version overwrites silently; here the recipe says (skip is the default). The naming ("MVC-MA7_output" folder beside the input) is the pattern and folder of the recipe.
