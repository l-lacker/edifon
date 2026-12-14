// Tests of the Samples window's decisions: the reduced waveform, the view and the selection, the ruler, the tools, what
// the chip will make of a sound, the numbers and keys that start a sound, and putting a sound into the tune.
#include "doctest.h"

#include <cstring>
#include <cmath>
#include <cstdlib>

#include "app/windows/samples/sample_model.h"
#include "core/audio/wav.h"
#include "core/model/edit.h"
#include "core/model/voice.h"
#include "platform/test_support.h"

using namespace edifon;
using namespace edifon::app::samples;
using edifon::testing::TempFolder;
namespace audio = edifon::core::audio;

namespace {

Sound ramp(int frames, int channels = 1, std::uint32_t rate = 8000) {
    Sound s;
    s.rate = rate;
    s.channels = channels;
    unsigned seed = 7;
    for (int i = 0; i < frames; i++)
        for (int c = 0; c < channels; c++) {
            seed = seed * 1103515245u + 12345u;
            s.samples.push_back((std::int16_t)(((int)((seed >> 16) & 0xFFFF) - 32768) / (c + 1)));
        }
    return s;
}

Column brute(const Sound& s, int ch, std::size_t a, std::size_t b) {
    Column c;
    b = std::min(b, s.frames());
    if (a >= b) return c;
    int lo = 32767, hi = -32768;
    for (std::size_t i = a; i < b; i++) {
        lo = std::min<int>(lo, s.at(i, ch));
        hi = std::max<int>(hi, s.at(i, ch));
    }
    c.lo = (std::int16_t)lo;
    c.hi = (std::int16_t)hi;
    return c;
}

core::Sample sampleOf(const Sound& s, const char* name = "Test") {
    core::Sample m;
    m.name = name;
    m.sound = s;
    return m;
}

}  // namespace

TEST_CASE("samples: the reduced waveform equals the brute force minimum and maximum") {
    for (int frames : {0, 1, 15, 16, 17, 255, 256, 257, 4095, 4096, 4097, 70000}) {
        const Sound s = ramp(frames, 2);
        WavePyramid p;
        p.build(s);
        unsigned seed = (unsigned)frames + 3;
        for (int t = 0; t < 60; t++) {
            seed = seed * 1664525u + 1013904223u;
            const std::size_t a = frames == 0 ? 0 : (seed >> 8) % (std::size_t)(frames + 2);
            seed = seed * 1664525u + 1013904223u;
            const std::size_t b = a + (seed >> 8) % (std::size_t)(frames + 40);
            for (int ch = 0; ch < 2; ch++) {
                const Column x = p.range(s, ch, a, b), y = brute(s, ch, a, b);
                CHECK(x.lo == y.lo);
                CHECK(x.hi == y.hi);
            }
        }
    }
}

TEST_CASE("samples: columns cover the frames of each pixel and are empty past the end") {
    const Sound s = ramp(1000);
    WavePyramid p;
    p.build(s);
    std::vector<Column> cols;
    p.columns(s, 0, 0.0, 10.0, 120, &cols);  // 120 pixels of 10 frames: the last 20 are past the end
    REQUIRE(cols.size() == 120);
    for (int i = 0; i < 100; i++) {
        const Column y = brute(s, 0, (std::size_t)i * 10, (std::size_t)i * 10 + 10);
        CHECK(cols[(std::size_t)i].lo == y.lo);
        CHECK(cols[(std::size_t)i].hi == y.hi);
    }
    CHECK(cols[110].lo == 0);
    CHECK(cols[110].hi == 0);
    // zoomed in past one frame a pixel: a column is the frame it falls on
    p.columns(s, 0, 100.0, 0.25, 8, &cols);
    CHECK(cols[0].lo == s.at(100, 0));
    CHECK(cols[3].hi == s.at(100, 0));
    CHECK(cols[4].lo == s.at(101, 0));
    // a view that starts before the sound
    p.columns(s, 0, -20.0, 10.0, 4, &cols);
    CHECK(cols[0].lo == 0);
    CHECK(cols[2].lo == brute(s, 0, 0, 10).lo);
}

