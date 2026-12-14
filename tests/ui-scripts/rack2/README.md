# Channel rack, second round, and first steps

Input scripts for the rack's window of bars, its channel menu and the first steps card. Run each from a scratch
folder, since the pictures are written to the current directory, and always hidden:

    build/msvc-x86-debug/bin/edifon.exe --hidden --size 1280x900 --scale 1 --demo --script tests/ui-scripts/rack2/<file>

On a smaller screen the window is clamped to the screen's height (1100 on the machine they were written on); the
coordinates assume that. Add `--theme silver` or `--lang ru` to see the same in the light theme or in Russian.

| Script | What it does | Run with |
| --- | --- | --- |
| long.txt | an imported MIDI file opened through the import dialog: the pager of bars, the drum grid of its drum channel, the next bars, one window of 16 steps | EDIFON_IMPORT_DEMO=<file.mid>, --size 1280x1400 |
| menu.txt | the arrow on a channel's name opens its menu; a drum channel's menu; Duplicate channel | --size 1280x900 |
| first.txt | a new tune shows the first steps card; a step, Play, a double click on a name and Export tick it off; it goes away | EDIFON_ENGINES_DIR=<engines> for Play, --size 1280x900 |
| s15.txt | a new tune at 150 percent: the card and the open kit | --scale 1.5 --size 1400x1400 |
