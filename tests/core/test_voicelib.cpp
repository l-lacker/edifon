// The voice catalogue over a made-up folder tree, copying library voices into songs, and the default voice sets.
#include "doctest.h"

#include <cstring>
#include <map>
#include <string>

#include "core/audio/smafwave.h"
#include "core/convert/smaf_export.h"
#include "core/convert/smaf_import.h"
#include "core/model/edit.h"
#include "core/model/sample.h"
#include "core/smaf/voice_msg.h"
#include "core/voicefile/m7p.h"
#include "core/voicefile/stream_list.h"
#include "core/voicefile/vma.h"
#include "core/voicefile/voice_list.h"
#include "core/voicelib.h"
#include "core/voicewave.h"
#include "platform/path.h"
#include "platform/voice_library_fs.h"
#include "voices/voice_test_util.h"

using namespace edifon::core;
using voicetest::Bytes;

namespace {

// A folder tree in memory. Folders are the prefixes of the file paths.
struct MemoryFs {
    std::map<std::string, Bytes> files;
    std::vector<std::string> unlistable;
    int reads = 0;

    LibraryFs fs() {
        LibraryFs f;
        f.list = [this](const std::string& folder, std::vector<LibraryEntry>* out) {
            for (const std::string& u : unlistable)
                if (u == folder) return false;
            std::map<std::string, LibraryEntry> seen;
            const std::string prefix = folder + "/";
            for (const auto& kv : files) {
                if (kv.first.compare(0, prefix.size(), prefix) != 0) continue;
                const std::string rest = kv.first.substr(prefix.size());
                const std::size_t slash = rest.find('/');
                LibraryEntry e;
                e.name = rest.substr(0, slash);
                e.isDir = slash != std::string::npos;
                e.size = e.isDir ? 0 : kv.second.size();
                seen[e.name] = e;
            }
            if (seen.empty()) return false;
            out->clear();
            for (const auto& kv : seen) out->push_back(kv.second);
            return true;
        };
        f.read = [this](const std::string& path, Bytes* out, std::uint64_t maxBytes) {
            reads++;
            const auto it = files.find(path);
            if (it == files.end() || it->second.size() > maxBytes) return false;
            *out = it->second;
            return true;
        };
        return f;
    }
};

Voice named(Voice v, const char* name) {
    v.name = name;
    return v;
}

Bytes vm3File() {
    voicefile::VoiceList l;
    l.format = voicefile::ListFormat::Vm3;
    voicefile::ListVoice a, b;
    a.voice = named(makeVoice(Chip::MA3, VoiceKind::Fm, 4), "Bell");
    b.voice = named(makeDrumVoice(Chip::MA3, VoiceKind::Wave, 36), "Kick");
    l.voices = {a, b};
    return voicefile::writeVoiceList(l);
}

Bytes vm5File() {
    voicefile::VoiceList l;
    l.format = voicefile::ListFormat::Vm5;
    voicefile::ListVoice a, b;
    a.voice = named(makeVoice(Chip::MA5, VoiceKind::AlFm, 2), "Filter Lead");
    b.voice = named(makeVoice(Chip::MA5, VoiceKind::Fm, 2), "Bright");
    b.voice.fm.op[0].ws = 20;
    l.voices = {a, b};
    return voicefile::writeVoiceList(l);
}

// An MA-2 bank like fm_temp.vma: bank 0 with three voices, then a drum voice in bank 10.
Bytes vmaFile() {
    voicefile::VmaFmBank bank;
    const char* names[] = {"GrandPno", "BritePno", "E.GrandP", "Drum"};
    for (int i = 0; i < 4; i++) {
        voicefile::VmaFmVoice v;
        v.voice = makeVoice(Chip::MA2, VoiceKind::Fm, i == 1 ? 4 : 2);
        v.voice.fm.storedOperators = 4;
        v.voice.name = names[i];
        v.voice.place.bankMsb = (std::uint8_t)(i == 3 ? 10 : 0);
        v.voice.place.program = (std::uint8_t)(i == 3 ? 0 : i);
        bank.voices.push_back(v);
    }
    return voicefile::writeVmaFm(bank);
}

Bytes sm5File() {
    voicefile::StreamWaveList l;
    voicefile::StreamWave w;
    w.name = "hit.wav";
    w.samples.assign(10, 1);
    l.waves = {w, w};
    return voicefile::writeStreamWaveList(l);
}

Bytes m7pFile() {
    voicefile::M7pFile f;
    f.hasRoot = true;
    f.root.form = voicefile::M7pNode::Form::List;
    voicefile::M7pNode voice, name;
    voice.tag = 0x898;
    voice.form = voicefile::M7pNode::Form::Container;
    name.tag = 0xC8;
    name.data = {'P', 'n', 'o', 0};
    voice.children = {name};
    f.root.children = {voice};
    return voicefile::writeM7p(f);
}

MemoryFs library() {
    MemoryFs m;
    m.files["root/LibA/a.vm3"] = vm3File();
    m.files["root/LibA/sub/fm_temp.vma"] = vmaFile();
    m.files["root/LibB/c.sm5"] = sm5File();
    m.files["root/LibB/broken.vm5"] = voicetest::bytes({'n', 'o', 'p', 'e', 1, 2, 3, 4, 5});
    m.files["root/LibB/d.m7p"] = m7pFile();
    m.files["root/LibB/e.vm5"] = vm5File();
    m.files["root/readme.txt"] = voicetest::bytes({'h', 'i'});
    return m;
}

}  // namespace

