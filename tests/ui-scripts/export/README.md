Scripts for the Export dialog. Run from the repository root, always hidden, for example:

    build/msvc-x86-debug/bin/edifon.exe --hidden --size 1280x800 --scale 1 --demo --script tests/ui-scripts/export/<file>

Pictures go to out/ (create it first). The system's Save dialog cannot be scripted, so development runs set environment
variables: EDIFON_EXPORT_FOLDER=<folder> writes the file there under the tune's name instead of asking, and
EDIFON_EXPORT_SLOW_MS=30 waits that long after every 10 ms block of a sound render, so that it can be looked at while
it runs (without it the demo renders in about a second). The sound pages need the engines (tools\fetch-engines.cmd).
Clicks are placed for 1280x800 at scale 1.

- pages.txt: Ctrl+E, then the MIDI, Sound and Ringtone pages.
- midi-export.txt: exports the MIDI file (set EDIFON_EXPORT_FOLDER) and shows the result page.
- write-fails.txt: the same into a folder that does not exist (set EDIFON_EXPORT_FOLDER to one): the problem page with its details fold.
- render.txt: renders the sound slowly (set both variables): progress at three moments, then the result page.
- cancel.txt: the same, cancelled half way: back on the options with a note, and no file.
- no-engine.txt: the Sound page when the engines are missing (rename build/msvc-x86-debug/bin/engines first).
- look.txt: the dialog for a theme and scale given on the command line (--theme silver --scale 1.5).
