// The player: what it compiles, where it says the listener is, when it compiles again, how the meters move; and,
// with the engines present, a short run through real hosts on the null sound device (no sound reaches a speaker).
#include "doctest.h"

#include <cmath>
#include <cstdio>
#include <functional>
#include <string>

#include "app/app.h"
#include "app/files.h"
#include "app/player_clock.h"
#include "app/default_voices.h"
#include "app/files_ringtone.h"
#include "app/player_compile.h"
#include "core/convert/smf_import.h"
#include "core/model/edit.h"
#include "core/smf/smf.h"
#include "engine/locate.h"
#include "platform/file.h"
#include "platform/time.h"

using namespace edifon;
using namespace edifon::app;

namespace {

int channelsWithNotes(const PlaybackProgram& p) {
    core::Findings f;
    const core::smf::File file = core::smf::read(core::ByteSpan(p.bytes), &f);
    int n = 0;
    for (const core::smf::Track& t : file.tracks) {
        bool notes = false;
        for (const core::smf::Event& e : t.events) notes = notes || (e.isChannel() && (e.status & 0xF0) == 0x90);
        n += notes ? 1 : 0;
    }
    return n;
}

}  // namespace

TEST_CASE("player compile: pattern or song, mute and solo") {  // as MIDI, whose tracks are easy to count
    core::Song song = makeDemoSong();  // four channels play: 0, 1, 2 and the drums on 9
    PlaybackProgram p = compileForPlayback(song, false, 0, 0, false);
    CHECK(p.kind == engine::FileKind::Midi);
    CHECK(p.length == core::patternLength(song, 0));
    CHECK(channelsWithNotes(p) == 4);
    CHECK(p.notes > 0);
    CHECK_FALSE(p.ma7);

    song.channels[1].muted = true;
    p = compileForPlayback(song, false, 0, 0, false);
    CHECK(channelsWithNotes(p) == 3);

    song.channels[2].solo = true;
    p = compileForPlayback(song, false, 0, 0, false);
    CHECK(channelsWithNotes(p) == 1);
    song.channels[1].solo = true;  // muted and soloed: the mute wins
    p = compileForPlayback(song, false, 0, 0, false);
    CHECK(channelsWithNotes(p) == 1);

    // song mode: the whole playlist; two clips of the pattern one after the other play twice as long
    song = makeDemoSong();
    const core::Tick len = core::patternLength(song, 0);
    core::Clip second = song.playlist[0];
    second.start = len;
    song.playlist.push_back(second);
    p = compileForPlayback(song, true, 0, 0, false);
    CHECK(p.length == 2 * len);
    const PlaybackProgram pattern = compileForPlayback(song, false, 0, 0, false);
    CHECK(p.notes == 2 * pattern.notes);

    song.target.chip = core::Chip::MA7;
    CHECK(compileForPlayback(song, true, 0, 0, false).ma7);
}

TEST_CASE("player compile: a song cut at a tick starts there with the tempo in force") {
    core::Song song = makeDemoSong();
    const core::Tick q = core::kTicksPerQuarter;
    song.time.setTempoBpm(0, 120.0);
    song.time.setTempoBpm(4 * q, 60.0);
    const core::Song cut = songStartingAt(songAsPlayed(song, false, 0), 4 * q);
    REQUIRE(cut.playlist.size() == 1);
    CHECK(cut.playlist[0].start == 0);
    CHECK(cut.playlist[0].offset == 4 * q);
    CHECK(cut.time.bpmAt(0) == doctest::Approx(60.0));
    const PlaybackProgram full = compileForPlayback(song, false, 0);
    const PlaybackProgram half = compileForPlayback(song, false, 0, 4 * q);
    CHECK(half.fromTick == 4 * q);
    CHECK(half.notes < full.notes);
    CHECK(half.notes > 0);
    // a cut beyond the end plays from the start
    CHECK(compileForPlayback(song, false, 0, 100 * q).fromTick == 0);
}