TEST_CASE("voicelib: scanning lists files without reading them") {
    MemoryFs m = library();
    VoiceCatalogue cat(m.fs());
    Findings f;
    cat.scan("root", &f);
    CHECK(f.empty());
    CHECK(m.reads == 0);
    REQUIRE(cat.files().size() == 6);
    CHECK(cat.files()[0].library == "LibA");
    CHECK(cat.files()[0].name == "a.vm3");
    CHECK(cat.files()[0].path == "root/LibA/a.vm3");
    CHECK(cat.files()[1].library == "LibA/sub");
    CHECK(cat.files()[2].library == "LibB");
    CHECK(cat.libraries() == std::vector<std::string>({"LibA", "LibA/sub", "LibB"}));
    for (const CatalogueFile& file : cat.files()) {
        CHECK(file.state == CatalogueFile::State::Listed);
        CHECK(file.count == -1);
    }
    CHECK(cat.findFile("FM_TEMP.VMA") == 1);
    CHECK(cat.findFile("nothing.vm3") == -1);

    // limits
    VoiceCatalogue few(m.fs());
    ScanLimits limits;
    limits.maxFiles = 2;
    Findings lf;
    few.scan("root", &lf, limits);
    CHECK(few.files().size() == 2);
    CHECK(lf.has("voicelib.too_many"));
    VoiceCatalogue flat(m.fs());
    ScanLimits shallow;
    shallow.maxDepth = 1;
    flat.scan("root", nullptr, shallow);
    CHECK(flat.findFile("fm_temp.vma") == -1);  // LibA/sub is two levels down
    CHECK(flat.findFile("a.vm3") >= 0);
    m.unlistable.push_back("root/LibB");
    VoiceCatalogue part(m.fs());
    Findings pf;
    part.scan("root", &pf);
    CHECK(pf.has("voicelib.list_failed"));
    CHECK(part.files().size() == 2);
}

