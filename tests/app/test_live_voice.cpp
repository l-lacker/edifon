// Tests of what a pressed key sends the live engine host (src/app/player_compile.h, liveVoice).
#include "doctest.h"

#include "app/player_compile.h"
#include "core/model/edit.h"
#include "core/model/voice.h"
#include "core/voicewave.h"

using namespace edifon;
using namespace edifon::app;

namespace {

// A live message: F0 43 79 06 7F <message> ... F7, with no length after the F0.
void checkLive(const std::vector<std::uint8_t>& m, int message) {
    REQUIRE(m.size() > 8);
    CHECK(m[0] == 0xF0);
    CHECK(m[1] == 0x43);
    CHECK(m[2] == 0x79);
    CHECK(m[3] == 0x06);
    CHECK(m[4] == 0x7F);
    CHECK(m[5] == message);
    CHECK(m.back() == 0xF7);
}

core::Voice waveVoice(core::Chip chip) {
    core::Voice v = core::makeVoice(chip, core::VoiceKind::Wave);
    core::setVoiceParam(&v, core::VoiceParam::WaveRom, 0);
    core::setVoiceParam(&v, core::VoiceParam::WaveId, 90);
    core::setVoiceParam(&v, core::VoiceParam::WaveEnd, 900);
    core::setVoiceParam(&v, core::VoiceParam::WaveLoop, 900);
    v.carriedWave = core::makeCarriedWave("w", 90, 0, std::vector<std::uint8_t>(500, 0x37));
    return v;
}

}  // namespace

TEST_CASE("live keys: a preset needs no message, a voice of the tune is defined first, with its wave") {
    for (core::Chip chip : {core::Chip::MA3, core::Chip::MA5, core::Chip::MA7}) {
        CAPTURE((int)chip);
        core::Target t;
        t.chip = chip;
        core::Song s = core::makeEmptySong(t);
        CHECK(liveVoice(s, 2, 2, 60, 0).voice.empty());
        core::Voice fm = core::makeVoice(chip, core::VoiceKind::Fm, 4);
        s.channels[2].voice = core::VoiceRef::song(core::addVoice(s, fm));
        LiveVoice v = liveVoice(s, 2, 2, 60, 0);
        checkLive(v.voice, 0x01);
        CHECK(v.wave.empty());
        CHECK(v.bankMsb == 0x7C);
        CHECK(v.program == 2);

        core::Voice w = waveVoice(chip);
        REQUIRE(core::settleCarriedWave(s, &w));
        s.channels[2].voice = core::VoiceRef::song(core::addVoice(s, w));
        v = liveVoice(s, 2, 2, 60, 5);
        checkLive(v.voice, 0x01);
        checkLive(v.wave, 0x03);
        CHECK(v.wave[6] == 5);  // the ID the live host takes, not the file's 90
    }
}

TEST_CASE("live keys: a drum of the tune sounds on its own key only") {
    core::Song s = core::makeEmptySong(core::Target());
    s.channels[9].role = core::ChannelRole::Drums;
    s.channels[9].voice = core::VoiceRef::preset(125, 0, 3);
    core::Voice d = core::makeDrumVoice(core::Chip::MA3, core::VoiceKind::Fm, 38, 2);
    d.place.program = 3;
    core::addVoice(s, d);
    const LiveVoice v = liveVoice(s, 9, 9, 38, 0);
    checkLive(v.voice, 0x01);
    CHECK(v.bankMsb == 0x7D);
    CHECK(v.program == 9);
    CHECK(liveVoice(s, 9, 9, 36, 0).voice.empty());
    // a channel that names no drum bank never hears the tune's drums
    s.channels[9].voice = core::VoiceRef::preset(0, 0, 0);
    CHECK(liveVoice(s, 9, 9, 38, 0).voice.empty());
}
