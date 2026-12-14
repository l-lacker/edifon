# Roadmap

The order things are built in. Each step ends with something that works and is tested.

## 1. Foundation

- Repository, build, the look of the interface, the control set. Done: five themes, a custom title bar, tooltips,
  English and Russian, interface sizes, pictures and scripted input for checking the look without a person.
- Knowledge: specifications of the format, the emulator DLLs' interface, what the old tools did. Done:
  `docs/spec`, `docs/research`; open questions are listed at the end of each specification.
- A toolchain whose output runs on Windows XP, and a check of every build against XP's and Windows 7's system DLLs.
  Done on paper and by static audit (`docs/dev/toolchain.md`); a run on a real XP has not happened.
- Platform layer, MIDI files, audio output and MIDI input, the song model with undo. Done.

## 2. Sound

- The engine host with Yamaha's DLLs, checked sample for sample against the reference renders.
- Audio output. Open a file and play it: position, seek, loop, lamp, motor, levels, clipping.
- `edifon-cli render`.

## 3. Files

- SMAF container without loss, every chunk type; MIDI files.
- Sequences of every format type decoded and encoded; voices, waves, contents information.
- The song model; import and export; saving a file that was not changed gives the same bytes.
- The inspector: the chunk tree with every field explained.

## 4. Editing

- Channel rack, piano roll, playlist, event list, undo.
- Target chip switch with a report of what changes.
- Checks and meters while you work.

## 5. Voices and waves

- FM, wavetable and AL voice editors with live audition; Yamaha's voice files and libraries.
- Samples and stream audio from WAV, with the conversions done in the program.

## 6. Converters

- MIDI to SMAF for every chip, with voice mapping that sounds right.
- SMAF to MIDI and to audio; between generations; loudness and trimming; MFi.
- The batch window and the command line for all of them.

## 7. Multimedia

- HV-Script editor and voice.
- Pictures, text and karaoke.
- SMAF Phrase.
- MA-7 effects and 3D.

## 8. Finish

- English and Russian throughout, settings, first-run page, help.
- Packaging, the compatibility audit as a release gate.
