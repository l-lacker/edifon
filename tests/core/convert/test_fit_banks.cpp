// The standard banks of one chip on another: a MIDI file made for one chip names that chip's bank of General MIDI
// voices (MA-2 122, MA-3 and MA-5 124, drum kits 123 or 125); fitted to another chip, the same program of that chip's
// bank is played, and each move is listed (core/convert/fit.h mapVoice). With the corpus, the voices folder and the
// engines: a corpus MIDI file of each chip, fitted to each other chip, is written without an error and sounds.
#include "doctest.h"

#include <string>
#include <vector>

#include "core/convert/fit.h"
#include "core/convert/smaf_export.h"
#include "core/convert/smf_import.h"
#include "core/model/edit.h"
#include "core/smf/smf.h"
#include "core/voicelib.h"
#include "engine/engine_test_support.h"
#include "platform/voice_library_fs.h"
#include "platform/voices_folder.h"

using namespace edifon::core;

namespace {

typedef std::vector<std::uint8_t> Bytes;

Song tuneWith(edifon::core::Chip chip, VoiceRef melody, VoiceRef drums) {
    Target t;
    t.chip = chip;
    Song s = makeEmptySong(t);
    s.channels[0].voice = melody;
    s.channels[9].voice = drums;
    s.channels[9].role = ChannelRole::Drums;
    for (int c : {0, 9}) {
        Note n;
        n.start = 0;
        n.length = 480;
        n.key = (std::uint8_t)(c == 0 ? 60 : 36);
        addNote(editPart(s, 0, c), n);
    }
    return s;
}

bool hasChange(const FitResult& r, const char* code, int channel) {
    for (const Change& c : r.changes)
        if (c.code == code && c.channel == channel) return true;
    return false;
}

}  // namespace

TEST_CASE("fit: a preset of another chip's standard bank becomes the same program of the target's") {
    // MA-3 banks on an MA-2: 124/0 becomes 122/0, the kit 125 becomes 123
    const FitResult toMa2 = fitSong(tuneWith(edifon::core::Chip::MA3, VoiceRef::preset(124, 0, 59), VoiceRef::preset(125, 0, 1)), [] {
        Target t;
        t.chip = edifon::core::Chip::MA2;
        return t;
    }());
    CHECK(toMa2.song.channels[0].voice == VoiceRef::preset(122, 0, 59));
    CHECK(toMa2.song.channels[9].voice == VoiceRef::preset(123, 0, 1));
    CHECK(hasChange(toMa2, "fit.voices.bank", 0));
    CHECK(hasChange(toMa2, "fit.voices.bank", 9));
    // MA-2 banks on an MA-5: 122/0 and 122/1 become 124/0, the kit 123 becomes 125
    for (int lsb : {0, 1}) {
        Target t;
        t.chip = edifon::core::Chip::MA5;
        const FitResult r = fitSong(tuneWith(edifon::core::Chip::MA2, VoiceRef::preset(122, (std::uint8_t)lsb, 33), VoiceRef::preset(123, 0, 0)), t);
        CHECK(r.song.channels[0].voice == VoiceRef::preset(124, 0, 33));
        CHECK(r.song.channels[9].voice == VoiceRef::preset(125, 0, 0));
    }
    // the chip's own bank stays, and fitting again changes nothing
    Target t;
    t.chip = edifon::core::Chip::MA2;
    const FitResult again = fitSong(toMa2.song, t);
    CHECK_FALSE(hasChange(again, "fit.voices.bank", 0));
    CHECK(again.song.channels[0].voice == VoiceRef::preset(122, 0, 59));
    // a user bank of the tune (124/1) is no standard bank: not moved by this rule
    t.chip = edifon::core::Chip::MA5;
    const FitResult user = fitSong(tuneWith(edifon::core::Chip::MA3, VoiceRef::preset(124, 1, 59), VoiceRef::preset(125, 0, 0)), t);
    CHECK_FALSE(hasChange(user, "fit.voices.bank", 0));
}