TEST_CASE("samples: a ten minute sound is reduced without reading it all") {
    Sound s = ramp(48000 * 600, 1, 48000);
    WavePyramid p;
    p.build(s);
    const Column all = p.range(s, 0, 0, s.frames());
    CHECK(all.lo == brute(s, 0, 0, s.frames()).lo);
    CHECK(all.hi == brute(s, 0, 0, s.frames()).hi);
}

TEST_CASE("samples: zooming keeps the frame under the mouse where it is") {
    const std::size_t frames = 100000;
    View v = fitView(frames, 500.0);
    CHECK(v.first == doctest::Approx(0.0));
    CHECK(v.framesPerPixel == doctest::Approx(200.0));
    const double under = frameAt(v, 250.0);
    View z = zoomAround(v, 250.0, 0.5, frames, 500.0);
    CHECK(z.framesPerPixel == doctest::Approx(100.0));
    CHECK(frameAt(z, 250.0) == doctest::Approx(under));
    // zooming out past the whole sound stops at the whole sound
    View out = zoomAround(z, 100.0, 100.0, frames, 500.0);
    CHECK(out.framesPerPixel == doctest::Approx(200.0));
    CHECK(out.first == doctest::Approx(0.0));
    // zooming in stops at 64 pixels a frame
    View in = z;
    for (int i = 0; i < 40; i++) in = zoomAround(in, 10.0, 0.5, frames, 500.0);
    CHECK(in.framesPerPixel == doctest::Approx(kMostZoomedIn));
    // scrolling stays inside the sound
    View s = scrollByPixels(z, 1e9, frames, 500.0);
    CHECK(s.first + s.framesPerPixel * 500.0 == doctest::Approx((double)frames));
    s = scrollByPixels(z, -1e9, frames, 500.0);
    CHECK(s.first == doctest::Approx(0.0));
    // nothing breaks for an empty sound or a window of no width
    CHECK(fitView(0, 100.0).framesPerPixel == doctest::Approx(1.0));
    CHECK(clampView(View(), 0, 0.0).first == doctest::Approx(0.0));
}

TEST_CASE("samples: a range is shown with a little air around it") {
    const View v = viewOfRange(1000, 500, 10000, 600.0);
    CHECK(v.first < 1000.0);
    CHECK(v.first + v.framesPerPixel * 600.0 > 1500.0);
    CHECK(v.framesPerPixel * 600.0 < 700.0);
}

TEST_CASE("samples: a selection is ordered, kept inside the sound and needs a frame") {
    Selection s = selectRange(300.0, 100.0, 1000);
    CHECK(s.has);
    CHECK(s.first == 100);
    CHECK(s.count == 200);
    CHECK(s.end() == 300);
    s = selectRange(-50.0, 5000.0, 1000);
    CHECK(s.first == 0);
    CHECK(s.count == 1000);
    CHECK_FALSE(selectRange(10.0, 10.2, 1000).has);
    CHECK_FALSE(selectRange(5.0, 50.0, 0).has);
    CHECK_FALSE(selectRange(2000.0, 3000.0, 1000).has);
    Selection c;
    c.has = true;
    c.first = 900;
    c.count = 500;
    c = clampSelection(c, 1000);
    CHECK(c.first == 900);
    CHECK(c.count == 100);
    CHECK_FALSE(clampSelection(Selection(), 1000).has);
}

