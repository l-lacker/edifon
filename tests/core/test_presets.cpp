// The built-in voice tables: banks, names, drum kits, kinds, General MIDI groups, and the label of a channel's voice.
#include "doctest.h"

#include <cstring>
#include <string>

#include "core/model/edit.h"
#include "core/model/voice.h"
#include "core/presets.h"
#include "core/voicefile/m7p.h"
#include "core/voicefile/vma.h"
#include "core/voicefile/voice_file.h"
#include "core/voicefile/voice_list.h"
#include "voices/voice_test_util.h"

using namespace edifon::core;

namespace {

Target target(Chip chip, int mode = 0) {
    Target t;
    t.chip = chip;
    t.fmMode = (std::uint8_t)mode;
    return t;
}

}  // namespace

TEST_CASE("presets: which chips have built-in voices and which banks") {
    CHECK(!hasBuiltInVoices(Chip::MA1));
    CHECK(!hasBuiltInVoices(Chip::MA2));
    CHECK(hasBuiltInVoices(Chip::MA3));
    CHECK(hasBuiltInVoices(Chip::MA5));
    CHECK(hasBuiltInVoices(Chip::MA7));
    CHECK(std::strstr(presetNote(Chip::MA2), "no voices of its own") != nullptr);
    CHECK(melodyBanks(Chip::MA1).empty());
    CHECK(drumKits(Chip::MA1).empty());

    // MA-2: no voices of its own, but its tool's presets: 122/0 2-op, 122/1 4-op, kits 0 and 1
    const std::vector<PresetBank> m2 = melodyBanks(Chip::MA2);
    REQUIRE(m2.size() == 10);
    for (const PresetBank& b : m2) {
        CHECK(b.role == (b.bankLsb <= 1 ? BankRole::Preset : BankRole::User));
        CHECK(b.bankMsb == 122);
    }
    const std::vector<PresetBank> k2 = drumKits(Chip::MA2);
    REQUIRE(k2.size() == 10);
    CHECK(k2[0].bankMsb == 123);
    CHECK(k2[1].role == BankRole::Preset);
    CHECK(k2[2].role == BankRole::User);

    for (Chip chip : {Chip::MA3, Chip::MA5, Chip::MA7}) {
        CAPTURE(chipName(chip));
        const std::vector<PresetBank> banks = melodyBanks(chip);
        REQUIRE(banks.size() == 11);
        CHECK(banks[0].bankMsb == 124);
        CHECK(banks[0].bankLsb == 0);
        CHECK(banks[0].role == BankRole::Preset);
        for (int i = 1; i <= 9; i++) {
            CHECK(banks[(std::size_t)i].bankLsb == i);
            CHECK(banks[(std::size_t)i].role == BankRole::User);
        }
        CHECK(banks[10].bankLsb == 10);
        CHECK(banks[10].role == BankRole::Rom);
        const std::vector<PresetBank> kits = drumKits(chip);
        REQUIRE(kits.size() == 11);
        for (std::size_t i = 0; i < kits.size(); i++) {
            CHECK(kits[i].bankMsb == 125);
            CHECK(kits[i].bankLsb == 0);
            CHECK(kits[i].kit == (int)i);
        }
        CHECK(kits[0].role == BankRole::Preset);
        CHECK(kits[1].role == BankRole::Preset);
        CHECK(kits[2].role == BankRole::User);
        CHECK(kits[10].role == BankRole::Rom);
        for (const PresetBank& b : banks) CHECK(std::strlen(b.meaning) > 0);
    }
}

