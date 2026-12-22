// Tests of src/app/windows/voice/voice_edit.h: the voice an edit writes to, MA-7 zones, voice files in and out.
#include "doctest.h"

#include "app/windows/voice/voice_edit.h"
#include "core/model/edit.h"
#include "core/model/voice.h"
#include "core/project/voice_text.h"
#include "core/voicewave.h"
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
    t.preset = std::make_shared<const std::vector<core::Voice>>(1, preset);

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
        const std::vector<std::vector<core::Voice>> back = voicesInFile(std::string("C:/x/mine.") + kind.extension, bytes, &g);
        REQUIRE(back.size() == 1);
        CHECK(back[0][0].name == "Mine");
        CHECK(back[0][0].kind == v.kind);
        CHECK(core::sameParameters(back[0][0], v));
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
    // the wave a voice carries is saved with it and comes back
    const std::vector<std::uint8_t> wave(500, 0x71);
    for (core::Chip chip : {core::Chip::MA3, core::Chip::MA5}) {
        core::Voice with = core::makeVoice(chip, core::VoiceKind::Wave);
        with.name = "Flute";
        core::setVoiceParam(&with, core::VoiceParam::WaveRom, 0);
        core::setVoiceParam(&with, core::VoiceParam::WaveId, 7);
        with.carriedWave = core::makeCarriedWave("flute", 7, 0, wave);
        core::Findings quiet;
        VoiceFileKind k;
        REQUIRE(voiceFileKind(chip, &k));
        const std::vector<std::vector<core::Voice>> back = voicesInFile(std::string("C:/x/w.") + k.extension, voiceFileBytes(with, &quiet), &quiet);
        CHECK_FALSE(quiet.has("voicefile.no_wave"));
        REQUIRE(back.size() == 1);
        REQUIRE((back[0][0].carriedWave != nullptr));
        CHECK(back[0][0].carriedWave->fileWave == wave);
        // and by the clipboard's text
        core::Voice pasted;
        REQUIRE(core::voiceFromText(core::voiceToText(with), &pasted, &quiet));
        REQUIRE((pasted.carriedWave != nullptr));
        CHECK(pasted.carriedWave->fileWave == wave);
        CHECK(pasted.carriedWave->name == "flute");
    }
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
        CHECK((s.channels.size() > 9 ? s.channels[9] : s.channels.back()).role == core::ChannelRole::Drums);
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

TEST_CASE("voice edit: a preset of several zones is copied whole, and the change goes to its zone") {
    core::Target tg;
    tg.chip = core::Chip::MA7;
    core::Song s = core::makeEmptySong(tg);
    s.channels[2].voice = core::VoiceRef::preset(124, 0, 0);
    std::vector<core::Voice> zones;
    for (int z = 0; z < 3; z++) {
        core::Voice v = core::makeVoice(core::Chip::MA7, core::VoiceKind::Wave);
        v.place.bankMsb = 0x7C;
        v.place.key = (std::uint8_t)(0x80 | (z * 40));
        v.zoneHigh = (std::uint8_t)(z == 2 ? 127 : z * 40 + 39);
        v.name = "GrandPno";
        zones.push_back(v);
    }
    VoiceTarget t;
    t.channel = 2;
    t.preset = std::make_shared<const std::vector<core::Voice>>(zones);
    t.presetZone = 1;
    core::Song a = s;
    core::Voice* v = targetVoice(a, t);
    REQUIRE(v != nullptr);
    core::setVoiceParam(v, core::VoiceParam::WaveAr, 5);
    REQUIRE(a.voices.size() == 3);
    CHECK(a.channels[2].voice == core::VoiceRef::song(0));
    CHECK(zonesOf(a, 0).size() == 3);
    CHECK(core::voiceParam(*a.voices[1], core::VoiceParam::WaveAr) == 5);
    CHECK(core::voiceParam(*a.voices[0], core::VoiceParam::WaveAr) != 5);
    // a second change of the same drag starts again from s and gives the same song
    core::Song b = s;
    v = targetVoice(b, t);
    REQUIRE(v != nullptr);
    core::setVoiceParam(v, core::VoiceParam::WaveAr, 5);
    CHECK(b.voices.size() == 3);
    // once copied, a change of zone 3 goes to the third voice and adds nothing
    t.presetZone = 2;
    v = targetVoice(b, t);
    REQUIRE(v != nullptr);
    core::setVoiceParam(v, core::VoiceParam::WaveDr, 9);
    CHECK(b.voices.size() == 3);
    CHECK(core::voiceParam(*b.voices[2], core::VoiceParam::WaveDr) == 9);
    // the same preset made the tune's own on another channel goes to another bank: the zones stay apart
    b.channels[3].voice = core::VoiceRef::preset(124, 0, 0);
    VoiceTarget t2 = t;
    t2.channel = 3;
    t2.presetZone = 0;
    v = targetVoice(b, t2);
    REQUIRE(v != nullptr);
    core::setVoiceParam(v, core::VoiceParam::WaveAr, 7);
    REQUIRE(b.voices.size() == 6);
    CHECK(b.voices[3]->place.bankLsb != b.voices[0]->place.bankLsb);
    CHECK(zonesOf(b, 0).size() == 3);
    CHECK(zonesOf(b, 3).size() == 3);
    CHECK(zonesOf(b, 3)[0].voice == 3);
    CHECK(core::voiceParam(*b.voices[3], core::VoiceParam::WaveAr) == 7);
    CHECK(core::voiceParam(*b.voices[0], core::VoiceParam::WaveAr) != 7);
}

