// Our MIDI to SMAF against Yamaha's: the corpus holds MIDI files with the ringtone Yamaha's authoring tool made of
// the same tune. Each MIDI file is converted for the chip of Yamaha's file, with the default voice set of that chip
// (core/voicelib.h), and the two files are compared: which voices the setup data holds, the time base, what stands
// before the first note, and how both sound on the engine. Needs the reference corpus, the voices folder
// (EDIFON_VOICES_DIR or <exe>/voices) and the engines; runs with EDIFON_LONG_TESTS=1. The results are in
// docs/spec/conversion.md 7.
#include "doctest.h"

#include <cmath>
#include <string>
#include <vector>

#include "core/convert/smaf_export.h"
#include "core/convert/smaf_import.h"
#include "core/convert/smf_import.h"
#include "core/model/voice.h"
#include "core/smaf/container.h"
#include "core/smaf/sequence.h"
#include "core/smaf/views.h"
#include "core/smf/smf.h"
#include "core/voicelib.h"
#include "engine/engine_test_support.h"
#include "platform/voice_library_fs.h"
#include "platform/voices_folder.h"

using namespace edifon::core;

namespace {

typedef std::vector<std::uint8_t> Bytes;

// A voice with its place, slot and name taken away, to compare what it sounds like.
Voice bare(Voice v) {
    v.place = VoicePlace();
    v.slot = 0;
    v.name.clear();
    return v;
}

struct Rendered {
    std::string line;
    int lengthMs = 0;
    double rms = 0.0;
};

Rendered renderRms(enginetest::Client& c, const Bytes& data, int seconds) {
    using namespace enginetest;
    Rendered r;
    const edifon::engine::LoadResult lr = c.load(ByteSpan(data));
    if (!lr.ok) {
        r.line = "load=" + std::to_string(edifon::engine::loadErrorNumber(lr));
        return r;
    }
    r.lengthMs = c.lengthMs();
    if (c.render(1) != 0) return r;
    BlockRecord b;
    double sum = 0;
    std::size_t n = 0;
    for (int i = 0; i < seconds * 100 && c.readBlock(&b, 10000); i++)
        for (unsigned k = 0; k < kBlockSamples; k++, n++) sum += (double)b.pcm[k] * b.pcm[k];
    c.stop();
    r.rms = n > 0 ? std::sqrt(sum / (double)n) : 0.0;
    r.line = "plays";
    return r;
}

// What a file's score track does before its first note: kinds of events, by name.
std::string beforeFirstNote(const Bytes& file) {
    const smaf::File f = smaf::read(ByteSpan(file));
    const std::vector<smaf::ScoreTrack> tracks = smaf::readScoreTracks(f);
    std::string out;
    int n = 0;
    if (!tracks.empty())
        for (const smaf::Event& e : tracks[0].sequence.events) {
            if (e.kind == smaf::EventKind::Note) break;
            if (e.kind == smaf::EventKind::Nop) continue;
            if (n++ < 12) out += std::string(smaf::eventKindName(e.kind)) + (e.kind == smaf::EventKind::Controller ? " " + std::to_string(e.number) : std::string()) + ", ";
        }
    if (n > 12) out += "... (" + std::to_string(n) + ")";
    return out;
}

}  // namespace

