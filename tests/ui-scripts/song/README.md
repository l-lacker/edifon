Scripts for the Song window and the About box. Run from the repository root, always hidden, for example:

    build/msvc-x86-debug/bin/edifon.exe --hidden --size 1280x800 --scale 1 --demo --script tests/ui-scripts/song/<file>

Pictures go to out/ (create it first). Add --theme silver and --scale 1.5 to check the light theme and a larger scale.

- open.txt: F9 opens the Song window docked in its narrow column (captions above the fields).
- wide.txt: drags the dock splitter wide (captions at the left) and scrolls the window.
- edit-fields.txt: types into fields (Latin, Cyrillic, Japanese), Enter, Tab, Escape and click away, Today, a check box, two undos.
- empty-and-knob.txt: clears the title (empty state), then turns the master volume knob, double-clicks it, drags and undoes.
- add-title.txt: the Add a title button puts the cursor in the Title field.
- look-wide-scale15.txt: wide window at scale 1.5 (use with --theme silver --scale 1.5).
- look.txt: the narrow window for a theme and scale given on the command line.
- narrow-bottom.txt: the narrow window scrolled down to the facts and the volume knob.
- about.txt and about-scale15.txt: the About box from the Help menu; Escape closes it (about-scale15 for --scale 1.5).
