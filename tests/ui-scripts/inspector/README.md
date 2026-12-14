Scripts for the Inspector window, run with `run.cmd [theme] [scale] [lang]` (they need the build in build\msvc-x86-debug and the demo
ringtones, see EDIFON_CORPUS_DIR). The file to show is set by the development switch EDIFON_INSPECT=<path>, which also opens the window;
EDIFON_INSPECT2=<path> is the second file of a comparison.

- empty.txt: F12 with nothing to show: what the Inspector is for and the button that opens a file
- start.txt: no tune at all: the Browser and the Inspector open from the start page with F8 and F12 (run without --demo)
- tree.txt (StreamStreeeo.mmf, MA-5 with a stream wave): a contents information table, the events of a sequence, setup messages
- graphics.txt (a SCAS file with a graphics track): pictures of the scenes, then one picture of the track
- voices.txt (TheWholeEnchilada.mmf, MA-7): the setup messages, a voice chosen and its named parameters at the right
- hv.txt (the same file): the voice synthesis chunk and its setup
- phrase.txt (a SMAF Phrase file): the voices and the events of a phrase
- compare.txt: two files side by side: the chunks that differ, the bytes that differ in red, the one-line summary

The click positions are for scale 1 and a 1600x1000 window.