TEST_CASE("voice edit: drum kits are sounds by key, copied to the kit's place") {
    for (core::Chip chip : {core::Chip::MA2, core::Chip::MA5}) {
        core::Target tg;
        tg.chip = chip;
        core::Song s = core::makeEmptySong(tg);
        const int drumChannel = (int)s.channels.size() - 1;
        s.channels[(std::size_t)drumChannel].role = core::ChannelRole::Drums;
        s.channels[(std::size_t)drumChannel].voice = chip == core::Chip::MA2 ? core::VoiceRef::preset(123, 0, 1) : core::VoiceRef::preset(125, 0, 1);
        CHECK(channelKitOf(s, drumChannel) == 1);
        CHECK(channelKitOf(s, 0) == -1);
        CHECK(drumSoundOf(s, 1, 36) == -1);
        CHECK(kitIsDefinable(chip, 1));
        CHECK_FALSE(kitIsDefinable(chip, 10));
        core::Voice preset = core::makeDrumVoice(chip, core::VoiceKind::Fm, 36);
        preset.place = drumPlace(chip, 1, 36);
        preset.name = "Bass Drum H";
        CHECK(preset.isDrum());
        CHECK(drumKitOf(chip, preset) == 1);
        CHECK(drumKeyOf(chip, preset) == 36);
        VoiceTarget t;
        t.channel = drumChannel;
        t.drum = true;
        t.preset = std::make_shared<const std::vector<core::Voice>>(1, preset);
        core::Voice* v = targetVoice(s, t);
        REQUIRE(v != nullptr);
        core::setVoiceParam(v, core::VoiceParam::Ar, 3, 0);
        CHECK(drumSoundOf(s, 1, 36) == 0);
        CHECK(s.channels[(std::size_t)drumChannel].voice.source == core::VoiceRef::Source::Preset);  // still the kit
        v = targetVoice(s, t);
        REQUIRE(v != nullptr);
        CHECK(s.voices.size() == 1);
        const std::vector<int> keys = kitKeys(s, 1);
        CHECK(keys.front() == 24);
        CHECK(keys.back() == 84);
    }
}

TEST_CASE("voice edit: one drum of a kit gets its own sound and the others stay") {
    for (core::Chip chip : {core::Chip::MA2, core::Chip::MA3, core::Chip::MA5, core::Chip::MA7}) {
        CAPTURE((int)chip);
        core::Target t;
        t.chip = chip;
        core::Song s = core::makeEmptySong(t);
        s.channels[9].role = core::ChannelRole::Drums;
        s.channels[9].voice = core::VoiceRef::preset(0, 0, 0);  // names no drum bank: the chip would never play the tune's drums
        core::Voice bell = core::makeVoice(chip, core::VoiceKind::Fm, 4);
        bell.name = "Bell";
        const int at = placeDrumSound(s, 9, 36, {bell});
        REQUIRE(at >= 0);
        const int kit = channelKitOf(s, 9);
        CHECK(s.channels[9].voice.bankMsb == (chip == core::Chip::MA2 ? 123 : 125));
        CHECK(drumSoundOf(s, kit, 36) == at);
        CHECK(drumSoundOf(s, kit, 38) == -1);
        CHECK(drumSoundLabel(s, 9, 36) == "Bell");
        CHECK_FALSE(drumSoundLabel(s, 9, 38).empty());  // still the chip's own
        CHECK(s.voices[(std::size_t)at]->isDrum());
        // another sound for the same drum takes its place
        bell.name = "Gong";
        CHECK(placeDrumSound(s, 9, 36, {bell}) == at);
        CHECK(s.voices.size() == 1);
        CHECK(drumSoundLabel(s, 9, 36) == "Gong");
        // the sound as a voice for a melody channel
        const core::Voice melody = asMelodyVoice(*s.voices[0]);
        CHECK_FALSE(melody.isDrum());
        // and back to the chip's own
        core::removeVoice(s, at);
        CHECK(drumSoundOf(s, kit, 36) == -1);
        CHECK(drumSoundLabel(s, 9, 36) != "Gong");
    }
}

