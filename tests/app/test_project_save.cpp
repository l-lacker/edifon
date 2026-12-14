// Tests of what a project save tells the user: the parts the project file cannot hold yet (app/files.h).
#include "doctest.h"

#include "app/files.h"
#include "core/model/edit.h"
#include "core/model/sample.h"
#include "core/model/script.h"
#include "core/project/project.h"

using namespace edifon;
using namespace edifon::core;

TEST_CASE("project save: samples and scripts left out are named, so the tune does not count as saved") {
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
    const std::string lost = app::projectPartsNotSaved(f);
    CHECK(lost.find("samples") != std::string::npos);
    CHECK(lost.find("speech scripts") != std::string::npos);
    CHECK(lost.find("voices") == std::string::npos);
}
