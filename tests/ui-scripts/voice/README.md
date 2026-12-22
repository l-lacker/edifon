# Voice window scripts

Input scripts for src/app/windows/voice.cpp and src/app/windows/voice/. Run each from a scratch folder, since the
pictures are written to the current directory, and always hidden:

    set EDIFON_VOICE_TUNE=ma7:0
    build/msvc-x86-debug/bin/edifon.exe --hidden --size 1280x1400 --scale 1 --demo --script tests/ui-scripts/voice/<file>

EDIFON_VOICE_TUNE=<chip>[:<channel>] (ma1, ma2, ma3, ma5, ma7) replaces the tune at the start with a made-up one for
that chip (app/windows/voice/voice_edit.h, voiceDemoTune) and shows the given channel. Its channels, from 0:

| Chip | Channels |
| --- | --- |
| ma7 | 0 FM, four operators, filter, fixed frequency on operator 1; 1 FM, two operators; 2 wave built into the chip, filter; 3 the tune's wave with a loop, filter and pitch envelope; 4 a voice of three key zones; 5 a voice kept as raw bytes; 6 the preset GrandPno, five key zones, settings from default.m7p; 9 drums (Standard kit) |
| ma5 | 0 FM four; 1 FM two; 2 built-in wave; 3 the tune's wave; 4 AL over FM; 5 AL over a wave with noise; 6 the preset SquareLd, settings known; 9 drums (Standard kit) |
| ma3 | 0 FM four; 1 FM two; 2 built-in wave; 3 the tune's wave; 4 SquareLd; 9 drums |
| ma2, ma1 | FM voices, then SquareLd (MA-2); drums on channel 9 (MA-2) or the last channel (MA-1) |

Every script presses F4 for the window and F6 and F8 to hide the Channels and the Browser, so that the Voice window
fills the workspace. The presets' settings come from the voices folder of the build (`tools\fetch-voices.cmd`); without
it a preset shows the sentence and the Make it my own buttons instead. On a screen smaller than 1400 pixels the window
is clamped to the screen's height (1100 on the machine they were written on), and the coordinates assume that. Add
`--theme silver` for the light theme and `--lang ru` for Russian. Do not script the copy, paste, save and load
buttons: copy writes the owner's clipboard and save and load open the system's dialogs.

| Script | What it does | Run with |
| --- | --- | --- |
| preset.txt | a preset shown at once; the wheel makes the tune's copy, undo, a drag copies it again as one step, the Edit menu | ma5:6 |
| ma7.txt | an MA-7 FM voice from the top to the filter; drags the filter's attack point | ma7:0 |
| wave7.txt | an MA-7 wave voice: the tune's wave, filter and pitch envelope; the wave chooser | ma7:3 (or ma7:2) |
| zones.txt | a multi-zone voice: chooses zone 3 on the map and opens its wave chooser | ma7:4 |
| al.txt | an AL voice: the AL part and its filter | ma5:4 or ma5:5 |
| more.txt | renames the voice by double-clicking its name, the wheel on Octave, Compare, Duplicate, the chooser | ma5:0 |
| chooser.txt | opens the chooser, searches for "bass", chooses two voices, closes, undoes | ma5:0 |
| library.txt (in ../fit) | the chooser with Yamaha's libraries, a library voice copied into the tune | voices folder filled |
| look.txt | a four-operator voice, scrolled to the waveforms | ma5:0, --theme silver |
| keys.txt | the keyboard with the computer's keys and with the mouse | ma5:0 |
| scale150.txt | at 150 percent | ma7:0, --scale 1.5 |
| narrow.txt | a narrow window: the panels wrap and the editor scrolls | ma7:3, --size 720x1000 |
| kits.txt | a drum channel: the kit's list scrolled to Bass Drum H, then Snare M chosen and its first change | ma5:9 (or ma7:9) |
| drummenu.txt | the menu of one drum and the chooser opened for it alone | ma5:9 (or ma3:9, ma7:9) |
| preset7.txt | an MA-7 preset of five key zones: zone 3 chosen, its first change copies every zone | ma7:6 |
| demo-kinds.txt | the wavetable, AL, raw and MA-2 editors, with EDIFON_VOICE_DEMO=wave, al, raw or ma2 instead | --size 1280x1400 |