TEST_CASE("voice edit: a channel of the built-in kit moves to a free kit of the tune") {
    core::Song s = core::makeEmptySong(core::Target());
    s.channels[9].role = core::ChannelRole::Drums;
    core::Voice v = core::makeVoice(core::Chip::MA3, core::VoiceKind::Fm, 2);
    v.place = drumPlace(core::Chip::MA3, 2, 40);
    core::addVoice(s, v);
    int rom = -1;
    for (int kit = 0; kit < 128 && rom < 0; kit++)
        if (!kitIsDefinable(core::Chip::MA3, kit)) rom = kit;
    REQUIRE(rom >= 0);
    s.channels[9].voice = core::VoiceRef::preset(125, 0, (std::uint8_t)rom);
    const int kit = editableKit(s, 9);
    CHECK(kit == 3);  // 2 has a sound already
    CHECK(channelKitOf(s, 9) == 3);
    CHECK(editableKit(s, 0) == -1);  // a melody channel
}

TEST_CASE("voice edit: a voice made to play another wave takes that wave's rate and loop") {
    core::Song s = core::makeEmptySong(core::Target());
    core::Sample a;
    a.use = core::Sample::Use::VoiceWave;
    a.waveNumber = 4;
    a.sound.rate = 11025;
    a.sound.samples.assign(3000, 100);
    core::addSample(s, a);
    core::Voice v = core::makeVoice(core::Chip::MA3, core::VoiceKind::Wave);
    REQUIRE(core::pointVoiceAtWave(s, &v, 4));
    CHECK_FALSE(v.wave.rom);
    CHECK(v.wave.waveId == 4);
    CHECK(v.wave.fs == 11025);
    CHECK(v.wave.loop == 2999);  // no loop: LP = EP plays once
    CHECK(v.wave.end == 2999);
    core::Sample& looped = core::editSample(s, 0);
    looped.sound.loops.push_back(core::audio::Loop{1000, 2500});
    REQUIRE(core::pointVoiceAtWave(s, &v, 4));
    CHECK(v.wave.loop == 1000);
    CHECK(v.wave.end == 2500);
    CHECK_FALSE(core::pointVoiceAtWave(s, &v, 5));
    CHECK(v.wave.waveId == 4);
}

TEST_CASE("voice edit: a channel that plays one drum of the tune gets another sound for that drum") {
    core::Song s = songFor(core::Chip::MA2);
    core::Voice hat = core::makeDrumVoice(core::Chip::MA2, core::VoiceKind::Fm, 42);
    hat.place = drumPlace(core::Chip::MA2, 3, 42);
    hat.name = "Hi-Hat Closed";
    core::addVoice(s, core::makeVoice(core::Chip::MA2, core::VoiceKind::Fm, 2));
    const int at = core::addVoice(s, hat);
    s.channels[2].role = core::ChannelRole::Drums;
    s.channels[2].voice = core::VoiceRef::song(at);
    CHECK(oneDrumOf(s, 2) == at);
    CHECK(oneDrumOf(s, 1) == -1);
    CHECK(channelKitOf(s, 2) == -1);
    CHECK(drumSoundLabel(s, 2, 71) == "Hi-Hat Closed");  // whatever pitch it is played at

    core::Voice bell = core::makeVoice(core::Chip::MA3, core::VoiceKind::Fm, 4);
    bell.name = "Bell";
    CHECK(replaceOneDrum(s, 2, {bell}) == at);
    CHECK(s.voices.size() == 2);
    CHECK(s.channels[2].voice == core::VoiceRef::song(at));
    CHECK(oneDrumOf(s, 2) == at);
    CHECK(drumKitOf(core::Chip::MA2, *s.voices[(std::size_t)at]) == 3);
    CHECK(drumKeyOf(core::Chip::MA2, *s.voices[(std::size_t)at]) == 42);
    CHECK(drumSoundLabel(s, 2, 71) == "Bell");
    CHECK(replaceOneDrum(s, 1, {bell}) == -1);
}
