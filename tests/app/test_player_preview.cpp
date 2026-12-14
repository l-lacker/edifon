// Previews with the controls of a player (the Browser's strip): position, length, pause, seek, volume, speed, loop,
// the end, and previewSong. Through engine hosts on the null sound device; skipped without the engines.
#include "doctest.h"

#include <cstdio>
#include <functional>
#include <string>

#include "app/app.h"
#include "core/convert/phrase_import.h"
#include "engine/locate.h"
#include "platform/file.h"
#include "platform/time.h"

using namespace edifon;
using namespace edifon::app;

namespace {

std::string guitarMan() {
    const std::string p = "D:\\GitHub\\mmf_web_player\\Yamaha SMAF demo ringtones\\GuitarMan.mmf";
    return platform::fileExists(p) ? p : std::string();
}

bool haveEngines() { return !engine::findEngineFolder(engine::Chip::Ma5).empty() && platform::fileExists(engine::hostExecutable()); }

}  // namespace

TEST_CASE("player preview: a file with the controls of a player") {
    const std::string file = guitarMan();
    if (!haveEngines() || file.empty()) {
        MESSAGE("the MA-5 engine or GuitarMan.mmf is not here; preview controls not tested");
        return;
    }
    App& a = edifon::app::app();
    Player& p = a.player;
    p.setDeviceOverride("null:0");
    a.doc.reset(makeDemoSong(), std::string());
    a.haveDocument = true;
    auto waitFor = [&](const std::function<bool()>& cond, int timeoutMs) {
        const std::int64_t end = platform::monotonicMillis() + timeoutMs;
        while (!cond() && platform::monotonicMillis() < end) {
            p.advance(a.doc.song(), false, 0, 0.016);
            platform::sleepMs(5);
        }
        return cond();
    };
    auto frames = [&](int ms) { waitFor([] { return false; }, ms); };

    p.previewFile(file);
    REQUIRE(waitFor([&] { return p.previewState().started && p.previewState().positionMs > 300; }, 15000));
    Player::PreviewState s = p.previewState();
    CHECK(s.active);
    CHECK(s.canSeek);
    CHECK(s.lengthMs > 25000);  // 32 s
    CHECK(s.lengthMs < 40000);
    const int length = s.lengthMs;

    // pause: the position stands and nothing is heard; resume: it goes on
    p.previewPause(true);
    frames(200);
    const int pausedAt = p.previewState().positionMs;
    p.resetStats();
    frames(600);
    CHECK(p.previewState().paused);
    CHECK(p.previewState().positionMs == pausedAt);
    CHECK(p.stats().loudFrames < 2000);  // the device buffer's last bit at most
    p.previewPause(false);
    CHECK(waitFor([&] { return p.previewState().positionMs > pausedAt + 200; }, 10000));
    p.previewSeek(1000);  // room for the checks below before the end
    CHECK(waitFor([&] { return p.previewState().positionMs >= 1000 && p.previewState().positionMs < 3000; }, 10000));

    // the speed: position and length are in the file's own time, which passes faster at 130 %
    auto progress = [&](int ms) {
        const int from = p.previewState().positionMs;
        frames(ms);
        return p.previewState().positionMs - from;
    };
    const int normal = progress(1500);
    p.setPreviewTempo(130);
    frames(300);
    const int faster = progress(1500);
    CHECK(faster > normal * 1.15);
    CHECK(p.previewState().lengthMs == length);
    p.setPreviewTempo(100);

    // the volume lowers what goes to the device
    auto loudest = [&](int ms) {
        float most = 0.0f;
        const std::int64_t end = platform::monotonicMillis() + ms;
        while (platform::monotonicMillis() < end) {
            p.advance(a.doc.song(), false, 0, 0.016);
            if (p.meters().left > most) most = p.meters().left;
            platform::sleepMs(5);
        }
        return most;
    };
    // the same second of the tune at both volumes
    auto stretch = [&]() {
        p.previewSeek(5000);
        waitFor([&] { return p.previewState().positionMs >= 5200; }, 10000);
        frames(1500);  // the meter falls back 20 dB a second: let what came before fade
        return loudest(1000);
    };
    const float full = stretch();
    p.setPreviewVolume(30);
    frames(200);
    const float quiet = stretch();
    CHECK(quiet < full * 0.7f);
    p.setPreviewVolume(127);
    p.setPreviewKey(3);
    p.setPreviewKey(0);

    // seek
    p.previewSeek(20000);
    CHECK(waitFor([&] { return p.previewState().positionMs >= 20000 && p.previewState().positionMs < 22000; }, 10000));

    // the end: by itself, said once
    p.previewSeek(length - 1500);
    CHECK(waitFor([&] { return !p.previewing(); }, 15000));
    CHECK(p.takePreviewEnded());
    CHECK_FALSE(p.takePreviewEnded());

    // paused, then moved: it stays paused there, and goes on from there
    p.previewFile(file);
    REQUIRE(waitFor([&] { return p.previewState().started && p.previewState().positionMs > 300; }, 15000));
    p.previewPause(true);
    p.previewSeek(10000);
    frames(9000);  // longer than the 8 s after which a start that never sounds is ended
    CHECK(p.previewing());
    CHECK(p.previewState().paused);
    CHECK(p.previewState().positionMs == 10000);
    p.previewPause(false);
    CHECK(waitFor([&] { return p.previewState().positionMs > 10300; }, 10000));
    CHECK(p.previewState().positionMs < 13000);

    // looped, switched on while it plays: it keeps playing, and at the end the position comes round again
    p.setPreviewLoop(true);
    {
        const int at = p.previewState().positionMs;
        CHECK(waitFor([&] { return p.previewState().positionMs > at + 500; }, 10000));
    }
    p.previewSeek(p.previewState().lengthMs - 1500);
    CHECK(waitFor([&] { return p.previewState().positionMs > 0 && p.previewState().positionMs < 3000 && p.previewState().lengthMs > 0; }, 15000));
    CHECK(p.previewing());
    CHECK_FALSE(p.takePreviewEnded());
    p.setPreviewLoop(false);
    p.stopPreview();
    CHECK_FALSE(p.takePreviewEnded());  // stopped, not ended

    char text[200];
    std::snprintf(text, sizeof text, "preview: length %d ms; in 1.5 s the position moved %d ms at 100 %%, %d ms at 130 %%; meter at volume 127 %.2f, at 30 %.2f",
                  length, normal, faster, (double)full, (double)quiet);
    MESSAGE(text);
    p.shutdown();
    a.haveDocument = false;
}

