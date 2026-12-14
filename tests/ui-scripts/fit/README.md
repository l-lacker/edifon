# Chip change, MIDI import and library voices scripts

Input scripts for src/app/windows/chip_chooser.cpp (changing the chip with a report), src/app/windows/import_dialog.cpp
(turning a MIDI file into a ringtone) and the real voice sources of the Voice window. Run each from a scratch folder,
since the pictures are written to the current directory, and always hidden:

    build/msvc-x86-debug/bin/edifon.exe --hidden --size 1280x800 --scale 1 --demo --script tests/ui-scripts/fit/<file>

The library scripts need the voices folder of the build: `tools\fetch-voices.cmd build\msvc-x86-debug\bin`. The import
script needs EDIFON_IMPORT_DEMO set to a MIDI file (the pictures were taken with BluesyPosition.mid from the Sound
Decorator's samples in the reference material).

| Script | What it does | Run with |
| --- | --- | --- |
| chip-change.txt | the demo to MA-2: the dialog, Details, a policy off and on, Change the chip, the Edit menu | --scale 1 (and --theme silver) |
| import.txt | the import dialog for a MIDI file, MA-2 chosen, Details, Open the tune | EDIFON_IMPORT_DEMO=<file.mid> |
| library.txt | the voice chooser with the libraries read in the background, a search, a library voice copied into the tune, undo | voices folder filled |
| own-default.txt | Make it my own from Yamaha's default voice list; a ROM preset that falls back to a plain voice | voices folder filled |
