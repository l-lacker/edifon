// The drum lines a channel keeps (core::Channel::drumLines) in the project file.
#include "doctest.h"

#include "core/model/compare.h"
#include "core/model/edit.h"
#include "core/project/project.h"

using namespace edifon::core;

TEST_CASE("project: drum lines round-trip, in their order, and make channels differ") {
    Song s = makeEmptySong(Target());
    s.channels[9].role = ChannelRole::Drums;
    s.channels[9].drumLines = {56, 39, 70};
    s.channels[12].drumLines = {81};
    const std::vector<std::uint8_t> bytes = saveProject(s);
    Findings findings;
    const Song back = loadProject(ByteSpan(bytes), &findings);
    CHECK_FALSE(findings.hasErrors());
    CHECK(describeDifference(s, back).empty());
    REQUIRE(back.channels[9].drumLines.size() == 3);
    CHECK(back.channels[9].drumLines[1] == 39);
    CHECK(back.channels[12].drumLines == std::vector<std::uint8_t>{81});
    CHECK(back.channels[0].drumLines.empty());

    Channel a = s.channels[9], b = s.channels[9];
    b.drumLines.push_back(42);
    CHECK(a != b);
}

TEST_CASE("project: the drum lines key of older files is read, and damaged values are left out") {
    // An older Edifon wrote the key through the extension point, in the channel object: the same place
    Song s = makeEmptySong(Target());
    ProjectExtras extras;
    json::Value obj = json::Value::object();
    json::Value list = json::Value::array();
    list.push(json::Value::integer(36));
    list.push(json::Value::string("snare"));
    list.push(json::Value::integer(-4));
    list.push(json::Value::integer(999));
    list.push(json::Value::integer(36));
    list.push(json::Value::integer(44));
    obj.set("drumLines", list);
    extras.unknownKeys.push_back(std::make_pair(std::string("channels/9"), obj));
    const std::vector<std::uint8_t> bytes = saveProject(s, &extras);
    Findings findings;
    ProjectExtras loaded;
    const Song back = loadProject(ByteSpan(bytes), &findings, &loaded);
    CHECK(back.channels[9].drumLines == std::vector<std::uint8_t>{36, 44});
    CHECK_FALSE(findings.all().empty());  // the damaged values are reported
    for (const auto& u : loaded.unknownKeys) CHECK(u.second.find("drumLines") == nullptr);  // not kept twice
}
