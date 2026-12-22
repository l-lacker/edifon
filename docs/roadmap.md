# Roadmap

The order things were built in, and where each stands. "Done" means built, merged into main and covered by the test
program (1,022 cases on 2026-12-14) or by pictures taken from hidden runs; where something was only read or assumed,
the line says so.

## 1. Foundation

Done. Repository, build, the look of the interface, the control set: five themes, a custom title bar, tooltips,
English and Russian, interface sizes, pictures and scripted input for checking the look without a person, drawn by
Direct3D 9 or, where there is no display, by a software renderer. Specifications of the format, of the emulator
DLLs' interface and of what the old tools did are in `docs/spec` and `docs/research`; open questions are listed at
the end of each. The platform layer, MIDI files, audio output, MIDI input and the song model with undo are done.

The toolchain whose output runs on Windows XP is done on paper and by static audit: every program is checked
against the export lists of the system DLLs of XP SP3 and Windows 7 SP1 (`docs/dev/toolchain.md`). Nothing has been
run on a real Windows XP or Windows 7 yet.

## 2. Sound

Done. The engine host runs Yamaha's DLLs in a process of its own and is checked against reference renders. The
player plays the tune through the file it would be saved as, follows edits while playing, sounds keys played by
hand, previews files with seek, volume, key and speed, plays recorded sounds, speech and SMAF Phrase files, shows
position, levels, lamp, motor and the size of the file, and has a metronome. `edifon-cli render` and the Export
dialog write WAV.

MIDI tunes play with FluidSynth and a sound bank (`docs/dev/soundfont-player.md`), without Yamaha's engines, and a
ringtone whose engine is missing plays that way too. Levels were compared with the fluidsynth program, not by ear.

Open: keys played by hand on an MA-7 tune use MA-5 voices (the MA-7's live interface could not be driven); a seek
into the middle drops notes that began earlier; phrases play on the MA-5 engine only.

## 3. Files

Done. The SMAF container without loss; sequences of every format type; voices, waves and contents information;
MIDI files; the project file with voices, samples, speech scripts, pictures and the source ringtone. A ringtone
opens as a tune, gets its tempo from its notes, and is written back; measured on 1,262 files of the demo collection
and Yamaha's tools: every one of the 1,221 that are ringtones is saved unchanged as the identical file, also with
its tempo found, and 808 of the 809 the emulators play render the same after being decoded and encoded again
(`docs/spec/conversion.md`). Recorded sound, speech and pictures are written from the tune itself; the standard
voices a tune plays are written into the file as Yamaha's converter did. The Inspector shows a file as it is on
disk and compares two files.

Open: MA-2 drums from a MIDI file are played at their own keys and at full velocity, where Yamaha's converter
moved each drum to a channel of its own and turned velocity into expression; the MA-7 has no standard voice set
to write; a ringtone of a few notes cannot have its tempo told.

## 4. Editing

Done. Channel rack with step and drum grids and a pager for long patterns, piano roll with tools, keys and chords,
playlist with a tempo lane, event list, undo with a history list, recording from the typing keyboard and a MIDI
keyboard, step entry. Start and stop markers and a loop on the rulers of the piano roll and the playlist. The target chip can be changed with a report of what changes; checks run while you work and
offer fixes. The patterns of a tune that has none can be found, with the sound proven unchanged. Recovery copies of
unsaved work.

Open: the named parts of a tune (ATS's rehearsal marks: intro, melody A, refrain and so on) and the scoring sections
for karaoke are kept in a file that is saved unchanged, and cannot be written or edited.

## 5. Voices and waves

Done. Editors for FM voices of MA-2, MA-3 and MA-5, for MA-7 FM and wave voices, the filter and pitch envelopes,
MA-5 AL voices and drum kits, with Yamaha's presets, voice files and libraries, also from the Browser. The voices
of an opened ringtone get the names of the presets they are. Samples from WAV, AIFF, FLAC and MP3 with the
conversions done in the program; "Ringtone from a sound", measured on the emulators for all four chips.

Open: MA-7 presets that play a wave of the tool's wave library and the chips' own ROM sets have no readable
settings; a few fields of the voice layouts are still marked as assumed in `docs/spec/smaf-voices.md`; voice
files of OPL sound cards are not read (what it would need is written down in `docs/spec/voice-files.md`).

## 6. Converters

Done. MIDI to SMAF and SMAF to MIDI for every chip, compared with Yamaha's own conversions of the same tunes
(`docs/spec/conversion.md` section 7), loudness, cutting and fading, speed, transposing and tidying for the open
tune and for many files at once, with recipes, in the window and on the command line.

The ringtones of other phones (MLD, PMD, iMelody, RTTTL, XMF) are read as MIDI tunes (`docs/spec/foreign-formats.md`)
and not written.

Open: those readers were tested on files made by the tests, not on files of real phones; recorded sounds in them are left
out; the base key of PMD's drums is a guess from the notes. Feelsound (DXM), MFM and a few others are named and not read:
nobody has published how they are built.

## 7. Multimedia

Done. Speech scripts with their marks, spoken by the engine; pictures and words on the phone's screen, words
tapped in along with the tune or taken from karaoke MIDI files; SMAF Phrase as a tune and back, with its own
checks, played by the engine.

Open: MA-7 effects and 3D positions are kept as they are in a file and cannot be edited; what a real phone shows
of words written here is assumed from Yamaha's files, not measured (the sound engines ignore graphics).

## 8. Finish

Done. English and Russian throughout with a glossary, settings, the start page with five roads, first steps, the
built-in help in both languages with F1 on every window, one running copy, file types, crash reports, a package
without Yamaha's files, and a dialog that finds Yamaha's engines and voice lists on the computer and installs them.
A beginner's five roads were walked by script twice and what they showed was put right.

Native programs for Linux and macOS, with the engine host in Wine (`docs/dev/linux-macos.md`).

Open: a run on real Windows XP and Windows 7 hardware, and on a Mac.
