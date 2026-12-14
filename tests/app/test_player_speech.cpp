// The file the player speaks a script with: the engines take it and the voice is heard.
#include "doctest.h"

#include <cstdio>
#include <memory>
#include <string>

#include "app/app.h"
#include "app/player_compile.h"
#include "platform/time.h"
#include "core/model/script.h"
#include "core/smaf/container.h"
#include "engine/client.h"
#include "engine/locate.h"
#include "platform/file.h"

using namespace edifon;
using namespace edifon::app;

namespace {

core::Song songWithScript(core::Chip chip, const char* text, core::ScriptDialect dialect) {
    core::Target t;
    t.chip = chip;
    core::Song song = core::makeEmptySong(t);
    core::Script s;
    s.number = 3;
    s.text = text;
    s.dialect = dialect;
    song.scripts.push_back(std::make_shared<const core::Script>(s));
    return song;
}

// Renders the file offline and counts the blocks with sound; -1 when the engine is not there, -2 when it refused.
int loudBlocks(engine::Chip chip, const std::vector<std::uint8_t>& bytes, std::string* why) {
    if (engine::findEngineFolder(chip).empty() || !platform::fileExists(engine::hostExecutable())) return -1;
    engine::Client c;
    std::string error;
    if (!c.start(chip, engine::ClientOptions(), &error)) {
        *why = error;
        return -1;
    }
    const engine::LoadResult r = c.load(core::ByteSpan(bytes));
    if (!r.ok) {
        char text[200];
        std::snprintf(text, sizeof text, "load %d: %s", engine::loadErrorNumber(r), r.message.c_str());
        *why = text;
        return -2;
    }
    if (c.render(1) != 0) return -2;
    int loud = 0;
    engine::BlockRecord b = {};
    for (int i = 0; i < 1000 && c.readBlock(&b, 5000); i++) {
        if (b.peakLeft > 300 || b.peakRight > 300) loud++;
        if (!b.playing && i > 10) break;
    }
    return loud;
}

}  // namespace

TEST_CASE("player speech: the smallest file that speaks a script") {
    const core::Song song = songWithScript(core::Chip::MA5, "HV#G\r\nkonnichiwa. sayounara.", core::ScriptDialect::Global);
    const SpeechProgram p = speechFile(song, 0);
    REQUIRE_FALSE(p.bytes.empty());
    CHECK_FALSE(p.ma7);
    CHECK(p.lengthMs > 500);
    core::Findings f;
    const core::smaf::File file = core::smaf::read(core::ByteSpan(p.bytes), &f);
    CHECK(file.valid);
    CHECK(file.crcOk());
    CHECK(speechFile(song, 1).bytes.empty());  // no such script

    std::string why;
    const int loud = loudBlocks(engine::Chip::Ma5, p.bytes, &why);
    if (loud == -1) {
        MESSAGE("the MA-5 engine is not beside the tests; speech not rendered");
    } else {
        INFO(why);
        CHECK(loud > 20);  // tenths of a second of voice
        char text[160];
        std::snprintf(text, sizeof text, "MA-5 speech: %d loud blocks of 10 ms for a script estimated at %d ms", loud, p.lengthMs);
        MESSAGE(text);
    }

    const core::Song song7 = songWithScript(core::Chip::MA7, "HV#G\r\nkonnichiwa. sayounara.", core::ScriptDialect::Global);
    const SpeechProgram p7 = speechFile(song7, 0);
    CHECK(p7.ma7);
    const int loud7 = loudBlocks(engine::Chip::Ma7, p7.bytes, &why);
    if (loud7 == -1) {
        MESSAGE("the MA-7 engine is not beside the tests; speech not rendered");
    } else {
        INFO(why);
        CHECK(loud7 > 20);
        char text[160];
        std::snprintf(text, sizeof text, "MA-7 speech: %d loud blocks of 10 ms", loud7);
        MESSAGE(text);
    }
}

TEST_CASE("player speech: the Speak button speaks through the player, and says why it cannot") {
    App& a = edifon::app::app();
    Player& p = a.player;
    p.setDeviceOverride("null:0");
    a.doc.reset(songWithScript(core::Chip::MA3, "HV#G\r\nkonnichiwa.", core::ScriptDialect::Global), std::string());
    a.haveDocument = true;
    std::string why;
    CHECK_FALSE(p.canSpeak(&why));
    CHECK_FALSE(why.empty());
    p.previewScript(0);
    CHECK_FALSE(p.previewing());

    a.doc.reset(songWithScript(core::Chip::MA5, "HV#G\r\nkonnichiwa. sayounara.", core::ScriptDialect::Global), std::string());
    if (!p.canSpeak(&why)) {
        const std::string note = "cannot speak here: " + why;
        MESSAGE(note);
        a.haveDocument = false;
        return;
    }
    p.resetStats();
    p.previewScript(0);
    CHECK(p.previewing());
    const std::int64_t end = platform::monotonicMillis() + 15000;
    while (p.previewing() && platform::monotonicMillis() < end) {
        p.advance(a.doc.song(), false, 0, 0.016);
        platform::sleepMs(5);
    }
    CHECK_FALSE(p.previewing());  // it ended by itself
    CHECK(p.stats().loudFrames > 20000);  // about a second and a half of voice
    p.shutdown();
    a.haveDocument = false;
}
