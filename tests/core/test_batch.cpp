#include "doctest.h"

#include <map>

#include "core/batch.h"
#include "core/target.h"
#include "core/check/check.h"
#include "core/convert/smf_export.h"
#include "core/model/edit.h"
#include "core/project/project.h"
#include "core/smf/smf.h"

using namespace edifon::core;

namespace {

typedef std::vector<std::uint8_t> Bytes;

// A file system in memory.
struct Disk {
    std::map<std::string, Bytes> files;
    std::vector<std::string> made;
    int writes = 0;

    BatchHooks hooks() {
        BatchHooks h;
        h.readFile = [this](const std::string& p, Bytes* out, std::string* e) {
            const std::map<std::string, Bytes>::const_iterator it = files.find(p);
            if (it == files.end()) {
                *e = "no such file";
                return false;
            }
            *out = it->second;
            return true;
        };
        h.writeFile = [this](const std::string& p, const Bytes& data, std::string*) {
            files[p] = data;
            writes++;
            return true;
        };
        h.fileExists = [this](const std::string& p) { return files.count(p) != 0; };
        h.listFiles = [this](const std::string& folder, std::vector<std::string>* out) {
            bool any = false;
            for (const std::pair<const std::string, Bytes>& f : files)
                if (f.first.compare(0, folder.size() + 1, folder + "/") == 0) {
                    out->push_back(f.first);
                    any = true;
                }
            return any;
        };
        h.makeFolder = [this](const std::string& f, std::string*) {
            made.push_back(f);
            return true;
        };
        return h;
    }
};

Song tune() {
    Song s = makeEmptySong(Target());
    s.masterVolume = 100;
    s.info.title = "A tune";
    for (int i = 0; i < 8; i++) {
        Note n;
        n.start = i * 480;
        n.length = 400;
        n.key = (std::uint8_t)(60 + i);
        addNote(editPart(s, 0, 1), n);
    }
    return s;
}

Bytes midiOf(const Song& s) { return smf::write(exportSmf(s)); }

}  // namespace

TEST_CASE("batch: the kind of a file is its extension") {
    CHECK(kindOfPath("a/b/Song.MID") == FileKind::Midi);
    CHECK(kindOfPath("x.midi") == FileKind::Midi);
    CHECK(kindOfPath("x.edifon") == FileKind::Project);
    CHECK(kindOfPath("C:\\a.b\\x.mmf") == FileKind::Smaf);
    CHECK(kindOfPath("x.txt") == FileKind::Unknown);
    CHECK(kindOfPath("noextension") == FileKind::Unknown);
    CHECK(kindOfPath("dir.mid/file") == FileKind::Unknown);
}

TEST_CASE("batch: output names") {
    Recipe r;
    CHECK(outputPathFor("in/tune.mid", 0, r) == "in/tune.edifon");
    r.outputFolder = "out";
    r.outputKind = FileKind::Midi;
    r.namePattern = "{index}-{name}_{kind}";
    CHECK(outputPathFor("in/tune.edifon", 6, r) == "out/7-tune_project.mid");
    r.namePattern = "a:b*c";
    CHECK(outputPathFor("tune.mmf", 0, r) == "out/a_b_c.mid");
    r.outputFolder = "C:\\out\\";
    r.namePattern = "{name}";
    CHECK(outputPathFor("tune.mmf", 0, r) == "C:\\out\\tune.mid");
    std::map<std::string, int> taken = {{"x/t.edifon", 1}, {"x/t (2).edifon", 1}};
    CHECK(numberedPath("x/t.edifon", [&](const std::string& p) { return taken.count(p) != 0; }) == "x/t (3).edifon");
}