TEST_CASE("voicelib: loading lists the voices, and voices are read when asked") {
    MemoryFs m = library();
    VoiceCatalogue cat(m.fs());
    cat.scan("root");
    Findings f;
    REQUIRE(cat.load(0, &f));
    const CatalogueFile& a = *cat.file(0);
    CHECK(a.state == CatalogueFile::State::Loaded);
    CHECK(a.chip == Chip::MA3);
    REQUIRE(a.count == 2);
    CHECK(a.voices[0].name == "Bell");
    CHECK(a.voices[0].kind == VoiceKind::Fm);
    CHECK(a.voices[0].operators == 4);
    CHECK(a.voices[1].name == "Kick");
    CHECK(a.voices[1].kind == VoiceKind::Wave);
    CHECK(a.voices[1].drum);
    CHECK(a.voices[1].place.key == 36);
    CHECK(m.reads == 1);

    Voice v;
    REQUIRE(cat.voice(0, 1, &v));
    CHECK(v.name == "Kick");
    CHECK(v.kind == VoiceKind::Wave);
    CHECK(v == named(makeDrumVoice(Chip::MA3, VoiceKind::Wave, 36), "Kick"));
    CHECK(cat.voice(0, 0, &v));
    CHECK(m.reads == 1);  // kept decoded
    CHECK(!cat.voice(0, 2, &v));

    // the MA-2 bank: drum banks are numbered 10 and up
    REQUIRE(cat.load(1));
    CHECK(cat.file(1)->chip == Chip::MA2);
    REQUIRE(cat.file(1)->count == 4);
    CHECK(!cat.file(1)->voices[0].drum);
    CHECK(cat.file(1)->voices[3].drum);
    CHECK(cat.file(1)->voices[3].place.bankMsb == 0x80);  // drum bank 10 of the file: kit 0
    CHECK(cat.file(1)->voices[3].place.program == 13);    // its first record is key 13

    // a file of waves, a damaged file, an MA-7 project
    const int sm5 = cat.findFile("c.sm5"), broken = cat.findFile("broken.vm5"), m7p = cat.findFile("d.m7p");
    CHECK(cat.load(sm5));
    CHECK(!cat.file(sm5)->hasVoices);
    CHECK(cat.file(sm5)->count == 2);
    Findings wf;
    CHECK(!cat.voice(sm5, 0, &v, &wf));
    CHECK(wf.has("voicelib.no_voices"));
    Findings bf;
    CHECK(!cat.load(broken, &bf));
    CHECK(bf.has("voicelib.not_voice_file"));
    CHECK(cat.file(broken)->state == CatalogueFile::State::Failed);
    CHECK(!cat.file(broken)->problem.empty());
    CHECK(!cat.load(broken));  // and it is not read again
    CHECK(cat.load(m7p));
    CHECK(cat.file(m7p)->count == 1);
    CHECK(cat.file(m7p)->voices[0].name == "Pno");
    Findings mf;
    CHECK(!cat.voice(m7p, 0, &v, &mf));  // this made-up voice has no records to read a voice from
    CHECK(mf.has("voicelib.layout_unknown"));

    // loadSome works through what is left
    VoiceCatalogue all(m.fs());
    all.scan("root");
    CHECK(all.loadSome(4) == 4);
    CHECK(all.loadSome(10) == 2);
    CHECK(all.loadSome(10) == 0);
}

