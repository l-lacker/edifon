Scripts for "Find the patterns" (Tools menu). Run from anywhere, always hidden:

    tests\ui-scripts\patterns\run.cmd <file> [theme] [scale] [lang] [new]

Pictures go to build/ui-shots/patterns. The development switch EDIFON_PATTERNIZE_DEMO=1, which run.cmd sets, replaces the
tune when the dialog first opens with an imported-like tune of one pattern: a one bar intro, a four bar verse twice, a
four bar chorus, the verse again and a one bar ending, with the same drum beat under all but the ending. The clicks are
placed for English at scale 1 (ru.txt and look15.txt have their own). Since rack3 the dialog takes the height of what it
shows and is centred, so the clicks inside it (drums.txt, join.txt, look15.txt, ru.txt) were placed for the older, fixed
height and need checking once hidden runs can draw again; split.txt uses Enter and Escape and does not depend on them.

- menu.txt: the Tools menu with the two new items.
- open.txt: the dialog as it opens: "Find it" takes four bar sections after the intro; the strip shows Intro, Part A three times, the chorus and the ending.
- drums.txt: drums in patterns of their own: two rows, the beat is one pattern, and a block's hint says how often it plays.
- split.txt: Enter splits the tune; the dialog says so and Split is greyed; Escape closes and shows the playlist in Song mode with the clips.
- join.txt: split, then Make it one pattern: one clip again (each is one undo step).
- empty.txt (run with "new"): a tune without notes says what to do and offers to open one.
- look15.txt (silver 1.5), ru.txt (slate 1 ru): the same dialog in other looks.