TEST_CASE("samples: the ruler steps by 1, 2 and 5") {
    CHECK(niceStepSeconds(0.013) == doctest::Approx(0.02));
    CHECK(niceStepSeconds(0.2) == doctest::Approx(0.2));
    CHECK(niceStepSeconds(0.21) == doctest::Approx(0.5));
    CHECK(niceStepSeconds(0.51) == doctest::Approx(1.0));
    CHECK(niceStepSeconds(7.0) == doctest::Approx(10.0));
    CHECK(niceStepSeconds(0.0) > 0.0);
    View v = fitView(8000 * 10, 800.0);  // ten seconds in 800 pixels
    const std::vector<RulerTick> t = rulerTicks(v, 8000.0, 800.0, 70.0);
    REQUIRE(!t.empty());
    double lastMajor = -1.0;
    int majors = 0;
    for (const RulerTick& k : t) {
        CHECK(k.seconds >= -1e-9);
        CHECK(k.seconds <= 10.0 + 1e-9);
        if (k.major) {
            majors++;
            if (lastMajor >= 0.0) CHECK(k.seconds - lastMajor == doctest::Approx(1.0));  // 70 px is 0.875 s: 1 s apart
            lastMajor = k.seconds;
        }
    }
    CHECK(majors == 11);
    CHECK(rulerLabel(0.0, 1.0) == "0 s");
    CHECK(rulerLabel(2.0, 1.0) == "2 s");
    CHECK(rulerLabel(0.25, 0.05) == "0.25 s");
    CHECK(rulerLabel(1.5, 0.5) == "1.5 s");
    CHECK(rulerLabel(62.5, 0.5) == "1:02.5");
    CHECK(rulerLabel(120.0, 10.0) == "2:00");
}

TEST_CASE("samples: numbers are said plainly") {
    CHECK(formatRate(8000) == "8 kHz");
    CHECK(formatRate(11025) == "11.025 kHz");
    CHECK(formatRate(44100) == "44.1 kHz");
    CHECK(formatRate(22050) == "22.05 kHz");
    // the unit goes through the translation, as the Russian "кГц"
    CHECK(formatRate(44100, [](const char* s) -> const char* { return std::strcmp(s, "%g kHz") == 0 ? "%g kHz!" : s; }) == "44.1 kHz!");
    CHECK(formatSeconds(0.25) == "0.25 s");
    CHECK(formatSeconds(12.34) == "12.3 s");
    CHECK(formatSeconds(125.0) == "2:05");
    CHECK(channelsText(1) == "mono");
    CHECK(channelsText(2) == "stereo");
    CHECK(channelsText(6) == "6 channels");
}

TEST_CASE("samples: trim, cut and silence work on the selection and keep the loops right") {
    Sound s = ramp(1000);
    s.loops.push_back(audio::Loop{100, 200});
    s.loops.push_back(audio::Loop{700, 800});
    Selection sel = selectRange(300, 600, 1000);
    Selection after;
    ToolParams p;
    Sound cut = s;
    REQUIRE(applyTool(cut, Tool::CutSelection, sel, p, &after));
    CHECK(cut.frames() == 700);
    CHECK_FALSE(after.has);
    CHECK(cut.samples[299] == s.samples[299]);
    CHECK(cut.samples[300] == s.samples[600]);
    REQUIRE(cut.loops.size() == 2);
    CHECK(cut.loops[0] == (audio::Loop{100, 200}));
    CHECK(cut.loops[1] == (audio::Loop{400, 500}));
    Sound trimmed = s;
    REQUIRE(applyTool(trimmed, Tool::TrimToSelection, sel, p, &after));
    CHECK(trimmed.frames() == 300);
    CHECK(trimmed.samples[0] == s.samples[300]);
    Sound before = s;
    REQUIRE(applyTool(before, Tool::SilenceBefore, sel, p, &after));
    CHECK(before.frames() == 1000);
    CHECK(before.samples[299] == 0);
    CHECK(before.samples[300] == s.samples[300]);
    CHECK(after == sel);
    Sound later = s;
    REQUIRE(applyTool(later, Tool::SilenceAfter, sel, p, &after));
    CHECK(later.samples[599] == s.samples[599]);
    CHECK(later.samples[600] == 0);
    CHECK(later.samples[999] == 0);
}

