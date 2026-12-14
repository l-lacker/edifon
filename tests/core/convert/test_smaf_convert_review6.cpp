// Review six of the converter's second round: what a file can make the importer allocate, file bytes of a sound used
// only where they fit, the graphics track import read, wavetable voices of an edited wave, MA-2 drum keys without a
// voice. Each case is one finding of D:/GitHub/edifon-ref/scratch/reports/review6-findings.md (converter section).
#include "doctest.h"

#include <cstring>
#include <string>
#include <vector>

#include "core/audio/pcm.h"
#include "core/convert/smaf_export.h"
#include "core/convert/smaf_import.h"
#include "core/convert/smaf_source.h"
#include "core/gfx/gtr.h"
#include "core/gfx/gtr_edit.h"
#include "core/model/edit.h"
#include "core/model/sample.h"
#include "core/model/voice.h"
#include "core/check/check.h"
#include "core/smaf/container.h"
#include "core/smaf/voice_msg.h"

using namespace edifon::core;

namespace {

typedef std::vector<std::uint8_t> Bytes;

Song pictureTune() {
    Target t;
    t.chip = edifon::core::Chip::MA5;
    Song s = makeEmptySong(t);
    Note n;
    n.start = 0;
    n.length = 480;
    n.key = 60;
    addNote(editPart(s, 0, 0), n);
    gfx::GtrTrack pic = gfx::newTrack(120, 130);
    gfx::TextSettings ts;
    ts.utf8 = "Hello";
    bool lossy = false;
    gfx::addEvent(pic, gfx::sequenceFor(pic, 0x20), 5, 0x40, gfx::textEventBody(pic, ts, &lossy));
    setGraphics(s, std::make_shared<const gfx::GtrTrack>(pic));
    return s;
}

std::vector<smaf::ChunkId> gtrIds(const Bytes& b) {
    std::vector<smaf::ChunkId> ids;
    const smaf::File f = smaf::read(ByteSpan(b));
    for (const smaf::Chunk& c : f.chunks)
        if (c.hasPrefix(smaf::id::kGraphicsTrack)) ids.push_back(c.id);
    return ids;
}

// A tune for MA-5 whose first score track's setup data holds these messages, written as a file.
Bytes withSetup(const std::vector<Bytes>& messages) {
    Target t;
    t.chip = edifon::core::Chip::MA5;
    Song s = makeEmptySong(t);
    Note n;
    n.start = 0;
    n.length = 480;
    n.key = 60;
    addNote(editPart(s, 0, 0), n);
    smaf::File f = smaf::read(ByteSpan(exportSmaf(s, SmafExportOptions(), nullptr)));
    Bytes setup;
    for (const Bytes& m : messages) setup.insert(setup.end(), m.begin(), m.end());
    for (smaf::Chunk& c : f.chunks) {
        if (!c.hasPrefix(smaf::id::kScoreTrack)) continue;
        smaf::Chunk su;
        su.id = smaf::id::kSetup;
        su.data = setup;
        bool placed = false;
        for (smaf::Chunk& k : c.children)
            if (k.id == smaf::id::kSetup) {
                k.data.insert(k.data.end(), setup.begin(), setup.end());
                placed = true;
            }
        if (!placed) {
            std::size_t at = 0;
            while (at < c.children.size() && c.children[at].id != smaf::id::kSequence) at++;
            c.children.insert(c.children.begin() + (std::ptrdiff_t)at, su);
        }
        break;
    }
    return smaf::writeFresh(f);
}

Bytes waveMsg(int id, std::uint8_t fill, std::size_t size) {
    smaf::WaveMessage w;
    w.chip = edifon::core::Chip::MA5;
    w.id = (std::uint8_t)id;
    w.samples.assign(size, fill);
    return smaf::encodeWaveMessage(w);
}

bool hasFinding(const Findings& f, const char* code) {
    for (const Finding& x : f.all())
        if (x.code == code) return true;
    return false;
}

// An MA-5 tune with stream sounds 1..count, written, and then each sound's wave replaced by this many bytes of
// silent 4-bit ADPCM (8000 Hz mono: two values a byte).
Bytes streamTune(int count, std::size_t waveBytes) {
    Target t;
    t.chip = edifon::core::Chip::MA5;
    Song song = makeEmptySong(t);
    song.channels[9].role = ChannelRole::Audio;
    song.channels[9].followsKey = false;
    for (int i = 1; i <= count; i++) {
        Sample s;
        s.name = "Sound " + std::to_string(i);
        s.sound.rate = 8000;
        s.sound.samples.assign(800, 1000);
        s.use = Sample::Use::StreamWave;
        s.waveNumber = i;
        s.coding = audio::WaveCoding::Adpcm4;
        s.rate = 8000;
        addSample(song, s);
        Note n;
        n.start = (Tick)(i - 1) * 480;
        n.length = 240;
        n.key = (std::uint8_t)keyForWave(s.use, i);
        addNote(editPart(song, 0, 9), n);
    }
    smaf::File f = smaf::read(ByteSpan(exportSmaf(song, SmafExportOptions(), nullptr)));
    int replaced = 0;
    for (smaf::Chunk& c : f.chunks)
        for (smaf::Chunk& k : c.children)
            if (k.id == smaf::id::kStreamPcm)
                for (smaf::Chunk& w : k.children) {
                    w.data.resize(3);
                    w.data.resize(3 + waveBytes, 0);
                    replaced++;
                }
    REQUIRE(replaced == count);
    return smaf::writeFresh(f);
}

}  // namespace

