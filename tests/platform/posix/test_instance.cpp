// One running copy: the lock on the name, and a path sent to the copy that holds it.
#include "doctest.h"

#include <string>

#include "platform/instance.h"
#include "platform/thread.h"
#include "platform/time.h"
#include "system.h"

using namespace edifon::platform;

namespace {

std::string uniqueName(const char* what) { return "Local\\Edifon.Test." + std::string(what) + "-" + std::to_string(edifon::testing::processId()) + "-" + std::to_string(monotonicMicros()); }

// Sends from another thread while this one, as the first copy's loop does, asks whether something came.
bool sendAndTake(const std::string& name, const std::string& path, std::string* got) {
    bool sent = false, taken = false;
    Thread sender;
    sender.start([&] { sent = forwardToInstance(name, path, 3000); }, "sender");
    for (int i = 0; i < 500 && !taken; i++) {
        taken = takeForwardedPath(got);
        if (!taken) sleepMs(10);
    }
    sender.join();
    return sent && taken;
}

}  // namespace

TEST_CASE("instance: the first claim of a name holds it, a second one is refused until the first ends") {
    const std::string name = uniqueName("lock");
    {
        InstanceLock first;
        CHECK(first.claim(name));
        CHECK(first.held());
        InstanceLock second;
        CHECK_FALSE(second.claim(name));
        CHECK_FALSE(second.held());
    }
    InstanceLock again;
    CHECK(again.claim(name));
}

TEST_CASE("instance: a path reaches the first copy, also with Cyrillic and Japanese letters") {
    const std::string name = uniqueName("send");
    CHECK_FALSE(forwardToInstance(name, "/a.mmf", 0));  // nobody there
    InstanceLock first;
    REQUIRE(first.claim(name));
    std::string got = "unchanged";
    CHECK_FALSE(takeForwardedPath(&got));
    CHECK(got == "unchanged");
    const std::string path = "/home/я/Музыка/着信音 1.mmf";
    REQUIRE(sendAndTake(name, path, &got));
    CHECK(got == path);
    // an empty path only asks the window to come to the front
    REQUIRE(sendAndTake(name, "", &got));
    CHECK(got.empty());
}

TEST_CASE("instance: a copy that does not answer is given up in time") {
    const std::string name = uniqueName("silent");
    InstanceLock first;
    REQUIRE(first.claim(name));
    const std::int64_t start = monotonicMillis();
    CHECK_FALSE(forwardToInstance(name, "/a.mmf", 300));
    CHECK(monotonicMillis() - start < 10000);
    std::string got;
    takeForwardedPath(&got);
}