TEST_CASE("samples: a tool that cannot work says why and changes nothing") {
    Sound s = ramp(100);
    const Sound original = s;
    ToolParams p;
    Selection after;
    CHECK(toolBlocked(Tool::TrimToSelection, s, Selection(), p) != nullptr);
    CHECK_FALSE(applyTool(s, Tool::CutSelection, Selection(), p, &after));
    Selection all = selectRange(0, 100, 100);
    CHECK(toolBlocked(Tool::CutSelection, s, all, p) != nullptr);  // would leave nothing
    CHECK(toolBlocked(Tool::TrimToSelection, s, all, p) != nullptr);
    CHECK(toolBlocked(Tool::SilenceBefore, s, selectRange(0, 50, 100), p) != nullptr);
    CHECK(toolBlocked(Tool::SilenceAfter, s, selectRange(50, 100, 100), p) != nullptr);
    CHECK(toolBlocked(Tool::Mono, s, Selection(), p) != nullptr);
    CHECK(toolBlocked(Tool::Gain, s, Selection(), p) != nullptr);  // 0 dB
    p.rate = s.rate;
    CHECK(toolBlocked(Tool::Resample, s, Selection(), p) != nullptr);
    p.rate = 500;
    CHECK(toolBlocked(Tool::Resample, s, Selection(), p) != nullptr);
    Sound silent;
    silent.samples.assign(100, 0);
    CHECK(toolBlocked(Tool::Normalise, silent, Selection(), p) != nullptr);
    Sound empty;
    CHECK(toolBlocked(Tool::Reverse, empty, Selection(), p) != nullptr);
    CHECK(s.samples == original.samples);
}

TEST_CASE("samples: level tools work on the selection only, or on everything") {
    Sound s;
    s.rate = 8000;
    s.channels = 1;
    for (int i = 0; i < 1000; i++) s.samples.push_back((std::int16_t)(i % 2 == 0 ? 1000 : -1000));
    ToolParams p;
    Selection after;
    Sound n = s;
    REQUIRE(applyTool(n, Tool::Normalise, Selection(), p, &after));
    CHECK(audio::peakOf(n) == 32767);
    Sound part = s;
    const Selection sel = selectRange(200, 400, 1000);
    REQUIRE(applyTool(part, Tool::Normalise, sel, p, &after));
    CHECK(part.samples[199] == s.samples[199]);
    CHECK(std::abs(part.samples[200]) == 32767);
    CHECK(part.samples[400] == s.samples[400]);
    CHECK(after == sel);
    Sound g = s;
    p.gainDb = -6.0;
    REQUIRE(applyTool(g, Tool::Gain, Selection(), p, &after));
    CHECK(std::abs(g.samples[0]) == doctest::Approx(501).epsilon(0.02));
    Sound f = s;
    REQUIRE(applyTool(f, Tool::FadeIn, sel, p, &after));
    CHECK(f.samples[199] == s.samples[199]);
    CHECK(std::abs(f.samples[200]) < 50);
    CHECK(std::abs(f.samples[399]) > 900);
    Sound o = s;
    REQUIRE(applyTool(o, Tool::FadeOut, Selection(), p, &after));
    CHECK(std::abs(o.samples[999]) < 50);
    CHECK(std::abs(o.samples[0]) > 990);
}

