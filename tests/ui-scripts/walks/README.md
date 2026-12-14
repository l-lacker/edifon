# The beginner's five roads

One scripted run per road, a picture at every step, to be read as a beginner reads them (see the report walk.md for what they showed).
Run all of them with `run.cmd <scratch folder> [lang] [scale]` (English, Russian with `ru`, 150 percent with 1.5). Always hidden, no
sound. The clicks are placed for 1280x800 at scale 1 and the English interface; at 1.5 or in Russian some moves land beside a
control and the picture shows it. Delete the scratch folder afterwards.

| Script | Road | Needs |
| --- | --- | --- |
| road1.txt, open-given.txt | the start page, Write a new tune, steps, Play, a voice, File Export, the ringtone page, Export, then the file opened again from the command line | EDIFON_EXPORT_FOLDER |
| road2.txt | opens a corpus ringtone given on the command line, moves one note, File Save, then compare with edifon-cli events | a copy of GuitarMan.mmf |
| road3.txt, road3b.txt | a MIDI file turned into a ringtone: MA-2 (the exporter refuses) and MA-3 (written) | EDIFON_IMPORT_DEMO, EDIFON_EXPORT_FOLDER |
| road4.txt | a ringtone from a sound: keeps a part, makes the tune, exports | EDIFON_SOUNDTUNE_DEMO, EDIFON_EXPORT_FOLDER |
| road5.txt | Convert many files from the start page: Ringtone kind, a trial, the run | EDIFON_BATCH_FILES (a folder with .mid files, which gets .mmf files beside them) |

The start page rows that open the system's file dialogs (Open, Turn a MIDI file, Make from a sound) cannot be answered in a hidden run, so
roads 2 to 4 open the same dialogs through the development switches and a file on the command line. "In one folder" in the batch window
also opens a system dialog: do not click it in a script.
