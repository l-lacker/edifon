Scripts for the "Convert many files" window, run with `run.cmd <folder> [theme] [scale] [lang]`. The folder should hold a few .mid
files (and may hold other files, to see them greyed). The list is filled by the development switch EDIFON_BATCH_FILES
(files or folders separated by "|", "-" for none), which also keeps the window from reading or writing the real last recipe.

- empty.txt: the window opened from the Tools menu with nothing in the list
- steps.txt: two steps ticked, then the "Save as" part after scrolling
- trial.txt: "Try on one file" on the chosen file: what would change, nothing written
- run.txt: the run on every file (it writes .edifon files beside the originals), failures first, one result opened

The click positions are for scale 1 and an English menu; at another scale or language the menu item is elsewhere.
