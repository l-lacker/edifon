// The samples and scripts of a song in the project file (format 1.3): kept exactly, and damaged ones read as far as
// they go (src/core/project/project_sample.cpp, project_script.cpp).
#include "doctest.h"

#include "core/model/compare.h"
#include "core/model/edit.h"
#include "core/model/sample.h"
#include "core/model/script.h"
#include "core/project/project.h"
#include "core/project/project_ext.h"

using namespace edifon::core;

namespace {

Sample stereoSample() {
    Sample s;
    s.name = "Guitar \xE3\x82\xAE\xE3\x82\xBF\xE3\x83\xBC";
    s.sourcePath = "C:\\Sounds\\guitar.wav";
    s.use = Sample::Use::StreamWave;
    s.waveNumber = 7;
    s.coding = audio::WaveCoding::Pcm8Offset;
    s.rate = 11025;
    s.stereo = true;
    s.sound.rate = 22050;
    s.sound.channels = 2;
    s.sound.unityNote = 64;
    for (int i = 0; i < 3001; i++) {
        s.sound.samples.push_back((std::int16_t)(i * 37 - 50000 % 65536));
        s.sound.samples.push_back((std::int16_t)(i % 2 ? 32767 : -32768));
    }
    audio::Loop l;
    l.start = 100;
    l.end = 2999;
    s.sound.loops.push_back(l);
    l.start = 0;
    l.end = 3001;
    s.sound.loops.push_back(l);
    s.fileWave = {1, 2, 3, 4, 5, 250};
    s.fileHeader = {0x91, 0x2B, 0x11};
    s.fileDescription.coding = audio::WaveCoding::Pcm8Offset;
    s.fileDescription.channels = 2;
    s.fileDescription.rate = 11025;
    return s;
}

Sample plainSample() {
    Sample s;
    s.name = "beep";
    s.use = Sample::Use::VoiceWave;
    s.waveNumber = 200;
    s.sound.rate = 8000;
    s.sound.channels = 1;
    for (int i = 0; i < 500; i++) s.sound.samples.push_back((std::int16_t)((i * 977) % 20000 - 10000));
    return s;
}

Script japanese() {
    Script s;
    s.number = 63;
    s.text = "HV#J\xE3\x81\x82\xE3\x81\x84";
    s.dialect = ScriptDialect::Japanese;
    s.fileBytes = {'H', 'V', '#', 'J', 0x82, 0xA0, 0x82, 0xA2};
    s.voiceBlock = {'H', 'V', 'D', 0, 0, 0, 0, 2, 9, 9};
    return s;
}

Script notUtf8() {
    Script s;
    s.number = 5;
    s.text = std::string("HV#Gko\xFF\xFEnnichiwa\0end", 20);  // not UTF-8, and a NUL inside
    s.dialect = ScriptDialect::Global;
    return s;
}

Song tuneWithParts() {
    Target t;
    t.chip = Chip::MA5;
    Song s = makeEmptySong(t);
    addSample(s, stereoSample());
    addSample(s, plainSample());
    addScript(s, japanese());
    addScript(s, notUtf8());
    Script chinese;
    chinese.number = 0;
    chinese.text = "HV#Cni3hao3";
    chinese.dialect = ScriptDialect::Chinese;
    addScript(s, chinese);
    return s;
}

}  // namespace

TEST_CASE("project parts: samples and scripts survive a save and a load exactly") {
    const Song s = tuneWithParts();
    Findings f;
    const std::vector<std::uint8_t> bytes = saveProject(s, nullptr, &f);
    CHECK(f.empty());
    Findings g;
    ProjectDetails details;
    const Song back = loadProject(ByteSpan(bytes), &g, nullptr, &details);
    CHECK(g.empty());
    CHECK(details.minor == kProjectMinor);
    REQUIRE(back.samples.size() == 2);
    REQUIRE(back.scripts.size() == 3);
    CHECK(contentEqualSample(*back.samples[0], *s.samples[0]));
    CHECK(contentEqualSample(*back.samples[1], *s.samples[1]));
    CHECK(back.scripts[1]->text == s.scripts[1]->text);  // kept as a piece, byte for byte
    CHECK(songsEqual(s, back));
    // and the same bytes again
    CHECK(saveProject(back) == bytes);
    // the pieces are there by their names
    bool pcm = false, text = false;
    for (const auto& p : details.pieces) {
        pcm = pcm || p.first == "sample/0/pcm";
        text = text || p.first == "script/1/text";
    }
    CHECK(pcm);
    CHECK(text);
}

