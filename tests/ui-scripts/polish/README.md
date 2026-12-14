# The polish set

`pictures.py` takes about sixty pictures of the whole interface in fixed situations (every window alone, empty and
with the demo tune, a MIDI file, five themes, four scales, three window sizes, Russian (every window and dialog again with --lang ru, names start with ru-), a hover, a menu, the
dialogs), always hidden:

    py tests/ui-scripts/polish/pictures.py build/msvc-x86-debug/bin/edifon.exe <folder> [--software] [part of a name ...]

`--software` draws with the software renderer, which is what a locked session needs.

Take the set before and after a change and compare the two folders. The MIDI picture needs the corpus of the
reference material and is left out without it.
