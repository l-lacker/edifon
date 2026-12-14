// Tests of what a project save tells the user: the parts the project file cannot hold yet (app/files.h).
#include "doctest.h"

#include "app/app.h"
#include "app/files.h"
#include "app/windows/export/ringtone_export.h"
#include "platform/file.h"
#include "platform/path.h"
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

TEST_CASE("project save: what a newer version wrote that this one does not know survives open and save") {
    Song s = makeEmptySong(Target());
    ProjectExtras extras;
    extras.unknownPieces.push_back(std::make_pair(std::string("futurepart/one"), std::vector<std::uint8_t>{1, 2, 3, 4}));
    const std::vector<std::uint8_t> original = saveProject(s, &extras);
    const std::string dir = platform::join(platform::tempDir(), "edifon-extras-test");
    std::string error;
    platform::makeDirs(dir, &error);
    const std::string from = platform::join(dir, "from.edifon"), to = platform::join(dir, "to.edifon"), plain = platform::join(dir, "plain.edifon");
    REQUIRE(platform::writeFileAtomic(from, original, &error));

    app::App a;
    app::Problem problem;
    REQUIRE(app::openDocument(a, from, &problem));
    REQUIRE(app::saveDocument(a, to, app::SaveKind::Project, &problem));
    std::vector<std::uint8_t> saved;
    REQUIRE(platform::readFile(to, &saved, &error));
    ProjectExtras got;
    loadProject(ByteSpan(saved), nullptr, &got);
    REQUIRE(got.unknownPieces.size() == 1);
    CHECK(got.unknownPieces[0].first == "futurepart/one");
    CHECK(got.unknownPieces[0].second == std::vector<std::uint8_t>({1, 2, 3, 4}));

    // another document opened afterwards does not inherit them
    REQUIRE(platform::writeFileAtomic(plain, saveProject(s), &error));
    REQUIRE(app::openDocument(a, plain, &problem));
    REQUIRE(app::saveDocument(a, to, app::SaveKind::Project, &problem));
    REQUIRE(platform::readFile(to, &saved, &error));
    ProjectExtras none;
    loadProject(ByteSpan(saved), nullptr, &none);
    CHECK(none.unknownPieces.empty());
    platform::removeFile(from, &error);
    platform::removeFile(to, &error);
    platform::removeFile(plain, &error);
}

TEST_CASE("save in place: a ringtone that cannot keep patterns leaves the tune changed") {
    // two patterns and a named channel: what a .mmf file has no place for
    Song s = app::makeDemoSong();
    addPattern(s, "second");
    s.channels[0].name = "Lead";
    const std::string dir = platform::join(platform::tempDir(), "edifon-inplace-test");
    std::string error;
    platform::makeDirs(dir, &error);
    const std::string mmf = platform::join(dir, "tune.mmf");
    app::App a;
    a.doc.reset(s, mmf);
    a.haveDocument = true;
    a.doc.edit("Rename", [](Song& song) { song.channels[0].name = "Lead 2"; });
    REQUIRE(a.doc.modified());
    app::Problem problem;
    REQUIRE(app::saveDocument(a, mmf, app::SaveKind::Ringtone, &problem));
    CHECK(platform::fileExists(mmf));
    CHECK(a.doc.modified());  // the file is written, but closing must still ask
    // a tune with nothing a ringtone cannot keep counts as saved
    Song plain = app::makeDemoSong();
    plain.patterns.resize(1);
    plain.playlist.clear();
    for (Channel& c : plain.channels) c.name.clear();
    a.doc.reset(plain, mmf);
    a.doc.edit("Volume", [](Song& song) { song.masterVolume = 90; });
    if (app::exporting::projectOnlyThings(a.doc.song()).empty()) {
        REQUIRE(app::saveDocument(a, mmf, app::SaveKind::Ringtone, &problem));
        CHECK_FALSE(a.doc.modified());
    }
    platform::removeFile(mmf, &error);
}
