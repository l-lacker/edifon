// Tests of the voice chooser's sources (src/app/windows/voice/voice_catalog.h).
#include "doctest.h"

#include "app/windows/voice/voice_catalog.h"
#include "core/model/edit.h"
#include "core/model/voice.h"
#include "core/voicefile/voice_list.h"
#include "core/voicelib.h"

using namespace edifon;
using namespace edifon::app;

TEST_CASE("voice chooser: the chip's banks and kits, the tune's voices, and preset definitions") {
    core::Song song = core::makeEmptySong(core::Target());
    core::Voice own = core::makeVoice(core::Chip::MA3, core::VoiceKind::Fm, 2);
    own.name = "Bell";
    core::addVoice(song, own);
    const std::vector<voiceui::ChooserGroup> melody = voiceui::chooserGroups(song, false, nullptr);
    REQUIRE(melody.size() >= 2);
    CHECK(melody.front().name == "Preset");
    int voices = 0, headers = 0;
    for (const voiceui::ChooserEntry& e : melody.front().entries) (e.header ? headers : voices)++;
    CHECK(voices == 128);
    CHECK(headers == 16);
    CHECK(melody.back().name == "This tune's voices");
    REQUIRE(melody.back().entries.size() == 1);
    CHECK(melody.back().entries[0].name == "Bell");

    const std::vector<voiceui::ChooserGroup> drums = voiceui::chooserGroups(song, true, nullptr);
    CHECK(drums.front().name == "Drum kits");
    CHECK_FALSE(drums.front().entries.empty());

    // a channel with no bank chosen is shown at the General MIDI program of the preset bank
    int g = -1, e = -1;
    voiceui::findCurrent(melody, core::VoiceRef::preset(0, 0, 5), &g, &e);
    REQUIRE(g == 0);
    CHECK(melody[0].entries[(std::size_t)e].ref == core::VoiceRef::preset(124, 0, 5));

    // the definition of a preset comes from the default set when it has the voice at that place
    core::Voice d = core::makeVoice(core::Chip::MA3, core::VoiceKind::Fm, 4);
    d.place.bankMsb = 0x7C;
    d.place.bankLsb = 0;
    d.place.program = 5;
    d.name = "E.Piano2";
    std::vector<core::Voice> out;
    CHECK(voiceui::presetDefinition(song, core::VoiceRef::preset(124, 0, 5), {d}, &out));
    REQUIRE(out.size() == 1);
    CHECK(out[0].name == "E.Piano2");
    CHECK(voiceui::presetDefinition(song, core::VoiceRef::preset(0, 0, 5), {d}, &out));
    CHECK_FALSE(voiceui::presetDefinition(song, core::VoiceRef::preset(124, 10, 5), {d}, &out));  // ROM: not in the set
    CHECK_FALSE(voiceui::presetDefinition(song, core::VoiceRef::preset(124, 0, 6), {d}, &out));
    CHECK_FALSE(voiceui::presetDefinition(song, core::VoiceRef::song(0), {d}, &out));
}

TEST_CASE("voice catalog: an MA-7 preset of several zones is every zone, and a kit's sound is found by key") {
    core::Target t;
    t.chip = core::Chip::MA7;
    core::Song song = core::makeEmptySong(t);
    std::vector<core::Voice> defaults;
    for (int z = 0; z < 3; z++) {
        core::Voice v = core::makeVoice(core::Chip::MA7, core::VoiceKind::Wave);
        v.place.bankMsb = 0x7C;
        v.place.bankLsb = 0;
        v.place.program = 48;
        v.place.key = (std::uint8_t)(0x80 | (z * 40));
        v.zoneHigh = (std::uint8_t)(z * 40 + 39);
        v.name = "Strings1";
        defaults.push_back(v);
    }
    core::Voice other = core::makeVoice(core::Chip::MA7, core::VoiceKind::Fm);
    other.place.bankLsb = 0;
    other.place.program = 49;
    defaults.push_back(other);
    core::Voice drum = core::makeDrumVoice(core::Chip::MA7, core::VoiceKind::Fm, 36);
    drum.place.program = 1;
    drum.name = "Bass Drum H";
    defaults.push_back(drum);
    std::vector<core::Voice> out;
    REQUIRE(voiceui::presetDefinition(song, core::VoiceRef::preset(124, 0, 48), defaults, &out));
    CHECK(out.size() == 3);
    REQUIRE(voiceui::presetDefinition(song, core::VoiceRef::preset(124, 0, 49), defaults, &out));
    CHECK(out.size() == 1);
    core::Voice found;
    REQUIRE(voiceui::kitSoundDefinition(song, 1, 36, defaults, &found));
    CHECK(found.name == "Bass Drum H");
    CHECK_FALSE(voiceui::kitSoundDefinition(song, 0, 36, defaults, &found));
    CHECK_FALSE(voiceui::kitSoundDefinition(song, 1, 38, defaults, &found));
}

TEST_CASE("voice chooser: a drum channel is offered the libraries too, drums first") {
    core::Song song = core::makeEmptySong(core::Target());
    std::vector<core::voicefile::ListVoice> list;
    core::Voice melody = core::makeVoice(core::Chip::MA3, core::VoiceKind::Fm, 2);
    melody.name = "Bell";
    core::Voice drum = core::makeDrumVoice(core::Chip::MA3, core::VoiceKind::Fm, 38, 2);
    drum.name = "Snare";
    core::voicefile::VoiceList file;
    file.format = core::voicefile::ListFormat::Vm3;
    for (const core::Voice& v : {melody, drum}) {
        core::voicefile::ListVoice lv;
        lv.voice = v;
        file.voices.push_back(lv);
    }
    core::Findings f;
    const std::vector<std::uint8_t> bytes = core::voicefile::writeVoiceList(file, &f);
    REQUIRE_FALSE(bytes.empty());
    core::LibraryFs fs;
    fs.list = [&](const std::string& folder, std::vector<core::LibraryEntry>* out) {
        out->clear();
        core::LibraryEntry e;
        e.isDir = folder == "root";
        e.name = e.isDir ? "Mine" : "mine.vm3";
        e.size = e.isDir ? 0 : bytes.size();
        out->push_back(e);
        return true;
    };
    fs.read = [&](const std::string&, std::vector<std::uint8_t>* out, std::uint64_t) {
        *out = bytes;
        return true;
    };
    core::VoiceCatalogue lib(fs);
    lib.scan("root");
    REQUIRE(lib.files().size() == 1);
    REQUIRE(lib.load(0));
    for (bool drums : {false, true}) {
        CAPTURE(drums);
        const std::vector<voiceui::ChooserGroup> groups = voiceui::chooserGroups(song, drums, &lib);
        const voiceui::ChooserGroup* g = nullptr;
        for (const voiceui::ChooserGroup& x : groups)
            if (x.name == "mine.vm3") g = &x;
        REQUIRE(g != nullptr);
        REQUIRE(g->entries.size() == 3);
        CHECK(g->entries[0].name == (drums ? "Snare" : "Bell"));
        CHECK(g->entries[1].header);
        CHECK(g->entries[2].name == (drums ? "Bell" : "Snare"));
    }
}
