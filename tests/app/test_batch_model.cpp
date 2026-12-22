// The model of the "Convert many files" window: the file list, the plan and its recipe, name patterns, a trial on one
// file, and a run on the worker thread, on a temporary folder.
#include <string>
#include <vector>

#include "app/app.h"
#include "app/formats.h"
#include "app/windows/batch/batch_model.h"
#include "core/project/project.h"
#include "doctest.h"
#include "app/files_ringtone.h"
#include "core/convert/phrase_import.h"
#include "core/convert/smaf_import.h"
#include "core/media_test_util.h"
#include "platform/file.h"
#include "platform/path.h"
#include "platform/test_support.h"

using namespace edifon::app;
using namespace edifon::app::batch;
namespace core = edifon::core;
namespace platform = edifon::platform;

namespace {

void writeProject(const std::string& path) {
    const std::vector<std::uint8_t> bytes = core::saveProject(makeDemoSong());
    std::string error;
    REQUIRE(platform::makeDirs(platform::dirName(path), &error));
    REQUIRE(platform::writeFileAtomic(path, bytes, &error));
}

void writeText(const std::string& path, const std::string& text) {
    std::string error;
    REQUIRE(platform::makeDirs(platform::dirName(path), &error));
    REQUIRE(platform::writeFileAtomic(path, text.data(), text.size(), &error));
}

}  // namespace

TEST_CASE("batch: the formats say what can be read and written") {
    CHECK(formatCanRead(core::FileKind::Midi));
    CHECK(formatCanWrite(core::FileKind::Project));
    CHECK_FALSE(formatCanRead(core::FileKind::Unknown));
    CHECK(std::string(formatName(core::FileKind::Midi)) == "MIDI file");
    CHECK(formats().size() == 3);
}

TEST_CASE("batch: files are described with their kind, size and reason") {
    edifon::testing::TempFolder dir;
    writeProject(dir.file("a.edifon"));
    writeText(dir.file("notes.txt"), "hello");
    const InputFile a = describeInput(dir.file("a.edifon"));
    CHECK(a.usable);
    CHECK(a.kind == core::FileKind::Project);
    CHECK(a.size > 0);
    CHECK(a.reason.empty());
    const InputFile n = describeInput(dir.file("notes.txt"));
    CHECK_FALSE(n.usable);
    CHECK(n.kind == core::FileKind::Unknown);
    CHECK(n.reason == "Not a MIDI, project or ringtone file");
    const InputFile gone = describeInput(dir.file("missing.mid"));
    CHECK(gone.usable);  // a kind it can read; the run says the file is missing
    CHECK(gone.size == 0);
}

TEST_CASE("batch: the list takes files and folders once") {
    edifon::testing::TempFolder dir;
    writeProject(dir.file("a.edifon"));
    writeProject(dir.file("sub\\b.edifon"));
    writeText(dir.file("sub\\c.txt"), "x");
    FileList list;
    CHECK(list.add(dir.file("a.edifon")));
#if defined(_WIN32) || defined(__APPLE__)
    CHECK_FALSE(list.add(dir.file("A.EDIFON")));  // the same file
#endif
    CHECK(list.addFolder(dir.path(), false) == 0);
    CHECK(list.addFolder(dir.path(), true) == 1);  // sub\b only
    CHECK(list.files().size() == 2);
    CHECK(list.add(dir.file("sub\\c.txt")));       // chosen by hand, shown greyed
    CHECK(list.files().size() == 3);
    CHECK(list.usableCount() == 2);
    CHECK(list.usablePaths().size() == 2);
    list.remove(0);
    CHECK(list.files().size() == 2);
    list.remove(99);
    list.clear();
    CHECK(list.files().empty());
}

