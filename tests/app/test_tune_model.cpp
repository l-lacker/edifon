// Tests of "Ringtone from a sound": the qualities of each chip, the part that is kept and what is done to it, the
// numbers that follow every change (checked against the real fit), what the chip cannot hold, and the tune that opens.
#include "doctest.h"

#include <cmath>

#include "app/windows/sound_tune/tune_model.h"
#include "core/model/edit.h"

using namespace edifon;
using namespace edifon::app::soundtune;
namespace audio = edifon::core::audio;

namespace {

Sound tone(double seconds, int channels = 1, std::uint32_t rate = 22050) {
    Sound s;
    s.rate = rate;
    s.channels = channels;
    const int n = (int)(seconds * rate);
    unsigned seed = 5;
    for (int i = 0; i < n; i++) {
        seed = seed * 1664525u + 1013904223u;
        const double noise = (double)((int)((seed >> 16) & 0xFFFF) - 32768) / 32768.0;
        const double v = 0.4 * std::sin(i * 0.05) + 0.2 * noise;
        for (int c = 0; c < channels; c++) s.samples.push_back((std::int16_t)(12000.0 * v * (c == 0 ? 1.0 : 0.6)));
    }
    return s;
}

core::Target chip(core::Chip c) {
    core::Target t;
    t.chip = c;
    return t;
}

Options whole(const Sound& s, core::Chip c, Quality q = Quality::Balanced) {
    Options o;
    o.target = chip(c);
    o.quality = q;
    defaultPart(s, &o);
    return o;
}

}  // namespace

TEST_CASE("tune: the three qualities are rates the chip plays, within what it can carry") {
    // MA-3: 8000 bytes a second for streams, so 4-bit mono ADPCM can go up to 16 kHz
    QualityInfo a = qualityInfo(chip(core::Chip::MA3), Quality::Smaller, false);
    QualityInfo b = qualityInfo(chip(core::Chip::MA3), Quality::Balanced, false);
    QualityInfo c = qualityInfo(chip(core::Chip::MA3), Quality::Best, false);
    CHECK(a.rate == 4000);
    CHECK(b.rate == 8000);
    CHECK(c.rate == 16000);
    CHECK(c.bytesPerSecond == doctest::Approx(8000.0));
    CHECK(a.channels == 1);
    // MA-3 takes no stereo streams
    CHECK(qualityInfo(chip(core::Chip::MA3), Quality::Best, true).channels == 1);
    CHECK_FALSE(stereoPossible(chip(core::Chip::MA3)));
    // MA-5 and MA-7 do, and two channels halve the rate the budget allows
    CHECK(stereoPossible(chip(core::Chip::MA5)));
    CHECK(qualityInfo(chip(core::Chip::MA5), Quality::Best, false).rate == 24000);
    CHECK(qualityInfo(chip(core::Chip::MA5), Quality::Best, true).rate == 12000);
    CHECK(qualityInfo(chip(core::Chip::MA5), Quality::Best, true).channels == 2);
    CHECK(qualityInfo(chip(core::Chip::MA7), Quality::Best, false).rate == 48000);
    // MA-2 plays only 4000 and 8000 Hz
    CHECK(qualityInfo(chip(core::Chip::MA2), Quality::Smaller, false).rate == 4000);
    CHECK(qualityInfo(chip(core::Chip::MA2), Quality::Balanced, false).rate == 8000);
    CHECK(qualityInfo(chip(core::Chip::MA2), Quality::Best, false).rate == 8000);
    // always in order and always a rate the chip's wave target takes
    for (core::Chip ch : {core::Chip::MA2, core::Chip::MA3, core::Chip::MA5, core::Chip::MA7})
        for (bool stereo : {false, true}) {
            const std::uint32_t lo = qualityInfo(chip(ch), Quality::Smaller, stereo).rate;
            const std::uint32_t mid = qualityInfo(chip(ch), Quality::Balanced, stereo).rate;
            const std::uint32_t hi = qualityInfo(chip(ch), Quality::Best, stereo).rate;
            CHECK(lo <= mid);
            CHECK(mid <= hi);
            for (std::uint32_t r : {lo, mid, hi}) CHECK(audio::targetAcceptsRate(waveTargetOf(chip(ch)), audio::WaveCoding::Adpcm4, r));
        }
}

