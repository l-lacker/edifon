Scripts for "Ringtone from a sound". Run from the repository root, always hidden, for example:

    build/msvc-x86-debug/bin/edifon.exe --hidden --size 1280x800 --scale 1 --demo --script tests/ui-scripts/soundtune/<file>

Pictures go to out/ (create it first). The system's Open dialog cannot be scripted, so the dialog is raised at the start by a
development switch: EDIFON_SOUNDTUNE_DEMO=<a sound file>, or test-stereo (1.5 s, two channels), test-long (12 s) or test-huge
(72 s) for sounds made in code. The clicks are placed for 1280x800 at scale 1.

- dialog.txt: the dialog as it opens (test-stereo). look.txt: the same for a theme, a language or a scale given on the command
  line (--lang ru, --theme silver --scale 1.5).
- part.txt: dragging across the waveform keeps another part; the length and the sizes follow.
- chip-quality.txt: another chip and another quality.
- huge.txt (test-huge): keep all of 72 seconds; MA-3 at the best quality cannot hold the file (red, button dim), MA-2 cuts the sound.
- make.txt (test-long): Make the ringtone opens the new tune with its sound channel.
- start.txt (run without --demo): the start page with its new row. menu.txt: File > Ringtone from a sound...
