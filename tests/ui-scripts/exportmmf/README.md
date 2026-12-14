# Input scripts for the ringtone export, the notice and the Ringtones settings

Run each from a scratch folder with the pictures going to out/ (delete it afterwards):

    build/msvc-x86-debug/bin/edifon.exe --hidden --size 1280x800 --scale 1 --demo --script tests/ui-scripts/exportmmf/<file>

Add `--theme silver`, `--scale 1.5` or `--lang ru` for the other pictures.

- page.txt: Ctrl+E, the Ringtone (MMF) page as it opens.
- page-more.txt: the same with More opened (at scale 1.5 the page scrolls).
- export.txt: opens More, presses Export and shows the Done page with "Hear the file" and "Open the folder". Needs the environment variable EDIFON_EXPORT_FOLDER=<folder> (written there instead of asking with the Save dialog).
- notice.txt: the status-bar notice after saving a ringtone with things only a project keeps. Needs EDIFON_NOTICE_DEMO=1, which adds a drum line and raises the notice as if Save as had just written an .mmf (the Save dialog cannot be scripted).
- settings.txt: Tools, Settings, Ringtones. It does not press "Open ringtones with Edifon": that writes to the registry.
