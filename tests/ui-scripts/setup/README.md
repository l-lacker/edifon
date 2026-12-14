# Engine setup and tempo dialog scripts

Input scripts for src/app/windows/engine_setup.cpp ("Set up the sound engines") and src/app/windows/tempo_dialog.cpp
("Tempo and bars of this tune"). Run them hidden from the folder the pictures should go to, for example:

    build/msvc-x86-debug/bin/edifon.exe --hidden --size 1280x800 --demo --windows enginesetup --script tests/ui-scripts/setup/engine-setup.txt

Add `--theme silver`, `--scale 1.5 --size 1400x900` or `--lang ru` for the other looks; the clicks are placed for
1280x800 at scale 1. What the setup dialog finds depends on the computer: for the "found" pictures, move
`bin/engines` and `bin/voices` aside first (and back afterwards), so that the search has something to offer.

| Script | Run with | What it shows |
| --- | --- | --- |
| engine-setup.txt | `--demo --windows enginesetup` | the search running, then what was found, then "Use these" and what was done |
| problem-box.txt | `--demo`, without bin/engines | Space plays, the engine is missing: the box with its main button "Find them..." |
| settings-engines.txt | `--demo --windows settings` | the Engines page of Settings, then "Find engines..." opening the setup dialog over it |
| tempo.txt | `--windows tempo <a ringtone>` | the tempo dialog on a ringtone: the guess, 160 chosen, bar 1 a beat later |
| tempo-notice.txt | `<a ringtone of three notes>` | the status bar after opening a ringtone whose tempo cannot be told |

A ringtone of three notes: write a MIDI file with three notes and convert it with
`edifon-cli midi-to-smaf three.mid three.mmf --chip ma3`.
