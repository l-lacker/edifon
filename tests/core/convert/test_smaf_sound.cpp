// Recorded sound from the song model to SMAF: a tune made as "Ringtone from a sound" makes it (one sample, one note
// on the sound channel) is written for MA-2, MA-3, MA-5 and MA-7, loaded into Yamaha's engines and listened to: the
// sound must be there for its whole length, at its pitch (the rate is right), and in stereo where the chip has it.
// The engines are found at run time; without them the test says so and passes. docs/spec/conversion.md 6 has the
// results.
#include "doctest.h"

#include <cmath>
#include <string>
#include <vector>

#include "core/audio/pcm.h"
#include "core/convert/smaf_export.h"
#include "core/convert/smaf_import.h"
#include "core/model/edit.h"
#include "core/model/sample.h"
#include "core/model/script.h"
#include "core/gfx/gtr.h"
#include "core/gfx/gtr_edit.h"
#include "engine/engine_test_support.h"

using namespace edifon::core;

namespace {

typedef std::vector<std::uint8_t> Bytes;

// A test recording: a tone of 1000 Hz on the left and 1500 Hz on the right (the same 1000 Hz on both for mono), at
// 44100 Hz, at half of full scale.
audio::Sound testSound(double seconds, bool stereo) {
    audio::Sound s;
    s.rate = 44100;
    s.channels = stereo ? 2 : 1;
    const std::size_t frames = (std::size_t)(seconds * s.rate);
    s.samples.resize(frames * (std::size_t)s.channels);
    for (std::size_t i = 0; i < frames; i++) {
        const double t = (double)i / s.rate;
        s.samples[i * (std::size_t)s.channels] = (std::int16_t)(16000.0 * std::sin(2.0 * 3.14159265358979 * 1000.0 * t));
        if (stereo) s.samples[i * 2 + 1] = (std::int16_t)(16000.0 * std::sin(2.0 * 3.14159265358979 * 1500.0 * t));
    }
    return s;
}

// The tune of "Ringtone from a sound" (src/app/windows/sound_tune/tune_model.cpp makeTune): the sample as wave 1,
// channel 10 with the role Audio, a note on the key of wave 1 as long as the sound.
Song soundTune(Chip chip, const audio::Sound& sound, std::uint32_t rate) {
    Target t;
    t.chip = chip;
    Song song = makeEmptySong(t);
    song.time.setTempoBpm(0, 120.0);
    song.info.title = "Sound";
    Sample s;
    s.name = "Sound";
    s.sound = sound;
    s.use = chip == Chip::MA2 ? Sample::Use::AudioTrackWave : Sample::Use::StreamWave;
    s.waveNumber = 1;
    s.coding = audio::WaveCoding::Adpcm4;
    s.rate = rate;
    s.stereo = sound.channels == 2;
    addSample(song, s);
    Channel& c = song.channels[9];
    c.role = ChannelRole::Audio;
    c.followsKey = false;
    Note n;
    n.start = 0;
    n.key = (std::uint8_t)keyForWave(s.use, 1);
    n.velocity = 100;
    n.length = std::max<Tick>(1, song.time.msToTicks(sound.seconds() * 1000.0));
    addNote(editPart(song, 0, 9), n);
    return song;
}

struct Heard {
    bool loaded = false;
    std::string why;
    double soundingMs = 0.0;   // from the first to the last block that is not silent
    double leftHz = 0.0, rightHz = 0.0;  // by zero crossings in the middle of the sound
    double leftRms = 0.0, rightRms = 0.0;
};

double crossingsHz(const std::vector<std::int16_t>& pcm, int channel, std::size_t from, std::size_t to) {
    std::size_t n = 0;
    for (std::size_t i = from + 1; i < to; i++) {
        const int a = pcm[(i - 1) * 2 + (std::size_t)channel], b = pcm[i * 2 + (std::size_t)channel];
        if ((a < 0 && b >= 0) || (a >= 0 && b < 0)) n++;
    }
    return to > from ? (double)n / 2.0 * 48000.0 / (double)(to - from) : 0.0;
}

Heard listen(enginetest::Client& c, const Bytes& file, double seconds) {
    using namespace enginetest;
    Heard h;
    const edifon::engine::LoadResult r = c.load(ByteSpan(file));
    if (!r.ok) {
        h.why = "load=" + std::to_string(edifon::engine::loadErrorNumber(r));
        return h;
    }
    h.loaded = true;
    if (c.render(1) != 0) {
        h.why = "start failed";
        return h;
    }
    std::vector<std::int16_t> pcm;
    BlockRecord b;
    const int blocks = (int)(seconds * 100.0) + 100;
    int first = -1, last = -1;
    for (int i = 0; i < blocks && c.readBlock(&b, 10000); i++) {
        pcm.insert(pcm.end(), b.pcm, b.pcm + kBlockSamples);
        if (!silentBlock(b)) {
            if (first < 0) first = i;
            last = i;
        }
    }
    c.stop();
    if (first < 0) return h;
    h.soundingMs = (last - first + 1) * 10.0;
    const std::size_t from = (std::size_t)first * 480 + (std::size_t)(h.soundingMs * 48.0 * 0.25);
    const std::size_t to = (std::size_t)first * 480 + (std::size_t)(h.soundingMs * 48.0 * 0.75);
    h.leftHz = crossingsHz(pcm, 0, from, to);
    h.rightHz = crossingsHz(pcm, 1, from, to);
    double l = 0, rr = 0;
    for (std::size_t i = from; i < to; i++) {
        l += (double)pcm[i * 2] * pcm[i * 2];
        rr += (double)pcm[i * 2 + 1] * pcm[i * 2 + 1];
    }
    h.leftRms = std::sqrt(l / (double)(to - from));
    h.rightRms = std::sqrt(rr / (double)(to - from));
    return h;
}

}  // namespace