TEST_CASE("player compile: the part between the markers, a marked loop, and starts outside them") {
    const core::Tick q = core::kTicksPerQuarter;
    core::Song song = makeDemoSong();
    core::Clip clip = song.playlist[0];
    song.playlist.assign(1, clip);
    clip.start = core::patternLength(song, 0);
    song.playlist.push_back(clip);  // the pattern twice
    const core::Tick whole = core::songLength(song), part = whole / 2;
    song.markers.start = 2 * q;
    song.markers.stop = 6 * q;
    auto at = [&](core::Tick from, bool loop, bool seeks) { return compileForPlayback(song, true, 0, from, true, loop, seeks); };
    // a host that seeks gets the whole range, and is told where in it to begin
    PlaybackProgram p = at(-1, false, true);
    CHECK(p.fromTick == 2 * q);
    CHECK(p.startTick == 2 * q);
    CHECK(p.length == 6 * q);
    CHECK_FALSE(p.restarts);
    p = at(4 * q, false, true);
    CHECK(p.fromTick == 2 * q);
    CHECK(p.startTick == 4 * q);
    CHECK_FALSE(p.restarts);
    // one that does not gets a file that begins there
    p = at(4 * q, false, false);
    CHECK(p.fromTick == 4 * q);
    CHECK(p.length == 6 * q);
    CHECK(p.restarts);
    CHECK(p.loopTick == 2 * q);
    // before the range it plays into it, after it to the end
    p = at(0, false, true);
    CHECK(p.fromTick == 0);
    CHECK(p.length == 6 * q);
    CHECK(p.restarts);
    p = at(7 * q, false, true);
    CHECK(p.fromTick == 7 * q);
    CHECK(p.length == whole);
    // a marked loop, with the loop switch on only; after its end it is the loop that plays
    song.markers.loopStart = part + q;
    song.markers.loopEnd = part + 3 * q;
    CHECK(at(-1, false, true).startTick == 2 * q);
    for (const core::Tick from : {(core::Tick)-1, part + 3 * q}) {
        p = at(from, true, true);
        CHECK(p.fromTick == part + q);
        CHECK(p.startTick == part + q);
        CHECK(p.length == part + 3 * q);
        CHECK_FALSE(p.restarts);
    }
    // in the pattern, whose first clip begins at 0, a loop in the second clip does not lie; one in the first does
    CHECK(compileForPlayback(song, false, 0, -1, true, true, true).length == part);
    song.markers.loopStart = q;
    song.markers.loopEnd = 2 * q;
    p = compileForPlayback(song, false, 0, -1, true, true, true);
    CHECK(p.startTick == q);
    CHECK(p.length == 2 * q);
    // MIDI has no markers: the file is cut to the range
    p = compileForPlayback(song, true, 0, -1, false, false, true);
    CHECK(core::songLength(core::importSmf(core::smf::read(core::ByteSpan(p.bytes)))) <= 4 * q + 4 * q);
    CHECK(p.fromTick == 2 * q);
}

TEST_CASE("player position: never ahead of the sound, never backwards, except at a loop") {
    PositionClock c;
    c.setLatency(40.0);
    c.reset(1000.0);
    CHECK(c.positionMs(0.0) == doctest::Approx(1000.0));
    // the first block of the new start: position 1010 after it, so 1000 when it began; heard 40 ms later
    c.onStatus(5, 1010.0, 100.0);
    CHECK(c.positionMs(100.0) == doctest::Approx(1000.0));  // never before the start
    double last = 0.0;
    double t = 100.0;
    double pos = 1010.0;
    std::uint32_t block = 5;
    unsigned seed = 7;
    for (int i = 0; i < 2000; i++) {
        seed = seed * 1103515245u + 12345u;
        t += (seed >> 16) % 7;  // frames come irregularly
        if ((seed >> 8) % 3 == 0) {
            pos += 10.0;
            c.onStatus(++block, pos, t);
        }
        const double p = c.positionMs(t);
        CHECK(p >= last);
        // not past the end of the block being heard less the latency; held at the start until that is reached
        CHECK(p <= (pos - 40.0 > 1000.0 ? pos - 40.0 : 1000.0) + 1e-9);
        last = p;
    }
    // the sequence starts again: the position may go back
    c.onStatus(++block, 10.0, t + 10.0);
    CHECK(c.positionMs(t + 10.0) < 100.0);
}

