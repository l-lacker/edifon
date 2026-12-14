Scripts for the tune tools (Tools menu). Run from the repository root, always hidden, for example:

    build/msvc-x86-debug/bin/edifon.exe --hidden --size 1280x800 --scale 1 --demo --script tests/ui-scripts/tunetools/<file>

Pictures go to out/ (create it first). The dialog has no key of its own, so every script opens it from the Tools menu; the clicks
are placed for English at scale 1 (ru-cutfade.txt and look-scale15.txt have theirs). The development switch
EDIFON_TUNETOOLS_DEMO=1 replaces the demo with an eight-bar tune that has a long note over several bars, drums, and things to
tidy up, so that every tool has something to list.

- menu.txt: the Tools menu. loudness.txt, cutfade.txt, speed.txt, transpose.txt, tidy.txt: each tool's page as it opens.
- loudness-apply.txt: turning the knob lists the volumes that would change; Apply; Undo puts it back (one step).
- cutfade-change.txt (with the demo switch): the two handles keep bars 5 to 8, a fade out is added, the list shows the transform's words.
- speed-set.txt: 200 percent shows the new tempo and length. transpose-up.txt: three octaves up lists the channels that move.
- look.txt (--theme silver), look-scale15.txt (--theme silver --scale 1.5), ru-cutfade.txt (--lang ru): the same pages in other looks.