TEST_CASE("engine: corpus MIDI files of each chip, fitted to every other chip, are written and sound") {
    using namespace enginetest;
    const std::string sd = "D:\\GitHub\\mmf_web_player\\Yamaha SMAF demo ringtones\\Software\\SMAF Sound Decorator\\";
    struct Source {
        const char* name;
        std::string path;
    };
    const Source sources[] = {
        {"BluesyPosition (MA-3 banks)", sd + "MA-3_MA-5\\SMF\\BluesyPosition.mid"},
        {"EarnestLight (MA-2 banks)", sd + "MA-2\\SMF\\EarnestLight.mid"},
        {"MA7_Sample (MA-7)", "D:\\GitHub\\edifon-ref\\yamaha\\SMAF Authoring Tool\\ATS-MA7-SMAF\\ATS-MA7-SMAF-S160-e\\Sample\\SMAF-MA7\\MA7_Sample.mid"},
    };
    const std::string folder = edifon::platform::voicesFolder();
    if (folder.empty()) {
        MESSAGE("no voices folder (EDIFON_VOICES_DIR); test skipped");
        return;
    }
    if (!haveEngine(edifon::engine::Chip::Ma5) || !haveEngine(edifon::engine::Chip::Ma7)) return;
    Client ma5, ma7;
    std::string error;
    REQUIRE_MESSAGE(ma5.start(edifon::engine::Chip::Ma5, ClientOptions(), &error), error);
    REQUIRE_MESSAGE(ma7.start(edifon::engine::Chip::Ma7, ClientOptions(), &error), error);
    VoiceCatalogue catalogue(edifon::platform::voiceLibraryFs());
    catalogue.scan(folder);
    int tried = 0;
    for (const Source& src : sources) {
        Bytes mid;
        if (!edifon::platform::readFile(src.path, &mid, nullptr)) {
            MESSAGE(std::string(src.name) << ": not in the corpus");
            continue;
        }
        // as the workstation opens a MIDI file: read for the MA-7 (the most channels), then fitted to the phone's chip
        Findings rf;
        SmfImportOptions io;
        io.target.chip = edifon::core::Chip::MA7;
        const Song read = importSmf(smf::read(ByteSpan(mid), &rf), io, &rf);
        for (edifon::core::Chip chip : {edifon::core::Chip::MA2, edifon::core::Chip::MA3, edifon::core::Chip::MA5, edifon::core::Chip::MA7}) {
            Target t;
            t.chip = chip;
            const FitResult fitted = fitSong(read, t);
            int moved = 0;
            for (const Change& c : fitted.changes)
                if (c.code == "fit.voices.bank") moved++;
            const std::vector<Voice> defaults = defaultVoices(fitted.song.target, catalogue);
            SmafExportOptions eo;
            eo.defaultVoices = &defaults;
            Findings f;
            SmafExportReport report;
            const Bytes file = exportSmaf(fitted.song, eo, &f, &report);
            std::string errors;
            for (const Finding& x : f.all())
                if (x.severity == Severity::Error) errors += " [" + x.detail + "]";
            INFO(std::string(src.name) << " on " << std::string(chipName(chip)));
            CHECK_MESSAGE(!f.hasErrors(), errors);
            REQUIRE(!file.empty());
            Client& c = chip == edifon::core::Chip::MA7 ? ma7 : ma5;
            const edifon::engine::LoadResult lr = c.load(ByteSpan(file));
            CHECK(lr.ok);
            unsigned loud = 0, blocks = 0;
            if (lr.ok && c.render(1) == 0) {
                BlockRecord b;
                for (int i = 0; i < 1500 && c.readBlock(&b, 10000); i++, blocks++)
                    if (!silentBlock(b)) loud++;
                c.stop();
            }
            MESSAGE(std::string(src.name) << " on " << std::string(chipName(chip)) << ": " << moved << " bank moves, " << report.voices << " voices (" << report.defaultVoices
                                          << " from the standard set), " << file.size() << " bytes, " << loud << " of " << blocks << " blocks sound" << errors);
            CHECK(loud > 300);
            tried++;
        }
    }
    if (tried == 0) MESSAGE("corpus not found; test skipped");
}
