# Piano roll input scripts

Each file feeds recorded input to the program and saves pictures (see the comment at the top of src/app/main.cpp).
Run them from the folder the pictures should go to, with the demo tune and the default layout:

    edifon.exe --hidden --size 1280x800 --scale 1 --demo --script <file>

The coordinates assume 1280x800 at scale 1; look.txt also works with `--theme silver` and `--scale 1.5`.

| Script | What it checks |
| --- | --- |
| draw_move_resize_delete.txt | drawing three notes, moving, resizing, deleting with the right button, four undos |
| select_copy_paste.txt | rectangle selection, moving a selection, Ctrl+C, seeking in the ruler, Ctrl+V, Ctrl+D, arrows, Delete, the Undo label |
| lane.txt | a velocity ramp, dragging the divider, drawing and removing a Volume curve, the Pan lane |
| zoom_scroll.txt | Ctrl+wheel, Alt+wheel, wheel, Shift+wheel and the middle button |
| paint_erase_copy.txt | the Paint tool, deleting with a right-button drag, Shift+drag copies, the Erase tool |
| channels_play.txt | the channel chooser, the first view of another channel, the keyboard, the view following playback |
| empty.txt | what an empty channel says, the Draw notes button |
| key_chords.txt | run with `--windows pianoroll`: the Key chooser, Stay in key, chords drawn inside A minor and dragged up |
| tools_transpose.txt | the Tools menu, the Transpose box with its preview, OK |
| tools_arpeggio_menu.txt | Arpeggio on chords, the menu of empty grid, Ctrl+A and the selection in words |
| zoom_fit.txt | Zoom to fit from the menu and Ctrl+F |
| tools_scale150.txt | Ctrl+Q and the Quantize box; with --scale 1.5 the tool row wraps |
| look.txt | the window at rest, for judging themes and scales |
| markers.txt | run with `--windows pianoroll`: a loop marked on the ruler, the markers' menu, a stop typed as 2:4, the box of the TIME display |
