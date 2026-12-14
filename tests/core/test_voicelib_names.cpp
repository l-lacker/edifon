// Names for the voices of an opened ringtone (core/voicelib_names.h).
#include "doctest.h"

#include <chrono>
#include <map>
#include <string>

#include "core/convert/smaf_export.h"
#include "core/convert/smaf_import.h"
#include "core/model/edit.h"
#include "core/presets.h"
#include "core/voicefile/voice_list.h"
#include "core/voicelib.h"
#include "core/voicelib_names.h"
#include "platform/file.h"
#include "platform/path.h"
#include "platform/voice_library_fs.h"
#include "voices/voice_test_util.h"

using namespace edifon::core;
using voicetest::Bytes;

namespace {

// One folder in memory holding the files given.
LibraryFs memoryFs(const std::map<std::string, Bytes>* files) {
    LibraryFs f;
    f.list = [files](const std::string& folder, std::vector<LibraryEntry>* out) {
        if (folder != "root") return false;
        for (const auto& kv : *files) {
            LibraryEntry e;
            e.name = kv.first;
            e.size = kv.second.size();
            out->push_back(e);
        }
        return true;
    };
    f.read = [files](const std::string& path, Bytes* out, std::uint64_t) {
        const auto it = files->find(path.substr(path.find('/') + 1));
        if (it == files->end()) return false;
        *out = it->second;
        return true;
    };
    return f;
}

Voice named(Voice v, const char* name, int program) {
    v.name = name;
    v.place.bankMsb = 0x7C;
    v.place.bankLsb = 0;
    v.place.program = (std::uint8_t)program;
    return v;
}

}  // namespace

TEST_CASE("voice names: how far two voices are apart") {
    const Voice a = makeVoice(Chip::MA5, VoiceKind::Fm, 4);
    Voice b = a;
    CHECK(voiceDifference(a, b) == 0);
    b.place.program = 9;  // the place does not count
    b.name = "x";
    CHECK(voiceDifference(a, b) == 0);
    setVoiceParam(&b, VoiceParam::Ar, 3, 1);
    setVoiceParam(&b, VoiceParam::Lfo, 2);
    CHECK(voiceDifference(a, b) == 2);
    Voice c = a;
    setVoiceParam(&c, VoiceParam::Alg, 4);
    CHECK(voiceDifference(a, c) == -1);  // another algorithm: another instrument
    Voice d = a;
    setVoiceParam(&d, VoiceParam::Ws, 6, 2);
    CHECK(voiceDifference(a, d) == -1);  // another waveform
    CHECK(voiceDifference(a, makeVoice(Chip::MA5, VoiceKind::Wave)) == -1);
    CHECK(voiceDifference(a, makeVoice(Chip::MA3, VoiceKind::Fm, 4)) == -1);
    Voice w1 = makeVoice(Chip::MA5, VoiceKind::Wave), w2 = w1;
    setVoiceParam(&w2, VoiceParam::WaveId, 3);
    CHECK(voiceDifference(w1, w2) == -1);
}

