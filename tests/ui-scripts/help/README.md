Scripts for the Help window. Run from the repository root, always hidden, for example:

    build/msvc-x86-debug/bin/edifon.exe --hidden --size 1280x800 --scale 1 --demo --script tests/ui-scripts/help/<file>

Pictures go to out/ (create it first). Add --theme silver, --scale 1.5 or --lang ru to check the light theme, a larger scale and
the Russian pages. The development switch EDIFON_HELP_PAGE=<page id> makes the first opening of the help show that page.

- open.txt: F1 opens the help; one picture (with EDIFON_HELP_PAGE set, the page of your choice).
- search.txt: types a word into the search box, takes a picture of the results, clicks the first result and takes another.
- back.txt: opens two pages through the contents, then Back, so that Forward lights up.
- keys.txt: opens a page of the contents by a click.
- f1-tempo.txt, f1-patternize.txt, f1-enginesetup.txt, f1-history.txt: open the dialog from the Tools or Edit menu by a click on the menu item (positions for 1280x800 at scale 1), press F1, then Escape; the picture shows the help on that dialog's page.
- f1-channels.txt: F1 with a window in front opens that window's page; F1 again closes the help.