TEST_CASE("player position: a device that takes several blocks at once, and a short loop") {
    PositionClock c;
    c.setLatency(0.0);
    c.reset(0.0);
    double t = 0.0, pos = 0.0, last = 0.0;
    std::uint32_t block = 0;
    for (int i = 0; i < 20; i++) {  // four blocks every 40 ms: the position moves on smoothly in between
        pos += 40.0;
        block += 4;
        c.onStatus(block, pos, t);
        for (int k = 0; k < 4; k++) {
            const double p = c.positionMs(t + k * 10.0);
            CHECK(p >= last);
            CHECK(p <= pos - 10.0 + 40.0 + 1e-9);
            last = p;
        }
        t += 40.0;
    }
    CHECK(c.positionMs(t) > 700.0);
    // a loop of 150 ms starts again: the position goes back
    c.onStatus(block + 4, 40.0, t);
    CHECK(c.positionMs(t) < 100.0);
}

TEST_CASE("player recompile: after a still moment, at once when a drag ends, never during one") {
    RecompileGate g(250.0);
    g.compiled(1);
    CHECK_FALSE(g.update(1, false, 0.0));
    CHECK_FALSE(g.update(2, false, 10.0));
    CHECK_FALSE(g.update(3, false, 100.0));  // still changing
    CHECK_FALSE(g.update(3, false, 300.0));
    CHECK(g.update(3, false, 351.0));         // 250 ms after the last change
    g.compiled(3);
    CHECK_FALSE(g.update(3, false, 400.0));
    // a drag: sixty changes a second, none compiled, one at its end
    int compiles = 0;
    for (int i = 0; i < 120; i++)
        if (g.update(4 + (std::uint64_t)i, true, 1000.0 + i * 16.0)) compiles++;
    CHECK(compiles == 0);
    CHECK(g.update(123, false, 3000.0));
    g.compiled(123);
    CHECK_FALSE(g.update(123, false, 3016.0));
}

TEST_CASE("player meters: rise at once, fall back, hold a clip for a second") {
    LevelMeter m;
    m.update(0.8, false, 0.016);
    CHECK(m.level() == doctest::Approx(0.8f));
    m.update(0.0, false, 0.5);
    CHECK(m.level() < 0.3f);
    CHECK(m.level() > 0.2f);  // 10 dB down after half a second
    m.update(1.0, true, 0.016);
    CHECK(m.clipped());
    m.update(0.1, false, 0.5);
    CHECK(m.clipped());
    m.update(0.1, false, 0.6);
    CHECK_FALSE(m.clipped());
}

TEST_CASE("player metronome: a beat each quarter in 4/4, the bars accented; the meter map decides") {
    core::Song song = makeDemoSong();
    song.time.setTempoBpm(0, 120.0);
    const core::Tick q = core::kTicksPerQuarter;
    const std::vector<Beat> beats = beatsOf(song, 8 * q);
    REQUIRE(beats.size() == 8);
    CHECK(beats[0].accent);
    CHECK_FALSE(beats[1].accent);
    CHECK(beats[4].accent);
    CHECK(beats[1].ms == doctest::Approx(500.0));
    CHECK(beats[7].ms == doctest::Approx(3500.0));
    song.time.setMeter(0, 3, 4);
    const std::vector<Beat> waltz = beatsOf(song, 6 * q);
    REQUIRE(waltz.size() == 6);
    CHECK(waltz[3].accent);
    CHECK_FALSE(waltz[4].accent);
    song.time.setMeter(0, 6, 8);  // a beat is an eighth
    CHECK(beatsOf(song, 3 * q).size() == 6);
}

TEST_CASE("player: a recorded sound is heard once, followed, and ends by itself") {
    App& a = edifon::app::app();
    Player& p = a.player;
    p.setDeviceOverride("null:0");
    core::audio::Sound tone;  // 0.4 s of 440 Hz, mono, at a rate the device does not have
    tone.rate = 22050;
    tone.channels = 1;
    for (int i = 0; i < 8820; i++) tone.samples.push_back((std::int16_t)(8000.0 * std::sin(2.0 * 3.14159265 * 440.0 * i / 22050.0)));
    p.resetStats();
    p.previewSound(tone);
    CHECK(p.soundPreviewPlaying());
    CHECK(p.previewing());
    std::size_t seen = 0;
    bool moved = false;
    const std::int64_t end = platform::monotonicMillis() + 10000;
    while (p.soundPreviewPlaying() && platform::monotonicMillis() < end) {
        p.advance(a.doc.song(), false, 0, 0.016);
        if (!p.soundPreviewPlaying()) break;
        const std::size_t now = p.soundPreviewFrames();
        CHECK(now >= seen);  // never backwards
        CHECK(now <= tone.frames());
        moved = moved || (now > 0 && now < tone.frames());
        seen = now;
        platform::sleepMs(5);
    }
    CHECK_FALSE(p.soundPreviewPlaying());
    CHECK(moved);
    CHECK(p.stats().loudFrames > 10000);  // about 19000 frames at 48 kHz
    // stopPreview ends it early
    p.previewSound(tone);
    p.stopPreview();
    CHECK_FALSE(p.soundPreviewPlaying());
    CHECK(p.soundPreviewFrames() == 0);
    p.shutdown();
}

