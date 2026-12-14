// Tests of what a project save tells the user: the parts the project file cannot hold yet (app/files.h).
#include "doctest.h"

#include "app/files.h"
#include "core/model/edit.h"
#include "core/model/sample.h"
#include "core/model/script.h"
#include "core/project/project.h"

using namespace edifon;
using namespace edifon::core;

TEST_CASE("project save: samples and scripts are kept, so nothing is named as left out") {
    Song s = makeEmptySong(Target());
    Findings plain;
    saveProject(s, nullptr, &plain);
    CHECK(app::projectPartsNotSaved(plain).empty());

    Sample smp;
    smp.name = "kick";
    smp.sound.rate = 8000;
    smp.sound.channels = 1;
    smp.sound.samples.assign(100, 0);
    addSample(s, smp);
    Script sc;
    sc.text = "HV#J";
    addScript(s, sc);
    Findings f;
    saveProject(s, nullptr, &f);
    CHECK(app::projectPartsNotSaved(f).empty());  // since format 1.3 they are written
    // a code of a part that could not be written still names it
    Findings g;
    g.warn("project.sample_not_saved", "sample 0: its pieces' names are taken");
    CHECK(app::projectPartsNotSaved(g) == "samples");
}