TEST_CASE("presets: the names of the melody voices") {
    const struct {
        int program;
        const char* name;
    } pinned[] = {{0, "GrandPno"}, {2, "E.GrandP"}, {6, "Harpsi."},  {15, "Dulcimer"}, {24, "NylonGtr"}, {43, "ContraBs"},
                  {55, "Orch.Hit"}, {64, "SprnoSax"}, {77, "Shakhchi"}, {87, "Bass &Ld"}, {88, "NewAgePd"}, {94, "Halo Pad"},
                  {103, "Sci-Fi"}, {109, "Bagpipe"}, {115, "WoodBlok"}, {119, "RevCymbl"}, {124, "Telphone"}, {127, "Gunshot"}};
    for (Chip chip : {Chip::MA3, Chip::MA5, Chip::MA7})
        for (int lsb : {0, 10})
            for (const auto& p : pinned) CHECK(std::string(presetName(chip, 124, lsb, p.program)) == p.name);
    // every name present, at most 8 characters, and all different
    std::size_t total = 0;
    for (int p = 0; p < 128; p++) {
        const std::string n = presetName(Chip::MA5, 124, 0, p);
        CHECK(!n.empty());
        CHECK(n.size() <= 8);
        total += n.size();
        for (int q = 0; q < p; q++) CHECK(n != presetName(Chip::MA5, 124, 0, q));
    }
    CHECK(total == 947);  // a checksum of the whole table
    // nothing where there is no preset
    CHECK(std::string(presetName(Chip::MA3, 124, 1, 0)).empty());
    CHECK(std::string(presetName(Chip::MA3, 124, 11, 0)).empty());
    CHECK(std::string(presetName(Chip::MA3, 125, 0, 0)).empty());
    CHECK(std::string(presetName(Chip::MA3, 124, 0, 128)).empty());
    CHECK(std::string(presetName(Chip::MA3, 124, 0, -1)).empty());
    CHECK(std::string(presetName(Chip::MA1, 0, 0, 0)).empty());
    // MA-2 spells ten of them its own way
    CHECK(std::string(presetName(Chip::MA2, 122, 0, 0)) == "GrandPno");
    CHECK(std::string(presetName(Chip::MA2, 122, 1, 6)) == "Harpsi");
    CHECK(std::string(presetName(Chip::MA2, 122, 0, 87)) == "Bass&Ld");
    CHECK(std::string(presetName(Chip::MA2, 122, 0, 127)) == "Gunshot");
    CHECK(std::string(presetName(Chip::MA2, 122, 2, 0)).empty());
    CHECK(std::string(presetName(Chip::MA2, 124, 0, 0)).empty());
    int differ = 0;
    for (int p = 0; p < 128; p++) differ += std::string(presetName(Chip::MA2, 122, 0, p)) != presetName(Chip::MA3, 124, 0, p);
    CHECK(differ == 10);
}

TEST_CASE("presets: drum kits") {
    CHECK(std::string(drumName(Chip::MA3, 0, 24)) == "Seq Click H");
    CHECK(std::string(drumName(Chip::MA3, 0, 36)) == "Bass Drum H");
    CHECK(std::string(drumName(Chip::MA3, 1, 37)) == "Closed Rim Shot");
    CHECK(std::string(drumName(Chip::MA5, 10, 53)) == "Ride Cymbal Cup");
    CHECK(std::string(drumName(Chip::MA7, 0, 72)) == "Samba Whistle L");
    CHECK(std::string(drumName(Chip::MA7, 10, 84)) == "Bell Tree");
    CHECK(std::string(drumName(Chip::MA3, 0, 23)).empty());   // the lists call 13..23 "Default": no instrument
    CHECK(std::string(drumName(Chip::MA3, 0, 85)).empty());
    CHECK(std::string(drumName(Chip::MA3, 2, 36)).empty());   // a user kit
    CHECK(std::string(drumName(Chip::MA7, 1, 36)) == "Bass Drum H");  // the same Standard kit as kit 0
    CHECK(std::string(drumName(Chip::MA7, 2, 36)).empty());
    CHECK(std::string(drumName(Chip::MA2, 0, 36)) == "Bass Drum H");
    CHECK(std::string(drumName(Chip::MA2, 1, 24)) == "SeqClick H");
    CHECK(std::string(drumName(Chip::MA2, 1, 28)) == "Brush Swirl H");
    CHECK(std::string(drumName(Chip::MA2, 2, 36)).empty());
    CHECK(!drumKeyInfo(Chip::MA2, 0, 42, nullptr, nullptr));
    bool off = false;
    int group = 0;
    CHECK(drumKeyInfo(Chip::MA5, 0, 26, &off, &group));
    CHECK(off);
    CHECK(group == 0);
    CHECK(drumKeyInfo(Chip::MA5, 0, 42, &off, &group));
    CHECK(!off);
    const int hihat = group;
    CHECK(hihat != 0);
    CHECK(drumKeyInfo(Chip::MA5, 0, 44, &off, &group));
    CHECK(group == hihat);
    CHECK(drumKeyInfo(Chip::MA5, 0, 46, &off, &group));
    CHECK(group == hihat);
    CHECK(drumKeyInfo(Chip::MA5, 0, 71, &off, &group));
    CHECK(off);
    const int whistle = group;
    CHECK(drumKeyInfo(Chip::MA5, 0, 72, &off, &group));
    CHECK(group == whistle);
    CHECK(whistle != hihat);
    // five groups in all: 42/44/46, 71/72, 73/74, 78/79, 80/81
    int members[8] = {0};
    int keyOff = 0;
    for (int k = 24; k <= 84; k++) {
        REQUIRE(drumKeyInfo(Chip::MA3, 0, k, &off, &group));
        if (group > 0 && group < 8) members[group]++;
        keyOff += off;
    }
    CHECK(members[1] == 3);
    for (int g = 2; g <= 5; g++) CHECK(members[g] == 2);
    CHECK(keyOff == 5);
    CHECK(!drumKeyInfo(Chip::MA3, 3, 36, &off, &group));
}