TEST_CASE("player preview: a song once from its start, and keys move the meter") {
    if (!haveEngines()) {
        MESSAGE("the MA-5 engine is not here; previewSong not tested");
        return;
    }
    App& a = edifon::app::app();
    Player& p = a.player;
    p.setDeviceOverride("null:0");
    a.doc.reset(makeDemoSong(), std::string());
    a.haveDocument = true;
    auto waitFor = [&](const std::function<bool()>& cond, int timeoutMs) {
        const std::int64_t end = platform::monotonicMillis() + timeoutMs;
        while (!cond() && platform::monotonicMillis() < end) {
            p.advance(a.doc.song(), false, 0, 0.016);
            platform::sleepMs(5);
        }
        return cond();
    };
    core::Song song = makeDemoSong();
    p.resetStats();
    p.previewSong(song);
    CHECK(p.previewing());
    CHECK(waitFor([&] { return p.stats().loudFrames > 10000; }, 15000));
    CHECK(waitFor([&] { return !p.previewing(); }, 30000));  // the demo's playlist, once
    CHECK_FALSE(p.takePreviewEnded());  // "ended" is for the Browser's files, not for "Hear it"

    // a key alone, nothing playing: the meter shows it
    p.noteOn(0, 72, 110);
    CHECK(waitFor([&] { return p.meters().left > 0.02f; }, 10000));
    p.noteOff(0, 72);
    p.shutdown();
    a.haveDocument = false;
}

TEST_CASE("player preview: a SMAF Phrase file, and a phrase song played as one") {
    const std::string spf = "D:\\GitHub\\mmf_web_player\\Yamaha SMAF demo ringtones\\MA-3 middleware test audio\\smaf_phrase\\default\\func\\vol.spf";
    if (!haveEngines() || !platform::fileExists(spf)) {
        MESSAGE("the MA-5 engine or the phrase files are not here; phrases not tested");
        return;
    }
    App& a = edifon::app::app();
    Player& p = a.player;
    p.setDeviceOverride("null:0");
    auto waitFor = [&](const std::function<bool()>& cond, int timeoutMs) {
        const std::int64_t end = platform::monotonicMillis() + timeoutMs;
        while (!cond() && platform::monotonicMillis() < end) {
            p.advance(a.doc.song(), a.view.songMode, a.view.pattern, 0.016);
            platform::sleepMs(5);
        }
        return cond();
    };
    // the file from the Browser: 8 s, then the end by itself
    p.resetStats();
    p.previewFile(spf);
    REQUIRE(waitFor([&] { return p.previewState().started; }, 15000));
    CHECK(p.previewState().lengthMs == 8000);
    CHECK_FALSE(p.previewState().canChangeSpeed);
    CHECK(waitFor([&] { return p.stats().loudFrames > 20000; }, 10000));
    CHECK(waitFor([&] { return !p.previewing(); }, 15000));
    CHECK(p.takePreviewEnded());

    // the same phrase opened as a song: played through the phrase interface, not as MIDI
    std::vector<std::uint8_t> bytes;
    std::string why;
    REQUIRE(platform::readFile(spf, &bytes, &why));
    core::Findings f;
    core::Song song = core::importPhrase(core::ByteSpan(bytes), &f);
    REQUIRE(song.target.phrase != 0);
    a.doc.reset(song, std::string());
    a.haveDocument = true;
    a.view.songMode = true;
    a.view.loop = false;
    p.resetStats();
    p.play();
    REQUIRE(waitFor([&] { return p.position() > 0; }, 15000));
    CHECK(waitFor([&] { return p.stats().loudFrames > 20000; }, 10000));
    CHECK(p.statusLine().empty());  // no fallback to MIDI
    p.stop();
    p.shutdown();
    a.haveDocument = false;
    a.view.songMode = false;
}
