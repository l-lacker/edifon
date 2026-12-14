# Pictures window scripts

Input scripts for src/app/windows/pictures.cpp and src/app/windows/pictures/. Run each from a scratch folder that has
an `out` folder, since the pictures are written there, and always hidden:

    build/msvc-x86-debug/bin/edifon.exe --hidden --size 1280x800 --scale 1 --demo --script tests/ui-scripts/pictures/<file>

Development switches: EDIFON_PICTURES_DEMO=<an .mmf with a graphics track> gives the demo tune that file's track (the
scripts were made with the corpus file `SCAS/GermanInThePotato-QQ-UTF8EN.mmf`); EDIFON_PICTURES_FILE=<a picture>
is used by "Add a picture..." instead of the Open dialog, which a hidden run cannot answer (`sun.png` here, drawn for
these scripts). Every script opens the window from the View menu first. Click positions are for scale 1 and a 1280x800
window unless the table says otherwise. Tapping the words in needs the tune to play: set EDIFON_ENGINES_DIR to a folder with the
engines (a hidden run plays to the null device, so nothing is heard).

| Script | What it does | Run with |
| --- | --- | --- |
| empty.txt | the plain demo tune: the sentence and the main action "Add words or a picture" | |
| track.txt | the corpus track: the phone screen and the event list | EDIFON_PICTURES_DEMO |
| row-and-screen.txt | a click on a row moves the play position there and the screen shows that moment | EDIFON_PICTURES_DEMO |
| add-words.txt | drags the time slider, opens Add words, types, chooses green letters, adds them | EDIFON_PICTURES_DEMO |
| new-track-and-undo.txt | "Add words or a picture" on a tune without a track, then Ctrl+Z takes the track away again | EDIFON_PICTURES_FILE |
| add-picture-move-delete.txt | adds sun.png to a new track (the reduced preview first), drags its start to 3.0 s, deletes it | EDIFON_PICTURES_FILE |
| look-silver.txt | the corpus track at a row, light theme | EDIFON_PICTURES_DEMO, --theme silver |
| words-edit-and-tap.txt | adds words, opens Edit words and chooses red for the lit letters, then taps the four parts in while the tune plays; run it with --theme silver too | EDIFON_ENGINES_DIR |
| words-russian.txt | the same in Russian (--lang ru) | EDIFON_ENGINES_DIR |
| words-scale15.txt | the edit form and tapping at 150 percent | EDIFON_ENGINES_DIR, --size 1600x1000 --scale 1.5 --theme silver |
| undo-clears-selection.txt | adds two words events, the second selected; Ctrl+Z takes it away and nothing is selected any more | |
| box-add.txt | Add words as "Words in a box": two lines, a cyan box, added | |
| box-scale15.txt | the same form at 150 percent | --size 1600x1000 --scale 1.5 --theme silver |
| look-scale15.txt | the same at 150 percent | EDIFON_PICTURES_DEMO, --size 1600x1000 --scale 1.5 --theme silver |