TEST_CASE("tune: the chips a ringtone can be made for") {
    CHECK_FALSE(chipUsable(core::Chip::MA1));
    CHECK(chipUsable(core::Chip::MA2));
    CHECK(chipUsable(core::Chip::MA7));
    CHECK(waveTargetOf(chip(core::Chip::MA2)) == audio::WaveTarget::AudioTrackMa2);
    CHECK(waveTargetOf(chip(core::Chip::MA5)) == audio::WaveTarget::StreamMa5);
    CHECK(longestSoundSeconds(chip(core::Chip::MA2), 8000, 1) == doctest::Approx(66.044));
}

TEST_CASE("tune: the part kept, made mono, faded and made loud") {
    const Sound s = tone(2.0, 2);
    Options o = whole(s, core::Chip::MA3);
    o.first = 11025;
    o.count = 22050;  // from half a second, one second long
    Sound m = makeSound(s, o);
    CHECK(m.frames() == 22050);
    CHECK(m.channels == 1);  // MA-3 takes no stereo
    CHECK(m.samples[0] == audio::mixToMono(s).samples[11025]);
    o.target = chip(core::Chip::MA5);
    o.stereo = true;
    CHECK(makeSound(s, o).channels == 2);
    o.stereo = false;
    CHECK(makeSound(s, o).channels == 1);
    o.fadeInMs = 100;
    o.fadeOutMs = 200;
    m = makeSound(s, o);
    CHECK(std::abs(m.samples[0]) < 20);
    CHECK(std::abs(m.samples[m.samples.size() - 1]) < 20);
    o.loud = true;
    CHECK(audio::peakOf(makeSound(s, o)) == 32767);
    // the part is kept inside the recording, and a part of nothing is nothing
    o.first = 40000;
    o.count = 99999;
    CHECK(makeSound(s, o).frames() == s.frames() - 40000);
    o.first = 999999;
    CHECK(makeSound(s, o).empty());
    o.first = 0;
    o.count = 0;
    CHECK(makeSound(s, o).empty());
    CHECK(makeSound(Sound(), o).empty());
}

TEST_CASE("tune: the first part is the start, up to thirty seconds") {
    Options o;
    defaultPart(tone(5.0), &o);
    CHECK(o.first == 0);
    CHECK(o.count == 5 * 22050);
    defaultPart(tone(100.0, 1, 8000), &o);
    CHECK(o.count == 30 * 8000);
}

TEST_CASE("tune: the size that follows an option is the size the fit makes") {
    const Sound mono = tone(3.0, 1, 22050);
    const Sound stereo = tone(3.0, 2, 44100);
    for (core::Chip ch : {core::Chip::MA2, core::Chip::MA3, core::Chip::MA5, core::Chip::MA7})
        for (Quality q : {Quality::Smaller, Quality::Balanced, Quality::Best})
            for (bool st : {false, true}) {
                const Sound& src = st ? stereo : mono;
                Options o = whole(src, ch, q);
                o.stereo = st;
                const Summary sum = summarize(src, o);
                const std::uint64_t measured = measuredWaveBytes(src, o);
                INFO("chip " << (int)ch << " quality " << (int)q << " stereo " << st);
                CHECK(sum.waveBytes + 2 >= measured);
                CHECK(sum.waveBytes <= measured + 2);
                CHECK(sum.fileBytes == sum.waveBytes + kFileOverheadBytes);
                CHECK(sum.seconds == doctest::Approx(3.0).epsilon(0.02));
            }
}

