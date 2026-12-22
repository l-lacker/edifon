// How long the engine takes for what the workstation does often, and how it behaves in real time. Measured, not
// judged: the numbers are printed, and the checks only catch the gross failures. Runs with EDIFON_LONG_TESTS=1.
#include "doctest.h"

#include <atomic>

#include "audio/output.h"
#include "engine_test_support.h"
#include "platform/time.h"

using namespace enginetest;

namespace {

double cpuSeconds(unsigned long pid) {
#if !defined(_WIN32)
    (void)pid;
    return -1.0;  // Wine's own processes share the work
#else
    HANDLE h = OpenProcess(PROCESS_QUERY_INFORMATION, FALSE, pid);
    if (h == nullptr) return -1.0;
    FILETIME c, e, k, u;
    double s = -1.0;
    if (GetProcessTimes(h, &c, &e, &k, &u)) {
        const ULONGLONG kt = ((ULONGLONG)k.dwHighDateTime << 32) | k.dwLowDateTime, ut = ((ULONGLONG)u.dwHighDateTime << 32) | u.dwLowDateTime;
        s = (double)(kt + ut) / 1e7;
    }
    CloseHandle(h);
    return s;
#endif
}

bool loud(const std::int16_t* pcm, std::uint32_t frames) {
    for (std::uint32_t i = 0; i < frames * 2; i++)
        if (pcm[i] > 300 || pcm[i] < -300) return true;
    return false;
}

}  // namespace

TEST_CASE("engine timing: start, load, play, the delay to the sound, CPU, a busy interface thread") {
    if (!longTests()) {
        MESSAGE("timing measurements run with EDIFON_LONG_TESTS=1");
        return;
    }
    if (!haveEngine(Chip::Ma5)) return;
    std::vector<std::uint8_t> data;
    if (!readCorpusFile("GuitarMan.mmf", &data)) {
        MESSAGE("demo corpus not found; test skipped");
        return;
    }
    Client c;
    std::string error;
    std::int64_t t = platform::monotonicMicros();
    REQUIRE_MESSAGE(c.start(Chip::Ma5, ClientOptions(), &error), error);
    const double startMs = (platform::monotonicMicros() - t) / 1000.0;
    t = platform::monotonicMicros();
    REQUIRE(c.load(core::ByteSpan(data)).ok);
    const double firstLoadMs = (platform::monotonicMicros() - t) / 1000.0;
    t = platform::monotonicMicros();
    REQUIRE(c.load(core::ByteSpan(data)).ok);  // after a load: with the re-initialisation of the DLLs
    const double reloadMs = (platform::monotonicMicros() - t) / 1000.0;

    // a real-time reader: the null device asks for sound at the pace of a sound card
    std::atomic<std::int64_t> firstSound(0);
    audio::Output out;
    out.setCallback([&c, &firstSound](std::int16_t* pcm, std::uint32_t frames) {
        c.read(pcm, frames);
        if (firstSound.load() == 0 && loud(pcm, frames)) firstSound.store(platform::monotonicMicros());
    });
    audio::OutputOptions oo;
    oo.deviceId = "null:0";
    REQUIRE_MESSAGE(out.open(oo, &error), error);
    REQUIRE_MESSAGE(out.start(&error), error);
    platform::sleepMs(200);
    t = platform::monotonicMicros();
    REQUIRE(c.play(1) == 0);
    const double playMs = (platform::monotonicMicros() - t) / 1000.0;
    for (int i = 0; i < 100 && firstSound.load() == 0; i++) platform::sleepMs(5);
    const double soundAfterMs = firstSound.load() != 0 ? (firstSound.load() - t) / 1000.0 : -1.0;

    // seek: the time until the reader hears the new place
    platform::sleepMs(500);
    t = platform::monotonicMicros();
    REQUIRE(c.seek(20000) == 0);
    double seekHeardMs = -1.0;
    for (int i = 0; i < 200; i++) {
        const PlayStatus s = c.status();
        if (s.positionMs >= 20000 && s.positionMs < 21000) {
            seekHeardMs = (platform::monotonicMicros() - t) / 1000.0;
            break;
        }
        platform::sleepMs(1);
    }

    // CPU of the host over five seconds of playing, and a main thread that does nothing for 200 ms at a time
    const unsigned before = c.status().underruns;
    const double cpu0 = cpuSeconds(c.hostProcessId());
    const std::int64_t wall0 = platform::monotonicMicros();
    for (int i = 0; i < 10; i++) {
        platform::sleepMs(200);  // "the interface thread is busy"
        platform::sleepMs(300);
    }
    const double cpu = cpuSeconds(c.hostProcessId()) - cpu0;
    const double wall = (platform::monotonicMicros() - wall0) / 1e6;
    const unsigned underruns = c.status().underruns - before;
    c.stop();
    out.stop();

    // a live note: no flush, so it is heard after what the host had rendered ahead (the lead)
    Client live;
    REQUIRE_MESSAGE(live.start(Chip::Ma5, ClientOptions(), &error), error);
    REQUIRE(live.startLive() == 0);
    const std::uint8_t program[] = {0xC0, 0x00};
    REQUIRE(live.midi(program, 2) == 0);
    std::atomic<std::int64_t> liveSound(0);
    out.setCallback([&live, &liveSound](std::int16_t* pcm, std::uint32_t frames) {
        live.read(pcm, frames);
        if (liveSound.load() == 0 && loud(pcm, frames)) liveSound.store(platform::monotonicMicros());
    });
    REQUIRE(out.start(&error));
    platform::sleepMs(300);  // the ring is at its lead now
    const std::uint8_t note[] = {0x90, 0x3C, 0x64};
    t = platform::monotonicMicros();
    REQUIRE(live.midi(note, 3) == 0);
    for (int i = 0; i < 200 && liveSound.load() == 0; i++) platform::sleepMs(2);
    const double noteAfterMs = liveSound.load() != 0 ? (liveSound.load() - t) / 1000.0 : -1.0;
    out.stop();

    char text[640];
    std::snprintf(text, sizeof text,
                  "host start %.0f ms; first load %.1f ms; load with re-initialisation %.1f ms; play command %.1f ms; "
                  "first loud sample read %.0f ms after the play command (device buffer %.0f ms on top); a seek heard after %.0f ms; "
                  "host CPU %.1f %% of one core while playing; underruns over %.1f s with the main thread idle 200 ms at a time: %u; "
                  "a live note read %.0f ms after it was sent (lead %u blocks)",
                  startMs, firstLoadMs, reloadMs, playMs, soundAfterMs, out.latencyMs(), seekHeardMs, 100.0 * cpu / wall, wall, underruns,
                  noteAfterMs, ClientOptions().leadBlocks);
    MESSAGE(text);
    CHECK(underruns == 0);
    CHECK(soundAfterMs > 0);
}