TEST_CASE("player compile: SMAF, MIDI with a reason when it cannot be") {
    const core::Song song = makeDemoSong();
    const PlaybackProgram p = compileForPlayback(song, false, 0);
    CHECK(p.kind == engine::FileKind::Smaf);
    CHECK(engine::detectFileKind(core::ByteSpan(p.bytes)) == engine::FileKind::Smaf);
    std::size_t bytes = 0;
    std::string why;
    CHECK(savedSize(song, &bytes, &why));
    CHECK(bytes > 100);
    // muted and soloed channels leave the file, as they leave the MIDI file
    core::Song quiet = song;
    for (core::Channel& c : quiet.channels) c.muted = true;
    const PlaybackProgram q = compileForPlayback(quiet, false, 0);
    CHECK(q.kind == engine::FileKind::Smaf);
    CHECK(q.bytes.size() < p.bytes.size());
    CHECK(q.length == p.length);
    // a target the SMAF writer refuses (MA-1 is only ever saved unchanged): MIDI, and why
    core::Song old = song;
    old.target.chip = core::Chip::MA1;
    const PlaybackProgram m = compileForPlayback(old, false, 0);
    CHECK(m.kind == engine::FileKind::Midi);
    CHECK_FALSE(m.fallback.empty());
}

TEST_CASE("player compile: an MA-2 tune plays as the file it is saved as") {
    core::Target t;
    t.chip = core::Chip::MA2;
    if (defaultVoiceSet(t)->empty()) {
        MESSAGE("no MA-2 voice list in the voices folder: the tune plays as MIDI");
        return;
    }
    core::Song s = core::makeEmptySong(t);
    for (int key : {60, 64, 67}) {
        core::Note n;
        n.length = 480;
        n.key = (std::uint8_t)key;
        core::addNote(core::editPart(s, 0, 0), n);
    }
    const PlaybackProgram p = compileForPlayback(s, true, 0);
    CHECK(p.kind == engine::FileKind::Smaf);
    std::vector<std::uint8_t> saved;
    CHECK(writeRingtone(s, &saved, nullptr, nullptr, -1));
    CHECK(saved == p.bytes);
    CHECK_FALSE(liveVoice(s, 0, 0, 60, 0).voice.empty());  // its keys too
}

TEST_CASE("player: without a sound device, play stops at once and says why") {
    App& a = edifon::app::app();
    Player& p = a.player;
    a.doc.reset(makeDemoSong(), std::string());
    a.haveDocument = true;
    a.view.songMode = false;
    p.setDeviceOverride("nothing:0");  // not a device id: refused before any sound backend is touched
    p.play();
    Problem problem;
    bool told = false;
    const std::int64_t end = platform::monotonicMillis() + 5000;
    while ((p.playing() || !told) && platform::monotonicMillis() < end) {
        p.advance(a.doc.song(), false, 0, 0.016);
        told = told || p.takeProblem(&problem);
        platform::sleepMs(5);
    }
    CHECK_FALSE(p.playing());
    CHECK(told);
    CHECK_FALSE(p.statusLine().empty());
    p.shutdown();
    p.setDeviceOverride("null:0");
    a.haveDocument = false;
}