TEST_CASE("tune: what the chip cannot hold is said before the ringtone is made") {
    // nothing kept, a silent part
    Options o = whole(tone(1.0), core::Chip::MA3);
    o.count = 0;
    Summary s = summarize(tone(1.0), o);
    CHECK_FALSE(s.canMake);
    CHECK_FALSE(s.blocker.empty());
    Sound silent = tone(1.0);
    std::fill(silent.samples.begin(), silent.samples.end(), (std::int16_t)0);
    s = summarize(silent, whole(silent, core::Chip::MA3));
    CHECK_FALSE(s.canMake);
    // a file too big for the chip: MA-3 takes 250 KB, 40 seconds at 16 kHz ADPCM are 320 KB
    const Sound big = tone(40.0, 1, 16000);
    Options bigBest = whole(big, core::Chip::MA3, Quality::Best);
    bigBest.count = big.frames();  // all forty seconds, not only the first thirty
    s = summarize(big, bigBest);
    CHECK_FALSE(s.canMake);
    CHECK(s.blocker.find("up to") != std::string::npos);
    bigBest.quality = Quality::Smaller;
    CHECK(summarize(big, bigBest).canMake);
    // MA-2 stops a sound at about a minute: the end is cut, and it is said
    Sound longOne = tone(30.0, 1, 8000);
    longOne.samples.insert(longOne.samples.end(), longOne.samples.begin(), longOne.samples.end());
    longOne.samples.insert(longOne.samples.end(), longOne.samples.begin(), longOne.samples.end());  // two minutes
    Options ma2;
    ma2.target = chip(core::Chip::MA2);
    ma2.first = 0;
    ma2.count = longOne.frames();
    s = summarize(longOne, ma2);
    CHECK(s.seconds == doctest::Approx(66.0).epsilon(0.01));
    bool said = false;
    for (const std::string& line : s.sayings)
        if (line.find("cut off") != std::string::npos) said = true;
    CHECK(said);
    // a recording that is poorer than the rate chosen
    Options hi = whole(tone(1.0, 1, 8000), core::Chip::MA5, Quality::Best);
    s = summarize(tone(1.0, 1, 8000), hi);
    said = false;
    for (const std::string& line : s.sayings)
        if (line.find("only 8 kHz") != std::string::npos) said = true;
    CHECK(said);
    // an ordinary one is fine and says nothing
    s = summarize(tone(5.0), whole(tone(5.0), core::Chip::MA3));
    CHECK(s.canMake);
    CHECK(s.sayings.empty());
    CHECK(s.rate == 8000);
}

TEST_CASE("tune: a very short part is lengthened and said so") {
    Options o = whole(tone(1.0), core::Chip::MA3);
    o.count = 100;  // 4.5 ms
    const Summary s = summarize(tone(1.0), o);
    CHECK(s.canMake);
    CHECK(s.seconds > 0.019);
    CHECK_FALSE(s.sayings.empty());
}

TEST_CASE("tune: the tune that opens has one sound channel whose first note plays the sound") {
    const Sound src = tone(2.0, 1, 22050);
    Options o = whole(src, core::Chip::MA5, Quality::Balanced);
    const core::Song song = makeTune(src, o, "My ringtone");
    CHECK(song.target.chip == core::Chip::MA5);
    CHECK(song.info.title == "My ringtone");
    REQUIRE(song.samples.size() == 1);
    CHECK(song.samples[0]->use == core::Sample::Use::StreamWave);
    CHECK(song.samples[0]->waveNumber == 1);
    CHECK(song.samples[0]->rate == qualityInfo(o.target, o.quality, false).rate);
    CHECK_FALSE(song.samples[0]->stereo);
    CHECK(song.samples[0]->sound.frames() == src.frames());
    int audioChannels = 0, channel = -1;
    for (int i = 0; i < (int)song.channels.size(); i++)
        if (song.channels[(std::size_t)i].role == core::ChannelRole::Audio) {
            audioChannels++;
            channel = i;
        }
    CHECK(audioChannels == 1);
    REQUIRE(channel >= 0);
    const core::Part* part = song.patterns[0]->part(channel);
    REQUIRE(part != nullptr);
    REQUIRE(part->notes.size() == 1);
    CHECK(part->notes[0].start == 0);
    CHECK(part->notes[0].key == 0);  // wave 1
    CHECK(part->notes[0].length == 1920);  // two seconds at 120 beats a minute
    CHECK(app::samples::sampleIsPlayed(song, 0));
    // the audio track chip gets the audio track's kind of wave
    const core::Song old = makeTune(src, whole(src, core::Chip::MA2), "Old");
    CHECK(old.samples[0]->use == core::Sample::Use::AudioTrackWave);
    CHECK(old.samples[0]->rate == 8000);
    // stereo is kept where it is wanted and possible
    const Sound two = tone(1.0, 2, 44100);
    Options st = whole(two, core::Chip::MA7);
    st.stereo = true;
    CHECK(makeTune(two, st, "S").samples[0]->stereo);
}
