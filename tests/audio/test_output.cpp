#include <atomic>
#include <cstdint>
#include <string>
#include <vector>

#include "audio/midi_in.h"
#include "audio/output.h"
#include "doctest.h"
#include "platform/time.h"

using namespace edifon::audio;
using edifon::platform::monotonicMicros;
using edifon::platform::sleepMs;

namespace {

OutputOptions nullDevice() {
    OutputOptions o;
    o.deviceId = "null:0";
    return o;
}

// Waits until the counter has moved past a value, for at most a few seconds: how soon a device thread gets to run
// depends on the machine, and the test is about whether it runs, not how fast.
bool waitBeyond(const std::atomic<std::uint64_t>& counter, std::uint64_t value) {
    for (int i = 0; i < 5000 && counter.load() <= value; i++) sleepMs(1);
    return counter.load() > value;
}

}  // namespace

TEST_CASE("listing devices does not crash whatever the machine has") {
    const std::vector<DeviceInfo> out = playbackDevices();
    for (const DeviceInfo& d : out) {
        CHECK_FALSE(d.id.empty());
        CHECK_FALSE(d.name.empty());
    }
    const std::vector<MidiDevice> in = midiInputDevices();
    for (const MidiDevice& d : in) CHECK_FALSE(d.id.empty());
}

TEST_CASE("bad device ids are refused with a reason") {
    Output o;
    std::string error;
    const char* bad[] = {"x", "wasapi:", "dsound:12", "dsound:zz00000000000000000000000000000000", "winmm:abc", "winmm:99999999999", "null:-1", ":"};
    for (const char* id : bad) {
        OutputOptions options;
        options.deviceId = id;
        error.clear();
        CHECK_FALSE(o.open(options, &error));
        CHECK_FALSE(error.empty());
        CHECK(o.state() == OutputState::Closed);
    }
}

TEST_CASE("the null device delivers frames in real time") {
    Output o;
    std::atomic<std::uint64_t> frames(0);
    REQUIRE(o.setCallback([&](std::int16_t* pcm, std::uint32_t n) {
        for (std::uint32_t i = 0; i < n * 2; i++) pcm[i] = 0;
        frames.fetch_add(n);
    }));
    std::string error;
    REQUIRE_MESSAGE(o.open(nullDevice(), &error), error);
    CHECK(o.state() == OutputState::Stopped);
    CHECK(o.format().sampleRate == 48000);
    CHECK(o.format().channels == 2);
    CHECK(o.format().backend == "Null");
    CHECK(o.latencyMs() > 0.0);
    REQUIRE_MESSAGE(o.start(&error), error);
    CHECK(o.state() == OutputState::Running);
    CHECK_FALSE(o.setCallback(nullptr));  // not while running
    const std::int64_t begin = monotonicMicros();
    // Wait for 0.2 s of sound, however long a busy machine takes to deliver it: the device must not run ahead of
    // the clock, but it may fall behind when its thread is not scheduled, so only the upper bound is checked.
    bool reached = false;
    double elapsed = 0.0, seconds = 0.0;
    for (int i = 0; i < 1000 && !reached; i++) {
        sleepMs(10);
        elapsed = static_cast<double>(monotonicMicros() - begin) / 1e6;
        seconds = static_cast<double>(frames.load()) / 48000.0;
        reached = seconds >= 0.2;
        // The device buffer is prefilled, so the count may be ahead of the wall clock by about one buffer.
        CHECK(seconds < elapsed + 0.3);
    }
    o.stop();
    CHECK(reached);
    CHECK(o.framesDelivered() == frames.load());
    o.close();
    CHECK(o.state() == OutputState::Closed);
}

TEST_CASE("the callback is never called after stop returns") {
    Output o;
    std::atomic<std::uint64_t> frames(0);
    REQUIRE(o.setCallback([&](std::int16_t* pcm, std::uint32_t n) {
        for (std::uint32_t i = 0; i < n * 2; i++) pcm[i] = 0;
        sleepMs(1);  // a slow callback widens the window in which stop could overlap it
        frames.fetch_add(n);
    }));
    std::string error;
    for (int round = 0; round < 4; round++) {
        REQUIRE_MESSAGE(o.open(nullDevice(), &error), error);
        const std::uint64_t before = frames.load();
        REQUIRE_MESSAGE(o.start(&error), error);
        REQUIRE(waitBeyond(frames, before));
        sleepMs(round * 7);  // stop at different moments of a callback
        o.stop();
        const std::uint64_t atStop = frames.load();
        sleepMs(40);
        CHECK(frames.load() == atStop);
        // A second start works after a stop.
        REQUIRE_MESSAGE(o.start(&error), error);
        CHECK(waitBeyond(frames, atStop));
        o.stop();
        const std::uint64_t again = frames.load();
        sleepMs(40);
        CHECK(frames.load() == again);
        o.close();
    }
}

TEST_CASE("open, start, stop and close repeatedly without a callback") {
    Output o;
    std::string error;
    for (int i = 0; i < 5; i++) {
        REQUIRE_MESSAGE(o.open(nullDevice(), &error), error);
        REQUIRE_MESSAGE(o.start(&error), error);
        sleepMs(15);
        o.stop();
        o.stop();  // twice is fine
        o.close();
        o.close();
    }
    CHECK_FALSE(o.start(&error));  // closed
}

TEST_CASE("a lost device is replaced and reported through poll") {
    Output o;
    std::atomic<std::uint64_t> frames(0);
    REQUIRE(o.setCallback([&](std::int16_t* pcm, std::uint32_t n) {
        for (std::uint32_t i = 0; i < n * 2; i++) pcm[i] = 0;
        frames.fetch_add(n);
    }));
    std::string error;
    REQUIRE_MESSAGE(o.open(nullDevice(), &error), error);
    CHECK_FALSE(o.poll());
    REQUIRE_MESSAGE(o.start(&error), error);
    o.simulateDeviceLoss();
    CHECK(o.poll());
    CHECK(o.state() == OutputState::Running);
    CHECK(o.deviceChanges() == 1);
    CHECK_FALSE(o.message().empty());
    CHECK(waitBeyond(frames, frames.load()));
    CHECK_FALSE(o.poll());
    o.close();
}

TEST_CASE("midi input with no device open") {
    MidiInput in;
    CHECK_FALSE(in.isOpen());
    std::vector<MidiEvent> events;
    CHECK(in.drain(&events) == 0);
    std::string error;
    CHECK_FALSE(in.open("no such device, surely", &error));
    CHECK_FALSE(error.empty());
    in.close();
    CHECK(in.droppedEvents() == 0);
}

TEST_CASE("midi message lengths") {
    CHECK(midiDataLength(0x80) == 2);
    CHECK(midiDataLength(0x9F) == 2);
    CHECK(midiDataLength(0xC3) == 1);
    CHECK(midiDataLength(0xD0) == 1);
    CHECK(midiDataLength(0xE5) == 2);
    CHECK(midiDataLength(0xF1) == 1);
    CHECK(midiDataLength(0xF2) == 2);
    CHECK(midiDataLength(0xF8) == 0);
    CHECK(midiDataLength(0x40) == 0);
}
