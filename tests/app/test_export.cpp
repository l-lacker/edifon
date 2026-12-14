// Tests of the Export dialog's work: the numbers of its summary, the compile step, the WAV header and the render
// job's state machine with a fake sound source. With the engines present, one test renders a tune through the real
// engine host to a WAV and listens to it. The app module is an executable, so its sources are included here, once.
#include "doctest.h"

#include "app/windows/export/engine_source.cpp"
#include "app/windows/export/export_job.cpp"

#include "core/model/edit.h"
#include "engine/engine_test_support.h"
#include "platform/test_support.h"

#include <atomic>
#include <cstdlib>

using namespace edifon;
using namespace edifon::core;
using namespace edifon::app::exporting;
using edifon::testing::TempFolder;

namespace {

// Eight quarter notes on channel 1 at 120 beats per minute: four seconds.
Song tune() {
    Song s = makeEmptySong(Target());
    s.time.setTempoBpm(0, 120.0);
    for (int i = 0; i < 8; i++) {
        Note n;
        n.start = (Tick)i * kTicksPerQuarter;
        n.length = kTicksPerQuarter - 40;
        n.key = (std::uint8_t)(60 + i);
        n.velocity = 100;
        addNote(editPart(s, 0, 0), n);
    }
    s.channels[0].name = "Lead";
    return s;
}

// A sound source that plays "playing" blocks, then a tail of "loud" blocks, then silence.
struct Probe {
    std::atomic<int> ended;
    std::atomic<int> reads;
    Probe() : ended(0), reads(0) {}
};

class FakeSource : public BlockSource {
public:
    FakeSource(int playing, int loudTail, Probe* probe) : playing_(playing), loudTail_(loudTail), probe_(probe) {}
    int failBeginWith = -1;        // a Failure value, or -1
    int failReadAt = -1;
    int delayMs = 0;
    bool endless = false;
    bool begin(const CompiledTune& tune, int passes, SourceError* error) override {
        (void)tune;
        (void)passes;
        if (failBeginWith >= 0) {
            error->failure = (Failure)failBeginWith;
            error->detail = "no such luck";
            return false;
        }
        return true;
    }
    bool read(Block* out, SourceError* error) override {
        if (delayMs > 0) platform::sleepMs((unsigned)delayMs);
        if (failReadAt >= 0 && n_ == failReadAt) {
            error->failure = Failure::EngineStopped;
            error->detail = "the host went away";
            return false;
        }
        const bool loud = endless || n_ < playing_ + loudTail_;
        for (int i = 0; i < kBlockSamples; i++) out->pcm[i] = loud ? (std::int16_t)(1000 + (i & 7)) : 0;
        out->playing = endless || n_ < playing_;
        n_++;
        probe_->reads++;
        return true;
    }
    void end() override { probe_->ended++; }

private:
    int playing_, loudTail_, n_ = 0;
    Probe* probe_;
};

JobStatus waitFor(RenderJob& job, int timeoutMs = 20000) {
    const std::int64_t until = platform::monotonicMillis() + timeoutMs;
    for (;;) {
        const JobStatus s = job.status();
        if (s.state != JobState::Running || platform::monotonicMillis() > until) return s;
        platform::sleepMs(2);
    }
}

JobSpec specFor(const std::string& path, FakeSource* source) {
    JobSpec spec;
    spec.outputPath = path;
    spec.makeSource = [source]() { return std::unique_ptr<BlockSource>(source); };
    return spec;
}

std::uint32_t le32(const std::vector<std::uint8_t>& b, std::size_t at) {
    return (std::uint32_t)b[at] | ((std::uint32_t)b[at + 1] << 8) | ((std::uint32_t)b[at + 2] << 16) | ((std::uint32_t)b[at + 3] << 24);
}

}  // namespace

TEST_CASE("export: sizes and durations are said in plain numbers") {
    CHECK(formatSize(0) == "0 B");
    CHECK(formatSize(843) == "843 B");
    CHECK(formatSize(1024) == "1.0 KB");
    CHECK(formatSize(1536) == "1.5 KB");
    CHECK(formatSize(1258291) == "1.2 MB");
    CHECK(formatSize(5ull * 1024 * 1024 * 1024) == "5.0 GB");
    CHECK(formatDuration(0) == "0:00");
    CHECK(formatDuration(-3) == "0:00");
    CHECK(formatDuration(32.4) == "0:32");
    CHECK(formatDuration(59.6) == "1:00");
    CHECK(formatDuration(725) == "12:05");
    CHECK(formatDuration(3723) == "1:02:03");
}

