# Playlist input scripts

Each file feeds recorded input to the program and saves pictures (see the comment at the top of src/app/main.cpp).
Run them from the folder the pictures should go to, always hidden, with the demo tune and the default layout:

    edifon.exe --hidden --size 1280x800 --scale 1 --demo --script <file>

The coordinates assume 1280x800 at scale 1 (F5 puts the playlist where the piano roll is; the rows start under the tempo lane); look.txt also works with
`--theme silver` and `--scale 1.5`.

| Script | What it checks |
| --- | --- |
| place_move_trim.txt | placing clips, moving between rows, trimming both ends, deleting with the right button, undo |
| select_copy_paint_erase.txt | rectangle selection, Ctrl+D, Shift+drag copies, the Paint and Erase tools, the ruler switching to song mode |
| clip_menu.txt | the clip's menu: Mute, Make unique, Colour |
| markers_rows_open.txt | dragging the start and stop flags, naming a row, a double click opening the piano roll |
| empty.txt | what an empty playlist says |
| paste_zoom_scroll.txt | copy and paste at the play position, Ctrl+wheel, the wheel |
| tempo.txt | adding, moving and changing a tempo change, the wheel, undo |
| meter.txt | a meter change from the tempo lane's menu; the bars follow |
| meter_in_piano_roll.txt | the piano roll's ruler and grid follow a meter change |
| menu_fit.txt | the menu of empty rows, the selection in words, Ctrl+F |
| look.txt | the window at rest, for themes and scales |
