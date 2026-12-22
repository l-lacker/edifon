# Ringtones of other phones

What it is: the formats that `src/core/foreign` reads as MIDI tunes, where each rule comes from, and what is left out.
Each reader makes a Standard MIDI File in memory; `core::importSmf` makes the song of it. Nothing here is written, only
read.

Status words: **read** in a published document or in the source of another reader, **polyfon** for a rule that was
established in polyfon's docs/mfi.md or its readers (there on files of real phones), **assumed** where neither settles it.
No collection of files of these formats was at hand when the readers were written: they are tested on files made by the
tests (tests/core/foreign), not on files of phones. A file that sounds wrong is therefore welcome.

| Format | Files | Known by | Source of the rules |
| --- | --- | --- | --- |
| MFi 1 to 5 | .mld | "melo" | polyfon, docs/mfi.md (1411 files of i-mode phones, DoCoMo's own player library) |
| CMF, CMX | .pmd, .cmf | "cmid" | read: Internet Draft draft-atarius-cmf-00 (Qualcomm, 2004) |
| iMelody 1.0, 1.2 | .imy | "BEGIN:IMELODY" | read: Android's reader, external/sonivox, eas_imelody.c |
| RTTTL | .rtttl, .rttl, .rtx | its shape: name:settings:notes | the text of the format as Nokia published it |
| XMF, Mobile XMF | .xmf, .mxmf | "XMF_" | polyfon, midi/Xmf.kt, which follows the MMA's RP-030, 039, 040, 042 and 043 |

## MFi and CMF

One family: up to four tracks of four voices, an event is a delta of one byte and a note (voice and key, gate time,
velocity and octave shift) or FF and a command.

- **Time.** C0 to CF set ticks a quarter note (6 to 960) and the tempo. All of them divide 1920, the resolution of the
  file that is made, so that no time is rounded. When the time base changes, what the other tracks still wait for and
  the notes that sound are counted on in the new ticks. polyfon; CMF: read.
- **Keys.** Key 0 is MIDI key 45, the shift adds 12, -24 or -12. polyfon and read. Drums of MFi start from key 35: polyfon.
  Drums of CMF: the draft gives them the keys of General MIDI's percussion map and says at the same time that key number
  15 is middle C, which is a base of 45. Both 45 and 35 make sense of it, so the base that puts more notes on the usual
  drums (kick, snare, hi-hat, crash, ride) is taken, 45 when they are even. **assumed**.
- **Loudness.** Volumes and velocities of six bits are spread over 0 to 127, so that full stays full. A file without
  velocities plays at 127. A velocity of 0 only lit the lamp and is left out: polyfon. The master volume is 100 in a file
  that sets none; that level becomes a MIDI master volume of 127. A file that goes above 100 is lowered as a whole.
- **Loops.** A counted loop is played out as many times as it says. One without end is written once, with its place marked
  as the tune's loop, and gives the note foreign.loop.
- **Ties.** A key that still sounds is held on and not struck again: polyfon. In CMF a note of gate 255 is continued by the
  same key that begins where it ends: read.
- **Instruments.** The banks give the 128 programs of General MIDI. MFi 1 has six voices of its own, mapped as its players
  map them: polyfon. Voices for one maker's sound source (Yamaha, Fuetrek, Rohm) are left out with foreign.voices, and
  General MIDI's instruments play.
- **Drums and an instrument on one channel** by turns become two MIDI channels, the drums on 10 when that is free.
- **Left out**: recorded sounds (foreign.sounds), pictures, words, lamp and motor.

## iMelody and RTTTL

One voice. The instrument is the square lead (program 81), which is nearest to a phone's buzzer and what Android takes.
iMelody: the styles S0, S1 and S2 decide how much of a note's length is a rest (S0 a short one, S1 none, S2 half), V0 to
V15 are the volume, repeats are played out, one without end is marked as the loop. RTTTL: missing settings are a duration
of 4, octave 6 and 63 beats a minute; the A of octave 4 is 440 Hz.

## XMF

The tree is walked from the root; the first Standard MIDI File is the tune, a DLS bank beside it becomes the tune's own
instruments (`Song::soundBank`) and is written again by saving as .rmi or as a project. Content packed with zlib is
unpacked by a decoder of our own, to 64 MB at the most. Content packed in a maker's own way, encrypted content and content
that lies in another file are not read.

## Named, not read

Feelsound (.dxm), MFM of Faith (.mfm), P-Melody, Cyara, dot-i and J-SKY's old melodies are named in the browser and in
the message, no more. Nobody has published how they are built, and there were no files to find it out from.