TEST_CASE("player: the demo song through engine hosts on the null device") {
    if (engine::findEngineFolder(engine::Chip::Ma5).empty() || !platform::fileExists(engine::hostExecutable())) {
        MESSAGE("the MA-5 engine or edifon-engine.exe is not beside the tests; player test skipped");
        return;
    }
    App& a = edifon::app::app();
    Player& p = a.player;
    p.setDeviceOverride("null:0");
    a.doc.reset(makeDemoSong(), std::string());
    a.haveDocument = true;
    a.view.songMode = false;
    a.view.pattern = 0;
    auto frames = [&](int ms) {
        const std::int64_t end = platform::monotonicMillis() + ms;
        while (platform::monotonicMillis() < end) {
            p.advance(a.doc.song(), a.view.songMode, a.view.pattern, 0.016);
            platform::sleepMs(5);
        }
    };
    // runs frames until cond holds or timeoutMs passes; the hosts start in the background, which can take a while
    // in a debug build on a busy machine
    auto waitFor = [&](const std::function<bool()>& cond, int timeoutMs) {
        const std::int64_t end = platform::monotonicMillis() + timeoutMs;
        while (!cond() && platform::monotonicMillis() < end) {
            p.advance(a.doc.song(), a.view.songMode, a.view.pattern, 0.016);
            platform::sleepMs(2);
        }
        return cond();
    };
    // a key, before anything plays: the live host
    p.resetStats();
    const std::int64_t keyAt = platform::monotonicMicros();
    p.noteOn(0, 72, 100);
    double keyMs = -1.0;
    for (int i = 0; i < 4000 && keyMs < 0.0; i++) {
        p.advance(a.doc.song(), false, 0, 0.0);
        if (p.stats().loudFrames > 0) keyMs = (platform::monotonicMicros() - keyAt) / 1000.0;
        platform::sleepMs(1);
    }
    p.noteOff(0, 72);
    // the same again: the hosts and the device are up now
    frames(600);
    p.resetStats();
    const std::int64_t key2At = platform::monotonicMicros();
    p.noteOn(0, 74, 100);
    double key2Ms = -1.0;
    for (int i = 0; i < 2000 && key2Ms < 0.0; i++) {
        p.advance(a.doc.song(), false, 0, 0.0);
        if (p.stats().loudFrames > 0) key2Ms = (platform::monotonicMicros() - key2At) / 1000.0;
        platform::sleepMs(1);
    }
    p.noteOff(0, 74);
    p.allNotesOff();
    frames(400);

    // play the pattern for a second
    p.resetStats();
    p.play();
    CHECK(p.playing());
    // conditions are waited for with generous deadlines, never checked after a fixed time: on a busy machine the
    // device thread and the hosts may be late by hundreds of milliseconds
    REQUIRE(waitFor([&] { return p.position() > 0; }, 15000));
    const core::Tick early = p.position();
    CHECK(waitFor([&] { return p.position() != early; }, 10000));
    CHECK(waitFor([&] { return p.stats().loudFrames > 10000; }, 10000));
    CHECK(waitFor([&] { return p.meters().voices > 0; }, 10000));
    CHECK(p.meters().voicesMax > 0);
    const Player::Stats s1 = p.stats();
    // the longest stretch of near silence in the tune itself, to compare the edits with
    p.resetStats();
    frames(2000);
    const Player::Stats plain = p.stats();

    // edits while playing: the sound changes without a stop
    p.resetStats();
    a.doc.edit("Change tempo", [](core::Song& s) { s.time.setTempoBpm(0, 140.0); });
    CHECK(waitFor([&] { return p.stats().recompiles >= 1 && p.stats().lastSwitchMs > 0.0; }, 15000));
    frames(1000);
    CHECK(waitFor([&] { return p.stats().loudFrames > 10000; }, 10000));
    const Player::Stats s2 = p.stats();
    CHECK(p.playing());
    p.resetStats();
    const double firstSwitch = p.stats().lastSwitchMs;
    a.doc.edit("Change tempo", [](core::Song& s) { s.time.setTempoBpm(0, 120.0); });
    CHECK(waitFor([&] { return p.stats().recompiles >= 2 && p.stats().lastSwitchMs != firstSwitch; }, 15000));
    frames(1000);
    const Player::Stats s3 = p.stats();

    // the position for recording: at least the frame's, moving on between frames
    {
        const core::Tick framePos = p.position();
        CHECK(p.positionNow() >= framePos);
        CHECK(p.positionAt(platform::monotonicMicros() - 1000000) <= p.positionNow());
    }
    // the metronome: clicks while the tune plays, the first beat of each bar accented
    p.resetStats();
    p.setMetronome(true);
    CHECK(waitFor([&] { return p.stats().clicks >= 6 && p.stats().accents >= 1; }, 15000));
    p.setMetronome(false);
    frames(100);
    p.resetStats();
    frames(1200);
    CHECK(p.stats().clicks == 0);

    // the size of the file
    CHECK(waitFor([&] { return p.fileSize().known && p.fileSize().current; }, 10000));
    CHECK(p.fileSize().bytes > 100);

    // a seek while playing
    p.seek(core::kTicksPerQuarter * 4);
    CHECK(p.position() >= core::kTicksPerQuarter * 4);
    CHECK(waitFor([&] { return p.position() > core::kTicksPerQuarter * 4; }, 15000));

    p.stop();
    CHECK_FALSE(p.playing());
    CHECK(p.position() == core::kTicksPerQuarter * 4);  // back to where play was last started
    p.stop();
    CHECK(p.position() == 0);
    // a bar of count-in before the tune: four clicks at 120 in 4/4, the position held at the start for 2 s
    {
        p.resetStats();
        const std::int64_t countAt = platform::monotonicMillis();
        p.playCountIn(1);
        CHECK(p.playing());
        CHECK(waitFor([&] { return p.position() > 0; }, 15000));
        const std::int64_t countMs = platform::monotonicMillis() - countAt;
        CHECK(countMs >= 1900);  // never sooner than the bar; later on a busy machine is fine
        CHECK(p.stats().clicks >= 4);
        CHECK(p.stats().accents >= 1);
        p.stop();
        p.stop();
        char text[120];
        std::snprintf(text, sizeof text, "count-in of one bar at 120: the tune moved after %d ms", (int)countMs);
        MESSAGE(text);
    }
    // play again, the hosts running: the delay of a press of Play
    frames(300);
    p.play();
    CHECK(waitFor([&] { return p.position() > 0; }, 15000));
    const double playAgainMs = p.stats().lastStartMs;
    p.stop();
    p.stop();
    char text[700];
    std::snprintf(text, sizeof text,
                  "first key heard (incl. starting the live host and the device) %.0f ms; a key with everything running %.0f ms; "
                  "play to the first block taken %.0f ms (first play, the host starts), %.0f ms (hosts running); edit to new sound ready %.0f ms, again %.0f ms "
                  "(plus the 250 ms still time); longest near silence in 2 s: playing on %u frames, around an edit %u and %u frames",
                  keyMs, key2Ms, s1.lastStartMs, playAgainMs, s2.lastSwitchMs, s3.lastSwitchMs, plain.longestSilenceFrames, s2.longestSilenceFrames,
                  s3.longestSilenceFrames);
    MESSAGE(text);

    // an MA-7 target plays through the MA-7 engine, which cannot seek in a MIDI file: the player cuts the file instead
    if (!engine::findEngineFolder(engine::Chip::Ma7).empty()) {
        a.doc.edit("Change chip", [](core::Song& s) { s.target.chip = core::Chip::MA7; });
        p.resetStats();
        p.seek(core::kTicksPerQuarter * 2);
        p.play();
        REQUIRE(waitFor([&] { return p.position() > core::kTicksPerQuarter * 2; }, 15000));
        p.resetStats();
        CHECK(waitFor([&] { return p.stats().loudFrames > 10000; }, 10000));
        CHECK(p.playing());
        p.resetStats();
        a.doc.edit("Change tempo", [](core::Song& s) { s.time.setTempoBpm(0, 100.0); });
        frames(1500);
        CHECK(waitFor([&] { return p.stats().loudFrames > 10000; }, 10000));
        const Player::Stats s7 = p.stats();
        char text7[200];
        std::snprintf(text7, sizeof text7, "MA-7: edit to new sound ready %.0f ms; longest near silence around it %u frames", s7.lastSwitchMs, s7.longestSilenceFrames);
        MESSAGE(text7);
        p.stop();
    }
    p.shutdown();
    a.haveDocument = false;
}