TEST_CASE("engine: a tune made from a sound plays its sound on every chip, at its rate, in stereo where the chip has it") {
    using namespace enginetest;
    if (!haveEngine(edifon::engine::Chip::Ma5) || !haveEngine(edifon::engine::Chip::Ma7)) return;
    Client ma5, ma7;
    std::string error;
    REQUIRE_MESSAGE(ma5.start(edifon::engine::Chip::Ma5, ClientOptions(), &error), error);
    REQUIRE_MESSAGE(ma7.start(edifon::engine::Chip::Ma7, ClientOptions(), &error), error);
    struct Case {
        edifon::core::Chip chip;
        std::uint32_t rate;
        bool stereo;
        bool expectStereo;  // the file keeps two channels
    };
    const Case cases[] = {
        {edifon::core::Chip::MA2, 4000, false, false}, {edifon::core::Chip::MA2, 8000, false, false},
        {edifon::core::Chip::MA3, 4000, false, false}, {edifon::core::Chip::MA3, 8000, false, false}, {edifon::core::Chip::MA3, 8000, true, false}, {edifon::core::Chip::MA3, 16000, false, false}, {edifon::core::Chip::MA3, 24000, false, false},
        {edifon::core::Chip::MA5, 8000, false, false}, {edifon::core::Chip::MA5, 24000, false, false}, {edifon::core::Chip::MA5, 12000, true, true}, {edifon::core::Chip::MA5, 24000, true, true},
        {edifon::core::Chip::MA7, 8000, false, false}, {edifon::core::Chip::MA7, 48000, false, false}, {edifon::core::Chip::MA7, 24000, true, true}, {edifon::core::Chip::MA7, 48000, true, true},
    };
    const double seconds = 3.0;
    for (const Case& k : cases) {
        // one case a chip by default, every case in a long run
        const bool main = (k.chip == edifon::core::Chip::MA2 && k.rate == 8000) || (k.chip == edifon::core::Chip::MA3 && k.rate == 16000) ||
                          (k.chip == edifon::core::Chip::MA5 && k.stereo && k.rate == 24000) || (k.chip == edifon::core::Chip::MA7 && k.stereo && k.rate == 48000);
        if (!main && !longTests()) continue;
        const std::string name = std::string(chipName(k.chip)) + (k.stereo ? " stereo " : " mono ") + std::to_string(k.rate) + " Hz";
        INFO(name);
        const Song song = soundTune(k.chip, testSound(seconds, k.stereo), k.rate);
        Findings f;
        SmafExportReport report;
        const Bytes file = exportSmaf(song, SmafExportOptions(), &f, &report);
        CHECK_MESSAGE(!f.hasErrors(), (f.all().empty() ? std::string() : f.all()[0].detail));
        REQUIRE(!file.empty());
        // read back: the sample and its note
        const Song back = importSmaf(ByteSpan(file), SmafImportOptions(), nullptr);
        REQUIRE(back.samples.size() == 1);
        CHECK(back.samples[0]->sound.channels == (k.expectStereo ? 2 : 1));
        Client& c = k.chip == edifon::core::Chip::MA7 ? ma7 : ma5;
        const Heard h = listen(c, file, seconds);
        MESSAGE(name << ": " << file.size() << " bytes (waves " << report.waveBytes << "), " << std::string(h.loaded ? "plays " : h.why + " ") << h.soundingMs
                     << " ms of sound, left " << (int)h.leftHz << " Hz rms " << (int)h.leftRms << ", right " << (int)h.rightHz << " Hz rms " << (int)h.rightRms);
        CHECK(h.loaded);
        CHECK(std::fabs(h.soundingMs - seconds * 1000.0) <= 60.0);
        if (k.stereo && !k.expectStereo) {
            CHECK(std::fabs(h.leftRms - h.rightRms) <= 1.0);  // mixed to mono: the same on both sides
        } else {
            CHECK(std::fabs(h.leftHz - 1000.0) <= 30.0);
            CHECK(std::fabs(h.rightHz - (k.expectStereo ? 1500.0 : 1000.0)) <= 30.0);
        }
    }
}