TEST_CASE("presets: what each preset is made of") {
    // MA-3 and MA-5: 4-op presets in FM16, 2-op in FM32 (and ALL64), the ROM bank 2-op
    for (Chip chip : {Chip::MA3, Chip::MA5}) {
        CHECK(presetKind(target(chip, 0), 124, 0, 2) == PresetKind::Fm4Op);  // the spec's "PCM" for program 2 is wrong
        CHECK(presetKind(target(chip, 1), 124, 0, 2) == PresetKind::Fm2Op);
        CHECK(presetKind(target(chip, 0), 124, 10, 2) == PresetKind::Fm2Op);
        CHECK(presetKind(target(chip, 0), 124, 3, 2) == PresetKind::Unknown);
    }
    CHECK(presetKind(target(Chip::MA5, 2), 124, 0, 0) == PresetKind::Fm2Op);
    CHECK(presetKind(target(Chip::MA2), 122, 0, 0) == PresetKind::Fm2Op);
    CHECK(presetKind(target(Chip::MA2), 122, 1, 0) == PresetKind::Fm4Op);
    CHECK(presetKind(target(Chip::MA2), 122, 2, 0) == PresetKind::Unknown);
    CHECK(drumKind(target(Chip::MA2), 0, 36) == PresetKind::Fm2Op);
    CHECK(drumKind(target(Chip::MA2), 1, 36) == PresetKind::Fm4Op);
    // drums: 21 keys of kits 0 and 10 are ROM waves, kit 1 is FM only
    int waves = 0;
    for (int k = 24; k <= 84; k++) {
        const PresetKind k0 = drumKind(target(Chip::MA3, 0), 0, k);
        if (k0 == PresetKind::Pcm) waves++;
        else CHECK(k0 == PresetKind::Fm4Op);
        CHECK(drumKind(target(Chip::MA3, 0), 10, k) == (k0 == PresetKind::Pcm ? PresetKind::Pcm : PresetKind::Fm2Op));
        CHECK(drumKind(target(Chip::MA3, 0), 1, k) == PresetKind::Fm4Op);
        CHECK(drumKind(target(Chip::MA5, 1), 1, k) == PresetKind::Fm2Op);
    }
    CHECK(waves == 21);
    CHECK(drumKind(target(Chip::MA3, 0), 0, 36) == PresetKind::Pcm);
    CHECK(drumKind(target(Chip::MA3, 0), 0, 37) == PresetKind::Fm4Op);
    CHECK(drumKind(target(Chip::MA3, 0), 0, 20) == PresetKind::Unknown);
    CHECK(drumKind(target(Chip::MA3, 0), 4, 36) == PresetKind::Unknown);

    // MA-7, as its manual lists them
    int counts[6] = {0}, romCounts[6] = {0};
    for (int p = 0; p < 128; p++) {
        counts[(int)presetKind(target(Chip::MA7), 124, 0, p)]++;
        romCounts[(int)presetKind(target(Chip::MA7), 124, 10, p)]++;
    }
    CHECK(counts[(int)PresetKind::Fm4Op] == 114);
    CHECK(counts[(int)PresetKind::Pcm] == 6);
    CHECK(counts[(int)PresetKind::PcmRam] == 5);
    CHECK(counts[(int)PresetKind::Noise] == 3);
    CHECK(romCounts[(int)PresetKind::Fm4Op] == 119);
    CHECK(romCounts[(int)PresetKind::PcmRam] == 0);
    CHECK(presetKind(target(Chip::MA7), 124, 0, 0) == PresetKind::Pcm);
    CHECK(presetKind(target(Chip::MA7), 124, 0, 45) == PresetKind::PcmRam);
    CHECK(presetKind(target(Chip::MA7), 124, 10, 45) == PresetKind::Fm4Op);
    CHECK(presetKind(target(Chip::MA7), 124, 0, 126) == PresetKind::Noise);
    CHECK(drumKind(target(Chip::MA7), 0, 30) == PresetKind::PcmRam);
    CHECK(drumKind(target(Chip::MA7), 10, 30) == PresetKind::Pcm);
    CHECK(drumKind(target(Chip::MA7), 0, 76) == PresetKind::PcmRam);
    CHECK(drumKind(target(Chip::MA7), 10, 76) == PresetKind::Fm4Op);
    CHECK(drumKind(target(Chip::MA7), 0, 53) == PresetKind::Fm4Op);
    CHECK(std::string(presetKindName(PresetKind::Fm4Op)) == "FM 4-op");
}

