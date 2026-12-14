Scripts for the Problems window and the toolbar's light. Run from the repository root, always hidden, with the development
switch that gives the tune problems of the worst kind you ask for (errors, warnings, advice, or clean for none):

    set EDIFON_PROBLEMS_DEMO=errors
    build/msvc-x86-debug/bin/edifon.exe --hidden --size 1280x800 --scale 1 --demo --script tests/ui-scripts/problems/<file>

Pictures go to out/ (create it first). Add --theme silver and --scale 1.5 to check the light theme and a larger scale.

- list.txt: F11 opens the window; the list for EDIFON_PROBLEMS_DEMO=errors.
- fix-undo.txt: presses the first fix button, then Ctrl+Z (errors).
- fix-all.txt: presses "Fix all that can be fixed", then Ctrl+Z (errors).
- goto.txt: F7 then a double click on the fifth row: the piano roll shows the channel and the play position moves (errors).
- filters.txt: switches Warnings off, then Errors off (errors).
- empty.txt: the empty state (clean).
- light.txt: one picture of the toolbar; run it once for each of clean, advice, warnings and errors to see the light's three colours.