TEST_CASE("samples: remove offset, reverse, mono and resample") {
    Sound s;
    s.rate = 8000;
    s.channels = 2;
    for (int i = 0; i < 4000; i++) {
        s.samples.push_back((std::int16_t)(5000 + (i % 2 == 0 ? 2000 : -2000)));
        s.samples.push_back((std::int16_t)(i));
    }
    ToolParams p;
    Selection after;
    Sound rev = s;
    REQUIRE(applyTool(rev, Tool::Reverse, Selection(), p, &after));
    CHECK(rev.at(0, 1) == s.at(3999, 1));
    CHECK(rev.at(3999, 1) == s.at(0, 1));
    CHECK(rev.at(10, 0) == s.at(3989, 0));
    Sound odd = s;
    REQUIRE(applyTool(odd, Tool::Reverse, selectRange(100, 105, 4000), p, &after));  // 5 frames: the middle stays
    CHECK(odd.at(102, 1) == s.at(102, 1));
    CHECK(odd.at(100, 1) == s.at(104, 1));
    Sound mono = s;
    s.unityNote = 60;
    mono.unityNote = 60;
    REQUIRE(applyTool(mono, Tool::Mono, Selection(), p, &after));
    CHECK(mono.channels == 1);
    CHECK(mono.frames() == 4000);
    CHECK(mono.unityNote == 60);
    Sound dc = s;
    REQUIRE(applyTool(dc, Tool::RemoveDc, Selection(), p, &after));
    // the second channel climbs steadily; the first had an offset of 5000 that is mostly gone in the middle
    double sum = 0.0;
    for (int i = 1000; i < 3000; i++) sum += dc.at((std::size_t)i, 0);
    CHECK(std::fabs(sum / 2000.0) < 500.0);
    Sound rs = s;
    p.rate = 4000;
    REQUIRE(applyTool(rs, Tool::Resample, Selection(), p, &after));
    CHECK(rs.rate == 4000);
    CHECK(rs.frames() == 2000);
    CHECK(rs.unityNote == 60);
    CHECK_FALSE(after.has);
}

TEST_CASE("samples: an edit makes the file's own bytes void") {
    core::Sample s = sampleOf(ramp(100));
    s.fileWave = {1, 2, 3};
    s.fileHeader = {9};
    soundChanged(s);
    CHECK(s.fileWave.empty());
    CHECK(s.fileHeader.empty());
}

TEST_CASE("samples: what each chip can do with a recording") {
    core::Target t;
    t.chip = core::Chip::MA2;
    CHECK(supportFor(t).audioTrack);
    CHECK_FALSE(supportFor(t).stream);
    CHECK(maxStreamWaves(t) == 0);
    t.chip = core::Chip::MA3;
    CHECK(supportFor(t).stream);
    CHECK(supportFor(t).wavetable);
    CHECK(maxStreamWaves(t) == 32);
    t.chip = core::Chip::MA7;
    CHECK(supportFor(t).stream);
    CHECK_FALSE(supportFor(t).wavetable);
    t.chip = core::Chip::MA5;
    CHECK(waveTargetFor(t, core::Sample::Use::StreamWave) == audio::WaveTarget::StreamMa5);
    CHECK(waveTargetFor(t, core::Sample::Use::VoiceWave) == audio::WaveTarget::WavetableMa5);
    CHECK(waveTargetFor(t, core::Sample::Use::None) == audio::WaveTarget::StreamMa5);
    t.chip = core::Chip::MA1;
    CHECK(waveTargetFor(t, core::Sample::Use::None) == audio::WaveTarget::AudioTrackMa2);
}

TEST_CASE("samples: the chip's version of a sound is said as one sentence") {
    core::Target t;
    t.chip = core::Chip::MA3;
    const core::Sample s = sampleOf(ramp(44100, 2, 44100));
    const Plan p = planFor(s, t);
    REQUIRE(p.ok);
    CHECK(p.converted);
    CHECK(p.channels == 1);  // the sample does not ask for stereo
    CHECK(p.rate <= 16000);
    CHECK(p.bytes > 100);
    const std::string text = planSentence(p);
    CHECK(text.find("Will be converted to ") == 0);
    CHECK(text.find("mono ADPCM") != std::string::npos);
    CHECK(text.find("KB") != std::string::npos);
    // a sound that is already as the chip wants it is only stored
    core::Sample plain = sampleOf(ramp(4000, 1, 8000));
    const Plan q = planFor(plain, t);
    REQUIRE(q.ok);
    CHECK_FALSE(q.converted);
    CHECK(planSentence(q).find("Will be stored as 8 kHz mono ADPCM") == 0);
    // an empty sound cannot be fitted, and says so
    const Plan e = planFor(sampleOf(Sound()), t);
    CHECK_FALSE(e.ok);
    CHECK(planHasWarning(e));
    CHECK(planSentence(e).find("cannot") != std::string::npos);
    CHECK_FALSE(findingSentences(e).empty());
}

