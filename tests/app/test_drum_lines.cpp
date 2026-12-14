// Tests of the drum lines kept with the tune (src/app/windows/channel_rack/drum_lines.h).
#include "doctest.h"

#include "app/windows/channel_rack/drum_lines.h"
#include "core/model/song.h"
#include "core/project/project.h"

using namespace edifon;
using namespace edifon::app::rack;

TEST_CASE("drum lines: added once each, forgotten on clear") {
    clearAddedDrumLines();
    CHECK(addDrumLine(9, 56));
    CHECK_FALSE(addDrumLine(9, 56));
    CHECK(addDrumLine(9, 70));
    CHECK_FALSE(addDrumLine(9, 200));
    REQUIRE(addedDrumLines(9).size() == 2);
    CHECK(addedDrumLines(9)[1] == 70);
    CHECK(addedDrumLines(3).empty());
    clearAddedDrumLines();
    CHECK(addedDrumLines(9).empty());
}

TEST_CASE("drum lines: they travel with the tune through the project file") {
    clearAddedDrumLines();
    addDrumLine(9, 56);
    addDrumLine(9, 70);
    addDrumLine(12, 39);
    core::Song song = core::makeEmptySong(core::Target());
    song.channels[9].role = core::ChannelRole::Drums;
    core::ProjectExtras extras;
    // a key another version left at the same place stays
    core::json::Value other = core::json::Value::object();
    other.set("futureKey", core::json::Value::integer(5));
    extras.unknownKeys.push_back(std::make_pair(std::string("channels/9"), other));
    drumLinesToExtras(&extras);
    const std::vector<std::uint8_t> bytes = core::saveProject(song, &extras);

    clearAddedDrumLines();
    core::ProjectExtras loaded;
    core::Findings findings;
    core::loadProject(core::ByteSpan(bytes), &findings, &loaded);
    drumLinesFromExtras(&loaded);
    REQUIRE(addedDrumLines(9).size() == 2);
    CHECK(addedDrumLines(9)[0] == 56);
    CHECK(addedDrumLines(9)[1] == 70);
    REQUIRE(addedDrumLines(12).size() == 1);
    CHECK(addedDrumLines(12)[0] == 39);
    // the lines were taken out of the extras; the other key is still there
    bool future = false, drum = false;
    for (const auto& u : loaded.unknownKeys) {
        if (u.second.find("futureKey") != nullptr) future = true;
        if (u.second.find("drumLines") != nullptr) drum = true;
    }
    CHECK(future);
    CHECK_FALSE(drum);
    clearAddedDrumLines();
}

TEST_CASE("drum lines: damaged values are left out") {
    clearAddedDrumLines();
    core::ProjectExtras extras;
    core::json::Value obj = core::json::Value::object();
    core::json::Value list = core::json::Value::array();
    list.push(core::json::Value::integer(36));
    list.push(core::json::Value::string("snare"));
    list.push(core::json::Value::integer(-4));
    list.push(core::json::Value::integer(999));
    obj.set("drumLines", list);
    extras.unknownKeys.push_back(std::make_pair(std::string("channels/9"), obj));
    extras.unknownKeys.push_back(std::make_pair(std::string("channels/x"), obj));
    extras.unknownKeys.push_back(std::make_pair(std::string("patterns/0"), obj));
    drumLinesFromExtras(&extras);
    REQUIRE(addedDrumLines(9).size() == 1);
    CHECK(addedDrumLines(9)[0] == 36);
    clearAddedDrumLines();
}
