Scripts for the Inspector window, run with `run.cmd [theme] [scale]` (they need the build in build\msvc-x86-debug and the demo
ringtones, see EDIFON_CORPUS_DIR). The file to show is set by the development switch EDIFON_INSPECT=<path>, which also opens the window.

- empty.txt: F12 with nothing to show: what the Inspector is for and the button that opens a file
- tree.txt (StreamStreeeo.mmf, MA-5 with a stream wave): the tree, a contents information table, the events of a sequence, setup messages
- hex.txt (China1.mmf, MA-2 with an audio track): the tree scrolled to the audio waves, a wave with its picture, a byte under the mouse
- findings.txt (Er_Crc.mmf, a wrong CRC): the findings list unfolds, a click on a finding selects the CRC and scrolls the hex view to it

The click positions are for scale 1 and a 1600x1000 window.
