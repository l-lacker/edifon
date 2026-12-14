Scripts for the "About this tune" window (View menu). Run from the repository root, always hidden:

    build/msvc-x86-debug/bin/edifon.exe --hidden --size 1280x800 --scale 1 --demo --windows stats --script tests/ui-scripts/stats/<file>

Pictures go to out/ (create it first). Add --theme silver, --scale 1.5 and --lang ru to see the other looks. Add --software in a
locked session. The development switch EDIFON_PROBLEMS_DEMO=errors gives the tune more notes at once than the chip plays, so that
the red numbers and their hints can be looked at.

- show.txt: the window as it opens.
- sort.txt: a click on the Notes header sorts the channels by notes, a second click reverses it.
- select.txt: a click on the third row chooses that channel (the piano roll, not on screen here, would follow it).
- red.txt: with EDIFON_PROBLEMS_DEMO=errors, rests the mouse on a red number so that its reason shows in the status bar.
- empty.txt: run with --new instead of --demo: a tune without notes says what to do and offers the piano roll.