TEST_CASE("player: a start after the tune's stop marker plays to the end, and a loop then begins at the start marker") {
    if (engine::findEngineFolder(engine::Chip::Ma5).empty() || !platform::fileExists(engine::hostExecutable())) {
        MESSAGE("the MA-5 engine or edifon-engine.exe is not beside the tests; player test skipped");
        return;
    }
    App& a = edifon::app::app();
    Player& p = a.player;
    p.setDeviceOverride("null:0");
    core::Song song = makeDemoSong();
    song.markers.stop = core::songLength(song) / 2;
    const core::Tick length = core::songLength(song);
    a.doc.reset(song, std::string());
    a.haveDocument = true;
    a.view.songMode = true;
    a.view.loop = true;
    p.stop();
    p.seek(length * 3 / 4);
    p.play();
    const std::int64_t end = platform::monotonicMillis() + 15000;
    bool atStart = false;
    while (!atStart && p.playing() && platform::monotonicMillis() < end) {
        p.advance(a.doc.song(), true, 0, 0.016);
        atStart = p.stats().lastStartMs > 0.0 && p.position() > 0 && p.position() < length / 2;
        platform::sleepMs(2);
    }
    Problem problem;
    const bool failed = p.takeProblem(&problem);
    INFO(problem.title << " " << problem.details << " at tick " << p.position() << " of " << length << ", started " << p.stats().lastStartMs);
    CHECK_FALSE(failed);
    CHECK(atStart);
    p.shutdown();
    a.view.songMode = false;
    a.view.loop = false;
}