TEST_CASE("review 6, 3: a sound longer than Edifon decodes keeps its bytes and is saved as it was") {
    // one sound of 9 M values: over the limit of one
    {
        const Bytes file = streamTune(1, 4600 * 1024);
        Findings f;
        const Song song = importSmaf(ByteSpan(file), SmafImportOptions(), &f);
        CHECK(!f.hasErrors());
        CHECK(hasFinding(f, "convert.smaf.sound_not_decoded"));
        REQUIRE(song.samples.size() == 1);
        CHECK(song.samples[0]->sound.empty());
        CHECK(song.samples[0]->fileWave.size() == 4600u * 1024);
        CHECK(exportSmaf(song, SmafExportOptions(), nullptr) == file);
        // a note added: the sound's bytes are written as they were
        Song noted = song;
        Note n;
        n.start = 2000;
        n.length = 240;
        n.key = 60;
        addNote(editPart(noted, 0, 0), n);
        const Song back = importSmaf(ByteSpan(exportSmaf(noted, SmafExportOptions(), nullptr)), SmafImportOptions(), nullptr);
        REQUIRE(back.samples.size() == 1);
        CHECK(back.samples[0]->fileWave == song.samples[0]->fileWave);
    }
    // five sounds of 5 M values each: four are decoded (20 M), the fifth would pass the 24 M of a song
    {
        const Bytes file = streamTune(5, 2560 * 1024);
        Findings f;
        const Song song = importSmaf(ByteSpan(file), SmafImportOptions(), &f);
        CHECK(hasFinding(f, "convert.smaf.sound_not_decoded"));
        REQUIRE(song.samples.size() == 5);
        int decoded = 0;
        for (const auto& s : song.samples)
            if (!s->sound.empty()) decoded++;
        CHECK(decoded == 4);
        CHECK(exportSmaf(song, SmafExportOptions(), nullptr) == file);
    }
}