TEST_CASE("yamaha: MIDI files converted by us against the ringtones Yamaha's tools made of them") {
    using namespace enginetest;
    if (!longTests()) {
        MESSAGE("the comparison with Yamaha's conversions runs with EDIFON_LONG_TESTS=1");
        return;
    }
    if (!haveEngine(edifon::engine::Chip::Ma5) || !haveEngine(edifon::engine::Chip::Ma7)) return;
    const std::string folder = edifon::platform::voicesFolder();
    if (folder.empty()) {
        MESSAGE("no voices folder (EDIFON_VOICES_DIR); comparison skipped");
        return;
    }
    const std::string y = "D:\\GitHub\\edifon-ref\\yamaha\\";
    const std::string d = "D:\\GitHub\\mmf_web_player\\Yamaha SMAF demo ringtones\\";
    struct Pair {
        const char* name;
        std::string mid, mmf;
    };
    const std::string ats = y + "SMAF Authoring Tool\\";
    const std::string vlw = ats + "ATS-MA3-SMAF\\ATS-MA3-L-100-e\\VoiceLibrary\\VLW-MA3\\Sample\\SMF\\";
    const std::string vlwMmf = ats + "ATS-MA5-SMAF\\ATS-MA5-SMAF-V140-e\\VoiceLibrary\\VLW-MA3\\Sample\\SMAF\\";
    const Pair pairs[] = {
        {"LMI-MA2", ats + "ATS-MA2-SMAF\\ATS-MA2-N-j\\Sample\\Sample2\\LMI-MA2.MID", ats + "ATS-MA2-SMAF\\ATS-MA2-SMAF-132-e\\Sample\\Sample2\\LMI-MA2.mmf"},
        {"Funky_DEMO", ats + "ATS-MA2-SMAF\\ATS-MA2-N-j\\Sample\\Sample1\\Funky_DEMO.MID", ats + "ATS-MA2-SMAF\\ATS-MA2-SMAF-132-e\\Sample\\Sample1\\Funky_DEMO.mmf"},
        {"Music_sample", d + "Software\\ATS-MA3\\Music_sample.MID", d + "Software\\ATS-MA3\\Music_sample.mmf"},
        {"StreamPCM_sample", d + "Software\\ATS-MA3\\StreamPCM_sample.MID", d + "Software\\ATS-MA3\\StreamPCM_sample.mmf"},
        {"Wavetable_sample", d + "Software\\ATS-MA3\\Wavetable_sample.MID", d + "Software\\ATS-MA3\\Wavetable_sample.mmf"},
        {"ChineseDrum1", vlw + "ChineseDrum1.mid", vlwMmf + "ChineseDrum1.mmf"},
        {"Erhu", vlw + "Erhu.mid", vlwMmf + "Erhu.mmf"},
        {"MusicSample (MA-5)", ats + "ATS-MA5-SMAF\\ATS-MA5-L-V230-e\\Sample\\NormalMusic\\MusicSample.MID", ats + "ATS-MA5-SMAF\\ATS-MA5-SMAF-V140-e\\Sample\\NormalMusic\\MusicSample.mmf"},
        {"StreamPCMSample (MA-5)", ats + "ATS-MA5-SMAF\\ATS-MA5-L-V230-e\\Sample\\StreamPCM\\StreamPCMSample.MID", ats + "ATS-MA5-SMAF\\ATS-MA5-SMAF-V140-e\\Sample\\StreamPCM\\StreamPCMSample.mmf"},
        {"MA7_Sample", ats + "ATS-MA7-SMAF\\ATS-MA7-SMAF-S160-e\\Sample\\SMAF-MA7\\MA7_Sample.mid", ats + "ATS-MA7-SMAF\\ATS-MA7-SMAF-S160-e\\Sample\\SMAF-MA7\\MA7_Sample.mmf"},
        {"BigBoy", d + "Dave Bristow\\BigBoy.mid", d + "Dave Bristow\\BigBoy.mmf"},
        {"J-Walk", d + "Dave Bristow\\J-Walk.mid", d + "Dave Bristow\\J-Walk.mmf"},
    };
    Client ma5, ma7;
    std::string error;
    REQUIRE_MESSAGE(ma5.start(edifon::engine::Chip::Ma5, ClientOptions(), &error), error);
    REQUIRE_MESSAGE(ma7.start(edifon::engine::Chip::Ma7, ClientOptions(), &error), error);
    VoiceCatalogue catalogue(edifon::platform::voiceLibraryFs());
    catalogue.scan(folder);
    for (const Pair& p : pairs) {
        Bytes mid, theirs;
        if (!edifon::platform::readFile(p.mid, &mid, nullptr) || !edifon::platform::readFile(p.mmf, &theirs, nullptr)) {
            MESSAGE(std::string(p.name) << ": not in the corpus");
            continue;
        }
        const Song yam = importSmaf(ByteSpan(theirs), SmafImportOptions(), nullptr);
        Findings f;
        SmfImportOptions io;
        io.target = yam.target;
        io.target.compress = false;
        const Song song = importSmf(smf::read(ByteSpan(mid), &f), io, &f);
        const std::vector<Voice> defaults = defaultVoices(song.target, catalogue);
        SmafExportOptions eo;
        eo.defaultVoices = &defaults;
        Findings ef;
        SmafExportReport report;
        const Bytes ours = exportSmaf(song, eo, &ef, &report);
        const Song back = importSmaf(ByteSpan(ours), SmafImportOptions(), nullptr);
        // voices: how many of Yamaha's are among ours (by what they sound like)
        std::size_t shared = 0;
        for (const std::shared_ptr<const Voice>& yv : yam.voices) {
            if (!yv) continue;
            for (const std::shared_ptr<const Voice>& ov : back.voices)
                if (ov && bare(*ov) == bare(*yv)) {
                    shared++;
                    break;
                }
        }
        Client& c = song.target.chip == edifon::core::Chip::MA7 ? ma7 : ma5;
        const Rendered rt = renderRms(c, theirs, 15);
        const Rendered ro = ours.empty() ? Rendered() : renderRms(c, ours, 15);
        std::string errors;
        for (const Finding& x : ef.all())
            if (x.severity == Severity::Error) errors += " [" + x.detail + "]";
        MESSAGE(std::string(p.name) << " (" << std::string(edifon::core::chipName(yam.target.chip)) << "): Yamaha " << theirs.size() << " bytes, " << yam.voices.size() << " voices, " << yam.samples.size()
                       << " waves, time base " << (int)yam.target.timebaseMs << " ms, length " << rt.lengthMs << " ms, rms " << (int)rt.rms << "; ours " << ours.size()
                       << " bytes, " << back.voices.size() << " voices (" << report.defaultVoices << " defaults, " << shared << " the same as Yamaha's), time base "
                       << (int)back.target.timebaseMs << " ms, length " << ro.lengthMs << " ms, rms " << (int)ro.rms << ", " << ro.line << errors
                       << "\n  before the first note, Yamaha: " << beforeFirstNote(theirs) << "\n  ours: " << (ours.empty() ? std::string("-") : beforeFirstNote(ours)));
    }
}
