// Tests of what the interface shows about fitting a song to a chip (src/app/windows/fit/fit_report.h) and of the MIDI
// import hook (src/app/files.h).
#include "doctest.h"

#include <cstring>
#include <string>

#include "app/files.h"
#include "app/windows/fit/fit_report.h"
#include "core/convert/smf_export.h"
#include "core/model/edit.h"
#include "core/smf/smf.h"
#include "platform/file.h"
#include "platform/path.h"

using namespace edifon;
using namespace edifon::app;

// files.cpp asks the frame for its window to own the system dialogs; the frame is main.cpp, which the test program
// does not have. The tests open no dialog.
namespace edifon::app {
void* frameNativeWindow() { return nullptr; }
void frameSetTitle(const std::string&) {}
bool frameIsVisible() { return false; }
int frameKeyAt(unsigned) { return 0; }
}

namespace {

void put(core::Song& s, int channel, core::Tick start, core::Tick length, int key, int velocity = 100) {
    core::Note n;
    n.start = start;
    n.length = length;
    n.key = (std::uint8_t)key;
    n.velocity = (std::uint8_t)velocity;
    core::addNote(core::editPart(s, 0, channel), n);
}

// An MA-3 tune that MA-2 has to change: a drum channel without a kit MA-2 knows, and twenty notes at once.
core::Song tuneForMa3() {
    core::Song s = core::makeEmptySong(core::Target());
    s.channels[9].role = core::ChannelRole::Drums;
    s.channels[9].name = "Drums";
    for (int i = 0; i < 8; i++) put(s, 9, i * 480, 120, 36);
    for (int k = 0; k < 20; k++) put(s, 1, 1920, 960, 48 + k);
    return s;
}

const char* reorder(const char* english) {
    // a "translation" that names its arguments the other way round
    if (std::strstr(english, "is a drum channel, but") != nullptr) return "KIT {1} ON {0}";
    return english;
}

}  // namespace

TEST_CASE("fit report: changes are grouped by kind in the order of the steps") {
    const core::Song song = tuneForMa3();
    core::Target ma2;
    ma2.chip = core::Chip::MA2;
    core::Song fitted;
    const fit::Report r = fit::fitReport(song, ma2, core::FitOptions(), nullptr, &fitted);
    REQUIRE_FALSE(r.empty());
    CHECK(fitted.target.chip == core::Chip::MA2);
    int total = 0;
    for (std::size_t i = 0; i < r.groups.size(); i++) {
        if (i > 0) CHECK(r.groups[i - 1].order < r.groups[i].order);
        total += (int)r.groups[i].rows.size();
        for (const fit::ReportRow& row : r.groups[i].rows) {
            CHECK(row.sentence.find("{0}") == std::string::npos);  // every argument was put in
            CHECK_FALSE(row.sentence.empty());
        }
    }
    CHECK(total == r.changes);
    bool voices = false, notes = false;
    for (const fit::ReportGroup& g : r.groups) {
        if (g.kind == "Voices") voices = true;
        if (g.kind == "Too many notes at once") {
            notes = true;
            CHECK(g.affected > 0);
        }
    }
    CHECK(voices);
    CHECK(notes);
}

TEST_CASE("fit report: the kind of a change comes from its code") {
    int order = -1;
    CHECK(std::string(fit::kindOf("fit.keys.note_octave", &order)) == "Notes out of range");
    CHECK(order == 5);
    CHECK(std::string(fit::kindOf("optimize.rests.start", &order)) == "Silence at the ends");
    CHECK(order == 0);
    CHECK(std::string(fit::kindOf("optimize.controls.busy")) == "Controllers and tempo");
    CHECK(std::string(fit::kindOf("optimize.voices.merged")) == "Voices");
    CHECK(std::string(fit::kindOf("optimize.size.cut")) == "The size of the file");
    CHECK(std::string(fit::kindOf("fit.target.timebase")) == "The chip's settings");
    CHECK(std::string(fit::kindOf("fit.velocity.silent")) == "Velocity");
    CHECK(std::string(fit::kindOf("fit.unheard_of.thing", &order)) == "Other changes");
    CHECK(std::string(fit::kindOf("nonsense")) == "Other changes");
}