TEST_CASE("review 6, 2: a file of very many wave messages makes one sample per wave ID, the last of each") {
    std::vector<Bytes> msgs;
    for (int i = 0; i < 3000; i++) msgs.push_back(waveMsg(i % 3, (std::uint8_t)(i & 0x7F), 16));
    const Bytes file = withSetup(msgs);
    Findings f;
    const Song song = importSmaf(ByteSpan(file), SmafImportOptions(), &f);
    CHECK(!f.hasErrors());
    CHECK(hasFinding(f, "convert.smaf.wave_repeated"));
    int waves = 0;
    for (const auto& s : song.samples)
        if (s && s->use == Sample::Use::VoiceWave) {
            waves++;
            // the last message of the ID: i = 2997 + ID
            REQUIRE(!s->fileWave.empty());
            CHECK(s->fileWave[0] == (std::uint8_t)((2997 + s->waveNumber) & 0x7F));
        }
    CHECK(waves == 3);
    // saved unchanged: the same bytes; the checks see no clash
    CHECK(exportSmaf(song, SmafExportOptions(), nullptr) == file);
    for (const Issue& is : checkSong(song)) CHECK(is.code != "check.samples.number");
    // a note added: every message is still there, the sounds of the last ones too
    Song noted = song;
    Note n;
    n.start = 960;
    n.length = 240;
    n.key = 64;
    addNote(editPart(noted, 0, 0), n);
    const Bytes again = exportSmaf(noted, SmafExportOptions(), nullptr);
    const Song back = importSmaf(ByteSpan(again), SmafImportOptions(), nullptr);
    int backWaves = 0;
    for (const auto& s : back.samples)
        if (s && s->use == Sample::Use::VoiceWave) {
            backWaves++;
            CHECK(s->fileWave[0] == (std::uint8_t)((2997 + s->waveNumber) & 0x7F));
        }
    CHECK(backWaves == 3);
}

TEST_CASE("review 6, 2: setup data of more messages than any file needs is split only so far") {
    std::vector<Bytes> msgs;
    for (int i = 0; i < 20000; i++) msgs.push_back(waveMsg(i & 0x7F, 1, 1));
    const Bytes file = withSetup(msgs);
    Findings sf;
    const smaf::File parsed = smaf::read(ByteSpan(file));
    const smaf::Chunk* su = nullptr;
    for (const smaf::Chunk& c : parsed.chunks)
        if (c.hasPrefix(smaf::id::kScoreTrack))
            for (const smaf::Chunk& k : c.children)
                if (k.id == smaf::id::kSetup) su = &k;
    REQUIRE(su != nullptr);
    const std::vector<smaf::SetupMessage> split = smaf::splitSetup(ByteSpan(su->data), smaf::SetupFormat::MobileStandard, &sf);
    CHECK(split.size() == smaf::kMaxSetupMessages + 1);
    CHECK(split.back().kind == smaf::SetupKind::Rest);
    CHECK(split.back().offset + split.back().size == su->data.size());
    CHECK(hasFinding(sf, "setup.many"));
    Findings f;
    const Song song = importSmaf(ByteSpan(file), SmafImportOptions(), &f);
    CHECK(hasFinding(f, "convert.smaf.setup_many"));
    std::size_t waves = 0;
    for (const auto& s : song.samples)
        if (s && s->use == Sample::Use::VoiceWave) waves++;
    CHECK(waves == 128);
    CHECK(exportSmaf(song, SmafExportOptions(), nullptr) == file);
}

