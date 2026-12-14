# Speech window scripts

Input scripts for src/app/windows/speech.cpp and src/app/windows/speech/. Run each from a scratch folder that has an
`out` folder, since the pictures are written there, and always hidden:

    build/msvc-x86-debug/bin/edifon.exe --hidden --size 1280x800 --scale 1 --demo --script tests/ui-scripts/speech/<file>

The development switch EDIFON_SPEECH_DEMO=1 gives the demo tune an MA-5 target, three scripts (Japanese, Japanese with
problems, Chinese), a speech channel and two starts; EDIFON_SPEECH_DEMO=empty gives it an MA-5 target and no scripts.
Every script opens the window from the View menu first. Click positions are for scale 1 and a 1280x800 window unless
the table says otherwise. The scripts other than speak*.txt were made before the toolbar got its second row: they
open the window, but their clicks inside it are about 34 pixels too high and need to be measured again.

| Script | What it does | Run with |
| --- | --- | --- |
| no-chip.txt | the plain demo tune (MA-3): the window says that the chip has no voice | |
| empty.txt | no scripts: the sentence and the main action "Add a script" | EDIFON_SPEECH_DEMO=empty |
| add-and-type.txt | adds a script, types over its greeting, clicks elsewhere (one undo step), scrolls to the starts | EDIFON_SPEECH_DEMO=empty |
| start-and-undo.txt | adds a script, starts it at the play position (the speech channel is made and said so), Ctrl+Z | EDIFON_SPEECH_DEMO=empty |
| script-and-time-line.txt | selects script 1 (problems underlined and listed), clicks a block of the time line (its syllable is selected in the text) | EDIFON_SPEECH_DEMO=1 |
| marks.txt | selects a syllable on the time line, opens Speed..., drags the number to 56, inserts S56 before the syllable, selects script 2 | EDIFON_SPEECH_DEMO=1 |
| convert-and-delete.txt | Convert to romaji, the language chooser, Chinese, Delete | EDIFON_SPEECH_DEMO=1 |
| scroll-to-starts.txt | script 2 scrolled to "Where the tune says it" | EDIFON_SPEECH_DEMO=1 |
| look-silver.txt | script 1 in the light theme | EDIFON_SPEECH_DEMO=1, --theme silver |
| speak.txt | clicks Speak on script 0 (heard only with a sound device; a hidden run plays to the null device) | EDIFON_SPEECH_DEMO=1, EDIFON_ENGINES_DIR |
| speak-no-engine.txt | without the engines Speak is disabled and its hint says which files are missing | EDIFON_SPEECH_DEMO=1 |
| look-scale15.txt | script 0 at 150 percent, a syllable of the text selected | EDIFON_SPEECH_DEMO=1, --size 1600x1000 --scale 1.5 (add --theme silver for the light theme) |