TEST_CASE("export: what a sound render would come to") {
    const Song s = tune();
    WavPlan p = planWav(s, true, 0, 1, false);
    CHECK_FALSE(p.empty);
    CHECK(p.seconds == doctest::Approx(4.0));
    CHECK(p.bytes == 44 + 4 * 48000 * 4);
    p = planWav(s, true, 0, 1, true);
    CHECK(p.seconds == doctest::Approx(7.0));  // the longest tail
    p = planWav(s, true, 0, 3, false);
    CHECK(p.seconds == doctest::Approx(12.0));
    // the passes stay between 1 and 9
    CHECK(planWav(s, true, 0, 0, false).seconds == doctest::Approx(4.0));
    CHECK(planWav(s, true, 0, 99, false).seconds == doctest::Approx(36.0));
    // a render never comes to more than the program holds in memory
    CHECK(planWav(s, true, 0, 9, true).seconds <= kMaxMinutes * 60.0);
}

TEST_CASE("export: an empty tune has nothing to render, a pattern is rendered alone") {
    Song s = makeEmptySong(Target());
    CHECK(planWav(s, true, 0, 1, true).empty);
    Song t = tune();
    addPattern(t, "Second");  // empty, and not in the playlist
    CHECK_FALSE(planWav(t, true, 0, 1, false).empty);
    CHECK(planWav(t, false, 1, 1, false).empty);
    CHECK_FALSE(planWav(t, false, 0, 1, false).empty);
    CHECK(planWav(t, false, 7, 1, false).empty);  // no such pattern
}

TEST_CASE("export: the MIDI file has the size and tracks it will be written with") {
    const Song s = tune();
    const MidiPlan one = planMidi(s, 1, true);
    const MidiPlan zero = planMidi(s, 0, true);
    CHECK(one.ok);
    CHECK(zero.ok);
    CHECK(one.tracks >= 2);   // the conductor and the channel
    CHECK(zero.tracks == 1);
    CHECK(one.bytes > 40);
    CHECK(one.seconds == doctest::Approx(4.0));
    std::vector<std::uint8_t> bytes;
    int tracks = 0;
    std::string details;
    REQUIRE(buildMidi(s, 1, true, &bytes, &tracks, &details));
    CHECK(bytes.size() == one.bytes);
    CHECK(bytes[0] == 'M');
    CHECK(bytes[1] == 'T');
}

TEST_CASE("export: muted channels can be left out of the MIDI file") {
    Song s = tune();
    s.channels[0].muted = true;
    const MidiPlan with = planMidi(s, 1, true);
    const MidiPlan without = planMidi(s, 1, false);
    CHECK(with.bytes > without.bytes);
}

TEST_CASE("export: the compile step picks the engine of the target and leaves out what is not heard") {
    Song s = tune();
    CompiledTune c;
    std::string details;
    REQUIRE(compileForEngine(s, true, 0, &c, &details));
    CHECK(c.chip == engine::Chip::Ma5);
    CHECK(c.bytes.size() > 40);
    s.target.chip = Chip::MA7;
    CompiledTune c7;
    REQUIRE(compileForEngine(s, true, 0, &c7, &details));
    CHECK(c7.chip == engine::Chip::Ma7);
    s.target.chip = Chip::MA2;
    CompiledTune c2;
    REQUIRE(compileForEngine(s, true, 0, &c2, &details));
    CHECK(c2.chip == engine::Chip::Ma5);
    // a muted channel is not rendered
    Song m = tune();
    m.channels[0].muted = true;
    CompiledTune cm;
    REQUIRE(compileForEngine(m, true, 0, &cm, &details));
    CHECK(cm.bytes.size() < c.bytes.size());
    // with a solo, the others are silent too
    Song solo = tune();
    for (int i = 0; i < 4; i++) {
        Note n;
        n.start = (Tick)i * kTicksPerQuarter;
        n.length = 100;
        n.key = 50;
        addNote(editPart(solo, 0, 1), n);
    }
    CompiledTune both;
    REQUIRE(compileForEngine(solo, true, 0, &both, &details));
    solo.channels[0].solo = true;
    CompiledTune alone;
    REQUIRE(compileForEngine(solo, true, 0, &alone, &details));
    CHECK(alone.bytes.size() < both.bytes.size());
    // the song itself is not touched
    CHECK_FALSE(solo.channels[1].muted);
}