TEST_CASE("voice names: exact, close, drum, guessed, and none") {
    // a default list with three voices of their own sound
    Voice guitar = makeVoice(Chip::MA5, VoiceKind::Fm, 4);
    setVoiceParam(&guitar, VoiceParam::Ar, 11, 0);
    setVoiceParam(&guitar, VoiceParam::Multi, 3, 1);
    Voice bell = makeVoice(Chip::MA5, VoiceKind::Fm, 4);
    setVoiceParam(&bell, VoiceParam::Alg, 6);
    setVoiceParam(&bell, VoiceParam::Multi, 7, 3);
    Voice kick = makeDrumVoice(Chip::MA5, VoiceKind::Wave, 36);
    kick.name = "Bass Drum H";
    voicefile::VoiceList list;
    list.format = voicefile::ListFormat::Vm5;
    for (const Voice& v : {named(guitar, "SteelGtr", 25), named(bell, "TubulBel", 14)}) {
        voicefile::ListVoice lv;
        lv.voice = v;
        list.voices.push_back(lv);
    }
    std::map<std::string, Bytes> files;
    files["DefMA5_16.vm5"] = voicefile::writeVoiceList(list);
    VoiceCatalogue cat(memoryFs(&files));
    cat.scan("root");

    Target t;
    t.chip = Chip::MA5;
    Song s = makeEmptySong(t);
    Voice exact = guitar;
    exact.place.bankLsb = 1;
    exact.place.program = 2;  // another place, the same sound
    const int iExact = addVoice(s, exact);
    Voice near = bell;
    setVoiceParam(&near, VoiceParam::Tl, 20, 0);
    setVoiceParam(&near, VoiceParam::Dr, 2, 3);
    const int iNear = addVoice(s, near);
    Voice drum = makeDrumVoice(Chip::MA5, VoiceKind::Fm, 38, 2);
    setVoiceParam(&drum, VoiceParam::Alg, 1);
    const int iDrum = addVoice(s, drum);
    Voice guessed = makeVoice(Chip::MA5, VoiceKind::Fm, 2);  // nothing like it in the list
    setVoiceParam(&guessed, VoiceParam::Alg, 1);
    guessed.place.bankMsb = 0x7C;
    guessed.place.bankLsb = 1;
    guessed.place.program = 56;
    const int iGuess = addVoice(s, guessed);
    Voice lost = guessed;
    lost.place.program = 57;
    const int iLost = addVoice(s, lost);
    Voice mine = guitar;
    mine.name = "Mine";
    const int iMine = addVoice(s, mine);

    Findings f;
    const VoiceNaming n = nameVoices(s, cat, NameVoicesOptions(), &f);
    CHECK(s.voices[(std::size_t)iExact]->name == "SteelGtr");
    CHECK(s.voices[(std::size_t)iNear]->name == "TubulBel*");
    CHECK(s.voices[(std::size_t)iDrum]->name == "Snare M");
    // the exact and near voices are not at 124/1: the song is not numbered as the converter numbers, no guesses
    CHECK(s.voices[(std::size_t)iGuess]->name.empty());
    CHECK(s.voices[(std::size_t)iLost]->name.empty());
    CHECK(s.voices[(std::size_t)iMine]->name == "Mine");
    CHECK(n.exact == 1);
    CHECK(n.near == 1);
    CHECK(n.drums == 1);
    CHECK(n.guessed == 0);
    CHECK(n.unnamed == 2);
    CHECK(f.has("voicelib.named"));
    CHECK(voiceLabel(s, VoiceRef::song(iLost)) == "Voice 5");

    // a converted tune, and no library at all: guesses by program, drums by key
    VoiceCatalogue empty;
    Song s2 = makeEmptySong(t);
    const int g2 = addVoice(s2, guessed);
    const int g3 = addVoice(s2, lost);
    const int d2 = addVoice(s2, drum);
    nameVoices(s2, empty);
    CHECK(s2.voices[(std::size_t)g2]->name == "Trumpet?");
    CHECK(s2.voices[(std::size_t)g3]->name == "Trombone?");
    CHECK(s2.voices[(std::size_t)d2]->name == "Snare M");
    // two voices on one program are not the converter's numbering
    Song s3 = makeEmptySong(t);
    addVoice(s3, guessed);
    addVoice(s3, guessed);
    nameVoices(s3, empty);
    CHECK(s3.voices[0]->name.empty());
}

