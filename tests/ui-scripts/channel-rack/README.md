# Channel rack scripts

Input scripts for the channel rack (src/app/windows/channel_rack.cpp). Run each from a scratch folder, since the
pictures are written to the current directory:

    build/msvc-x86-debug/bin/edifon.exe --hidden --size 1280x800 --scale 1 --demo --script tests/ui-scripts/channel-rack/<file>

Add `--theme silver` (or another theme) to see the same in another look. Coordinates are for the size and scale
named here; the window layout at that size is the one the program builds on its first start.

| Script | What it does | Size and scale |
| --- | --- | --- |
| steps.txt | adds channel 5, toggles two steps, drags across steps with the left button, clears some with the right, undoes twice | 1280x800, 1 |
| knob-mute-solo.txt | drags a volume knob, shows the Edit menu's undo label, undoes; mutes a channel, solos another with Ctrl+click and solos it again to undo | 1280x800, 1 |
| menu-rename.txt | opens a channel's right-click menu and its Colour submenu, picks a colour, renames the channel in place with a name too long to fit | 1280x800, 1 |
| colour-fill-remove-keys.txt | colour from the menu, Fill every 4 steps, Clear this pattern's notes and Remove channel on an added channel, then up and down keys | 1280x800, 1 |
| header-play.txt | adds a pattern, renames it, steps back with the arrow, opens the chooser, makes the pattern 64 steps, fills a channel and plays | 1280x800, 1 |
| pianoroll-open.txt | closes the piano roll with F7, then opens it by double-clicking a name and by clicking a picture of notes | 1280x800, 1 |
| empty.txt | a new tune: the empty rack, the list of channels with channel 10 as drums, the menu of a drum channel | 1280x800, 1 |
| look-silver.txt | the demo in the light theme (run with `--theme silver`) | 1280x800, 1 |
| look-150.txt | the demo at 150 percent (run with `--scale 1.5`) | 1280x800, 1.5 |
| steps-150.txt | adds channel 4 and sets steps by clicks and a drag, opens a menu | 1400x1300, 1.5 |
| narrow.txt | a narrow window: names cut with an ellipsis, steps scrolled with Shift and the wheel | 760x900, 1.5 |
| narrow-bar.txt | a narrow window: the bar under the steps dragged | 640x800, 1 |