TEST_CASE("batch: a plan becomes a recipe and back") {
    Plan p;
    p.fit = true;
    p.recipe.fitTarget.chip = core::Chip::MA5;
    p.cut = true;
    p.fade = true;
    p.trim = false;
    p.recipe.fadeOptions.milliseconds = 3000.0;
    p.speed = true;
    p.recipe.speedPercent = 120.0;
    const core::Recipe r = toRecipe(p);
    CHECK(r.fit);
    CHECK(r.fade);
    CHECK_FALSE(r.trim);
    CHECK(r.readTarget.chip == core::Chip::MA5);  // MIDI is read for the chip it is fitted to
    p.cut = false;
    CHECK_FALSE(toRecipe(p).fade);  // the step is off, its settings stay
    CHECK(p.recipe.fadeOptions.milliseconds == 3000.0);
    CHECK_FALSE(onlyConverts(p));
    Plan q;
    CHECK(onlyConverts(q));

    edifon::testing::TempFolder dir;
    p.cut = true;
    std::string error;
    REQUIRE(savePlanTo(p, dir.file("r.ini"), &error));
    Plan back;
    REQUIRE(loadPlanFrom(dir.file("r.ini"), &back, &error));
    CHECK(back.fit);
    CHECK(back.fade);
    CHECK(back.cut);
    CHECK(back.speed);
    CHECK(back.recipe.speedPercent == 120.0);
    CHECK(back.recipe.fitTarget.chip == core::Chip::MA5);
    CHECK_FALSE(loadPlanFrom(dir.file("none.ini"), &back, &error));
    writeText(dir.file("empty.ini"), "just text, no recipe");
    CHECK_FALSE(loadPlanFrom(dir.file("empty.ini"), &back, &error));
}

TEST_CASE("batch: the name pattern shows what a file will be called") {
    Plan p;
    p.recipe.outputKind = core::FileKind::Midi;
    p.recipe.namePattern = "{name}-loud";
    CHECK(exampleOutput(p, edifon::testing::native("C:\\songs\\Tune.edifon"), false) == "Tune-loud.mid");
    CHECK(exampleOutput(p, edifon::testing::native("C:\\songs\\Tune.edifon"), true) == edifon::testing::native("C:\\songs\\Tune-loud.mid"));
    p.recipe.outputFolder = edifon::testing::native("D:\\out");
    CHECK(exampleOutput(p, edifon::testing::native("C:\\songs\\Tune.edifon"), true) == edifon::testing::native("D:\\out\\Tune-loud.mid"));
    p.recipe.namePattern = "{index}_{name}";
    CHECK(exampleOutput(p, edifon::testing::native("C:\\songs\\Tune.edifon"), false) == "1_Tune.mid");
}

TEST_CASE("batch: results are sentences, failures first") {
    CHECK(translatedMessage("{0} exists already", {"a.mid"}) == "a.mid exists already");
    CHECK(translatedMessage("no arguments", {}) == "no arguments");
    CHECK(summaryLine(10, 1, 2) == "13 files: 10 done, 1 skipped, 2 failed");
    std::vector<ResultRow> rows(4);
    rows[0].status = core::FileResult::Status::Done;
    rows[0].name = "d1";
    rows[1].status = core::FileResult::Status::Failed;
    rows[1].name = "f1";
    rows[2].status = core::FileResult::Status::Skipped;
    rows[2].name = "s1";
    rows[3].status = core::FileResult::Status::Failed;
    rows[3].name = "f2";
    sortFailedFirst(&rows);
    CHECK(rows[0].name == "f1");
    CHECK(rows[1].name == "f2");
    CHECK(rows[2].name == "s1");
    CHECK(rows[3].name == "d1");
}

TEST_CASE("batch: a trial changes nothing on disk and lists the changes") {
    edifon::testing::TempFolder dir;
    writeProject(dir.file("a.edifon"));
    Plan p;
    p.transpose = true;
    p.recipe.semitones = 3;
    p.recipe.outputKind = core::FileKind::Midi;
    const ResultRow row = tryOnFile(dir.file("a.edifon"), toRecipe(p));
    CHECK(row.status == core::FileResult::Status::Done);
    CHECK_FALSE(row.changes.empty());
    CHECK(row.reason.find("\\") == std::string::npos);  // a name, not a whole path
    CHECK_FALSE(platform::fileExists(dir.file("a.mid")));
    // a file that exists already does not stop a trial
    writeText(dir.file("a.mid"), "old");
    const ResultRow again = tryOnFile(dir.file("a.edifon"), toRecipe(p));
    CHECK(again.status == core::FileResult::Status::Done);
    uint64_t size = 0;
    platform::fileSize(dir.file("a.mid"), &size);
    CHECK(size == 3);
}

