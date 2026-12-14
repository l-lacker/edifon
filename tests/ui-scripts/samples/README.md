Scripts for the Samples window. Run from the repository root, always hidden, for example:

    build/msvc-x86-debug/bin/edifon.exe --hidden --size 1280x1100 --scale 1 --demo --script tests/ui-scripts/samples/<file>

Pictures go to out/ (create it first). The window has no key of its own, so every script opens it from the View menu (the
clicks are placed for scale 1; look-scale15.txt has them for 1.5). A taller window (1280x1100) shows more of it.
Development switches in the environment: EDIFON_SAMPLES_DEMO=1 adds four sounds made in code (a kick, a snare, a stereo
sweep and twelve seconds of tone), EDIFON_SAMPLES_LOAD=<file>|<file> adds those WAV files, for example from
D:/GitHub/edifon-ref/yamaha/SMAF Authoring Tool/ATS-MA2-SMAF/ATS-MA2-N-j/Sample/Sample1.

- menu.txt, open.txt: the View menu and the window opened (with EDIFON_SAMPLES_DEMO=1).
- empty.txt: the window with no sound (no switch): what samples are for and the Add a sound button.
- real.txt: two real recordings (EDIFON_SAMPLES_LOAD); stereo.txt: the stereo sweep with its two channels.
- select.txt, trim.txt: a selection by dragging, then Trim to selection and undo.
- zoom.txt: the wheel zooms around the mouse down to single samples and back.
- scroll.txt: the page scrolled to the format and the use of the sound.
- use-note.txt, add-to-tune.txt: the sound as a stream started by a note; Add it to the tune makes a sound channel and a note, and undo takes them away.
- voice.txt, make-voice.txt: the sound as the wave of a voice; Make a voice from it opens the Voice window on the new voice.
- remove-asks.txt: removing a sound the tune plays asks first.
- rename.txt: double-click a name, type, Enter.
- look.txt (--theme silver) and look-scale15.txt (--theme silver --scale 1.5): the light theme and the larger scale.