TEST_CASE("voicelib: copying a voice into a song adapts it to the song's chip") {
    MemoryFs m = library();
    VoiceCatalogue cat(m.fs());
    cat.scan("root");
    const int e = cat.findFile("e.vm5");
    Voice al, bright;
    REQUIRE(cat.voice(e, 0, &al));
    REQUIRE(cat.voice(e, 1, &bright));

    // same chip: copied as it is
    Song s5 = makeEmptySong(Target());
    s5.target.chip = Chip::MA5;
    Findings f5;
    const VoiceRef r5 = copyVoiceToSong(s5, al, &f5);
    CHECK(r5.source == VoiceRef::Source::Song);
    REQUIRE(s5.voices.size() == 1);
    CHECK(*s5.voices[0] == al);
    CHECK(f5.empty());

    // MA-5 AL to MA-3: the AL part goes
    Song s3 = makeEmptySong(Target());
    s3.target.chip = Chip::MA3;
    Findings f3;
    const VoiceRef r3 = copyVoiceToSong(s3, al, &f3);
    REQUIRE(r3.source == VoiceRef::Source::Song);
    const Voice& c3 = *s3.voices[(std::size_t)r3.voice];
    CHECK(c3.chip == Chip::MA3);
    CHECK(c3.kind == VoiceKind::Fm);
    CHECK(c3.name == "Filter Lead");
    CHECK(f3.has("voicelib.adapted"));
    CHECK(f3.has("voicelib.changed"));
    CHECK(!smaf::encodeVoiceMessage(c3).empty());

    // MA-5 to MA-2: waveform 20 is out of range, and the message stores two operators
    Song s2 = makeEmptySong(Target());
    s2.target.chip = Chip::MA2;
    Findings f2;
    const VoiceRef r2 = copyVoiceToSong(s2, bright, &f2);
    REQUIRE(r2.source == VoiceRef::Source::Song);
    const Voice& c2 = *s2.voices[(std::size_t)r2.voice];
    CHECK(c2.fm.op[0].ws == 7);
    bool said = false;
    for (const Finding& fi : f2.all()) said = said || fi.detail.find("Waveform of operator 1: 20 became 7") != std::string::npos;
    CHECK(said);
    // a 2-op MA-2 library voice keeps four operators in the file; in the song it stores the two it uses
    Voice fromVma;
    REQUIRE(cat.voice(cat.findFile("fm_temp.vma"), 0, &fromVma));
    CHECK(fromVma.fm.storedOperators == 4);
    const VoiceRef rv = copyVoiceToSong(s2, fromVma);
    CHECK(s2.voices[(std::size_t)rv.voice]->fm.storedOperators == 2);
    CHECK(smaf::encodeVoiceMessage(*s2.voices[(std::size_t)rv.voice])[2] == 0x12);

    // drums move between the two numberings
    Findings fd;
    const VoiceRef rd = copyVoiceToSong(s2, named(makeDrumVoice(Chip::MA3, VoiceKind::Fm, 38), "Snare"), &fd);
    REQUIRE(rd.source == VoiceRef::Source::Song);
    CHECK(s2.voices[(std::size_t)rd.voice]->place.bankMsb == 0x80);
    CHECK(s2.voices[(std::size_t)rd.voice]->place.program == 38);
    CHECK(s2.voices[(std::size_t)rd.voice]->isDrum());
    CHECK(fd.has("voicelib.place"));
    Voice ma2drum = *s2.voices[(std::size_t)rd.voice];
    Song back = makeEmptySong(Target());
    back.target.chip = Chip::MA5;
    const VoiceRef rb = copyVoiceToSong(back, ma2drum);
    const Voice& d5 = *back.voices[(std::size_t)rb.voice];
    CHECK(d5.place.bankMsb == 0x7D);
    CHECK(d5.place.program == 0);
    CHECK(d5.place.key == 38);
    CHECK(d5.fm.drumKey == 38);
    // a second voice at the same place is pointed out; an explicit place is taken as it is
    Findings ft;
    copyVoiceToSong(back, ma2drum, &ft);
    CHECK(ft.has("voicelib.place_taken"));
    VoicePlace where;
    where.bankMsb = 0x7C;
    where.bankLsb = 3;
    where.program = 9;
    const VoiceRef rw = copyVoiceToSong(back, bright, nullptr, &where);
    CHECK(back.voices[(std::size_t)rw.voice]->place == where);

    // a wave voice cannot go to MA-2
    Voice kick;
    REQUIRE(cat.voice(0, 1, &kick));
    Findings fk;
    const VoiceRef rk = copyVoiceToSong(s2, kick, &fk);
    CHECK(rk.source == VoiceRef::Source::None);
    CHECK(fk.has("voicelib.not_playable"));
    CHECK(s2.voices.size() == 3);
}

TEST_CASE("voicelib: editing a song's voices copies on write") {
    Song a = makeEmptySong(Target());
    const int i = addVoice(a, named(makeVoice(Chip::MA3, VoiceKind::Fm, 2), "One"));
    CHECK(i == 0);
    Song b = a;
    Voice& v = editVoice(b, i);
    v.name = "Two";
    v.fm.op[1].tl = 40;
    CHECK(a.voices[0]->name == "One");
    CHECK(b.voices[0]->name == "Two");
    CHECK(a.voices[0]->fm.op[1].tl != 40);
    CHECK(addVoice(b, *a.voices[0]) == 1);
    CHECK(a.voices.size() == 1);
}