TEST_CASE("export: the WAV header describes 16-bit stereo at 48 kHz") {
    const std::vector<std::uint8_t> h = wavHeader(1920);
    REQUIRE(h.size() == 44);
    CHECK(std::string((const char*)&h[0], 4) == "RIFF");
    CHECK(le32(h, 4) == 36 + 1920);
    CHECK(std::string((const char*)&h[8], 8) == "WAVEfmt ");
    CHECK(le32(h, 24) == 48000);
    CHECK(le32(h, 28) == 48000 * 4);
    CHECK(std::string((const char*)&h[36], 4) == "data");
    CHECK(le32(h, 40) == 1920);
}

TEST_CASE("export job: a render to the end of the tune writes a WAV of exactly its length") {
    TempFolder dir;
    Probe probe;
    // 300 blocks of tune, no tail: the file ends with the block in which the tune ended
    FakeSource* source = new FakeSource(300, 0, &probe);
    JobSpec spec = specFor(dir.file("a.wav"), source);
    spec.keepTail = false;
    RenderJob job;
    REQUIRE(job.start(spec));
    const JobStatus s = waitFor(job);
    REQUIRE(s.state == JobState::Done);
    CHECK(s.failure == Failure::None);
    CHECK(s.lengthMs == 3010);  // the block that said "no longer playing" is the last one kept
    CHECK(s.renderedMs == 3010);
    std::vector<std::uint8_t> file;
    REQUIRE(platform::readFile(dir.file("a.wav"), &file, nullptr));
    CHECK(file.size() == 44 + 301 * kBlockSamples * 2);
    CHECK(s.fileBytes == file.size());
    CHECK(le32(file, 40) == 301 * kBlockSamples * 2);
    CHECK(le32(file, 4) == file.size() - 8);
    CHECK(probe.ended == 1);
}

TEST_CASE("export job: the tail is followed up to its limit, or until it falls silent") {
    TempFolder dir;
    {
        Probe probe;  // a tail that never dies: cut at the limit
        FakeSource* source = new FakeSource(100, 100000, &probe);
        JobSpec spec = specFor(dir.file("tail.wav"), source);
        spec.tailMs = 500;
        RenderJob job;
        REQUIRE(job.start(spec));
        const JobStatus s = waitFor(job);
        REQUIRE(s.state == JobState::Done);
        CHECK(s.lengthMs == (101 + 50) * 10);  // the tune, its last block, then the tail
    }
    {
        Probe probe;  // a tail of 30 loud blocks, then silence: cut at the first silent block
        FakeSource* source = new FakeSource(100, 30, &probe);
        JobSpec spec = specFor(dir.file("quiet.wav"), source);
        RenderJob job;
        REQUIRE(job.start(spec));
        const JobStatus s = waitFor(job);
        REQUIRE(s.state == JobState::Done);
        CHECK(s.lengthMs == (101 + 29) * 10);
    }
    {
        Probe probe;  // no tail wanted
        FakeSource* source = new FakeSource(100, 30, &probe);
        JobSpec spec = specFor(dir.file("none.wav"), source);
        spec.keepTail = false;
        RenderJob job;
        REQUIRE(job.start(spec));
        const JobStatus s = waitFor(job);
        REQUIRE(s.state == JobState::Done);
        CHECK(s.lengthMs == 101 * 10);
    }
}

TEST_CASE("export job: cancelling ends it and leaves no file") {
    TempFolder dir;
    Probe probe;
    FakeSource* source = new FakeSource(0, 0, &probe);
    source->endless = true;
    source->delayMs = 1;
    JobSpec spec = specFor(dir.file("never.wav"), source);
    RenderJob job;
    REQUIRE(job.start(spec));
    CHECK_FALSE(job.start(spec));  // one at a time
    // wait until it has rendered something
    const std::int64_t until = platform::monotonicMillis() + 10000;
    while (job.status().renderedMs == 0 && platform::monotonicMillis() < until) platform::sleepMs(2);
    CHECK(job.status().state == JobState::Running);
    CHECK(job.status().renderedMs > 0);
    job.cancel();
    const JobStatus s = waitFor(job);
    CHECK(s.state == JobState::Cancelled);
    CHECK_FALSE(platform::fileExists(dir.file("never.wav")));
    CHECK(probe.ended == 1);
    job.reset();
    CHECK(job.status().state == JobState::Idle);
    // and the job can be used again
    Probe probe2;
    FakeSource* source2 = new FakeSource(5, 0, &probe2);
    JobSpec again = specFor(dir.file("again.wav"), source2);
    again.keepTail = false;
    REQUIRE(job.start(again));
    CHECK(waitFor(job).state == JobState::Done);
    CHECK(platform::fileExists(dir.file("again.wav")));
}