TEST_CASE("player: the start marker, and a marked loop that repeats, on both engines") {
    if (engine::findEngineFolder(engine::Chip::Ma5).empty() || !platform::fileExists(engine::hostExecutable())) {
        MESSAGE("the MA-5 engine or edifon-engine.exe is not beside the tests; player test skipped");
        return;
    }
    App& a = edifon::app::app();
    Player& p = a.player;
    p.setDeviceOverride("null:0");
    const core::Tick q = core::kTicksPerQuarter;
    for (const core::Chip chip : {core::Chip::MA3, core::Chip::MA7}) {
        if (chip == core::Chip::MA7 && engine::findEngineFolder(engine::Chip::Ma7).empty()) continue;
        CAPTURE((int)chip);
        core::Song song = makeDemoSong();
        song.target.chip = chip;
        song.markers.start = 2 * q;
        a.doc.reset(song, std::string());
        a.haveDocument = true;
        a.view.songMode = true;
        a.view.loop = false;
        p.reset();
        CHECK(p.position() == 2 * q);  // what plays from its beginning begins at the marker
        core::Tick least = 1 << 30, most = 0;
        int turns = 0;
        auto run = [&](int ms, const std::function<bool()>& until) {
            const std::int64_t end = platform::monotonicMillis() + ms;
            core::Tick last = p.position();
            least = 1 << 30, most = 0, turns = 0;
            while (platform::monotonicMillis() < end && !until()) {
                p.advance(a.doc.song(), true, 0, 0.016);
                const core::Tick now = p.position();
                turns += now < last - q / 4 ? 1 : 0;
                last = now;
                least = std::min(least, now), most = std::max(most, now);
                platform::sleepMs(2);
            }
        };
        p.play();
        run(8000, [&] { return p.position() > 3 * q; });
        CHECK(least >= 2 * q);
        CHECK(p.position() > 3 * q);
        CHECK(p.position() < 4 * q);
        p.stop();
        CHECK(p.position() == 2 * q);
        // the loop: from its start, round and round, at another speed
        a.doc.edit("Mark a loop", [&](core::Song& s) { s.markers.loopStart = 4 * q; s.markers.loopEnd = 5 * q; });
        a.view.loop = true;
        p.reset();
        CHECK(p.position() == 4 * q);
        p.setListening(130, 2);
        p.play();
        run(8000, [&] { return turns >= 3; });
        CHECK(turns >= 3);
        CHECK(least >= 4 * q);
        CHECK(most <= 5 * q + q / 8);
        // started before the loop it plays into it and stays there
        p.seek(3 * q);
        run(6000, [&] { return turns >= 2; });
        CHECK(least >= 3 * q);
        CHECK(least < 4 * q);
        CHECK(turns >= 2);
        run(400, [] { return false; });
        CHECK(least >= 4 * q);
        // the switch goes off: the tune goes on past the loop's end, to its own
        a.view.loop = false;
        run(6000, [&] { return p.position() > 6 * q; });
        CHECK(p.position() > 6 * q);
        p.stop();
        p.setListening(100, 0);
        Problem problem;
        CHECK_FALSE(p.takeProblem(&problem));
    }
    p.shutdown();
    a.view.songMode = false;
    a.view.loop = false;
    a.haveDocument = false;
}