TEST_CASE("voicelib: default voice sets") {
    MemoryFs m = library();
    VoiceCatalogue cat(m.fs());
    cat.scan("root");
    Target t;
    t.chip = Chip::MA2;
    CHECK(std::string(defaultVoiceFile(t)) == "fm_temp.vma");
    Findings f;
    const std::vector<Voice> v = defaultVoices(t, cat, &f);
    REQUIRE(v.size() == 3);  // bank 0 only
    CHECK(v[0].name == "GrandPno");
    CHECK(v[0].chip == Chip::MA2);
    CHECK(v[0].fm.storedOperators == 2);
    CHECK(v[1].fm.storedOperators == 4);  // a 4-op algorithm
    t.chip = Chip::MA3;
    t.fmMode = 1;
    CHECK(std::string(defaultVoiceFile(t)) == "DefMA3_32.vm3");
    Findings missing;
    CHECK(defaultVoices(t, cat, &missing).empty());
    CHECK(missing.has("voicelib.default_missing"));
    CHECK(missing.all()[0].detail.find("DefMA3_32.vm3") != std::string::npos);
    t.chip = Chip::MA1;
    Findings none;
    CHECK(defaultVoices(t, cat, &none).empty());
    CHECK(none.has("voicelib.no_defaults"));
}

// Yamaha's own default sets, where the reference material is on this machine.
TEST_CASE("voicelib: the default voices of Yamaha's tools load through the catalogue") {
    int checked = 0;
    struct Case {
        const char* file;
        Chip chip;
        int mode;
        std::size_t count;
    };
    const Case cases[] = {{"fm_temp.vma", Chip::MA2, 0, 2 * 128 + 2 * 61}, {"DefMA3_16.vm3", Chip::MA3, 0, 128 + 2 * 79}, {"DefMA5_32.vm5", Chip::MA5, 1, 128 + 2 * 79}};
    for (const Case& c : cases) {
        const std::vector<std::string> paths = voicetest::referenceFiles({c.file});
        if (paths.empty()) continue;
        VoiceCatalogue cat(edifon::platform::voiceLibraryFs());
        Findings sf;
        cat.scan(edifon::platform::dirName(paths[0]), &sf);
        Target t;
        t.chip = c.chip;
        t.fmMode = (std::uint8_t)c.mode;
        Findings f;
        const std::vector<Voice> voices = defaultVoices(t, cat, &f);
        CAPTURE(c.file);
        CHECK(!f.hasErrors());
        REQUIRE(voices.size() == c.count);
        CHECK(voices[0].name == "GrandPno");
        for (const Voice& v : voices) {
            CHECK(v.chip == c.chip);
            const Bytes msg = smaf::encodeVoiceMessage(v);
            REQUIRE(!msg.empty());
            Voice back;
            REQUIRE(smaf::decodeVoiceMessage(ByteSpan(msg), &back));
            back.name = v.name;
            if (c.chip == Chip::MA2) back.fm.drumKey = v.fm.drumKey;  // no message holds it: the notes play it
            CHECK(back == v);
            if (c.chip == Chip::MA2) CHECK(msg[2] == (operatorCount(v) == 4 ? 0x1C : 0x12));
        }
        checked++;
    }
    if (checked == 0) MESSAGE("no default voice files found; test skipped");
}

TEST_CASE("voicelib: damaged files in a library never crash") {
    MemoryFs base = library();
    voicetest::Rng rng{0xC0FFEEu};
    for (int iter = 0; iter < 300; iter++) {
        MemoryFs m = base;
        for (auto& kv : m.files) voicetest::damage(kv.second, rng);
        VoiceCatalogue cat(m.fs());
        cat.scan("root");
        for (int i = 0; i < (int)cat.files().size(); i++) {
            cat.load(i);
            const CatalogueFile& file = *cat.file(i);
            for (int k = 0; k < (int)file.voices.size() && k < 8; k++) {
                Voice v;
                if (!cat.voice(i, k, &v)) continue;
                Song s = makeEmptySong(Target());
                copyVoiceToSong(s, v);
            }
        }
        Target t;
        t.chip = Chip::MA2;
        defaultVoices(t, cat);
    }
}