TEST_CASE("batch: a run on the worker thread finishes, and one bad file does not stop it") {
    edifon::testing::TempFolder dir;
    writeProject(dir.file("one.edifon"));
    writeText(dir.file("bad.edifon"), "this is not a project");
    writeProject(dir.file("two.edifon"));
    Plan p;
    p.recipe.outputKind = core::FileKind::Midi;
    p.tidy = true;
    Job job;
    REQUIRE(job.start({dir.file("one.edifon"), dir.file("bad.edifon"), dir.file("two.edifon")}, toRecipe(p)));
    CHECK_FALSE(job.start({dir.file("one.edifon")}, toRecipe(p)));  // one run at a time
    std::vector<ResultRow> rows;
    Job::Progress pr;
    for (int i = 0; i < 400; i++) {
        pr = job.poll(&rows);
        if (!pr.running) break;
        platform::sleepMs(25);
    }
    pr = job.poll(&rows);
    CHECK_FALSE(pr.running);
    REQUIRE(rows.size() == 3);
    CHECK(pr.finished == 3);
    std::size_t done = 0, failed = 0;
    for (const ResultRow& r : rows) {
        if (r.status == core::FileResult::Status::Done) done++;
        if (r.status == core::FileResult::Status::Failed) failed++;
        CHECK_FALSE(r.reason.empty());
    }
    CHECK(done == 2);
    CHECK(failed == 1);
    CHECK(platform::fileExists(dir.file("one.mid")));
    CHECK_FALSE(platform::fileExists(dir.file("bad.mid")));
    sortFailedFirst(&rows);
    CHECK(rows[0].status == core::FileResult::Status::Failed);
}

TEST_CASE("batch: a run can be cancelled between files") {
    edifon::testing::TempFolder dir;
    std::vector<std::string> inputs;
    for (int i = 0; i < 6; i++) {
        writeProject(dir.file("f" + std::to_string(i) + ".edifon"));
        inputs.push_back(dir.file("f" + std::to_string(i) + ".edifon"));
    }
    Plan p;
    p.recipe.outputKind = core::FileKind::Midi;
    Job job;
    job.cancel();  // before the start: start clears it
    REQUIRE(job.start(inputs, toRecipe(p)));
    job.cancel();
    std::vector<ResultRow> rows;
    for (int i = 0; i < 400; i++) {
        if (!job.poll(&rows).running) break;
        platform::sleepMs(25);
    }
    job.poll(&rows);
    CHECK(rows.size() == 6);
    std::size_t cancelled = 0;
    for (const ResultRow& r : rows)
        if (r.status == core::FileResult::Status::Skipped) cancelled++;
    CHECK(cancelled >= 1);  // the thread may have done the first files before the flag was seen
}

TEST_CASE("batch: a SMAF Phrase converted to Ringtone (MMF) is written as a ringtone") {
    std::vector<std::string> files;
    mediatest::findFiles(mediatest::corpusRoot(), ".spf", &files);
    if (files.empty()) {
        MESSAGE("no phrase files in the corpus; skipped");
        return;
    }
    std::vector<std::uint8_t> in;
    REQUIRE(mediatest::readBytes(files[0], &in));
    edifon::core::Song song;
    edifon::core::Findings f;
    REQUIRE(edifon::app::readRingtone(in, &song, &f));
    REQUIRE(song.target.phrase != 0);
    std::vector<std::uint8_t> out;
    edifon::core::Findings g;
    REQUIRE(edifon::app::writeBatchRingtone(song, &out, &g));
    CHECK_FALSE(edifon::core::isPhraseFile(edifon::core::ByteSpan(out)));  // the file is named .mmf: phrase bytes there were refused
    edifon::core::Findings h;
    edifon::core::importSmaf(edifon::core::ByteSpan(out), edifon::core::SmafImportOptions(), &h);
    CHECK_FALSE(h.hasErrors());
}

TEST_CASE("batch: a window with no saved recipe makes ringtones for the chip of new tunes") {
    const Plan p = defaultPlan(5);
    CHECK(p.recipe.outputKind == core::FileKind::Smaf);
    CHECK(p.fit);
    CHECK(p.recipe.fitTarget.chip == core::Chip::MA5);
    const core::Recipe r = toRecipe(p);
    CHECK(r.fit);
    CHECK(r.readTarget.chip == core::Chip::MA5);
    CHECK(defaultPlan(99).recipe.fitTarget.chip == core::Chip::MA3);  // a setting that is none of the chips
    CHECK_FALSE(p.loudness);
    CHECK_FALSE(p.tidy);
    const Plan midi = defaultPlan(0);  // MIDI tunes: MIDI files, as they are
    CHECK(midi.recipe.outputKind == core::FileKind::Midi);
    CHECK_FALSE(midi.fit);
    CHECK(toRecipe(midi).readTarget.isMidi());
}
