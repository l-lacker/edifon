// Tests of src/app/windows/voice/voice_edit.h: the voice an edit writes to, MA-7 zones, voice files in and out.
#include "doctest.h"

#include "app/windows/voice/voice_edit.h"
#include "core/model/edit.h"
#include "core/model/voice.h"
#include "core/smaf/voice_msg.h"

using namespace edifon;
using namespace edifon::app::voiceui;

namespace {

core::Song songFor(core::Chip chip) {
    core::Target t;
    t.chip = chip;
    return core::makeEmptySong(t);
}

}  // namespace

TEST_CASE("voice edit: a change to a preset copies it into the tune first, in the same step") {
    core::Song s = songFor(core::Chip::MA5);
    s.channels[1].voice = core::VoiceRef::preset(124, 0, 80);
    core::Voice preset = core::makeVoice(core::Chip::MA5, core::VoiceKind::Fm, 4);
    preset.name = "SquareLd";
    preset.place.program = 80;
    VoiceTarget t;
    t.channel = 1;
    t.preset = std::make_shared<const core::Voice>(preset);

    core::Song a = s;
    core::Voice* v = targetVoice(a, t);
    REQUIRE(v != nullptr);
    core::setVoiceParam(v, core::VoiceParam::Ar, 3, 0);
    REQUIRE(a.voices.size() == 1);
    CHECK(a.channels[1].voice == core::VoiceRef::song(0));
    CHECK(a.voices[0]->name == "SquareLd");
    CHECK(core::voiceParam(*a.voices[0], core::VoiceParam::Ar, 0) == 3);
    CHECK(s.voices.empty());  // the song it started from is not touched

    // the next change of a drag starts again from the song before it and makes the same copy
    core::Song b = s;
    v = targetVoice(b, t);
    REQUIRE(v != nullptr);
    core::setVoiceParam(v, core::VoiceParam::Ar, 5, 0);
    CHECK(b.voices.size() == 1);
    // once the channel plays the copy, a later change goes to it and makes no second one
    v = targetVoice(b, t);
    REQUIRE(v != nullptr);
    core::setVoiceParam(v, core::VoiceParam::Dr, 2, 0);
    CHECK(b.voices.size() == 1);
    CHECK(core::voiceParam(*b.voices[0], core::VoiceParam::Ar, 0) == 5);
    CHECK(core::voiceParam(*b.voices[0], core::VoiceParam::Dr, 0) == 2);

    // a tune's own voice
    VoiceTarget own;
    own.channel = 1;
    own.voice = 0;
    CHECK(targetVoice(b, own) != nullptr);
    own.voice = 3;
    CHECK(targetVoice(b, own) == nullptr);
    CHECK(songVoiceOf(b, 1) == 0);
    CHECK(songVoiceOf(b, 0) == -1);
    CHECK(songVoiceOf(b, 99) == -1);
}

TEST_CASE("voice edit: the zones of an MA-7 multi-zone voice") {
    core::Song s = songFor(core::Chip::MA7);
    const int lows[] = {0x50, 0x00, 0x35};
    const int highs[] = {0x7F, 0x34, 0x4F};
    for (int i = 0; i < 3; i++) {
        core::Voice v = core::makeVoice(core::Chip::MA7, core::VoiceKind::Wave);
        v.place.bankMsb = 0x7C;
        v.place.bankLsb = 1;
        v.place.program = 9;
        v.place.key = (std::uint8_t)(0x80 | lows[i]);
        v.zoneHigh = (std::uint8_t)highs[i];
        core::addVoice(s, v);
    }
    core::Voice other = core::makeVoice(core::Chip::MA7, core::VoiceKind::Fm);
    other.place.program = 9;
    core::addVoice(s, other);
    const std::vector<VoiceZone> z = zonesOf(s, 2);
    REQUIRE(z.size() == 3);
    CHECK(z[0].voice == 1);
    CHECK(z[0].low == 0);
    CHECK(z[0].high == 0x34);
    CHECK(z[1].voice == 2);
    CHECK(z[2].voice == 0);
    CHECK(z[2].high == 0x7F);
    CHECK(zonesOf(s, 3).empty());
    CHECK(zonesOf(s, 7).empty());
}