TEST_CASE("export job: a source that cannot begin or stops midway is a failure with its words") {
    TempFolder dir;
    {
        Probe probe;
        FakeSource* source = new FakeSource(10, 0, &probe);
        source->failBeginWith = (int)Failure::TuneRefused;
        RenderJob job;
        REQUIRE(job.start(specFor(dir.file("a.wav"), source)));
        const JobStatus s = waitFor(job);
        CHECK(s.state == JobState::Failed);
        CHECK(s.failure == Failure::TuneRefused);
        CHECK(s.detail == "no such luck");
        CHECK_FALSE(platform::fileExists(dir.file("a.wav")));
        CHECK(probe.ended == 1);
    }
    {
        Probe probe;
        FakeSource* source = new FakeSource(1000, 0, &probe);
        source->failReadAt = 50;
        RenderJob job;
        REQUIRE(job.start(specFor(dir.file("b.wav"), source)));
        const JobStatus s = waitFor(job);
        CHECK(s.state == JobState::Failed);
        CHECK(s.failure == Failure::EngineStopped);
        CHECK(s.detail == "the host went away");
        CHECK_FALSE(platform::fileExists(dir.file("b.wav")));
    }
    {
        RenderJob job;  // no source at all
        JobSpec spec;
        spec.outputPath = dir.file("c.wav");
        REQUIRE(job.start(spec));
        CHECK(waitFor(job).state == JobState::Failed);
    }
}

TEST_CASE("export job: a file that cannot be written is said so, and nothing is left") {
    TempFolder dir;
    Probe probe;
    FakeSource* source = new FakeSource(5, 0, &probe);
    JobSpec spec = specFor(dir.file("no\\such\\folder\\x.wav"), source);
    spec.keepTail = false;
    RenderJob job;
    REQUIRE(job.start(spec));
    const JobStatus s = waitFor(job);
    CHECK(s.state == JobState::Failed);
    CHECK(s.failure == Failure::WriteFailed);
    CHECK_FALSE(s.detail.empty());
}

TEST_CASE("export job: destroying a running job stops it") {
    Probe probe;
    {
        FakeSource* source = new FakeSource(0, 0, &probe);
        source->endless = true;
        source->delayMs = 1;
        JobSpec spec = specFor("unused.wav", source);
        RenderJob job;
        REQUIRE(job.start(spec));
        platform::sleepMs(20);
    }
    CHECK(probe.ended == 1);
}

TEST_CASE("export job: with the engines present the tune is rendered to a WAV that is not silent") {
    if (!enginetest::haveEngine(engine::Chip::Ma5)) return;
    TempFolder dir;
    const Song s = tune();
    JobSpec spec;
    std::string details;
    REQUIRE(compileForEngine(s, true, 0, &spec.tune, &details));
    spec.makeSource = makeEngineSource;
    spec.outputPath = dir.file("tune.wav");
    spec.keepTail = true;
    spec.expectedMs = 7000;
    RenderJob job;
    REQUIRE(job.start(spec));
    const JobStatus st = waitFor(job, 90000);
    INFO(st.detail);
    REQUIRE(st.state == JobState::Done);
    std::vector<std::uint8_t> file;
    REQUIRE(platform::readFile(dir.file("tune.wav"), &file, nullptr));
    REQUIRE(file.size() > 44);
    CHECK(std::string((const char*)&file[0], 4) == "RIFF");
    CHECK(le32(file, 24) == 48000);
    CHECK(le32(file, 4) == file.size() - 8);
    const std::size_t dataBytes = le32(file, 40);
    CHECK(dataBytes == file.size() - 44);
    const double seconds = (double)dataBytes / (48000.0 * 4.0);
    CHECK(seconds >= 3.5);   // the tune is four seconds long
    CHECK(seconds <= 7.5);   // and at most three more of its dying away
    int peak = 0;
    for (std::size_t i = 44; i + 1 < file.size(); i += 2) {
        const int v = (int)(std::int16_t)(file[i] | (file[i + 1] << 8));
        peak = std::max(peak, v < 0 ? -v : v);
    }
    CHECK(peak > 200);  // it sounds
}
