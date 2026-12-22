# The player of MIDI tunes

`engine::SynthCore` (src/engine/synth_core.*) plays MIDI files and live MIDI with FluidSynth 2.6.3 and a sound bank.
It has the operations of `engine::Core`, so that the player, the previews, the export and the command line drive it as
they drive Yamaha's emulators. It runs in the program itself, on a thread of `engine::LocalHost`: FluidSynth keeps no
state in globals, needs no fresh process for reproducible output, and is no foreign DLL that could take the program down.
`engine::Client` makes a LocalHost for `Chip::Synth` and a process for the others; both understand the commands of
`host_commands.h`.

FluidSynth is linked statically into every program (LGPL 2.1; its whole source and our changes are in `third_party`).
It is built without its drivers, its shell and its own MIDI player, and with its built-in system layer, so it brings no
GLib. SF3 banks are unpacked by stb_vorbis.

## Levels

| What | Value | Why |
| --- | --- | --- |
| synth.gain | 0.5 at 100 percent | FluidSynth's own 0.2 is quiet. 0.5 is what polyfon settled on for the same bank (its docs/midi.md) |
| Limiter | ceiling 0.97 of full scale | a block that would pass it is turned down, within 1 ms and before its first sample that would; the level comes back by 0.2 dB a block (10 ms). As in polyfon. A file built to be too loud clipped 55,553 samples at the same gain without it and none with it (peak -0.26 dBFS) |
| Volume, expression, velocity | 40 log(v / 127) dB | General MIDI's curve, FluidSynth's own |
| Master volume | the same curve | FluidSynth ignores the messages: GM's F0 7F 7F 04 01, GS's 40 00 04 and XG's 00 00 04 are taken here. Measured: -11.8 and -24.0 dB for 64 and 32, against -11.9 and -24.0 expected |
| Reverb | off | the instruments then sound clear, and as in polyfon it is the listener's choice. Settings, Sound switches it on |
| Chorus | on | as in polyfon; it does nothing to instruments that do not ask for it |
| Polyphony | 256 voices | as in polyfon |
| Sample rate | 48 kHz, 16 bit | as the engines give |

Checked against the fluidsynth 2.3.4 program with the same bank, gain and effects, over windows of a full arrangement:
the median difference of level is 0.04 dB; of a string piece 0.40 dB. Nobody has compared the sound by ear with other
players yet.

## What is added to FluidSynth

- GS and XG messages for the volume, pan and sends of a part, and which parts play drums ("use for rhythm part"; XG's
  part mode and drum banks).
- SP-MIDI's vibrator channel: a channel with bank 121/6, program 124 runs the motor lamp and makes no sound.
- Up to four ports: a track with a port message plays on channels 17 to 64, channel 10 of every port being drums.
- A bank that comes with the file (.rmi with DLS or SF2) is asked before the bank of the settings.
- **Seeking**: everything up to the place is taken in without sound (programs, controllers, bends, messages), and the
  notes that would still be held are struck. A start in the middle thus sounds as the tune does there.
- **Loops**: a pass after the first begins at the cue point "START", which the export for playback writes at the start of
  the loop.
- **The end**: notes ring out for up to five seconds after the last event, sooner when it is silent; the position stands
  at the length meanwhile.
- The programs a file uses are loaded before it starts, so that no note waits for a disk.
- Every start begins on a multiple of 64 frames, FluidSynth's own block, so that the same start gives the same samples to
  within a few units of the last place.

## The bank

`findSoundBank()`: the setting or `--soundfont`, else the environment variable `EDIFON_SOUNDFONT`, else
`GeneralUser-GS.sf3` in the folder `soundfonts` beside the program (`share/edifon/soundfonts` or `Resources/soundfonts`
where the program is installed), else any bank there, else in Edifon's folder of the user's profile. A bank is shared
between the synths that play at once; the lock for that is one of the patches in `third_party/fluidsynth/patches`.

## Ringtones without Yamaha's engine

`app::readAsMidi` makes a MIDI tune of anything that opens. When the engine of a ringtone's chip is missing the player
plays that instead and says so in the hint bar. The notes and the tempo are right; the chip's voices are General MIDI
instruments with the same numbers. Export does the same and says so before it renders.