TEST_CASE("review 6, 12: MA-2 drum notes on keys the kits have no sound for are left out, and the check says so") {
    Target t;
    t.chip = edifon::core::Chip::MA2;
    Song s = makeEmptySong(t);
    s.channels[9].role = ChannelRole::Drums;
    s.channels[9].voice = VoiceRef::preset(123, 0, 0);
    int at = 0;
    for (int key : {36, 38, 87, 36}) {
        Note n;
        n.start = (Tick)(at++ * 240);
        n.length = 120;
        n.key = (std::uint8_t)key;
        addNote(editPart(s, 0, 9), n);
    }
    // a default set with the kit's keys 24 to 84, as fm_temp.vma has them
    std::vector<Voice> defaults;
    for (int key = kMa2DrumKeyLow; key <= kMa2DrumKeyHigh; key++) {
        Voice v = makeVoice(edifon::core::Chip::MA2, VoiceKind::Fm, 2);
        v.place.bankMsb = 0x80;
        v.place.bankLsb = 0;
        v.place.program = (std::uint8_t)key;
        defaults.push_back(v);
    }
    SmafExportOptions o;
    o.defaultVoices = &defaults;
    Findings f;
    const Bytes file = exportSmaf(s, o, &f);
    for (const Finding& x : f.all())
        if (x.severity == Severity::Error) MESSAGE(x.code << ": " << x.detail);
    CHECK(!f.hasErrors());
    REQUIRE(!file.empty());
    bool told = false;
    for (const Finding& x : f.all())
        if (x.code == "convert.smaf.dropped" && x.detail.find("drum notes on keys") != std::string::npos) told = true;
    CHECK(told);
    const Song back = importSmaf(ByteSpan(file), SmafImportOptions(), nullptr);
    std::size_t notes = 0;
    for (const FlatChannel& fc : flatten(back)) notes += fc.notes.size();
    CHECK(notes == 3);
    // the check: one issue for the channel, its fix removes the note
    int issues = 0;
    for (const Issue& is : checkSong(s))
        if (is.code == "check.voices.drum_key") {
            issues++;
            CHECK(is.found == 1);
            REQUIRE(is.fix.apply);
            const Song fixed = is.fix.apply(s);
            CHECK(flatten(fixed)[9].notes.size() == 3);
        }
    CHECK(issues == 1);
    // no voice of the kit at all (no voices folder): the save still stops, as before
    std::vector<Voice> none;
    o.defaultVoices = &none;
    Findings g;
    exportSmaf(s, o, &g);
    CHECK(hasFinding(g, "convert.smaf.no_voice"));
}

TEST_CASE("review 6, 13: whether the default set is needed is the exporter's own rule") {
    // MA-3: the song defines drum kit 7D/00/0 for key 36 only and plays 36 and 38: key 38 needs the default set
    Target t;
    t.chip = edifon::core::Chip::MA3;
    Song s = makeEmptySong(t);
    s.channels[9].role = ChannelRole::Drums;
    s.channels[9].voice = VoiceRef::preset(0x7D, 0, 0);
    Voice kick = makeVoice(edifon::core::Chip::MA3, VoiceKind::Fm, 2);
    kick.place.bankMsb = 0x7D;
    kick.place.bankLsb = 0;
    kick.place.program = 0;
    kick.place.key = 36;
    addVoice(s, kick);
    int at = 0;
    for (int key : {36, 38}) {
        Note n;
        n.start = (Tick)(at++ * 240);
        n.length = 120;
        n.key = (std::uint8_t)key;
        addNote(editPart(s, 0, 9), n);
    }
    CHECK(needsDefaultVoices(s));
    // only key 36: the song's voice is enough
    Song one = s;
    removeNotes(editPart(one, 0, 9), std::vector<int>(1, 1));
    CHECK_FALSE(needsDefaultVoices(one));
    // MA-2: a file whose only score track is the second (channels 5 to 8); a note added on channel 1 plays a
    // built-in voice, which the first track, new in the file, has to define
    std::vector<Voice> defaults;
    for (int p = 0; p < 128; p++) {
        Voice v = makeVoice(edifon::core::Chip::MA2, VoiceKind::Fm, 2);
        v.place.bankMsb = 0;
        v.place.bankLsb = 0;
        v.place.program = (std::uint8_t)p;
        defaults.push_back(v);
    }
    Target t2;
    t2.chip = edifon::core::Chip::MA2;
    Song m = makeEmptySong(t2);
    Note n;
    n.start = 0;
    n.length = 240;
    n.key = 60;
    addNote(editPart(m, 0, 4), n);
    SmafExportOptions o;
    o.defaultVoices = &defaults;
    Findings f;
    smaf::File written = smaf::read(ByteSpan(exportSmaf(m, o, &f)));
    std::vector<smaf::Chunk> kept;
    for (const smaf::Chunk& c : written.chunks)
        if (c.id != smaf::chunkId3("MTR", 1)) kept.push_back(c);
    REQUIRE(kept.size() + 1 == written.chunks.size());
    written.chunks = kept;
    const Bytes file = smaf::writeFresh(written);
    const Song opened = importSmaf(ByteSpan(file), SmafImportOptions(), nullptr);
    REQUIRE(opened.source.get() != nullptr);
    REQUIRE(opened.source->tracks.size() == 1);
    CHECK_FALSE(needsDefaultVoices(opened));
    Song added = opened;
    addNote(editPart(added, 0, 0), n);
    const bool needs = needsDefaultVoices(added);
    Findings without;
    exportSmaf(added, SmafExportOptions(), &without);
    // the rule and the exporter agree: it asks exactly when a write without the set misses a voice
    MESSAGE("MA-2 file with a new first track: needs the default set " << needs);
    CHECK(needs);
    CHECK(needs == hasFinding(without, "convert.smaf.no_voice"));
    Findings with;
    exportSmaf(added, o, &with);
    CHECK(!with.hasErrors());
}

