# Roadmap

The order things are built in, and where each stands. "Done" means built, merged into main and covered by the test
program or by pictures taken from hidden runs; where something was only read or assumed, the line says so. The
state below is of 2026-12-14.

## 1. Foundation

Done. Repository, build, the look of the interface, the control set: five themes, a custom title bar, tooltips,
English and Russian, interface sizes, pictures and scripted input for checking the look without a person.
Specifications of the format, of the emulator DLLs' interface and of what the old tools did are in `docs/spec` and
`docs/research`; open questions are listed at the end of each. The platform layer, MIDI files, audio output, MIDI
input and the song model with undo are done.

The toolchain whose output runs on Windows XP is done on paper and by static audit: every program is checked
against the export lists of the system DLLs of XP SP3 and Windows 7 SP1 (`docs/dev/toolchain.md`). Nothing has been
run on a real Windows XP or Windows 7 yet.

## 2. Sound

Done. The engine host runs Yamaha's DLLs in a process of its own and is checked against reference renders. The
player plays the tune through the file it would be saved as, follows edits while playing, sounds keys played by
hand, previews files, recorded sounds and speech, shows position, levels, lamp, motor and the size of the file, and
has a metronome. `edifon-cli render` and the Export dialog write WAV.

Open: playing SMAF Phrase files (the interface of the DLLs is described, not driven yet); keys played by hand on an
MA-7 tune use MA-5 voices; a seek into the middle drops notes that began earlier.

## 3. Files

Done. The SMAF container without loss; sequences of every format type; voices, waves and contents information;
MIDI files; the project file with voices, samples, speech scripts, pictures and the source ringtone. A ringtone
opens as a tune and is written back; measured on 1,262 files of the demo collection and Yamaha's tools: every one
of the 1,221 that are ringtones is saved unchanged as the identical file, and 808 of the 809 the emulators play
render the same after being decoded and encoded again (`docs/spec/conversion.md`). The Inspector shows a file as it
is on disk and compares two files.

Open: with the tempo found at opening, an unchanged save is not yet byte for byte the same; recorded sound, speech
and pictures are copied from the source file but not yet written from the tune's own samples, scripts and pictures;
preset voices are not yet written into the file from the default voice lists.

## 4. Editing

Done. Channel rack with step and drum grids, piano roll with tools, keys and chords, playlist with a tempo lane,
event list, undo, recording from the typing keyboard and a MIDI keyboard, step entry. The target chip can be
changed with a report of what changes; checks run while you work and offer fixes. Recovery copies of unsaved work.

Open: finding the patterns of an imported tune; the tempo dialog for an opened ringtone.

## 5. Voices and waves

Done. Editors for FM voices of MA-2, MA-3 and MA-5, for MA-7 FM and wave voices, the filter and pitch envelopes and
MA-5 AL voices, with Yamaha's presets, voice files and libraries. Samples from WAV, AIFF, FLAC and MP3 with the
conversions done in the program; "Ringtone from a sound".

Open: drum kits cannot be edited; MA-7 presets have no readable settings; imported voices have no names; a few
fields of the voice layouts are still marked as assumed in `docs/spec/smaf-voices.md`.

## 6. Converters

Done. MIDI to SMAF and SMAF to MIDI for every chip, loudness, cutting and fading, speed, transposing and tidying for
the open tune and for many files at once, with recipes, in the window and on the command line.

Open: how close a converted MIDI file is to Yamaha's own conversion has not been measured yet. Other ringtone
formats (i-melody MLD, PMD and the rest that PsmPlayer read) are not read or written; this is a decision, not an
oversight: Edifon is a workshop for SMAF.

## 7. Multimedia

Done. Speech scripts with their marks and a Speak button; pictures and words on the phone's screen; SMAF Phrase as a
tune and back, with its own checks.

Open: speech and pictures made in the program are not written into ringtones yet; karaoke timing cannot be edited;
MA-7 effects and 3D positions are kept as they are in a file and cannot be edited.

## 8. Finish

Done. English and Russian throughout with a glossary, settings, the start page, first steps, the built-in help with
46 pages in both languages, one running copy, file types, crash reports, a package without Yamaha's files and a
finder that installs the engines from a Yamaha tool that is on the computer.

Open: the dialog on that finder; a run on real Windows XP and Windows 7 hardware; a last pass of the help and of
the Russian after the open points above are closed.
