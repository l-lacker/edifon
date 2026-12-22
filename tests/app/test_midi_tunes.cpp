// MIDI tunes in the workstation: the list of instruments and what choosing one does, the file handed to the synthesizer,
// and other files as MIDI tunes.
#include "doctest.h"

#include <algorithm>
#include <cstdlib>
#include <string>
#include <vector>

#include "app/app.h"
#include "app/files.h"
#include "app/files_midi.h"
#include "app/files_ringtone.h"
#include "app/player_compile.h"
#include "app/settings.h"
#include "app/windows/instruments/instrument_model.h"
#include "core/convert/fit.h"
#include "core/convert/midi_file.h"
#include "core/smf/smf.h"
#include "engine/synth_core.h"
#include "platform/time.h"

using namespace edifon;
using namespace edifon::app;
using instruments::Row;

namespace {

std::vector<engine::BankPreset> shelf() {
    std::vector<engine::BankPreset> out;
    auto add = [&](int bank, int program, const char* name) {
        engine::BankPreset p;
        p.bank = bank;
        p.program = program;
        p.name = name;
        out.push_back(p);
    };
    add(0, 0, "Grand Piano");
    add(8, 0, "Wide Piano");
    add(120, 0, "Standard, for GM2");  // a kit, not a variation of the piano
    add(0, 1, "Bright Grand");
    add(128, 0, "Standard");
    add(128, 57, "Marching");
    return out;
}

core::Song midiDemo() { return core::fitSong(makeDemoSong(), core::Target::midi()).song; }

}  // namespace

TEST_CASE("instruments: families, their instruments, and the variations of the bank") {
    bool open[16] = {};
    std::vector<Row> rows = instruments::rows(shelf(), false, "", open);
    CHECK(rows.size() == 16);  // the families alone
    open[0] = true;
    rows = instruments::rows(shelf(), false, "", open);
    REQUIRE(rows.size() == 16 + 8 + 1);
    CHECK(rows[0].type == Row::Type::Family);
    CHECK(rows[1].name == "Acoustic Grand Piano");
    CHECK_FALSE(rows[1].missing);
    CHECK(rows[2].type == Row::Type::Variation);
    CHECK(rows[2].bank == 8);
    CHECK(rows[4].missing);  // the bank has no program 2
    // a search opens what matches, whatever is open
    open[0] = false;
    rows = instruments::rows(shelf(), false, "WIDE", open);
    REQUIRE(rows.size() == 2);
    CHECK(rows[1].name == "Wide Piano");
    // without a bank the list is General MIDI's and nothing is said to be missing
    open[0] = true;
    rows = instruments::rows({}, false, "", open);
    REQUIRE(rows.size() == 24);
    CHECK_FALSE(rows[3].missing);
}

TEST_CASE("instruments: drum kits, those of the bank too") {
    const bool open[16] = {};
    const std::vector<Row> rows = instruments::rows(shelf(), true, "", open);
    REQUIRE(rows.size() > 2);
    CHECK(rows[0].program == 0);
    CHECK_FALSE(rows[0].missing);
    CHECK(std::any_of(rows.begin(), rows.end(), [](const Row& r) { return r.program == 57 && r.name == "Marching"; }));
}

TEST_CASE("instruments: a chosen row is where the system of the tune looks for it") {
    for (const core::MidiSystem system : {core::MidiSystem::None, core::MidiSystem::Gs, core::MidiSystem::Xg, core::MidiSystem::Gm2}) {
        Row r;
        r.type = Row::Type::Variation;
        r.bank = 8;
        r.program = 5;
        int bank = -1, program = -1;
        instruments::placeOf(instruments::voiceOf(r, system), system, &bank, &program);
        CHECK(bank == 8);
        CHECK(program == 5);
    }
    core::Song song = midiDemo();
    song.midiSystem = core::MidiSystem::Gm;
    Row plain;
    plain.program = 40;
    CHECK_FALSE(instruments::give(&song, 0, plain));
    CHECK(song.midiSystem == core::MidiSystem::Gm);
    CHECK(song.channels[0].voice.program == 40);
    Row variation;
    variation.type = Row::Type::Variation;
    variation.bank = 8;
    variation.program = 0;
    CHECK(instruments::give(&song, 0, variation));  // plain General MIDI knows no variations
    CHECK(song.midiSystem == core::MidiSystem::Gs);
    CHECK_FALSE(instruments::give(&song, 99, plain));
}