TEST_CASE("review 6, 7: a graphics track of another number than 0 is the one replaced") {
    const Bytes made = exportSmaf(pictureTune(), SmafExportOptions(), nullptr);
    REQUIRE(!made.empty());
    smaf::File f = smaf::read(ByteSpan(made));
    bool renamed = false;
    for (smaf::Chunk& c : f.chunks)
        if (c.id == smaf::chunkId3("GTR", 0)) {
            c.id = smaf::chunkId3("GTR", 1);
            renamed = true;
        }
    REQUIRE(renamed);
    const Bytes one = smaf::writeFresh(f);
    const Song opened = importSmaf(ByteSpan(one), SmafImportOptions(), nullptr);
    REQUIRE(opened.graphics.get() != nullptr);
    // unchanged: the same bytes, one graphics track
    CHECK(exportSmaf(opened, SmafExportOptions(), nullptr) == one);
    // a note added: still one graphics track, the source's
    Song noted = opened;
    Note n;
    n.start = 960;
    n.length = 240;
    n.key = 64;
    addNote(editPart(noted, 0, 0), n);
    const std::vector<smaf::ChunkId> afterNote = gtrIds(exportSmaf(noted, SmafExportOptions(), nullptr));
    REQUIRE(afterNote.size() == 1);
    CHECK(afterNote[0] == smaf::chunkId3("GTR", 1));
    // the picture edited: written into the same chunk
    Song edited = opened;
    gfx::GtrTrack pic = *opened.graphics;
    gfx::TextSettings ts;
    ts.utf8 = "Bye";
    bool lossy = false;
    gfx::addEvent(pic, gfx::sequenceFor(pic, 0x20), 50, 0x40, gfx::textEventBody(pic, ts, &lossy));
    setGraphics(edited, std::make_shared<const gfx::GtrTrack>(pic));
    const Bytes e = exportSmaf(edited, SmafExportOptions(), nullptr);
    const std::vector<smaf::ChunkId> afterEdit = gtrIds(e);
    REQUIRE(afterEdit.size() == 1);
    CHECK(afterEdit[0] == smaf::chunkId3("GTR", 1));
    const Song back = importSmaf(ByteSpan(e), SmafImportOptions(), nullptr);
    REQUIRE(back.graphics.get() != nullptr);
    CHECK(gfx::encodeGtr(*back.graphics) == gfx::encodeGtr(pic));
    // the pictures removed: the track goes, and the file is not the source's
    Song removed = opened;
    setGraphics(removed, nullptr);
    const Bytes r = exportSmaf(removed, SmafExportOptions(), nullptr);
    CHECK(gtrIds(r).empty());
    CHECK(r != one);
}