TEST_CASE("engine: the size limit of a ringtone with a long sound") {
    using namespace enginetest;
    if (!haveEngine(edifon::engine::Chip::Ma5) || !haveEngine(edifon::engine::Chip::Ma7)) return;
    if (!longTests()) {
        MESSAGE("the size limit is measured with EDIFON_LONG_TESTS=1");
        return;
    }
    Client ma5, ma7;
    std::string error;
    REQUIRE_MESSAGE(ma5.start(edifon::engine::Chip::Ma5, ClientOptions(), &error), error);
    REQUIRE_MESSAGE(ma7.start(edifon::engine::Chip::Ma7, ClientOptions(), &error), error);
    // ADPCM: rate / 2 bytes a second; files of about 200, 250, 260, 300 and 500 KB
    struct Case {
        edifon::core::Chip chip;
        std::uint32_t rate;
        double seconds;
    };
    const Case cases[] = {
        {edifon::core::Chip::MA3, 16000, 25.0}, {edifon::core::Chip::MA3, 16000, 31.0}, {edifon::core::Chip::MA3, 16000, 32.5},
        {edifon::core::Chip::MA3, 16000, 37.5}, {edifon::core::Chip::MA3, 16000, 62.5},
        {edifon::core::Chip::MA5, 24000, 21.0}, {edifon::core::Chip::MA5, 24000, 25.0}, {edifon::core::Chip::MA5, 24000, 41.0},
        {edifon::core::Chip::MA7, 48000, 11.0}, {edifon::core::Chip::MA7, 48000, 21.0},
        {edifon::core::Chip::MA2, 8000, 60.0},
    };
    for (const Case& k : cases) {
        const Song song = soundTune(k.chip, testSound(k.seconds, false), k.rate);
        Findings f;
        const Bytes file = exportSmaf(song, SmafExportOptions(), &f);
        REQUIRE(!file.empty());
        Client& c = k.chip == edifon::core::Chip::MA7 ? ma7 : ma5;
        const Heard h = listen(c, file, k.seconds);
        MESSAGE(std::string(edifon::core::chipName(k.chip)) << " " << k.rate << " Hz, " << k.seconds << " s: " << file.size() << " bytes, " << std::string(h.loaded ? "plays " : h.why + " ")
                                 << h.soundingMs << " ms of sound, " << (int)h.leftHz << " Hz");
    }
}

