# Interface scripts

Each folder holds input scripts for one part of the interface (see its own README for what each script shows). A
script feeds recorded mouse and key input to `edifon.exe --hidden --script <file>` and takes pictures; see the
comment at the top of src/app/main.cpp for the commands.

To run all of them against one build, hidden, with one line per script (ran, crashed, timed out):

    tools\dev\ui-scripts.cmd                              the MSVC debug build
    tools\dev\ui-scripts.cmd build\mingw-i686-release      the MinGW release build
    tools\dev\ui-scripts.cmd --only piano-roll            one folder (or one script: piano-roll/lane.txt)
    tools\dev\ui-scripts.cmd --list                       how each script would be started, nothing run

The window size, scale, theme and development switches of every script are in runs.txt; a new script needs a line
there when its folder's default does not fit. The pictures go to build\ui-shots\<build>\<folder>\<script>\, with
the program's output beside them.

A new script clicks controls by their labels, not by positions: "click-item Export...", "dblclick-item voicename",
"move-in 0.5 0.4 grid" (the commands are in src/app/main.cpp; "dump-items <file>" lists every label a frame has).
Such a script keeps working when a row is added above the control. The walks, and the scripts listed as stale by the
release check (events/add-event, inspector/phrase, patterns/split, playlist/empty, problems/fix-all and fix-undo,
soundtune/huge, voice/more), are written that way. Many older scripts click positions that were right when they were
written. A script whose pictures are all the same, or
that took fewer pictures than it asks for, is listed apart at the end: it probably no longer reaches its window,
which is not a failure of the program. A crash or a timeout is. A locked screen refuses Direct3D; the runner then
waits for it (up to 30 minutes, --wait-display) and runs the script again.
