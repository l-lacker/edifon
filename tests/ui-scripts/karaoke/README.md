# Karaoke scripts: the words of MIDI files on the phone's screen

The three small files here were made by make_files.py (run it with this folder as its argument), since no MIDI file
with words was found in the reference material:

| File | What it has |
| --- | --- |
| twinkle.kar | a KAR file: a "Words" track with "@" headers, "\\" and "/" marks, Latin letters |
| kirakira-xf.mid | an XF file: lyrics in an XFKM chunk, "$Lyrc:1:240:JP", Shift-JIS |
| yolochka-1251.kar | a KAR file in Cyrillic Windows-1251, which it does not say |

The development switch EDIFON_IMPORT_DEMO=<file> raises the MIDI import dialog for the file at the start. Run hidden
from a scratch folder that has an out folder:

    build/msvc-x86-debug/bin/edifon.exe --hidden --size 1280x800 --scale 1 --demo --script tests/ui-scripts/karaoke/<file>

| Script | What it does | Run with |
| --- | --- | --- |
| dialog.txt | the import dialog with its row about the words | EDIFON_IMPORT_DEMO=<one of the files>; also --lang ru, --theme silver, --size 1600x1000 --scale 1.5 |
| open-and-show.txt | opens the tune and shows the Pictures window with the lines of words | EDIFON_IMPORT_DEMO=twinkle.kar or kirakira-xf.mid |
| strip.txt | opens twinkle.kar, Edit words on the first line: the strip of times; selects "twin" and splits it | EDIFON_IMPORT_DEMO=twinkle.kar; --theme silver |
| strip-russian.txt | the strip in Russian | EDIFON_IMPORT_DEMO=twinkle.kar, --lang ru |
| leave-words-now.txt | ticks "Leave the words out", then "Make the ringtone now...": the Pictures window is empty | EDIFON_IMPORT_DEMO=twinkle.kar |
