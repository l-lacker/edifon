# Settings dialog and chip chooser scripts

Input scripts for src/app/windows/settings_dialog.cpp and src/app/windows/chip_chooser.cpp. Run each from a scratch
folder, since the pictures are written to the current directory, and always hidden:

    build/msvc-x86-debug/bin/edifon.exe --hidden --size 1280x800 --scale 1 --demo --script tests/ui-scripts/settings/<file>

Add `--theme silver` to see the light theme. None of them presses "Play a test tone" or a button that opens a
system folder dialog. Set EDIFON_ENGINES_DIR to a folder with ma5/ and ma7/ to see the Engines section with files.

| Script | What it does | Scale |
| --- | --- | --- |
| chooser.txt | opens the chip chooser, chooses MA-5, switches it to FM32, shows the Edit menu, undoes both, opens the chooser again | 1 |
| dialog.txt | opens Settings from the Tools menu, shows Sound, Folders, Engines and Look, previews Silver and 150 percent, cancels with Escape | 1 |
| scale150.txt | the chooser and the Sound section at 150 percent | 1.5 |