TEST_CASE("presets: General MIDI groups") {
    int next = 0;
    for (int g = 0; g < kGmGroupCount; g++) {
        const GmGroup& group = gmGroup(g);
        CHECK(group.first == next);
        CHECK(group.last == next + 7);
        next = group.last + 1;
        for (int p = group.first; p <= group.last; p++) CHECK(gmGroupOf(p) == g);
    }
    CHECK(next == 128);
    CHECK(std::string(gmGroup(0).name) == "Piano");
    CHECK(std::string(gmGroup(1).name) == "Chromatic Percussion");
    CHECK(std::string(gmGroup(9).name) == "Pipe");
    CHECK(std::string(gmGroup(15).name) == "Sound Effects");
    CHECK(gmGroupOf(-1) == -1);
    CHECK(gmGroupOf(128) == -1);
}

TEST_CASE("presets: the label of a channel's voice") {
    Song song = makeEmptySong(target(Chip::MA3));
    CHECK(voiceLabel(song, VoiceRef::preset(124, 0, 0)) == "GrandPno");
    CHECK(voiceLabel(song, VoiceRef::preset(124, 10, 127)) == "Gunshot");
    CHECK(voiceLabel(song, VoiceRef::preset(124, 3, 5)) == "E.Piano2");  // no voice defined there: the ROM voice
    CHECK(voiceLabel(song, VoiceRef::preset(124, 1, 0)) == "GrandPno");
    CHECK(voiceLabel(song, VoiceRef::preset(125, 0, 0)) == "Standard kit");
    CHECK(voiceLabel(song, VoiceRef::preset(125, 0, 10)) == "ROM kit");
    CHECK(voiceLabel(song, VoiceRef::preset(125, 0, 3)) == "Kit 3");
    Voice v = makeVoice(Chip::MA3, VoiceKind::Fm, 4);
    v.name = "My Bell";
    const int a = addVoice(song, v);
    v.name.clear();
    const int b = addVoice(song, v);
    CHECK(voiceLabel(song, VoiceRef::song(a)) == "My Bell");
    CHECK(voiceLabel(song, VoiceRef::song(b)) == "Voice 2");
    CHECK(voiceLabel(song, VoiceRef::song(8)) == "Voice 9");
    VoiceRef none;
    none.source = VoiceRef::Source::None;
    CHECK(voiceLabel(song, none).empty());
    Song m2 = makeEmptySong(target(Chip::MA2));
    CHECK(voiceLabel(m2, VoiceRef::preset(122, 0, 3)) == "HnkyTonk");
    CHECK(voiceLabel(m2, VoiceRef::preset(122, 4, 3)) == "Bank 122/4, program 3");
    CHECK(voiceLabel(m2, VoiceRef::preset(123, 0, 1)) == "Kit 4-op");
    CHECK(voiceLabel(m2, VoiceRef::preset(123, 0, 5)) == "Kit 5");
}