TEST_CASE("voice edit: a voice saved to a file reads back the same") {
    const core::Chip chips[] = {core::Chip::MA2, core::Chip::MA3, core::Chip::MA5, core::Chip::MA5};
    const core::VoiceKind kinds[] = {core::VoiceKind::Fm, core::VoiceKind::Fm, core::VoiceKind::AlFm, core::VoiceKind::Wave};
    for (int i = 0; i < 4; i++) {
        core::Voice v = core::makeVoice(chips[i], kinds[i], 4);
        v.name = "Mine";
        if (kinds[i] == core::VoiceKind::Wave) core::setVoiceParam(&v, core::VoiceParam::WaveRom, 1);
        core::setVoiceParam(&v, core::VoiceParam::Ar, 9, 1);
        VoiceFileKind kind;
        REQUIRE(voiceFileKind(v.chip, &kind));
        core::Findings f;
        const std::vector<std::uint8_t> bytes = voiceFileBytes(v, &f);
        CAPTURE(i);
        REQUIRE(!bytes.empty());
        CHECK_FALSE(f.hasErrors());
        core::Findings g;
        const std::vector<core::Voice> back = voicesInFile(std::string("C:/x/mine.") + kind.extension, bytes, &g);
        REQUIRE(back.size() == 1);
        CHECK(back[0].name == "Mine");
        CHECK(back[0].kind == v.kind);
        CHECK(core::sameParameters(back[0], v));
    }
    VoiceFileKind kind;
    CHECK_FALSE(voiceFileKind(core::Chip::MA7, &kind));
    CHECK_FALSE(voiceFileKind(core::Chip::MA1, &kind));
    core::Findings f;
    CHECK(voiceFileBytes(core::makeVoice(core::Chip::MA7, core::VoiceKind::Fm), &f).empty());
    CHECK(f.hasErrors());
    // a wave voice that plays the tune's own wave is written, with a warning
    core::Findings w;
    core::Voice ram = core::makeVoice(core::Chip::MA5, core::VoiceKind::Wave);
    core::setVoiceParam(&ram, core::VoiceParam::WaveRom, 0);
    CHECK(!voiceFileBytes(ram, &w).empty());
    CHECK(w.has("voicefile.no_wave"));
    // not a voice file
    core::Findings n;
    CHECK(voicesInFile("song.mmf", {1, 2, 3}, &n).empty());
    CHECK(n.hasErrors());
    core::Findings d;
    CHECK(voicesInFile("broken.vm5", {'V', 'O', 'M', '5', 9, 9}, &d).empty());
    CHECK(!d.empty());
}

TEST_CASE("voice edit: the made-up tunes have a voice of each kind, every one writable") {
    const core::Chip chips[] = {core::Chip::MA1, core::Chip::MA2, core::Chip::MA3, core::Chip::MA5, core::Chip::MA7};
    for (core::Chip chip : chips) {
        const core::Song s = voiceDemoTune(chip);
        const int chipNumber = (int)chip;
        CAPTURE(chipNumber);
        CHECK(!s.voices.empty());
        for (const std::shared_ptr<const core::Voice>& v : s.voices) {
            REQUIRE(static_cast<bool>(v));
            CHECK(v->chip == chip);
            core::Voice c = *v;
            CHECK(core::clampVoice(&c, chip));
            CHECK(c == *v);  // already in range
            CHECK(!core::smaf::encodeVoiceMessage(*v).empty());
        }
        CHECK(s.channels.back().role == core::ChannelRole::Drums);
    }
    const core::Song ma7 = voiceDemoTune(core::Chip::MA7);
    int zoned = -1;
    for (int i = 0; i < (int)ma7.voices.size(); i++)
        if (!zonesOf(ma7, i).empty()) zoned = i;
    REQUIRE(zoned >= 0);
    CHECK(zonesOf(ma7, zoned).size() == 3);
    bool pitch = false, filter = false;
    for (const std::shared_ptr<const core::Voice>& v : ma7.voices) {
        pitch = pitch || v->hasPitchEg;
        filter = filter || v->hasFilter;
    }
    CHECK(pitch);
    CHECK(filter);
    CHECK(voiceDemoTune(core::Chip::MA5).samples.size() == 1);
}