TEST_CASE("fit report: a translation may reorder the arguments; the place names the channel and the bar") {
    core::Change c;
    c.code = "fit.voices.drum_kit";
    c.message = "Channel {0} is a drum channel, but bank {1}, program {2} is no drum kit of {3}.";
    c.args = {"10", "0/0", "0", "MA-2"};
    c.channel = 9;
    c.tick = 1920 * 2;
    CHECK(fit::changeSentence(c, nullptr) == "Channel 10 is a drum channel, but bank 0/0, program 0 is no drum kit of MA-2.");
    CHECK(fit::changeSentence(c, reorder) == "KIT 0/0 ON 10");
    core::Song song = core::makeEmptySong(core::Target());
    CHECK(fit::placeText(song, c, nullptr) == "Channel 10, bar 3");
    song.channels[9].name = "Drums";
    CHECK(fit::placeText(song, c, nullptr) == "Drums, bar 3");
    c.channel = -1;
    CHECK(fit::placeText(song, c, nullptr) == "Bar 3");
    c.tick = -1;
    CHECK(fit::placeText(song, c, nullptr).empty());
}

TEST_CASE("fit report: a tune that fits reports nothing; switches turn steps off") {
    core::Song song = core::makeEmptySong(core::Target());
    put(song, 0, 0, 480, 60);
    CHECK(fit::fitReport(song, song.target, core::FitOptions(), nullptr).empty());
    const core::Song busy = tuneForMa3();
    core::Target ma2;
    ma2.chip = core::Chip::MA2;
    core::FitOptions off;
    for (const fit::FitSwitch& s : fit::fitSwitches()) off.*(s.flag) = false;
    const fit::Report r = fit::fitReport(busy, ma2, off, nullptr);
    for (const fit::ReportGroup& g : r.groups) CHECK(g.kind != "Too many notes at once");
    CHECK(fit::fitSwitches().size() == 11);
    CHECK(fit::changeChipLabel(ma2) == "Change chip to MA-2");
    core::Target ma3;
    ma3.fmMode = 1;
    CHECK(fit::targetName(ma3) == "MA-3 FM32");
}

TEST_CASE("import: a MIDI file is read for the chip with the most channels; anything else is refused") {
    core::Song tune = tuneForMa3();
    const std::vector<std::uint8_t> bytes = core::smf::write(core::exportSmf(tune));
    const std::string dir = platform::tempDir();
    const std::string mid = platform::join(dir, "edifon-test-import.mid");
    const std::string txt = platform::join(dir, "edifon-test-import.txt");
    std::string error;
    REQUIRE(platform::writeFileAtomic(mid, bytes, &error));
    const char text[] = "not a tune";
    REQUIRE(platform::writeFileAtomic(txt, text, sizeof text - 1, &error));

    core::Song song;
    Problem problem;
    REQUIRE(readMidiForImport(mid, &song, &problem));
    CHECK(song.target.chip == core::Chip::MA7);
    CHECK(song.channels.size() == 32);
    CHECK(song.info.title == "edifon-test-import");
    int notes = 0;
    for (const auto& p : song.patterns)
        for (const auto& part : p->parts)
            if (part) notes += (int)part->notes.size();
    CHECK(notes == 28);

    core::Song other;
    CHECK_FALSE(readMidiForImport(txt, &other, &problem));
    CHECK_FALSE(problem.title.empty());
    CHECK_FALSE(readMidiForImport(platform::join(dir, "edifon-no-such-file.mid"), &other, &problem));

    App app;
    core::Song fitted = song;
    fitted.target.chip = core::Chip::MA3;
    openImportedSong(app, fitted, mid);
    CHECK(app.haveDocument);
    CHECK(app.doc.path().empty());  // untitled: saving asks for a name
    CHECK(app.doc.song().target.chip == core::Chip::MA3);
    CHECK(app.view.showProblems);
    platform::removeFile(mid, &error);
    platform::removeFile(txt, &error);
}

TEST_CASE("fit report: the words among the arguments are translated, numbers and names are not") {
    std::vector<std::string> args = {"12", "16 FM notes", "MA-3 in FM16 mode", "bar 4, beat 1", "13 to 91", "22 ms", "drum", "Lead"};
    fit::translateArguments(&args, [](const char* english) -> const char* {
        const std::string t = english;
        if (t == "%d {#FM note|FM notes}") return "%d {#FM-N|FM-Ns}";
        if (t == "%s in %s mode") return "%s @ %s";
        if (t == "bar %d, beat %d") return "B%d b%d";
        if (t == "%d to %d") return "%d..%d";
        if (t == "%d ms") return "%d MS";
        if (t == "drum") return "DRUM";
        return english;
    });
    CHECK(args == std::vector<std::string>{"12", "16 FM-Ns", "MA-3 @ FM16", "B4 b1", "13..91", "22 MS", "DRUM", "Lead"});
    fit::translateArguments(&args, nullptr);
    CHECK(args[0] == "12");
}