TEST_CASE("batch: a recipe goes to text and back") {
    Recipe r;
    r.readTarget.chip = Chip::MA5;
    r.fit = true;
    r.optimize = true;
    r.fitTarget.chip = Chip::MA2;
    r.fitTarget.fmMode = 1;
    r.fitOptions.polyphonyPolicy = PolyphonyPolicy::ThinChannels;
    r.fitOptions.rescaleVelocity = true;
    r.tidy = true;
    r.tidyOptions.emptyChannels = false;
    r.trim = true;
    r.trimOptions.unit = TimeUnit::Bars;
    r.trimOptions.from = 2;
    r.trimOptions.to = 5;
    r.silence = true;
    r.silenceMilliseconds = 250.5;
    r.speed = true;
    r.speedPercent = 120;
    r.transpose = true;
    r.semitones = -3;
    r.loudness = true;
    r.loudnessOptions.absolute = true;
    r.loudnessOptions.db = -6.5;
    r.loudnessOptions.masterValue = 90;
    r.loudnessOptions.channelValues = {-1, 50, 60};
    r.loudnessOptions.carrier = LoudnessCarrier::ChannelVolumes;
    r.loudnessOptions.audioChannels = false;
    r.fade = true;
    r.fadeOptions.milliseconds = 3000;
    r.fadeOptions.steps = 7;
    r.outputKind = FileKind::Smaf;
    r.outputFolder = "C:\\Tunes\\out";
    r.namePattern = "{name} ({kind})";
    r.onExists = OnExists::Number;
    const std::string text = recipeToText(r);
    Recipe back;
    Findings f;
    REQUIRE(recipeFromText(text, &back, &f));
    CHECK(f.empty());
    CHECK(recipeToText(back) == text);
    CHECK(back.loudnessOptions.channelValues == r.loudnessOptions.channelValues);
    CHECK(back.optimize);
    CHECK(back.fitTarget.chip == Chip::MA2);
    CHECK(back.namePattern == "{name} ({kind})");
    CHECK(back.onExists == OnExists::Number);
    CHECK(back.trimOptions.unit == TimeUnit::Bars);
}

TEST_CASE("batch: a recipe that is damaged keeps its defaults and says what it did not understand") {
    Recipe r;
    Findings f;
    REQUIRE(recipeFromText("[Fit]\nenabled = yes\nchip = ma9\n[Speed]\nenabled = 1\npercent = 5000\n[Write]\nexists = maybe\nname =\n", &r, &f));
    CHECK(r.fit);
    CHECK(r.fitTarget.chip == Chip::MA3);
    CHECK(r.speedPercent == 100.0);
    CHECK(r.onExists == OnExists::Skip);
    CHECK(r.namePattern == "{name}");
    CHECK(f.count(Severity::Warning) == 3);
    CHECK(f.has("batch.recipe.bad_value"));
    CHECK(!recipeFromText("", &r));
    CHECK(!recipeFromText("just words\nno sections here", &r));
}

TEST_CASE("batch: files are read by kind, written by kind, and one bad file does not stop the run") {
    Disk disk;
    disk.files["in/a.mid"] = midiOf(tune());
    disk.files["in/b.edifon"] = saveProject(tune());
    disk.files["in/c.mid"] = Bytes{1, 2, 3, 4, 5};
    disk.files["in/d.txt"] = Bytes{65};
    disk.files["in/e.edifon"] = Bytes{'x'};
    Recipe r;
    r.outputFolder = "out";
    std::vector<std::size_t> started;
    std::size_t expectTotal = 5;
    BatchHooks h = disk.hooks();
    h.progress = [&](std::size_t i, std::size_t total, const std::string&) {
        started.push_back(i);
        CHECK(total == expectTotal);
    };
    int notified = 0;
    h.fileDone = [&](const FileResult&) { notified++; };
    const BatchReport rep = runBatch({"in/a.mid", "in/b.edifon", "in/c.mid", "in/d.txt", "in/e.edifon"}, r, h);
    REQUIRE(rep.files.size() == 5);
    CHECK(rep.done == 2);
    CHECK(rep.failed == 2);
    CHECK(rep.skipped == 1);
    CHECK(notified == 5);
    CHECK(started.size() == 5);
    CHECK(rep.files[0].status == FileResult::Status::Done);
    CHECK(rep.files[0].output == "out/a.edifon");
    CHECK(rep.files[2].code == "batch.fail.parse");
    CHECK(rep.files[3].code == "batch.skip.unknown_kind");
    CHECK(rep.files[4].code == "batch.fail.parse");
    CHECK(resultText(rep.files[0]) == "Written to out/a.edifon");
    CHECK(disk.files.count("out/a.edifon") == 1);
    CHECK(disk.files.count("out/b.edifon") == 1);
    CHECK(disk.files.count("out/c.edifon") == 0);
    CHECK(!disk.made.empty());
    // what was written is the tune
    Findings f;
    const Song out = loadProject(ByteSpan(disk.files["out/a.edifon"]), &f);
    CHECK(out.info.title == "A tune");
    const Part* part = out.patterns[0]->part(1);
    REQUIRE(part != nullptr);
    CHECK(part->notes.size() == 8);
    // to MIDI and back out
    expectTotal = 1;
    r.outputKind = FileKind::Midi;
    r.outputFolder = "mid";
    const BatchReport again = runBatch({"out/b.edifon"}, r, h);
    CHECK(again.done == 1);
    CHECK(kindOfPath(again.files[0].output) == FileKind::Midi);
    CHECK(!smf::read(ByteSpan(disk.files[again.files[0].output])).tracks.empty());
}

