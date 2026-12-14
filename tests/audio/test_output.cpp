#include <atomic>
#include <cstdint>
#include <string>
#include <vector>

#include <windows.h>

#include "audio/audio.h"
#include "audio/midi_in.h"
#include "audio/output.h"
#include "doctest.h"

using namespace edifon::audio;

namespace {

OutputOptions nullDevice() {
    OutputOptions o;
    o.deviceId = "null:0";
    return o;
}

}  // namespace

TEST_CASE("the clock moves forward in microseconds") {
    const std::uint64_t a = clockMicros();
    Sleep(20);
    const std::uint64_t b = clockMicros();
    CHECK(b > a);
    CHECK(b - a >= 15000);
    CHECK(b - a < 2000000);
}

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
    const DWORD begin = GetTickCount();
    Sleep(500);
    const DWORD elapsed = GetTickCount() - begin;
    o.stop();
    const double seconds = static_cast<double>(frames.load()) / 48000.0;
    // The device buffer is prefilled, so the count may be ahead of the wall clock by about one buffer.
    CHECK(seconds > elapsed / 1000.0 * 0.6);
    CHECK(seconds < elapsed / 1000.0 + 0.3);
    CHECK(o.framesDelivered() == frames.load());
    o.close();
    CHECK(o.state() == OutputState::Closed);
}

TEST_CASE("the callback is never called after stop returns") {
    Output o;
    std::atomic<std::uint64_t> frames(0);
    REQUIRE(o.setCallback([&](std::int16_t* pcm, std::uint32_t n) {
        for (std::uint32_t i = 0; i < n * 2; i++) pcm[i] = 0;
        Sleep(1);
        frames.fetch_add(n);
    }));
    std::string error;
    for (int round = 0; round < 8; round++) {
        REQUIRE_MESSAGE(o.open(nullDevice(), &error), error);
        REQUIRE_MESSAGE(o.start(&error), error);
        Sleep(30 + round * 5);
        o.stop();
        const std::uint64_t atStop = frames.load();
        Sleep(60);
        CHECK(frames.load() == atStop);
        // A second start works after a stop.
        REQUIRE_MESSAGE(o.start(&error), error);
        Sleep(30);
        o.stop();
        const std::uint64_t again = frames.load();
        CHECK(again > atStop);
        Sleep(40);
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
        Sleep(15);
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
    const std::uint64_t before = frames.load();
    Sleep(100);
    CHECK(frames.load() > before);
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
