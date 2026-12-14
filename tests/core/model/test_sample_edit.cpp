#include "doctest.h"

#include "core/model/edit.h"
#include "core/model/sample.h"

using namespace edifon::core;

TEST_CASE("samples: editing one leaves the song it came from alone") {
    Song a = makeEmptySong(Target());
    Sample s;
    s.name = "one";
    s.sound.samples = {1, 2, 3};
    const int i = addSample(a, s);
    REQUIRE(i == 0);
    Song b = a;  // an undo step
    editSample(b, 0).name = "two";
    editSample(b, 0).sound.samples.push_back(4);
    CHECK(a.samples[0]->name == "one");
    CHECK(a.samples[0]->sound.samples.size() == 3);
    CHECK(b.samples[0]->name == "two");
    CHECK(b.samples[0]->sound.samples.size() == 4);
}

TEST_CASE("samples: adding and removing keep the others in order") {
    Song s = makeEmptySong(Target());
    for (const char* n : {"a", "b", "c"}) {
        Sample x;
        x.name = n;
        addSample(s, x);
    }
    removeSample(s, 1);
    REQUIRE(s.samples.size() == 2);
    CHECK(s.samples[0]->name == "a");
    CHECK(s.samples[1]->name == "c");
    removeSample(s, 5);   // no such sample: nothing happens
    removeSample(s, -1);
    CHECK(s.samples.size() == 2);
    // a sample that was never filled in is made on the first edit
    s.samples.push_back(nullptr);
    editSample(s, 2).name = "made";
    CHECK(s.samples[2]->name == "made");
}