TEST_CASE("batch: an output that exists is skipped, overwritten or numbered") {
    Disk disk;
    disk.files["in/a.mid"] = midiOf(tune());
    disk.files["in/a.edifon"] = Bytes{9};
    Recipe r;
    BatchHooks h = disk.hooks();
    BatchReport rep = runBatch({"in/a.mid"}, r, h);
    CHECK(rep.skipped == 1);
    CHECK(rep.files[0].code == "batch.skip.exists");
    CHECK(disk.files["in/a.edifon"] == Bytes{9});
    r.onExists = OnExists::Number;
    rep = runBatch({"in/a.mid"}, r, h);
    CHECK(rep.files[0].output == "in/a (2).edifon");
    CHECK(disk.files.count("in/a (2).edifon") == 1);
    rep = runBatch({"in/a.mid"}, r, h);
    CHECK(rep.files[0].output == "in/a (3).edifon");
    r.onExists = OnExists::Overwrite;
    rep = runBatch({"in/a.mid"}, r, h);
    CHECK(rep.done == 1);
    CHECK(disk.files["in/a.edifon"].size() > 100);
}

TEST_CASE("batch: fit and transforms are applied in order and listed") {
    Disk disk;
    disk.files["in/a.mid"] = midiOf(tune());
    Recipe r;
    r.outputFolder = "out";
    r.fit = true;
    r.fitTarget.chip = Chip::MA2;
    r.transpose = true;
    r.semitones = 2;
    r.loudness = true;
    r.loudnessOptions.db = -6.0;
    r.trim = true;
    r.trimOptions.unit = TimeUnit::Ticks;
    r.trimOptions.from = 0;
    r.trimOptions.to = 1920;
    const BatchReport rep = runBatch({"in/a.mid"}, r, disk.hooks());
    REQUIRE(rep.done == 1);
    bool transposed = false, louder = false, trimmed = false;
    for (const Change& c : rep.files[0].changes) {
        transposed = transposed || c.code == "transpose.channel";
        louder = louder || c.code == "loudness.channel";
        trimmed = trimmed || c.code == "trim.range";
    }
    CHECK(transposed);
    CHECK(louder);
    CHECK(trimmed);
    const Song out = loadProject(ByteSpan(disk.files["out/a.edifon"]));
    CHECK(out.target.chip == Chip::MA2);
    CHECK(songLength(out) == 1920);
}

TEST_CASE("batch: SMAF goes through the functions the caller registers") {
    Disk disk;
    disk.files["in/x.mmf"] = Bytes{'M', 'M', 'M', 'D'};
    disk.files["in/y.mid"] = midiOf(tune());
    Recipe r;
    r.outputFolder = "out";
    // without a reader: failed, and said so
    BatchReport rep = runBatch({"in/x.mmf"}, r, disk.hooks());
    CHECK(rep.files[0].code == "batch.fail.no_smaf_reader");
    BatchHooks h = disk.hooks();
    int read = 0, written = 0;
    h.readSmaf = [&](ByteSpan data, const Target&, Song* song, Findings*) {
        read++;
        *song = tune();
        return data.size == 4;
    };
    h.writeSmaf = [&](const Song&, Bytes* bytes, Findings*) {
        written++;
        *bytes = Bytes{'M', 'M', 'M', 'D', 0};
        return true;
    };
    rep = runBatch({"in/x.mmf"}, r, h);
    CHECK(rep.done == 1);
    CHECK(read == 1);
    r.outputKind = FileKind::Smaf;
    rep = runBatch({"in/y.mid"}, r, h);
    CHECK(rep.done == 1);
    CHECK(written == 1);
    CHECK(disk.files["out/y.mmf"].size() == 5);
    h.writeSmaf = nullptr;
    r.onExists = OnExists::Overwrite;
    CHECK(runBatch({"in/y.mid"}, r, h).files[0].code == "batch.fail.no_smaf_writer");
}