TEST_CASE("samples: a short sound and a long one bring their warnings in plain words") {
    core::Target t;
    t.chip = core::Chip::MA3;
    const Plan shortOne = planFor(sampleOf(ramp(40, 1, 8000)), t);  // 5 ms
    bool said = false;
    for (const std::string& line : findingSentences(shortOne))
        if (line.find("20 ms") != std::string::npos) said = true;
    CHECK(said);
}

TEST_CASE("samples: stream waves have numbers and keys as the chip has them") {
    CHECK(keyForStreamWave(1) == 0);
    CHECK(keyForStreamWave(13) == 12);
    CHECK(keyForStreamWave(14) == 92);
    CHECK(keyForStreamWave(32) == 110);
    CHECK(keyForStreamWave(0) == -1);
    CHECK(keyForStreamWave(33) == -1);
    for (int n = 1; n <= 32; n++) CHECK(streamWaveForKey(keyForStreamWave(n)) == n);
    CHECK(streamWaveForKey(13) == -1);
    CHECK(streamWaveForKey(91) == -1);
    CHECK(streamWaveForKey(111) == -1);
    CHECK(keyName(60) == "C5 (60)");
    CHECK(keyName(2) == "D0 (2)");
}

TEST_CASE("samples: numbers are given out in order and given back") {
    core::Song song = core::makeEmptySong(core::Target());
    for (int i = 0; i < 3; i++) core::addSample(song, sampleOf(ramp(800), "x"));
    CHECK(nextFreeWaveNumber(song, core::Sample::Use::StreamWave, -1) == 1);
    REQUIRE(useSample(song, 0, core::Sample::Use::StreamWave));
    REQUIRE(useSample(song, 1, core::Sample::Use::StreamWave));
    CHECK(song.samples[0]->waveNumber == 1);
    CHECK(song.samples[1]->waveNumber == 2);
    CHECK(nextFreeWaveNumber(song, core::Sample::Use::StreamWave, -1) == 3);
    CHECK(nextFreeWaveNumber(song, core::Sample::Use::StreamWave, 1) == 2);  // its own number is free to itself
    REQUIRE(useSample(song, 0, core::Sample::Use::None));
    CHECK(nextFreeWaveNumber(song, core::Sample::Use::StreamWave, -1) == 1);
    // using it as it is already used changes nothing
    const core::Sample* before = song.samples[1].get();
    REQUIRE(useSample(song, 1, core::Sample::Use::StreamWave));
    CHECK(song.samples[1].get() == before);
    // wave ids of voices start at 0
    REQUIRE(useSample(song, 2, core::Sample::Use::VoiceWave));
    CHECK(song.samples[2]->waveNumber == 0);
    // a chip without streams refuses
    song.target.chip = core::Chip::MA2;
    CHECK_FALSE(useSample(song, 0, core::Sample::Use::StreamWave));
    CHECK_FALSE(useSample(song, 7, core::Sample::Use::StreamWave));
    // all 32 taken
    core::Song full = core::makeEmptySong(core::Target());
    for (int i = 0; i < 33; i++) core::addSample(full, sampleOf(ramp(800)));
    for (int i = 0; i < 32; i++) REQUIRE(useSample(full, i, core::Sample::Use::StreamWave));
    CHECK_FALSE(useSample(full, 32, core::Sample::Use::StreamWave));
}