TEST_CASE("project parts: a file's wave too long to decode keeps only its bytes when the sound's piece is missing") {
    Sample big;
    big.name = "Long";
    big.use = Sample::Use::StreamWave;
    big.waveNumber = 1;
    big.fileDescription.coding = audio::WaveCoding::Adpcm4;
    big.fileDescription.channels = 1;
    big.fileDescription.rate = 8000;
    big.fileHeader = {0x01, 0x10, 0x40};
    big.fileWave.assign(4600u * 1024, 0);  // 9.4 M values, past audio::kMaxDecodedValues
    PieceSet pieces;
    json::Value v;
    Findings f;
    REQUIRE(sampleToJson(big, 0, &v, &pieces, &f));
    PieceSet noPcm;
    for (const PieceSet::Piece& p : pieces.all())
        if (p.name != "sample/0/pcm") noPcm.add(p.name, p.data);
    std::shared_ptr<const Sample> out;
    Findings g;
    REQUIRE(sampleFromJson(v, 0, &noPcm, &out, &g));
    CHECK(g.has("project.piece_missing"));
    CHECK(out->sound.empty());
    CHECK(out->fileWave.size() == big.fileWave.size());
}

TEST_CASE("project parts: a sample whose pieces are damaged is read as far as it goes") {
    PieceSet pieces;
    json::Value v;
    Findings f;
    REQUIRE(sampleToJson(stereoSample(), 0, &v, &pieces, &f));
    // without its samples it is decoded from the file's wave
    PieceSet noPcm;
    for (const PieceSet::Piece& p : pieces.all())
        if (p.name != "sample/0/pcm") noPcm.add(p.name, p.data);
    std::shared_ptr<const Sample> out;
    Findings g;
    REQUIRE(sampleFromJson(v, 0, &noPcm, &out, &g));
    CHECK(g.has("project.piece_missing"));
    CHECK(out->sound.channels == 2);
    CHECK(out->sound.frames() == 3);  // six bytes of 8-bit stereo
    CHECK(out->fileWave == stereoSample().fileWave);
    // with neither, it is not read
    PieceSet none;
    Findings h;
    CHECK_FALSE(sampleFromJson(v, 0, &none, &out, &h));
    CHECK(h.has("project.sample_not_loaded"));
    // a piece that ends inside a frame, loops outside the sound and fields out of range
    json::Value bad = v;
    json::Value sound = bad.get("sound");
    json::Value loops = json::Value::array();
    json::Value outside = json::Value::array();
    outside.push(json::Value::integer(10));
    outside.push(json::Value::integer(999999));
    loops.push(outside);
    loops.push(json::Value::string("x"));
    sound.set("loops", loops);
    sound.set("channels", json::Value::integer(99));
    sound.set("rate", json::Value::integer(-5));
    bad.set("sound", sound);
    bad.set("use", json::Value::string("whatever"));
    bad.set("waveNumber", json::Value::integer(1000000));
    PieceSet odd;
    odd.add("sample/0/pcm", std::vector<std::uint8_t>(37, 0x11));
    Findings k;
    REQUIRE(sampleFromJson(bad, 0, &odd, &out, &k));
    CHECK(k.has("project.bad_field"));
    CHECK(k.has("project.piece_damaged"));
    CHECK(out->sound.channels == audio::kMaxChannels);
    CHECK(out->sound.rate == audio::kMinRate);
    CHECK(out->sound.frames() == 2);  // 37 bytes: two frames of eight channels
    CHECK(out->sound.loops.empty());
    CHECK(out->use == Sample::Use::None);
    CHECK(out->waveNumber == 255);
    // not an object at all
    Findings m;
    CHECK_FALSE(sampleFromJson(json::Value::integer(3), 0, &odd, &out, &m));
}

TEST_CASE("project parts: a script whose pieces are missing keeps its text") {
    PieceSet pieces;
    json::Value v;
    REQUIRE(scriptToJson(japanese(), 2, &v, &pieces, nullptr));
    PieceSet none;
    std::shared_ptr<const Script> out;
    Findings f;
    REQUIRE(scriptFromJson(v, 2, &none, &out, &f));
    CHECK(f.has("project.piece_missing"));
    CHECK(out->text == japanese().text);
    CHECK(out->fileBytes.empty());
    CHECK(out->number == 63);
    // text kept as a piece cannot do without it
    PieceSet p2;
    json::Value w;
    REQUIRE(scriptToJson(notUtf8(), 0, &w, &p2, nullptr));
    Findings g;
    CHECK_FALSE(scriptFromJson(w, 0, &none, &out, &g));
    CHECK(g.has("project.script_not_loaded"));
    // a number out of range and an unknown dialect
    json::Value bad = v;
    bad.set("number", json::Value::integer(64));
    bad.set("dialect", json::Value::string("Q"));
    Findings h;
    REQUIRE(scriptFromJson(bad, 2, &pieces, &out, &h));
    CHECK(h.has("project.bad_field"));
    CHECK(out->number == 0);
    CHECK(out->dialect == ScriptDialect::Japanese);
}

TEST_CASE("project parts: an empty slot stays empty and keeps the indices of the others") {
    Song s = tuneWithParts();
    s.samples.insert(s.samples.begin(), nullptr);
    Findings f;
    const Song back = loadProject(ByteSpan(saveProject(s, nullptr, &f)), &f);
    REQUIRE(back.samples.size() == 3);
    CHECK(back.samples[0].get() == nullptr);
    CHECK(contentEqualSample(*back.samples[2], *s.samples[2]));
}