TEST_CASE("batch: a run can be cancelled between files, and folders are walked") {
    Disk disk;
    for (int i = 0; i < 4; i++) disk.files["in/sub/t" + std::to_string(i) + ".mid"] = midiOf(tune());
    disk.files["in/readme.txt"] = Bytes{1};
    disk.files["other/z.edifon"] = saveProject(tune());
    BatchHooks h = disk.hooks();
    const std::vector<std::string> inputs = collectInputs({"in", "other/z.edifon", "loose.mid"}, h);
    REQUIRE(inputs.size() == 6);
    CHECK(inputs[0] == "in/sub/t0.mid");
    CHECK(inputs[4] == "other/z.edifon");
    CHECK(inputs[5] == "loose.mid");
    Recipe r;
    r.outputFolder = "out";
    int seen = 0;
    h.fileDone = [&](const FileResult&) { seen++; };
    h.cancelled = [&]() { return seen >= 2; };
    const BatchReport rep = runBatch(inputs, r, h);
    CHECK(rep.cancelled);
    CHECK(rep.done == 2);
    CHECK(rep.skipped == 4);
    CHECK(rep.files[5].code == "batch.skip.cancelled");
}

TEST_CASE("batch: a missing file fails with the reason") {
    Disk disk;
    Recipe r;
    const BatchReport rep = runBatch({"nowhere/a.mid"}, r, disk.hooks());
    CHECK(rep.failed == 1);
    CHECK(rep.files[0].code == "batch.fail.read");
    CHECK(resultText(rep.files[0]) == "The file could not be read: no such file");
    CHECK(runBatch({}, r, disk.hooks()).files.empty());
}

TEST_CASE("batch: an output never replaces an input still to be read, nor one written in the same run") {
    Disk d;
    d.files["in/a.mid"] = midiOf(tune());
    d.files["in/a.edifon"] = saveProject(tune());
    const Bytes original = d.files["in/a.mid"];
    Recipe r;
    r.outputKind = FileKind::Midi;
    r.onExists = OnExists::Overwrite;
    r.transpose = true;
    r.semitones = 2;
    // a.edifon comes first and would write a.mid, which the run reads next
    const BatchReport rep = runBatch({"in/a.edifon", "in/a.mid"}, r, d.hooks());
    REQUIRE(rep.files.size() == 2);
    CHECK(rep.files[0].code == "batch.fail.input_ahead");
    CHECK(rep.files[1].status == FileResult::Status::Done);  // a.mid written over itself: the user's choice
    CHECK(d.files["in/a.mid"] != original);
    // two inputs with one output: the second is refused
    Disk e;
    e.files["x/song.mid"] = midiOf(tune());
    e.files["y/song.mid"] = midiOf(tune());
    Recipe two = r;
    two.outputFolder = "out";
    const BatchReport rep2 = runBatch({"x/song.mid", "y/song.mid"}, two, e.hooks());
    CHECK(rep2.files[0].status == FileResult::Status::Done);
    CHECK(rep2.files[1].code == "batch.fail.written_twice");
    // one file by two names is read once
    Disk f;
    f.files["in/b.mid"] = midiOf(tune());
    Recipe once;
    once.outputFolder = "out";
    const BatchReport rep3 = runBatch({"in/b.mid", "IN\\B.MID"}, once, f.hooks());
    CHECK(rep3.files[1].code == "batch.skip.duplicate");
    CHECK(rep3.done == 1);
}

TEST_CASE("batch: names of devices and trailing dots do not become output names") {
    Recipe r;
    r.outputKind = FileKind::Midi;
    for (const char* name : {"nul", "CON", "com1", "Lpt9", "aux.x", "conout$"}) {
        r.namePattern = name;
        const std::string out = outputPathFor("in/a.mid", 0, r);
        INFO(out);
        CHECK(out.find("/_") != std::string::npos);
    }
    r.namePattern = "song.";
    CHECK(outputPathFor("in/a.mid", 0, r) == "in/song_.mid");
    r.namePattern = "console";
    CHECK(outputPathFor("in/a.mid", 0, r) == "in/console.mid");
    r.namePattern = "com10";
    CHECK(outputPathFor("in/a.mid", 0, r) == "in/com10.mid");
}