TEST_CASE("samples: adding a sound to the tune makes a sound channel and a note that starts it") {
    core::Song song = core::makeEmptySong(core::Target());
    core::addSample(song, sampleOf(ramp(8000, 1, 8000), "Hit"));  // one second
    song.time.setTempoBpm(0, 120.0);
    std::string why;
    const int channel = addToTune(song, 0, 0, 480, &why);
    REQUIRE(channel >= 0);
    CHECK(song.channels[(std::size_t)channel].role == core::ChannelRole::Audio);
    CHECK(channel == 9);  // a SMAF plays its streams on channel 10
    CHECK(song.samples[0]->use == core::Sample::Use::StreamWave);
    const core::Part* part = song.patterns[0]->part(channel);
    REQUIRE(part != nullptr);
    REQUIRE(part->notes.size() == 1);
    CHECK(part->notes[0].start == 480);
    CHECK(part->notes[0].key == 0);  // wave 1
    CHECK(part->notes[0].length == 960);  // one second at 120 beats a minute
    CHECK(sampleIsPlayed(song, 0));
    // a second sound goes to the same channel with its own key
    core::addSample(song, sampleOf(ramp(800), "Hat"));
    REQUIRE(addToTune(song, 1, 0, 0, &why) == channel);
    CHECK(song.samples[1]->waveNumber == 2);
    CHECK(song.patterns[0]->part(channel)->notes.size() == 2);
    CHECK(song.patterns[0]->part(channel)->notes[0].key == 1);
    // a chip that plays no streams, a bad index and a bad pattern say why
    core::Song ma2 = core::makeEmptySong(core::Target());
    ma2.target.chip = core::Chip::MA2;
    core::addSample(ma2, sampleOf(ramp(800)));
    CHECK(addToTune(ma2, 0, 0, 0, &why) == -1);
    CHECK_FALSE(why.empty());
    CHECK(addToTune(song, 9, 0, 0, &why) == -1);
    CHECK(addToTune(song, 0, 9, 0, &why) == -1);
}

TEST_CASE("samples: a sound is played only when a note or a voice starts it") {
    core::Song song = core::makeEmptySong(core::Target());
    core::addSample(song, sampleOf(ramp(800)));
    CHECK_FALSE(sampleIsPlayed(song, 0));
    useSample(song, 0, core::Sample::Use::StreamWave);
    CHECK_FALSE(sampleIsPlayed(song, 0));  // chosen, but nothing starts it yet
    std::string why;
    REQUIRE(addToTune(song, 0, 0, 0, &why) >= 0);
    CHECK(sampleIsPlayed(song, 0));
    CHECK_FALSE(sampleIsPlayed(song, 5));
}

TEST_CASE("samples: a wavetable voice is made from a sound and given to a channel") {
    core::Song song = core::makeEmptySong(core::Target());
    core::addSample(song, sampleOf(ramp(4000, 1, 8000), "Bell"));
    std::string why;
    const int voice = addWaveVoice(song, 0, 3, &why);
    REQUIRE(voice == 0);
    REQUIRE(song.voices.size() == 1);
    const core::Voice& v = *song.voices[0];
    CHECK(v.kind == core::VoiceKind::Wave);
    CHECK(v.name == "Bell");
    CHECK_FALSE(v.wave.rom);
    CHECK(v.wave.waveId == song.samples[0]->waveNumber);
    CHECK(v.wave.fs == 8000);
    CHECK(song.channels[3].voice.source == core::VoiceRef::Source::Song);
    CHECK(song.channels[3].voice.voice == 0);
    CHECK(song.samples[0]->use == core::Sample::Use::VoiceWave);
    CHECK(sampleIsPlayed(song, 0));
    CHECK(addWaveVoice(song, 0, 99, &why) == -1);
    core::Song ma7 = core::makeEmptySong(core::Target());
    ma7.target.chip = core::Chip::MA7;
    core::addSample(ma7, sampleOf(ramp(800)));
    CHECK(addWaveVoice(ma7, 0, 0, &why) == -1);
    CHECK_FALSE(why.empty());
}

