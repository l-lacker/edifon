# Rack, third round: History, Follow in Song mode, clips of found patterns

Scripts for the History window, the rack's Follow in Song mode and the playlist's clips after Find the patterns. Run
from anywhere, always hidden:

    tests\ui-scripts\rack3\run.cmd <file> [theme] [scale] [lang]

Pictures go to build/ui-shots/rack3. run.cmd sets EDIFON_PATTERNIZE_DEMO=1, so that Find the patterns has the demo tune
of tests/ui-scripts/patterns to split. The clicks are placed for English at scale 1 in a 1280x800 window from the
layout of the demo tune. They were written while hidden runs could not draw (the session was locked), so none of them
has been seen yet: check the positions on the first run.

- history.txt: three notes drawn in the piano roll, one undone, Edit, History...: four rows, the last one undone, the current one marked.
- follow.txt: the tune split and played in Song mode: the rack shows the pattern of the clip that plays, its step lit.
- clips.txt: a clip's hint names its pattern; a double click opens it in the piano roll on a channel that plays there.
