Scripts for the Events window. Run from the repository root, always hidden, for example:

    build/msvc-x86-debug/bin/edifon.exe --hidden --size 1280x800 --scale 1 --demo --script tests/ui-scripts/events/<file>

Pictures go to out/ (create it first). Add --theme silver and --scale 1.5 for the light theme and a larger scale. The clicks are
placed for 1280x800 at scale 1 with F10 opening the window as a tab beside the piano roll.

- open.txt: F10 shows the lead channel of the demo as a list.
- edit-cells.txt: selects a row (the play position follows), types a velocity out of range (clamped, said below the list), undoes it, moves a note by typing a time, undoes it, types a bad time.
- filter.txt: searches for a note name and a kind, finds nothing, switches the Notes kind off.
- select-delete-paste.txt: Shift and Ctrl selection, Ctrl+A, Delete, undo, then Ctrl+C and Ctrl+V at another play position.
- add-event.txt: the Add event menu adds a note and a voice change; two undos take them away.