TEST_CASE("samples: sound files are read, and what is not a sound says so") {
    TempFolder dir;
    const Sound s = ramp(2000, 2, 22050);
    const std::vector<std::uint8_t> wav = audio::writeWav(s);
    REQUIRE(platform::writeFileAtomic(dir.file("Kick Drum.wav"), wav, nullptr));
    core::Sample out;
    std::string why, details;
    REQUIRE(loadSoundFile(dir.file("Kick Drum.wav"), &out, &why, &details));
    CHECK(out.name == "Kick Drum");
    CHECK(out.sound.rate == 22050);
    CHECK(out.sound.channels == 2);
    CHECK(out.sound.frames() == 2000);
    CHECK(out.sound.samples == s.samples);
    CHECK(out.sourcePath == dir.file("Kick Drum.wav"));
    const std::string junk = "this is not a sound";
    REQUIRE(platform::writeFileAtomic(dir.file("junk.wav"), junk.data(), junk.size(), nullptr));
    CHECK_FALSE(loadSoundFile(dir.file("junk.wav"), &out, &why, &details));
    CHECK_FALSE(why.empty());
    CHECK_FALSE(details.empty());
    CHECK_FALSE(loadSoundFile(dir.file("missing.wav"), &out, &why, &details));
    CHECK(isSoundFileName("a.WAV"));
    CHECK(isSoundFileName("a.aiff"));
    CHECK(isSoundFileName("a.mp3"));
    CHECK(isSoundFileName("a.FLAC"));
    CHECK_FALSE(isSoundFileName("a.mid"));
    CHECK_FALSE(isSoundFileName("wav"));
}

TEST_CASE("samples: the sounds made for looking at the window are sound") {
    const std::vector<core::Sample> list = makeTestSounds();
    REQUIRE(list.size() >= 3);
    for (const core::Sample& s : list) {
        CHECK_FALSE(s.name.empty());
        CHECK(s.sound.frames() > 1000);
        CHECK(audio::peakOf(s.sound) > 1000);
    }
}

TEST_CASE("samples: an MP3 of the demo corpus is added as a sound when the corpus is there") {
    const char* env = std::getenv("EDIFON_CORPUS_DIR");
    const std::string file = platform::join(env != nullptr ? env : "D:\\GitHub\\mmf_web_player\\Yamaha SMAF demo ringtones", "777_3D_SP.mp3");
    if (!platform::fileExists(file)) {
        MESSAGE("demo corpus not found; test skipped");
        return;
    }
    core::Sample out;
    std::string why, details;
    REQUIRE(loadSoundFile(file, &out, &why, &details));
    CHECK(out.name == "777_3D_SP");
    CHECK(out.sound.seconds() > 2.0);
}

TEST_CASE("samples: a rate change too long to hold is refused, not applied as an empty sound") {
    // eight channels at 1 kHz to 192 kHz: 192 times the frames, past what audio::resample holds
    Sound s;
    s.rate = 1000;
    s.channels = 8;
    s.samples.assign((std::size_t)400000 * 8, 100);
    ToolParams p;
    p.rate = 192000;
    CHECK(toolBlocked(Tool::Resample, s, Selection(), p) != nullptr);
    Selection after;
    CHECK_FALSE(applyTool(s, Tool::Resample, Selection(), p, &after));
    CHECK(s.frames() == 400000);
    // a short one still changes
    Sound small = ramp(1000);
    p.rate = 16000;
    REQUIRE(applyTool(small, Tool::Resample, Selection(), p, &after));
    CHECK(small.frames() == 2000);
}

TEST_CASE("samples: normalise is blocked only for a part that is all silence") {
    Sound s;
    s.rate = 8000;
    s.channels = 2;
    s.samples.assign(200, 0);
    s.samples[150] = 5;  // frame 75, left
    ToolParams p;
    CHECK(toolBlocked(Tool::Normalise, s, selectRange(0, 50, 100), p) != nullptr);
    CHECK(toolBlocked(Tool::Normalise, s, selectRange(70, 80, 100), p) == nullptr);
    CHECK(toolBlocked(Tool::Normalise, s, Selection(), p) == nullptr);
}
