// The player lets go of the engine files when asked (the setup dialog replaces them), and a seek during a count-in.
#include "doctest.h"

#include <functional>
#include <memory>
#include <string>

#include "app/app.h"
#include "engine/locate.h"
#include "platform/file.h"
#include "platform/path.h"
#include "platform/time.h"
#include "system.h"

using namespace edifon;
using namespace edifon::app;

namespace {

bool haveEngine() { return !engine::findEngineFolder(engine::Chip::Ma5).empty() && platform::fileExists(engine::hostExecutable()); }

// Whether a file could be renamed now: an open for DELETE fails while a handle that does not share it is held.
bool canRename(const std::string& path) {
#if !defined(_WIN32)
    return platform::fileExists(path);  // nothing holds a file there
#else
    HANDLE h = CreateFileW(platform::toWidePath(path).c_str(), DELETE, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, 0, nullptr);
    if (h == INVALID_HANDLE_VALUE) return false;
    CloseHandle(h);
    return true;
#endif
}

}  // namespace

TEST_CASE("player: releaseEngines lets go of the engine files, and the keys sound again after") {
    if (!haveEngine()) {
        MESSAGE("the MA-5 engine is not here; not tested");
        return;
    }
    App& a = edifon::app::app();
    Player& p = a.player;
    p.setDeviceOverride("null:0");
    a.doc.reset(makeDemoSong(), std::string());
    a.haveDocument = true;
    auto waitFor = [&](const std::function<bool()>& cond, int timeoutMs) {
        const std::int64_t end = platform::monotonicMillis() + timeoutMs;
        while (!cond() && platform::monotonicMillis() < end) {
            p.advance(a.doc.song(), false, 0, 0.016);
            platform::sleepMs(5);
        }
        return cond();
    };
    const std::string dll = platform::join(engine::findEngineFolder(engine::Chip::Ma5), "M5_EmuSmw5.dll");
    p.resetStats();
    p.noteOn(0, 72, 100);  // starts the live host, which holds the files
    REQUIRE(waitFor([&] { return p.stats().loudFrames > 0; }, 15000));
    p.noteOff(0, 72);
#if defined(_WIN32)
    CHECK_FALSE(canRename(dll));  // what the setup dialog ran into (review 6)
#endif
    std::shared_ptr<const std::atomic<bool>> done = p.releaseEngines();
    REQUIRE(waitFor([&] { return done->load(); }, 15000));
    CHECK(waitFor([&] { return canRename(dll); }, 5000));  // the hosts have ended
    // and they come back by themselves
    p.resetStats();
    p.noteOn(0, 74, 100);
    CHECK(waitFor([&] { return p.stats().loudFrames > 0; }, 15000));
    p.noteOff(0, 74);
    p.shutdown();
    a.haveDocument = false;
}

TEST_CASE("player: a seek during a count-in plays from there") {
    if (!haveEngine()) {
        MESSAGE("the MA-5 engine is not here; not tested");
        return;
    }
    App& a = edifon::app::app();
    Player& p = a.player;
    p.setDeviceOverride("null:0");
    a.doc.reset(makeDemoSong(), std::string());
    a.haveDocument = true;
    a.view.songMode = false;
    auto waitFor = [&](const std::function<bool()>& cond, int timeoutMs) {
        const std::int64_t end = platform::monotonicMillis() + timeoutMs;
        while (!cond() && platform::monotonicMillis() < end) {
            p.advance(a.doc.song(), false, 0, 0.016);
            platform::sleepMs(5);
        }
        return cond();
    };
    p.setMetronome(true);  // the clicks read the beats the seek's job writes (review 6)
    p.playCountIn(2);
    waitFor([] { return false; }, 300);  // inside the count-in
    const core::Tick to = core::kTicksPerQuarter * 4;
    p.seek(to);
    CHECK(waitFor([&] { return p.position() > to; }, 15000));
    CHECK(p.playing());
    p.stop();
    p.setMetronome(false);
    p.shutdown();
    a.haveDocument = false;
}