TEST_CASE("sound: a sample written to a file comes back with its bytes, and only an edited one is encoded again") {
    for (edifon::core::Chip chip : {edifon::core::Chip::MA2, edifon::core::Chip::MA3, edifon::core::Chip::MA5, edifon::core::Chip::MA7}) {
        INFO(std::string(edifon::core::chipName(chip)));
        const Song made = soundTune(chip, testSound(0.5, false), 8000);
        const Bytes first = exportSmaf(made, SmafExportOptions(), nullptr);
        REQUIRE(!first.empty());
        Findings f;
        const Song opened = importSmaf(ByteSpan(first), SmafImportOptions(), &f);
        CHECK(!f.hasErrors());
        REQUIRE(opened.samples.size() == 1);
        const Sample& s = *opened.samples[0];
        CHECK(s.use == (chip == edifon::core::Chip::MA2 ? Sample::Use::AudioTrackWave : Sample::Use::StreamWave));
        CHECK(s.waveNumber == 1);
        CHECK(!s.fileWave.empty());
        CHECK(s.sound.rate == 8000);
        CHECK(opened.channels[9].role == ChannelRole::Audio);
        CHECK(flatten(opened)[9].notes.size() == 1);
        // unchanged: the same file; a new title: the sound's bytes stay
        CHECK(exportSmaf(opened, SmafExportOptions(), nullptr) == first);
        Song renamed = opened;
        renamed.info.title = "Other";
        const Song back = importSmaf(ByteSpan(exportSmaf(renamed, SmafExportOptions(), nullptr)), SmafImportOptions(), nullptr);
        REQUIRE(back.samples.size() == 1);
        CHECK(back.samples[0]->fileWave == s.fileWave);
        // an edited sound is encoded again: half as loud
        Song edited = opened;
        Sample& e = editSample(edited, 0);
        for (std::int16_t& v : e.sound.samples) v = (std::int16_t)(v / 2);
        e.fileWave.clear();
        const Song again = importSmaf(ByteSpan(exportSmaf(edited, SmafExportOptions(), nullptr)), SmafImportOptions(), nullptr);
        REQUIRE(again.samples.size() == 1);
        CHECK(again.samples[0]->fileWave != s.fileWave);
        CHECK(again.samples[0]->fileWave.size() == s.fileWave.size());
    }
}

TEST_CASE("engine: a tune made here with a speech script and a picture carries both, and the engine speaks") {
    using namespace enginetest;
    Target t;
    t.chip = edifon::core::Chip::MA5;
    Song s = makeEmptySong(t);
    s.time.setTempoBpm(0, 120.0);
    Pattern& p = editPattern(s, 0);
    p.length = s.time.msToTicks(4000.0);
    s.channels[15].role = ChannelRole::Speech;
    Script sc;
    sc.number = 3;
    sc.text = "HV#J\xE3\x81\x93\xE3\x82\x93\xE3\x81\xAB\xE3\x81\xA1\xE3\x81\xAF";  // konnichiha
    sc.dialect = ScriptDialect::Japanese;
    addScript(s, sc);
    setControl(editPart(s, 0, 15), kControlChannelPressure, 0, 3);  // starts script 3
    gfx::GtrTrack pic = gfx::newTrack(120, 130);
    gfx::TextSettings ts;
    ts.utf8 = "Hello";
    bool lossy = false;
    gfx::addEvent(pic, gfx::sequenceFor(pic, 0x20), 5, 0x40, gfx::textEventBody(pic, ts, &lossy));
    setGraphics(s, std::make_shared<const gfx::GtrTrack>(pic));
    Findings f;
    const Bytes file = exportSmaf(s, SmafExportOptions(), &f);
    CHECK_MESSAGE(!f.hasErrors(), (f.all().empty() ? std::string() : f.all()[0].detail));
    REQUIRE(!file.empty());
    // read back: the script, the start event and the picture
    const Song back = importSmaf(ByteSpan(file), SmafImportOptions(), nullptr);
    REQUIRE(back.scripts.size() == 1);
    CHECK(back.scripts[0]->number == 3);
    CHECK(back.channels[15].role == ChannelRole::Speech);
    REQUIRE(back.graphics.get() != nullptr);
    CHECK(gfx::encodeGtr(*back.graphics) == gfx::encodeGtr(pic));
    // saved again unchanged: the same file
    CHECK(exportSmaf(back, SmafExportOptions(), nullptr) == file);
    // heard: the engine speaks where the same tune without its script is silent
    if (!haveEngine(edifon::engine::Chip::Ma5)) return;
    Client c;
    std::string error;
    REQUIRE_MESSAGE(c.start(edifon::engine::Chip::Ma5, ClientOptions(), &error), error);
    const Heard spoken = listen(c, file, 4.0);
    Song mute = s;
    mute.scripts.clear();
    const Heard silent = listen(c, exportSmaf(mute, SmafExportOptions(), nullptr), 4.0);
    MESSAGE("speech: " << file.size() << " bytes, " << spoken.soundingMs << " ms heard (rms " << (int)spoken.leftRms << "); without the script " << silent.soundingMs << " ms");
    CHECK(spoken.loaded);
    CHECK(spoken.soundingMs >= 300.0);
    CHECK(silent.soundingMs == 0.0);
}