// The demo ringtones with Yamaha's default voice lists, where both are on this machine: the voices get names, and a
// tune written again is the same bytes with the names as without them.
TEST_CASE("voice names: opened ringtones get names and are written the same") {
    const std::vector<std::string> defaults = voicetest::referenceFiles({"DefMA5_16.vm5"});
    const std::string folder = "D:/GitHub/mmf_web_player/Yamaha SMAF demo ringtones";
    if (defaults.empty() || !edifon::platform::dirExists(folder)) {
        MESSAGE("reference files not found; test skipped");
        return;
    }
    VoiceCatalogue cat(edifon::platform::voiceLibraryFs());
    cat.scan(edifon::platform::dirName(defaults[0]));
    int files = 0, voices = 0, namedVoices = 0;
    long long slowest = 0;
    for (const char* name : {"GuitarMan.mmf", "BodyandBody.mmf", "Carousel.mmf", "Fields.mmf"}) {
        Bytes bytes;
        if (!voicetest::readAll(folder + "/" + name, &bytes)) continue;
        files++;
        Findings f;
        const Song plain = importSmaf(ByteSpan(bytes), SmafImportOptions(), &f);
        Song song = plain;
        NameVoicesOptions o;
        o.readLibraries = false;
        VoiceCatalogue fresh(edifon::platform::voiceLibraryFs());  // as readRingtone does: a catalogue for each file
        fresh.scan(edifon::platform::dirName(defaults[0]));
        const auto t0 = std::chrono::steady_clock::now();
        nameVoices(song, fresh, o);
        const long long ms = (long long)std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - t0).count();
        slowest = ms > slowest ? ms : slowest;
        std::string list;
        for (const std::shared_ptr<const Voice>& v : song.voices) {
            voices++;
            if (v && !v->name.empty()) {
                namedVoices++;
                list += v->name + " ";
            }
        }
        const std::string line = std::string(name) + ": " + list;
        MESSAGE(line);
        Findings a, b;
        CHECK(exportSmaf(plain, SmafExportOptions(), &a) == exportSmaf(song, SmafExportOptions(), &b));
    }
    const std::string total = std::to_string(files) + " ringtones, " + std::to_string(namedVoices) + " of " + std::to_string(voices) +
                              " voices named; naming one took at most " + std::to_string(slowest) + " ms";
    MESSAGE(total);
}

TEST_CASE("voice names: a song of too many voices is left alone, and a big one is quick") {
    Target t;
    t.chip = Chip::MA5;
    VoiceCatalogue empty;
    Song big = makeEmptySong(t);
    Voice d = makeDrumVoice(Chip::MA5, VoiceKind::Fm, 38, 2);
    for (std::size_t i = 0; i < kMaxNamedVoices + 1; i++) addVoice(big, d);
    Findings f;
    const VoiceNaming n = nameVoices(big, empty, NameVoicesOptions(), &f);
    CHECK(n.tooMany);
    CHECK(big.voices[0]->name.empty());
    CHECK(f.has("voicelib.not_named"));
    // just under the limit, every voice at 124/1 on few programs: not numbered as converted, drums named by key
    Song many = makeEmptySong(t);
    Voice v = makeVoice(Chip::MA5, VoiceKind::Fm, 2);
    v.place.bankMsb = 0x7C;
    v.place.bankLsb = 1;
    for (std::size_t i = 0; i < kMaxNamedVoices; i++) {
        v.place.program = (std::uint8_t)(i % 7);
        addVoice(many, i % 2 == 0 ? v : d);
    }
    const auto t0 = std::chrono::steady_clock::now();
    const VoiceNaming m = nameVoices(many, empty);
    const long long ms = (long long)std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - t0).count();
    CHECK_FALSE(m.tooMany);
    CHECK(m.guessed == 0);
    CHECK(m.drums == (int)kMaxNamedVoices / 2);
    CHECK(ms < 5000);
}

TEST_CASE("voice names: an index built once names as the catalogue does, and only songs of its chip") {
    Voice guitar = makeVoice(Chip::MA5, VoiceKind::Fm, 4);
    setVoiceParam(&guitar, VoiceParam::Ar, 11, 0);
    voicefile::VoiceList list;
    list.format = voicefile::ListFormat::Vm5;
    voicefile::ListVoice lv;
    lv.voice = named(guitar, "SteelGtr", 25);
    list.voices.push_back(lv);
    std::map<std::string, Bytes> files;
    files["DefMA5_16.vm5"] = voicefile::writeVoiceList(list);
    VoiceCatalogue cat(memoryFs(&files));
    cat.scan("root");
    Target t;
    t.chip = Chip::MA5;
    const std::shared_ptr<const VoiceNameIndex> index = buildNameIndex(t, cat);
    REQUIRE(index->candidates.size() == 1);
    for (int i = 0; i < 2; i++) {
        Song s = makeEmptySong(t);
        addVoice(s, guitar);
        nameVoices(s, *index);
        CHECK(s.voices[0]->name == "SteelGtr");
    }
    Target t3;
    t3.chip = Chip::MA3;
    Song other = makeEmptySong(t3);
    Voice g3 = guitar;
    g3.chip = Chip::MA3;
    addVoice(other, g3);
    nameVoices(other, *index);
    CHECK(other.voices[0]->name != "SteelGtr");  // the MA-5 list says nothing about an MA-3 voice
}
