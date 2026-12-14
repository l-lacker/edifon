// The voice merge of the tidy transform. Its own file because the voice model and the target limits both define a VoiceKind,
// so that voice.h cannot be included where fit.h is.
#include "doctest.h"

#include "core/convert/transform_internal.h"
#include "core/model/voice.h"

using namespace edifon::core;

TEST_CASE("tidy: equal voices become one, in the order of the first") {
    auto make = [](int program, const char* name) {
        auto v = std::make_shared<Voice>();
        v->name = name;
        v->place.program = (std::uint8_t)program;
        return std::shared_ptr<const Voice>(v);
    };
    std::vector<std::shared_ptr<const Voice>> voices = {make(1, "a"), make(2, "b"), make(1, "other name"), make(3, "c"), make(2, "b"), nullptr};
    std::vector<int> target;
    const long long merged = mergeEqualVoices(&voices, &target);
    CHECK(merged == 2);
    REQUIRE(voices.size() == 4);
    CHECK(voices[0]->name == "a");
    const std::vector<int> expected = {0, 1, 0, 2, 1, 3};
    CHECK(target == expected);
    // nothing equal: nothing changes
    std::vector<std::shared_ptr<const Voice>> distinct = {make(1, "a"), make(2, "b")};
    CHECK(mergeEqualVoices(&distinct, &target) == 0);
    CHECK(distinct.size() == 2);
}