TEST_CASE("player compile: a MIDI tune is handed to the synthesizer whole") {
    const core::Song song = midiDemo();
    const PlaybackProgram p = compileForPlayback(song, true, 0, 960, true, false, true);
    CHECK(p.synth);
    CHECK_FALSE(p.ma7);
    CHECK(p.kind == engine::FileKind::Midi);
    CHECK(p.fromTick == 0);
    CHECK(p.startTick == 960);
    CHECK(p.fallback.empty());
    core::Findings f;
    core::smf::read(core::ByteSpan(p.bytes), &f);
    CHECK_FALSE(f.hasErrors());
    CHECK_FALSE(compileForPlayback(makeDemoSong(), true, 0).synth);
}

TEST_CASE("files as MIDI: a MIDI file stays as it is, a ringtone and an RTTTL melody become one") {
    core::Findings f;
    const std::vector<std::uint8_t> midi = core::writeMidiFile(midiDemo(), core::MidiFileOptions(), &f);
    REQUIRE_FALSE(midi.empty());
    std::vector<std::uint8_t> out;
    std::string why;
    CHECK(midiFileOf(midi, "a.mid", &out, &why));
    CHECK(out == midi);

    const std::string text = "Demo:d=4,o=5,b=120:c,e,g,2c6";
    const std::vector<std::uint8_t> rtttl(text.begin(), text.end());
    CHECK(midiFileOf(rtttl, "a.rtttl", &out, &why));
    REQUIRE(out.size() > 4);
    CHECK(out[0] == 'M');
    core::Song song;
    REQUIRE(readAsMidi(rtttl, &song, &f));
    CHECK(song.target.isMidi());
    CHECK(song.info.title == "Demo");

    std::vector<std::uint8_t> mmf;
    core::Findings g;
    REQUIRE(writeRingtone(makeDemoSong(), &mmf, &g));
    REQUIRE(readAsMidi(mmf, &song, &g));
    CHECK(song.target.isMidi());
    CHECK(midiFileOf(mmf, "a.mmf", &out, &why));

    const std::vector<std::uint8_t> nothing = {1, 2, 3, 4};
    CHECK_FALSE(midiFileOf(nothing, "a.bin", &out, &why));
    CHECK_FALSE(why.empty());
}

TEST_CASE("settings: the synthesizer starts dry, with the chorus on and at full volume") {
    const Settings s;
    CHECK(s.newTuneChip == 0);
    CHECK_FALSE(s.synthReverb);
    CHECK(s.synthChorus);
    CHECK(s.synthVolume == 100);
    CHECK(s.soundBank.empty());
}

TEST_CASE("player: a MIDI tune and its keys sound on the null device without any engine host") {
    if (engine::findSoundBank().empty()) {
        MESSAGE("no sound bank beside the tests; player test skipped");
        return;
    }
    App& a = edifon::app::app();
    Player& p = a.player;
    p.setDeviceOverride("null:0");
    const Settings before = settings();
    settings() = Settings();
    a.doc.reset(midiDemo(), std::string());
    a.haveDocument = true;
    a.view.songMode = true;
    a.view.pattern = 0;
    auto waitFor = [&](auto cond) {
        const std::int64_t end = platform::monotonicMillis() + 20000;
        while (!cond() && platform::monotonicMillis() < end) {
            p.advance(a.doc.song(), a.view.songMode, a.view.pattern, 0.016);
            platform::sleepMs(2);
        }
        return cond();
    };
    p.resetStats();
    p.noteOn(0, 60, 100);
    CHECK(waitFor([&] { return p.stats().loudFrames > 0; }));
    p.noteOff(0, 60);
    p.allNotesOff();
    p.play();
    CHECK(waitFor([&] { return p.meters().voices > 0; }));
    CHECK(p.playing());
    // the volume and the effects of the settings act on what plays
    settings().synthReverb = true;
    settings().synthVolume = 60;
    p.soundSettingsChanged();
    CHECK(waitFor([&] { return p.meters().voices > 0 && p.playing(); }));
    p.stop();
    CHECK(waitFor([&] { return !p.playing(); }));
    settings() = before;
    p.shutdown();
}
