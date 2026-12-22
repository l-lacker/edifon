// The SoundFont engine. Tests that play skip themselves when there is no sound bank beside the program.
#include "doctest.h"

#include <algorithm>
#include <cmath>

#include "core/convert/midi_file.h"
#include "core/model/edit.h"
#include "engine/client.h"
#include "engine/synth_core.h"
#include "platform/time.h"

using namespace edifon;
using namespace edifon::engine;

namespace {

bool haveBank() {
    if (!findSoundBank().empty()) return true;
    MESSAGE("no sound bank: skipped");
    return false;
}

core::smf::Event sx(std::uint64_t tick, std::vector<std::uint8_t> body) { return core::smf::sysEx(tick, 0xF0, body); }

std::vector<std::uint8_t> fileOf(std::vector<core::smf::Event> ev, std::uint64_t end) {
    core::smf::File f;
    f.format = 0;
    f.division = core::smf::Division::perQuarter(480);
    std::stable_sort(ev.begin(), ev.end(), [](const core::smf::Event& a, const core::smf::Event& b) { return a.tick < b.tick; });
    ev.push_back(core::smf::endOfTrack(end));
    f.tracks.resize(1);
    f.tracks[0].events = ev;
    return core::smf::write(f);
}

struct Sound {
    std::vector<std::int16_t> pcm;
    int endMs = 0;
    bool motor = false;
    double rms(double fromMs, double toMs) const {
        const std::size_t a = (std::size_t)(fromMs * 48) * 2, b = std::min(pcm.size(), (std::size_t)(toMs * 48) * 2);
        double sum = 0.0;
        for (std::size_t i = a; i < b; i++) sum += (double)pcm[i] * pcm[i];
        return b > a ? std::sqrt(sum / (double)(b - a)) / 32768.0 : 0.0;
    }
    int peak() const {
        int p = 0;
        for (std::int16_t v : pcm) p = std::max(p, std::abs((int)v));
        return p;
    }
};

Sound render(SynthCore& core, int passes, int from = -1, int blocks = 2000) {
    Sound s;
    REQUIRE(core.start(passes, from) == 0);
    std::int16_t b[2 * kBlockFrames];
    for (int i = 0; i < blocks; i++) {
        BlockStatus st;
        core.render(b, &st);
        s.pcm.insert(s.pcm.end(), b, b + 2 * kBlockFrames);
        s.motor = s.motor || st.motor;
        s.endMs = (i + 1) * 10;
        if (!st.playing) break;
    }
    return s;
}

// The same but for the last bits, in which FluidSynth differs from start to start.
bool same(const std::vector<std::int16_t>& a, const std::vector<std::int16_t>& b) {
    if (a.size() != b.size()) return false;
    for (std::size_t i = 0; i < a.size(); i++)
        if (std::abs((int)a[i] - b[i]) > 4) return false;
    return true;
}

double db(double a, double b) { return 20.0 * std::log10(a / b); }

}  // namespace

TEST_CASE("synth: without a bank it says so, and a bad bank is refused") {
    SynthCore core;
    SynthOptions o;
    o.bank = "/no/such/bank.sf2";
    std::string error;
    CHECK_FALSE(core.open(o, &error));
    CHECK_FALSE(error.empty());
    CHECK(core.start(1) == kNotOpen);
    std::int16_t b[2 * kBlockFrames];
    core.render(b, nullptr);
    CHECK(b[0] == 0);
}

TEST_CASE("synth: the reverb is off unless it is asked for") {
    CHECK_FALSE(SynthOptions().reverb);
    if (!haveBank()) return;
    // a short note with a full reverb send: with the effect it rings on, without it is gone
    const std::vector<std::uint8_t> file = fileOf({core::smf::programChange(0, 0, 115), core::smf::controller(0, 0, 91, 127), core::smf::noteOn(0, 0, 70, 127), core::smf::noteOff(100, 0, 70)}, 1920);
    double tail[2] = {};
    for (int wet = 0; wet < 2; wet++) {
        SynthCore core;
        SynthOptions o;
        o.reverb = wet != 0;
        REQUIRE(core.open(o, nullptr));
        REQUIRE(core.load(core::ByteSpan(file)).ok);
        tail[wet] = render(core, 1).rms(900, 1500);
    }
    CHECK(tail[0] < 1e-4);
    CHECK(tail[1] > 5 * std::max(tail[0], 1e-5));
}

