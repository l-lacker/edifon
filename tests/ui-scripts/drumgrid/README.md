# Drum grid scripts

Input scripts for the channel rack's drum grid (src/app/windows/channel_rack.cpp, channel_rack/drum_grid.*). Run each
from a scratch folder, since the pictures are written to the current directory, and always hidden:

    build/msvc-x86-debug/bin/edifon.exe --hidden --size 1280x1400 --scale 1 --demo --script tests/ui-scripts/drumgrid/<file>

On a screen smaller than the size asked for, the window is clamped to the screen's height (1100 on the machine
they were written on); the coordinates assume that. Add `--theme silver` or `--lang ru` to see the same in the light
theme or in Russian.

| Script | What it does | Run with |
| --- | --- | --- |
| grid.txt | opens the demo's drum grid, sets a clap, paints claps, erases some with the right button, changes velocities with the wheel and with Shift and a drag, shows the Edit menu, undoes twice | --size 1280x1400 |
| newtune.txt | a new tune: the empty rack, then channel 1 and the drum channel; the grid opens by itself | --size 1280x900 |
| more.txt | a double click on a name opens the Voice window, on a melody's notes the piano roll; the grid scrolled to Add a sound | --size 1280x1400 |
| scale150.txt | selecting the drum channel opens its grid, at 150 percent | --scale 1.5 --size 1400x1400 |
| play.txt | the playing step lit in the grid; needs the engines (EDIFON_ENGINES_DIR) | --size 1280x1400 |