// MA-7: the tool's default.m7p, where it is on this machine: bank 7C/00 and kits 0 and 1, every zone of a multi-zone
// voice; the voices that play a wave of the tool's wave library bring it with them.
TEST_CASE("voicelib: the MA-7 default voices keep every zone") {
    const std::vector<std::string> paths = voicetest::referenceFiles({"default.m7p"});
    if (paths.empty()) {
        MESSAGE("default.m7p not found; test skipped");
        return;
    }
    VoiceCatalogue cat(edifon::platform::voiceLibraryFs());
    cat.scan(edifon::platform::dirName(paths[0]));
    Target t;
    t.chip = Chip::MA7;
    CHECK(std::string(defaultVoiceFile(t)) == "default.m7p");
    Findings f;
    const std::vector<Voice> voices = defaultVoices(t, cat, &f);
    CHECK(!f.hasErrors());
    REQUIRE(!voices.empty());
    std::vector<const Voice*> grand;
    int melody = 0, drums = 0, ram = 0;
    for (const Voice& v : voices) {
        CHECK(v.chip == Chip::MA7);
        if (playsRamWave(v)) {
            // the wave of the number the voice names, and long enough for its end point (a wave ends at EP up to its length)
            REQUIRE((v.carriedWave != nullptr));
            CHECK(v.carriedWave->waveNumber == v.wave.waveId);
            Sample s = *v.carriedWave;
            describeVoiceWave(&s, &v.wave);
            const std::uint64_t frames = audio::waveFramesInBytes(s.fileDescription, s.fileWave.size());
            CAPTURE(v.name);
            CHECK(v.wave.end <= frames);
            CHECK(v.wave.end + 2 >= frames);
            ram++;
        }
        if (v.isDrum()) drums++;
        else melody++;
        if (!v.isDrum() && v.place.program == 0) grand.push_back(&v);
        CHECK(!smaf::encodeVoiceMessage(v).empty());
    }
    MESSAGE("default.m7p: " << melody << " melody voices and zones, " << drums << " drum voices, " << ram << " with a wave of their own");
    // GrandPno: five zones on the waves of the piano, keys as the tool writes them (presets.md)
    REQUIRE(grand.size() == 5);
    const int lows[5] = {0x00, 0x35, 0x3A, 0x4E, 0x5E}, highs[5] = {0x34, 0x39, 0x4D, 0x5D, 0x7F};
    for (int z = 0; z < 5; z++) {
        CHECK(grand[(std::size_t)z]->name == "GrandPno");
        CHECK(grand[(std::size_t)z]->place.key == (0x80 | lows[z]));
        CHECK(grand[(std::size_t)z]->zoneHigh == highs[z]);
        CHECK(grand[(std::size_t)z]->wave.rom);
    }
    // Pizz.Str (45) plays a wave of the wave library
    int pizz = 0;
    for (const Voice& v : voices) pizz += !v.isDrum() && v.place.program == 45 && playsRamWave(v);
    CHECK(pizz > 0);
    CHECK(melody >= 120);
}