TEST_CASE("synth: volume, expression, velocity and master volume follow General MIDI's curve") {
    if (!haveBank()) return;
    SynthCore core;
    REQUIRE(core.open(SynthOptions(), nullptr));
    auto level = [&](std::vector<core::smf::Event> ev, int velocity = 100) {
        ev.push_back(core::smf::programChange(0, 0, 16));
        ev.push_back(core::smf::noteOn(10, 0, 60, velocity));
        ev.push_back(core::smf::noteOff(960, 0, 60));
        REQUIRE(core.load(core::ByteSpan(fileOf(ev, 960))).ok);
        return render(core, 1).rms(200, 900);
    };
    const double full = level({core::smf::controller(0, 0, 7, 127)});
    CHECK(db(level({core::smf::controller(0, 0, 7, 64)}), full) == doctest::Approx(-11.9).epsilon(0.05));
    CHECK(db(level({core::smf::controller(0, 0, 7, 127), core::smf::controller(0, 0, 11, 64)}), full) == doctest::Approx(-11.9).epsilon(0.05));
    const std::vector<core::smf::Event> loud = {core::smf::controller(0, 0, 7, 127)};
    std::vector<core::smf::Event> gm = loud, gs = loud, xg = loud;
    gm.push_back(sx(0, {0x7F, 0x7F, 0x04, 0x01, 0x00, 64, 0xF7}));
    gs.push_back(sx(0, {0x41, 0x10, 0x42, 0x12, 0x40, 0x00, 0x04, 64, 0x7C, 0xF7}));
    xg.push_back(sx(0, {0x43, 0x10, 0x4C, 0x00, 0x00, 0x04, 64, 0xF7}));
    CHECK(db(level(gm), full) == doctest::Approx(-11.9).epsilon(0.05));
    CHECK(db(level(gs), full) == doctest::Approx(-11.9).epsilon(0.05));
    CHECK(db(level(xg), full) == doctest::Approx(-11.9).epsilon(0.05));
}

TEST_CASE("synth: a wall of sound is limited, not clipped") {
    if (!haveBank()) return;
    std::vector<core::smf::Event> ev;
    for (int c = 0; c < 9; c++) {
        ev.push_back(core::smf::programChange(0, c, 60 + c));
        ev.push_back(core::smf::controller(0, c, 7, 127));
        for (int k : {36, 48, 52, 55, 60, 64, 67, 72}) {
            ev.push_back(core::smf::noteOn(0, c, k, 127));
            ev.push_back(core::smf::noteOff(960, c, k));
        }
    }
    SynthCore core;
    REQUIRE(core.open(SynthOptions(), nullptr));
    REQUIRE(core.load(core::ByteSpan(fileOf(ev, 960))).ok);
    const Sound s = render(core, 1);
    CHECK(s.peak() <= 31900);
    CHECK(s.peak() > 25000);
}

TEST_CASE("synth: the same file gives the same samples; a seek puts everything in force and holds what is held") {
    if (!haveBank()) return;
    std::vector<core::smf::Event> ev = {core::smf::programChange(0, 0, 48), core::smf::controller(0, 0, 7, 60), core::smf::noteOn(0, 0, 60, 100), core::smf::noteOff(3840, 0, 60),
                                        core::smf::controller(960, 0, 7, 127)};
    SynthCore core;
    SynthOptions plain;
    plain.chorus = false;  // the chorus swings on from one start to the next
    REQUIRE(core.open(plain, nullptr));
    REQUIRE(core.load(core::ByteSpan(fileOf(ev, 3840))).ok);
    CHECK(core.getLengthMs() == 4000);
    const Sound a = render(core, 1), b = render(core, 1);
    CHECK(same(a.pcm, b.pcm));
    const Sound late = render(core, 1, 2000);
    CHECK(late.endMs < a.endMs - 1900);
    CHECK(std::fabs(db(late.rms(800, 1800), a.rms(2800, 3800))) < 1.5);
}

TEST_CASE("synth: loops begin as the tune began, from the cue point START where there is one") {
    if (!haveBank()) return;
    // it fades out: the second pass is as loud as the first all the same
    std::vector<core::smf::Event> ev = {core::smf::programChange(0, 0, 16), core::smf::noteOn(0, 0, 60, 100), core::smf::noteOff(400, 0, 60), core::smf::controller(700, 0, 11, 10),
                                        core::smf::noteOn(720, 0, 60, 100), core::smf::noteOff(900, 0, 60)};
    SynthCore core;
    REQUIRE(core.open(SynthOptions(), nullptr));
    REQUIRE(core.load(core::ByteSpan(fileOf(ev, 960))).ok);
    const Sound two = render(core, 2);
    CHECK(two.endMs >= 2000);
    CHECK(std::fabs(db(two.rms(1050, 1400), two.rms(50, 400))) < 1.0);
    ev.push_back(core::smf::cuePoint(480, "START"));
    REQUIRE(core.load(core::ByteSpan(fileOf(ev, 960))).ok);
    const Sound part = render(core, 2);
    CHECK(part.endMs >= 1500);
    CHECK(part.endMs < 2000);
}

