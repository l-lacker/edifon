// Tests of the voice chooser's sources (src/app/windows/voice/voice_catalog.h). A file of its own: core/model/voice.h
// and core/target.h both declare a core::VoiceKind, so the two cannot be included together.
#include "doctest.h"

#include "app/windows/voice/voice_catalog.h"
#include "core/model/edit.h"
#include "core/model/voice.h"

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
    core::Voice out;
    CHECK(voiceui::presetDefinition(song, core::VoiceRef::preset(124, 0, 5), {d}, &out));
    CHECK(out.name == "E.Piano2");
    CHECK(voiceui::presetDefinition(song, core::VoiceRef::preset(0, 0, 5), {d}, &out));
    CHECK_FALSE(voiceui::presetDefinition(song, core::VoiceRef::preset(124, 10, 5), {d}, &out));  // ROM: not in the set
    CHECK_FALSE(voiceui::presetDefinition(song, core::VoiceRef::preset(124, 0, 6), {d}, &out));
    CHECK_FALSE(voiceui::presetDefinition(song, core::VoiceRef::song(0), {d}, &out));
}
