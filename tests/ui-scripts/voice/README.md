# Voice window scripts

Input scripts for src/app/windows/voice.cpp and src/app/windows/voice/. Run each from a scratch folder, since the
pictures are written to the current directory, and always hidden:

    build/msvc-x86-debug/bin/edifon.exe --hidden --size 1280x800 --scale 1 --demo --script tests/ui-scripts/voice/<file>

The scripts that make a voice the tune's own assume the voices folder of the build is filled (`tools\fetch-voices.cmd`), so that "Make it my own" is one button and copies the preset's settings; without it the buttons sit elsewhere.

Most scripts ask for `--size 1280x1400`; on a smaller screen the window is clamped to the screen's height (1100 on
the machine they were written on), and the coordinates assume that. Add `--theme silver` for the light theme.

| Script | What it does | Run with |
| --- | --- | --- |
| chooser.txt | opens the chooser, searches for "bass", chooses two voices one after the other, closes, undoes | --size 1280x800 |
| library.txt (in ../fit) | the chooser with Yamaha's libraries, a library voice copied into the tune | --size 1280x800, voices folder filled |
| own.txt | makes the preset the tune's own, drags the decay point of operator 2, shows the Edit menu, undoes, chooses algorithm 5 | --size 1280x1400 |
| look.txt | a four-operator voice, scrolled to the waveforms | --size 1280x1400 --theme silver |
| more.txt | renames the voice by double-clicking its name, changes its octave with the wheel, Compare, Duplicate | --size 1280x1400 |
| keys.txt | the keyboard with the computer's keys and with the mouse | --size 1280x800 |
| scale150.txt | a four-operator voice at 150 percent | --scale 1.5 --size 1280x1400 |
| narrow.txt | a narrow window: the operator panels wrap and the editor scrolls | --size 720x1000 |
| demo-kinds.txt | the wavetable, AL, raw and MA-2 editors, with EDIFON_VOICE_DEMO=wave, al, raw or ma2 | --size 1280x1400 |