namespace {

// A list of three wave voices: two on wave 5, one on wave 9, which the file does not hold.
Bytes waveListFile(voicefile::ListFormat format) {
    const Chip chip = format == voicefile::ListFormat::Vm3 ? Chip::MA3 : Chip::MA5;
    voicefile::VoiceList l;
    l.format = format;
    for (int i = 0; i < 3; i++) {
        voicefile::ListVoice v;
        const char* names[] = {"Flute", "Flute low", "Lost"};
        v.voice = named(makeVoice(chip, VoiceKind::Wave), names[i]);
        v.voice.place.program = (std::uint8_t)(i == 2 ? 3 : 1);
        v.voice.wave.rom = false;
        v.voice.wave.mode = 0;
        v.voice.wave.waveId = (std::uint8_t)(i == 2 ? 9 : 5);
        v.voice.wave.fs = 8000;
        v.voice.wave.loop = 40;
        v.voice.wave.end = 199;
        l.voices.push_back(v);
    }
    voicefile::ListChunk c;
    std::memcpy(c.tag, format == voicefile::ListFormat::Vm3 ? "WVM3" : "WVM5", 4);
    c.kind = voicefile::ListChunk::Kind::Waves;
    voicefile::ListWave w;
    w.id = 5;
    w.name = "flute.wav";
    w.header.assign(format == voicefile::ListFormat::Vm3 ? 17 : 1, 0);
    for (int i = 0; i < 100; i++) w.samples.push_back((std::uint8_t)(i * 37 + 11));
    c.waves.push_back(w);
    l.chunks.push_back(c);
    return voicefile::writeVoiceList(l);
}

int waveCount(const Song& s) {
    int n = 0;
    for (const std::shared_ptr<const Sample>& x : s.samples) n += x && x->use == Sample::Use::VoiceWave;
    return n;
}

}  // namespace

TEST_CASE("voicelib: a wave voice brings its wave into the tune") {
    for (const voicefile::ListFormat format : {voicefile::ListFormat::Vm3, voicefile::ListFormat::Vm5}) {
        MemoryFs m;
        m.files[format == voicefile::ListFormat::Vm3 ? "root/w.vm3" : "root/w.vm5"] = waveListFile(format);
        VoiceCatalogue cat(m.fs());
        cat.scan("root");
        Voice flute, low, lost;
        Findings fl;
        REQUIRE(cat.voice(0, 0, &flute, &fl));
        CHECK(fl.empty());
        REQUIRE(cat.voice(0, 1, &low));
        Findings fm;
        REQUIRE(cat.voice(0, 2, &lost, &fm));
        CHECK(fm.has("voicelib.partial"));
        REQUIRE((flute.carriedWave != nullptr));
        CHECK(flute.carriedWave->sound.empty());  // decoded when it is used, not when the library is listed

        Song song = makeEmptySong(Target());
        song.target.chip = flute.chip;
        // the ID the file gave the wave is taken by a wave of the tune
        Sample other;
        other.use = Sample::Use::VoiceWave;
        other.waveNumber = 5;
        other.fileWave = {1, 2, 3, 4};
        addSample(song, other);

        Findings f;
        const VoiceRef a = copyVoiceToSong(song, flute, &f);
        REQUIRE(a.source == VoiceRef::Source::Song);
        CHECK(!f.has("voicelib.wave_missing"));
        REQUIRE(waveCount(song) == 2);
        const Voice& va = *song.voices[(std::size_t)a.voice];
        CHECK((va.carriedWave == nullptr));
        CHECK(va.wave.waveId == 0);
        const std::shared_ptr<const Sample> wave = voiceWaveOf(song, va);
        REQUIRE((wave != nullptr));
        CHECK(wave->name == (format == voicefile::ListFormat::Vm3 ? "Flute" : "flute.wav"));
        CHECK(wave->sound.frames() == 200);
        CHECK(wave->sound.rate == 8000);
        REQUIRE(wave->sound.loops.size() == 1);
        CHECK(wave->sound.loops[0].start == 40);
        CHECK(wave->sound.loops[0].end == 199);

        // a second voice on the same wave uses it again, at a place of its own
        const VoiceRef b = copyVoiceToSong(song, low);
        const Voice& vb = *song.voices[(std::size_t)b.voice];
        CHECK(waveCount(song) == 2);
        CHECK(vb.wave.waveId == 0);
        CHECK(vb.place != song.voices[(std::size_t)a.voice]->place);

        // the wave is not in the file: the voice is copied and the finding says so
        Findings fx;
        copyVoiceToSong(song, lost, &fx);
        CHECK(fx.has("voicelib.wave_missing"));
        CHECK(waveCount(song) == 2);

        // to the chip next door the wave goes too
        Song next = makeEmptySong(Target());
        next.target.chip = flute.chip == Chip::MA3 ? Chip::MA5 : Chip::MA3;
        const VoiceRef n = copyVoiceToSong(next, flute);
        REQUIRE(n.source == VoiceRef::Source::Song);
        CHECK(waveCount(next) == 1);
        CHECK(next.voices[(std::size_t)n.voice]->wave.waveId == 5);

        // and it is in the file that is written, byte for byte
        next.channels[0].voice = n;
        const int p = next.patterns.empty() ? addPattern(next, "p") : 0;
        Note note;
        note.key = 60;
        note.velocity = 100;
        note.length = 480;
        addNote(editPart(next, p, 0), note);
        if (next.playlist.empty()) {
            Clip c;
            c.pattern = p;
            c.length = 1920;
            addClip(next, c);
        }
        Findings fe;
        const std::vector<std::uint8_t> file = exportSmaf(next, SmafExportOptions(), &fe);
        REQUIRE(!file.empty());
        const Song back = importSmaf(ByteSpan(file));
        REQUIRE(waveCount(back) == 1);
        const Voice* played = nullptr;
        for (const std::shared_ptr<const Voice>& v : back.voices)
            if (v && playsRamWave(*v)) played = v.get();
        REQUIRE(played != nullptr);
        const std::shared_ptr<const Sample> kept = voiceWaveOf(back, *played);
        REQUIRE((kept != nullptr));
        CHECK(kept->fileWave == flute.carriedWave->fileWave);
    }
}