TEST_CASE("batch: the fit is the last step, so that a transposition is fitted too") {
    Song s = makeEmptySong(Target());
    Note n;
    n.start = 0;
    n.length = 400;
    n.key = 110;  // near the top of what an MA-3 plays
    addNote(editPart(s, 0, 1), n);
    Disk disk;
    disk.files["in/a.mid"] = midiOf(s);
    Recipe r;
    r.outputFolder = "out";
    r.transpose = true;
    r.semitones = 12;
    r.fit = true;
    r.fitTarget.chip = Chip::MA3;
    const BatchReport rep = runBatch({"in/a.mid"}, r, disk.hooks());
    REQUIRE(rep.done == 1);
    const Song out = loadProject(ByteSpan(disk.files["out/a.edifon"]));
    int highest = 0;
    for (const FlatChannel& c : flatten(out))
        for (const Note& note : c.notes) highest = std::max<int>(highest, note.key);
    CHECK(highest > 0);
    CHECK(highest <= 114);  // 122 was brought back into the chip's keys
    bool fitted = false, transposed = false;
    std::size_t transposeAt = 0, fitAt = 0;
    for (std::size_t i = 0; i < rep.files[0].changes.size(); i++) {
        const std::string& code = rep.files[0].changes[i].code;
        if (code == "transpose.channel") { transposed = true; transposeAt = i; }
        if (code.compare(0, 8, "fit.keys") == 0) { fitted = true; fitAt = i; }
    }
    CHECK(transposed);
    CHECK(fitted);
    CHECK(transposeAt < fitAt);
}

TEST_CASE("batch: a fit that optimises lists what it left out") {
    Song s = tune();
    for (int ch = 1; ch < 8; ch++)
        for (int k = 0; k < 6; k++) {
            Note n;
            n.start = 0;
            n.length = 1900;
            n.key = (std::uint8_t)(36 + ch * 6 + k);
            n.velocity = 90;
            addNote(editPart(s, 0, ch), n);
        }
    for (int i = 0; i < 200; i++) setControl(editPart(s, 0, 1), kControlVolume, i * 8, 100 + (i & 1));
    Disk disk;
    disk.files["in/a.mid"] = midiOf(s);
    Recipe r;
    r.outputFolder = "out";
    r.fit = r.optimize = true;
    r.fitTarget.chip = Chip::MA3;
    const BatchReport rep = runBatch({"in/a.mid"}, r, disk.hooks());
    REQUIRE(rep.done == 1);
    bool thinned = false;
    for (const Change& c : rep.files[0].changes) thinned = thinned || c.code.compare(0, 18, "optimize.controls.") == 0;
    CHECK(thinned);
    const Song out = loadProject(ByteSpan(disk.files["out/a.edifon"]));
    CHECK(out.target.fmMode == 1);  // the mode of 32 FM notes: the one of 16 would lose too many
    CHECK(polyphonyOf(out).total <= limitsOf(out.target).fmVoices + limitsOf(out.target).pcmVoices);
}

TEST_CASE("batch: the loudness carrier is the one of the chip the file is fitted to") {
    Disk disk;
    disk.files["in/a.mid"] = midiOf(tune());
    Recipe r;
    r.outputFolder = "out";
    r.loudness = true;
    r.loudnessOptions.db = -6.0;
    r.fit = true;
    r.fitTarget.chip = Chip::MA2;
    REQUIRE(runBatch({"in/a.mid"}, r, disk.hooks()).done == 1);
    const Song out = loadProject(ByteSpan(disk.files["out/a.edifon"]));
    CHECK(out.target.chip == Chip::MA2);
    CHECK(out.masterVolume == 100);          // an MA-2 has channel volumes, not a master volume
    CHECK(out.channels[1].volume < 100);
    CHECK(recipeFlattensPatterns(r) == false);
    r.trim = true;
    CHECK(recipeFlattensPatterns(r));
}
