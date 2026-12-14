Scripts for the browser window, run with `run.cmd [theme] [scale]` (they need the build in build\msvc-x86-debug).
`make-fixture.cmd` builds the folder tree they use. The places are set by the development switch
EDIFON_BROWSER_FOLDERS (folders separated by "|"), which replaces the saved list and is never written to edifon.ini.
Click positions are for scale 1 and a 1280x800 window; other scales still run but click elsewhere.

- empty.txt: no folder is added, the panel offers "Add a folder..."
- tree.txt: nested folders open on a click, a file is selected, the status line shows its name, size and date
- menu.txt: right click on a file, then on a place
- search.txt: typing filters, Escape clears, the search reaches one level below opened folders
- keys.txt: left and right open, close and go to the parent; down moves; End and Home scroll to the ends
- open.txt: Enter opens the selected file (the problem box appears because ringtones cannot be opened yet)
- drag.txt: a file dragged out of the list carries the EDIFON_FILE payload (the preview shows its name)
- all-files.txt: "All files" lists everything, a missing place and an empty folder say so (clicks are for scale 1)
- corpus.txt: 1400 files scroll with the keys and the wheel