TEST_CASE("voicelib: a library voice does not take the place of a preset the tune plays") {
    Song s = makeEmptySong(Target());
    s.target.chip = Chip::MA5;
    s.channels[1].voice = VoiceRef::preset(0x7C, 0, 5);
    const VoiceRef r = copyVoiceToSong(s, [] {
        Voice v = makeVoice(Chip::MA5, VoiceKind::Fm, 2);
        v.place.program = 5;
        v.place.bankLsb = 0;
        return v;
    }());
    const VoicePlace& p = s.voices[(std::size_t)r.voice]->place;
    CHECK(p.bankMsb == 0x7C);
    CHECK(p.bankLsb == 1);
    CHECK(p.program == 5);
}

TEST_CASE("voicelib: a scan skips linked folders and stops when it is asked to") {
    // a tree where "loop" is a junction that leads back to the root, and a folder with a voice file in it
    int listCalls = 0;
    LibraryFs fs;
    fs.list = [&listCalls](const std::string& folder, std::vector<LibraryEntry>* out) {
        listCalls++;
        out->clear();
        if (folder == "root") {
            LibraryEntry loop;
            loop.name = "loop";
            loop.isDir = true;
            loop.link = true;
            LibraryEntry real;
            real.name = "real";
            real.isDir = true;
            out->push_back(loop);
            out->push_back(real);
        } else if (folder == "root/real") {
            LibraryEntry f;
            f.name = "a.vm3";
            f.size = 10;
            out->push_back(f);
        }
        return true;
    };
    fs.read = [](const std::string&, std::vector<std::uint8_t>*, std::uint64_t) { return false; };
    VoiceCatalogue cat(fs);
    cat.scan("root");
    CHECK(cat.files().size() == 1);
    CHECK(listCalls == 2);  // root and real; the junction was not entered

    // asked to stop before the first folder: nothing is listed at all
    listCalls = 0;
    ScanLimits limits;
    limits.cancelled = [] { return true; };
    VoiceCatalogue stopped(fs);
    stopped.scan("root", nullptr, limits);
    CHECK(listCalls == 0);
    CHECK(stopped.files().empty());

    // asked to stop after the root: the sub-folder is not read
    listCalls = 0;
    ScanLimits later;
    later.cancelled = [&listCalls] { return listCalls >= 1; };
    VoiceCatalogue partial(fs);
    partial.scan("root", nullptr, later);
    CHECK(listCalls == 1);
    CHECK(partial.files().empty());
}