// The tables against Yamaha's own default voice lists, where the reference material is on this machine.
TEST_CASE("presets: the names and kinds agree with the authoring tools' default voice lists") {
    struct Expect {
        const char* file;
        Chip chip;
        int mode;
    };
    const Expect files[] = {{"DefMA3_16.vm3", Chip::MA3, 0}, {"DefMA3_32.vm3", Chip::MA3, 1}, {"DefMA5_16.vm5", Chip::MA5, 0}, {"DefMA5_32.vm5", Chip::MA5, 1}};
    int checked = 0;
    for (const Expect& e : files) {
        const std::vector<std::string> paths = voicetest::referenceFiles({e.file});
        if (paths.empty()) continue;
        voicetest::Bytes data;
        REQUIRE(voicetest::readAll(paths[0], &data));
        const voicefile::VoiceList list = voicefile::readVoiceList(ByteSpan(data));
        const Target t = target(e.chip, e.mode);
        int melody = 0, drums = 0;
        for (const voicefile::ListVoice& lv : list.voices) {
            const Voice& v = lv.voice;
            if (v.place.bankMsb == 0x7C && (v.place.bankLsb == 0 || v.place.bankLsb == 10)) {
                CAPTURE(e.file);
                CAPTURE(v.place.program);
                CHECK(v.name == presetName(e.chip, 124, v.place.bankLsb, v.place.program));
                if (v.place.bankLsb == 0) CHECK(presetKind(t, 124, 0, v.place.program) == (operatorCount(v) == 4 ? PresetKind::Fm4Op : PresetKind::Fm2Op));
                melody++;
            } else if (v.place.bankMsb == 0x7D && v.place.program <= 1 && v.place.key >= 24 && v.place.key <= 84) {
                CAPTURE(e.file);
                CAPTURE(v.place.key);
                CHECK(v.name == drumName(e.chip, v.place.program, v.place.key));
                const PresetKind k = drumKind(t, v.place.program, v.place.key);
                if (v.kind == VoiceKind::Wave) CHECK(k == PresetKind::Pcm);
                else CHECK(k == (operatorCount(v) == 4 ? PresetKind::Fm4Op : PresetKind::Fm2Op));
                drums++;
            }
        }
        CHECK(melody == 256);
        CHECK(drums == 2 * 61);
        checked++;
    }
    // fm_temp.vma: banks 0 and 1 hold the MA-2 presets, drum banks 10 and 11 the kits, key 13 + record
    const std::vector<std::string> ft = voicetest::referenceFiles({"fm_temp.vma"});
    if (!ft.empty()) {
        voicetest::Bytes data;
        REQUIRE(voicetest::readAll(ft[0], &data));
        const voicefile::VmaFmBank bank = voicefile::readVmaFm(ByteSpan(data));
        REQUIRE(bank.voices.size() == 2070);
        int drumRecord = 0, lastBank = -1;
        for (const voicefile::VmaFmVoice& r : bank.voices) {
            const Voice& v = r.voice;
            const int b = v.place.bankMsb;
            if (b != lastBank) drumRecord = 0;
            lastBank = b;
            if (b <= 1) {
                CHECK(v.name == presetName(Chip::MA2, 122, b, v.place.program));
                CHECK(operatorCount(v) == (b == 0 ? 2 : 4));
            } else if (b == 11) {
                const int key = 13 + drumRecord;
                if (key >= 24 && key <= 84) {
                    CHECK(v.name == drumName(Chip::MA2, 1, key));
                    CHECK(operatorCount(v) == 4);
                }
            }
            if (b >= 10) drumRecord++;
        }
        checked++;
    }
    const std::vector<std::string> m7 = voicetest::referenceFiles({"default.m7p"});
    if (!m7.empty()) {
        voicetest::Bytes data;
        REQUIRE(voicetest::readAll(m7[0], &data));
        const std::vector<voicefile::M7pVoice> voices = voicefile::m7pVoices(voicefile::readM7p(ByteSpan(data)));
        REQUIRE(voices.size() >= 128);
        for (int p = 0; p < 128; p++) CHECK(voices[(std::size_t)p].voice.name == presetName(Chip::MA7, 124, 0, p));
        checked++;
    }
    if (checked == 0) MESSAGE("no default voice lists found; test skipped");
}

TEST_CASE("presets: the built-in waves have names") {
    CHECK(romWaveCount(Chip::MA3) == 7);
    CHECK(romWaveCount(Chip::MA5) == 7);
    CHECK(romWaveCount(Chip::MA7) == 29);
    CHECK(romWaveCount(Chip::MA2) == 0);
    CHECK(std::string(romWaveName(Chip::MA5, 0)) == "Kick");
    CHECK(std::string(romWaveName(Chip::MA3, 6)) == "Crash");
    CHECK(std::string(romWaveName(Chip::MA3, 7)).empty());
    CHECK(std::string(romWaveName(Chip::MA7, 28)) == "Strings C5");
    CHECK(std::string(romWaveName(Chip::MA7, 29)).empty());
    CHECK(std::string(romWaveName(Chip::MA7, -1)).empty());
}