TEST_CASE("synth: a GS part and an XG bank play drums, a second port has its own channels") {
    if (!haveBank()) return;
    SynthCore core;
    SynthOptions plain;
    plain.chorus = false;
    REQUIRE(core.open(plain, nullptr));
    auto play = [&](std::vector<core::smf::Event> ev, int channel) {
        ev.push_back(core::smf::noteOn(480, channel, 38, 120));
        ev.push_back(core::smf::noteOff(600, channel, 38));
        REQUIRE(core.load(core::ByteSpan(fileOf(ev, 960))).ok);
        return render(core, 1).pcm;
    };
    const std::vector<std::int16_t> snare = play({}, 9);
    CHECK(same(play({sx(0, {0x41, 0x10, 0x42, 0x12, 0x40, 0x1A, 0x15, 0x01, 0x10, 0xF7})}, 10), snare));
    CHECK(same(play({sx(0, {0x43, 0x10, 0x4C, 0x00, 0x00, 0x7E, 0x00, 0xF7}), core::smf::controller(10, 3, 0, 127), core::smf::programChange(10, 3, 0)}, 3), snare));
    CHECK_FALSE(same(play({}, 3), snare));
    core::smf::File f;
    f.format = 1;
    f.division = core::smf::Division::perQuarter(480);
    f.tracks.resize(1);
    f.tracks[0].events = {core::smf::metaEvent(0, core::smf::meta::kPort, {1}), core::smf::noteOn(480, 9, 38, 120), core::smf::noteOff(600, 9, 38), core::smf::endOfTrack(960)};
    REQUIRE(core.load(core::ByteSpan(core::smf::write(f))).ok);
    CHECK(same(render(core, 1).pcm, snare));
}

TEST_CASE("synth: a phone's vibrator channel runs the motor and makes no sound") {
    if (!haveBank()) return;
    SynthCore core;
    REQUIRE(core.open(SynthOptions(), nullptr));
    REQUIRE(core.load(core::ByteSpan(fileOf({core::smf::controller(0, 2, 0, 121), core::smf::controller(0, 2, 32, 6), core::smf::programChange(0, 2, 124), core::smf::noteOn(10, 2, 60, 127), core::smf::noteOff(400, 2, 60)}, 480))).ok);
    const Sound s = render(core, 1);
    CHECK(s.motor);
    CHECK(s.peak() == 0);
}

TEST_CASE("synth: live notes, keys and tempo") {
    if (!haveBank()) return;
    SynthCore core;
    REQUIRE(core.open(SynthOptions(), nullptr));
    CHECK(core.presets().size() > 200);
    REQUIRE(core.startLive() == 0);
    const std::uint8_t on[3] = {0x90, 60, 100}, off[3] = {0x80, 60, 0};
    CHECK(core.midiMessage(on, 3) == 0);
    std::int16_t b[2 * kBlockFrames];
    BlockStatus st;
    for (int i = 0; i < 5; i++) core.render(b, &st);
    CHECK(st.peakLeft > 100);
    CHECK(core.midiMessage(off, 3) == 0);
    CHECK(core.midiMessage(on, 1) == kBadArgument);
    const std::vector<std::uint8_t> file = fileOf({core::smf::noteOn(0, 0, 60, 100), core::smf::noteOff(1900, 0, 60)}, 1920);
    REQUIRE(core.load(core::ByteSpan(file)).ok);
    CHECK(core.setTempo(200) == 0);
    const Sound fast = render(core, 1);
    CHECK(fast.endMs >= 1000);
    CHECK(fast.endMs < 1900);
    CHECK(core.setTempo(1000) == kBadArgument);
}

TEST_CASE("synth: the client drives it as it drives an engine host, two at once") {
    if (!haveBank()) return;
    const std::vector<std::uint8_t> file = fileOf({core::smf::noteOn(0, 0, 60, 100), core::smf::noteOff(960, 0, 60)}, 960);
    Client a, b;
    std::string error;
    REQUIRE(a.start(Chip::Synth, ClientOptions(), &error));
    REQUIRE(b.start(Chip::Synth, ClientOptions(), &error));
    CHECK(a.alive());
    CHECK_FALSE(a.info().bank.empty());
    std::vector<std::int16_t> sound[2];
    Client* clients[2] = {&a, &b};
    for (int i = 0; i < 2; i++) {
        const LoadResult r = clients[i]->load(core::ByteSpan(file));
        REQUIRE(r.ok);
        CHECK(r.lengthMs == 1000);
        REQUIRE(clients[i]->render(1) == 0);
    }
    for (int n = 0; n < 60; n++)
        for (int i = 0; i < 2; i++) {
            BlockRecord block;
            REQUIRE(clients[i]->readBlock(&block, 2000));
            CHECK(block.flushCount == clients[i]->lastFlushCount());
            sound[i].insert(sound[i].end(), block.pcm, block.pcm + kBlockSamples);
        }
    CHECK((sound[0] == sound[1]));
    CHECK(a.seek(500) == 0);
    CHECK(a.stop() == 0);
    a.killHost();
    CHECK_FALSE(a.alive());
    CHECK(a.play(1) == kHostGone);
    REQUIRE(a.start(Chip::Synth, ClientOptions(), &error));
    CHECK(a.load(core::ByteSpan(file)).ok);
}
