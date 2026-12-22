# The beginner's five roads

One scripted run per road, a picture at every step, to be read as a beginner reads them (see the report walk.md for what they showed).
Run all of them with `run.cmd <scratch folder> [lang] [scale]` (English, Russian with `ru`, 150 percent with 1.5). Always hidden, no
sound. The scripts name the controls they click by their labels (`click-item Export...`, `click-item step@5`, see the comment
at the top of src/app/main.cpp), so they keep working when rows are added and run in Russian too; only the drags inside the piano
roll's grid and the sound's wave are given as places inside those surfaces (`move-in`), which depend on the window's size.
`dump-items <file>` in a script writes every label of a frame, to write new steps by. Delete the scratch folder afterwards.

| Script | Road | Needs |
| --- | --- | --- |
| road1.txt, open-given.txt | the start page, Write a new tune, steps, Play, a voice, File Export, the ringtone page, Export, then the file opened again from the command line | EDIFON_EXPORT_FOLDER |
| road2.txt | opens a corpus ringtone given on the command line, moves one note, File Save, then compare with edifon-cli events | a copy of GuitarMan.mmf |
| road3.txt, road3b.txt | a MIDI file turned into a ringtone: MA-2 (the exporter refuses) and MA-3 (written) | EDIFON_IMPORT_DEMO, EDIFON_EXPORT_FOLDER |
| road4.txt | a ringtone from a sound: keeps a part, makes the tune, exports | EDIFON_SOUNDTUNE_DEMO, EDIFON_EXPORT_FOLDER |
| road5.txt | Convert many files from the start page: Ringtone kind, a trial, the run | EDIFON_BATCH_FILES (a folder with .mid files, which gets .mmf files beside them) |
| titlebar.txt | presses and double clicks on the title bar, with and without an open menu; the window is maximised and restored | the demo tune (--demo) |

The start page rows that open the system's file dialogs (Open, Turn a MIDI file, Make from a sound) cannot be answered in a hidden run, so
roads 2 to 4 open the same dialogs through the development switches and a file on the command line. "In one folder" in the batch window
also opens a system dialog: do not click it in a script.
