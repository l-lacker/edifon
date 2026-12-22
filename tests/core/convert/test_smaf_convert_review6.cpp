// Review six of the converter's second round: what a file can make the importer allocate, file bytes of a sound used
// only where they fit, the graphics track import read, wavetable voices of an edited wave, MA-2 drum keys without a
// voice. Each case is one finding of the sixth review, converter section, by its number.
#include "doctest.h"

#include <algorithm>
#include <cstring>
#include <string>
#include <vector>

#include "core/audio/pcm.h"
#include "core/convert/fit.h"
#include "core/convert/smaf_export.h"
#include "core/convert/smaf_import.h"
#include "core/convert/smaf_source.h"
#include "core/gfx/gtr.h"
#include "core/gfx/gtr_edit.h"
#include "core/model/edit.h"
#include "core/model/sample.h"
#include "core/model/voice.h"
#include "core/media_test_util.h"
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

// A tune of one stream sound (1 s of a 1000 Hz tone) on channel 10, for a chip.
Song toneTune(edifon::core::Chip chip, std::uint32_t rate, bool stereo) {
    Target t;
    t.chip = chip;
    Song song = makeEmptySong(t);
    song.channels[9].role = ChannelRole::Audio;
    song.channels[9].followsKey = false;
    Sample s;
    s.name = "Tone";
    s.sound.rate = rate;
    s.sound.channels = stereo ? 2 : 1;
    const std::size_t frames = rate;
    for (std::size_t i = 0; i < frames; i++)
        for (int c = 0; c < s.sound.channels; c++) s.sound.samples.push_back((std::int16_t)(((i * 1000 / rate) % 2 == 0 ? 8000 : -8000) * (c + 1) / 2));
    s.use = Sample::Use::StreamWave;
    s.waveNumber = 1;
    s.coding = audio::WaveCoding::Adpcm4;
    s.rate = rate;
    s.stereo = stereo;
    addSample(song, s);
    Note n;
    n.start = 0;
    n.length = 480;
    n.key = (std::uint8_t)keyForWave(s.use, 1);
    addNote(editPart(song, 0, 9), n);
    return song;
}

const Sample* firstOfUse(const Song& s, Sample::Use use) {
    for (const auto& x : s.samples)
        if (x && x->use == use) return x.get();
    return nullptr;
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
    // the tune's own drums: in the preset kit in place of its sound, or in a kit of the tune (the other keys then play
    // the preset kit's), each written once; one on key 87 makes that key sound
    for (int kit : {0, 3}) {
        CAPTURE(kit);
        Song own = s;
        own.channels[9].voice = VoiceRef::preset(123, 0, (std::uint8_t)kit);
        for (int key : {38, 87}) {
            Voice v = makeVoice(edifon::core::Chip::MA2, VoiceKind::Fm, 4);
            v.place.bankMsb = (std::uint8_t)(0x80 + kit);
            v.place.bankLsb = 0;
            v.place.program = (std::uint8_t)key;
            v.slot = (std::uint8_t)(key == 38 ? 0 : 1);
            addVoice(own, v);
        }
        Findings g;
        const Song read = importSmaf(ByteSpan(exportSmaf(own, o, &g)), SmafImportOptions(), nullptr);
        CHECK_FALSE(hasFinding(g, "convert.smaf.dropped"));
        std::vector<std::pair<int, int>> places;
        for (const std::shared_ptr<const Voice>& v : read.voices) places.push_back(std::make_pair(v->place.bankMsb & 0x7F, (int)v->place.program));
        std::sort(places.begin(), places.end());
        const std::vector<std::pair<int, int>> want = kit == 0 ? std::vector<std::pair<int, int>>{{0, 36}, {0, 38}, {0, 87}}
                                                               : std::vector<std::pair<int, int>>{{0, 36}, {3, 38}, {3, 87}};
        CHECK(places == want);
        for (const Issue& is : checkSong(own)) CHECK(is.code != "check.voices.drum_key");
        // and the fitter leaves the tune's kit to the channel
        CHECK(fitSong(own, own.target).song.channels[9].voice == own.channels[9].voice);
    }
    // a tune from another chip's file saved for MA-2 is a new MA-2 file too: its drum notes on such keys are left out
    // as well, not an Error that stops the save (the check counts them for it alike)
    {
        Song fromMa5 = s;
        auto src = std::make_shared<SourceFile>();
        src->generation = smaf::Generation::MA5;
        fromMa5.source = src;
        Findings h;
        const Bytes converted = exportSmaf(fromMa5, o, &h);
        for (const Finding& x : h.all())
            if (x.severity == Severity::Error) MESSAGE(x.code << ": " << x.detail);
        CHECK(!h.hasErrors());
        CHECK(!converted.empty());
        CHECK(hasFinding(h, "convert.smaf.dropped"));
        // and its drum notes select the kit's voice of each key, as in a tune made here: the drum channel of both
        // files is read back alike
        const std::vector<FlatChannel> a = flatten(importSmaf(ByteSpan(converted), SmafImportOptions(), nullptr));
        const std::vector<FlatChannel> b = flatten(importSmaf(ByteSpan(file), SmafImportOptions(), nullptr));
        std::size_t notesA = 0, notesB = 0, changesA = 0, changesB = 0;
        for (const FlatChannel& fc : a) { notesA += fc.notes.size(); changesA += fc.voiceChanges.size(); }
        for (const FlatChannel& fc : b) { notesB += fc.notes.size(); changesB += fc.voiceChanges.size(); }
        CHECK(notesA == 3);
        CHECK(notesA == notesB);
        CHECK(changesA == changesB);
        int counted = 0;
        for (const Issue& is : checkSong(fromMa5))
            if (is.code == "check.voices.drum_key") counted++;
        CHECK(counted == 1);
    }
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

TEST_CASE("review 6, 4 and 9: a sound's file bytes are used only where they fit the chip and the use") {
    // an MA-5 stereo sound saved for MA-3: the MA-3 has no stereo, so it is encoded again in mono
    {
        const Song opened = importSmaf(ByteSpan(exportSmaf(toneTune(edifon::core::Chip::MA5, 8000, true), SmafExportOptions(), nullptr)), SmafImportOptions(), nullptr);
        const Sample* was = firstOfUse(opened, Sample::Use::StreamWave);
        REQUIRE(was != nullptr);
        REQUIRE(was->fileDescription.channels == 2);
        Song ma3 = opened;
        ma3.target.chip = edifon::core::Chip::MA3;
        const Song back = importSmaf(ByteSpan(exportSmaf(ma3, SmafExportOptions(), nullptr)), SmafImportOptions(), nullptr);
        const Sample* now = firstOfUse(back, Sample::Use::StreamWave);
        REQUIRE(now != nullptr);
        CHECK(now->fileDescription.channels == 1);
    }
    // an MA-7 sound at 32000 Hz on an MA-5, whose streams play at most 24000 Hz: the check's fix lets the rate be
    // chosen, and the sound is then saved at a rate the MA-5 plays
    {
        const Song opened = importSmaf(ByteSpan(exportSmaf(toneTune(edifon::core::Chip::MA7, 32000, false), SmafExportOptions(), nullptr)), SmafImportOptions(), nullptr);
        Song ma5 = opened;
        ma5.target.chip = edifon::core::Chip::MA5;
        bool fixed = false;
        for (const Issue& is : checkSong(ma5))
            if (is.code == "check.samples.rate" && is.fix.apply) {
                ma5 = is.fix.apply(ma5);
                fixed = true;
                break;
            }
        CHECK(fixed);
        const Song back = importSmaf(ByteSpan(exportSmaf(ma5, SmafExportOptions(), nullptr)), SmafImportOptions(), nullptr);
        const Sample* now = firstOfUse(back, Sample::Use::StreamWave);
        REQUIRE(now != nullptr);
        CHECK(now->fileDescription.rate <= 24000);
    }
    // a wavetable wave made a stream sound: its Mwa is encoded, not the wave message's bytes with a stream header
    {
        Song made = toneTune(edifon::core::Chip::MA5, 8000, false);
        editSample(made, 0).use = Sample::Use::VoiceWave;
        editSample(made, 0).waveNumber = 3;
        const Song opened = importSmaf(ByteSpan(exportSmaf(made, SmafExportOptions(), nullptr)), SmafImportOptions(), nullptr);
        const Sample* wave = firstOfUse(opened, Sample::Use::VoiceWave);
        REQUIRE(wave != nullptr);
        REQUIRE(wave->fileHeader.size() == 1);
        Song moved = opened;
        for (int i = 0; i < (int)moved.samples.size(); i++)
            if (moved.samples[(std::size_t)i]->use == Sample::Use::VoiceWave) {
                editSample(moved, i).use = Sample::Use::StreamWave;
                editSample(moved, i).waveNumber = 1;
            }
        const Song back = importSmaf(ByteSpan(exportSmaf(moved, SmafExportOptions(), nullptr)), SmafImportOptions(), nullptr);
        const Sample* now = firstOfUse(back, Sample::Use::StreamWave);
        REQUIRE(now != nullptr);
        CHECK(now->fileHeader.size() == 3);
        CHECK(now->fileDescription.rate == 8000);
        // as long as the wave was, give or take the encoder's padding
        CHECK(now->sound.frames() + 16 >= wave->sound.frames());
        CHECK(now->sound.frames() <= wave->sound.frames() + 16);
    }
}

TEST_CASE("review 6, 11: a wave ID given to another sound takes that sound's bytes, not the message's") {
    Song made = toneTune(edifon::core::Chip::MA5, 8000, false);
    editSample(made, 0).use = Sample::Use::VoiceWave;
    editSample(made, 0).waveNumber = 5;
    Sample other = *made.samples[0];
    other.name = "Other";
    other.waveNumber = 6;
    for (std::int16_t& v : other.sound.samples) v = (std::int16_t)(v / 4);
    addSample(made, other);
    const Song opened = importSmaf(ByteSpan(exportSmaf(made, SmafExportOptions(), nullptr)), SmafImportOptions(), nullptr);
    int a = -1, b = -1;
    for (int i = 0; i < (int)opened.samples.size(); i++) {
        if (opened.samples[(std::size_t)i]->use != Sample::Use::VoiceWave) continue;
        if (opened.samples[(std::size_t)i]->waveNumber == 5) a = i;
        if (opened.samples[(std::size_t)i]->waveNumber == 6) b = i;
    }
    REQUIRE(a >= 0);
    REQUIRE(b >= 0);
    const std::vector<std::uint8_t> bBytes = opened.samples[(std::size_t)b]->fileWave;
    REQUIRE((bBytes != opened.samples[(std::size_t)a]->fileWave));
    // the second sound takes number 5 and the first is removed
    Song edited = opened;
    editSample(edited, b).waveNumber = 5;
    removeSample(edited, a);
    const Song back = importSmaf(ByteSpan(exportSmaf(edited, SmafExportOptions(), nullptr)), SmafImportOptions(), nullptr);
    int waves = 0;
    for (const auto& s : back.samples)
        if (s->use == Sample::Use::VoiceWave) {
            waves++;
            CHECK(s->waveNumber == 5);
            CHECK((s->fileWave == bBytes));
        }
    CHECK(waves == 1);
}

TEST_CASE("review 6, 8: the voices of a wavetable wave encoded again get its rate, format and points") {
    Target t;
    t.chip = edifon::core::Chip::MA5;
    Song s = makeEmptySong(t);
    Sample w;
    w.name = "Wave";
    w.sound.rate = 8000;
    for (int i = 0; i < 8000; i++) w.sound.samples.push_back((std::int16_t)((i / 4) % 2 == 0 ? 6000 : -6000));
    w.use = Sample::Use::VoiceWave;
    w.waveNumber = 0;
    w.coding = audio::WaveCoding::Adpcm4;
    w.rate = 8000;
    addSample(s, w);
    // two voices of the wave with their own points
    for (int k = 0; k < 2; k++) {
        Voice v = makeVoice(edifon::core::Chip::MA5, VoiceKind::Wave);
        v.place.bankMsb = 0x7C;
        v.place.bankLsb = 1;
        v.place.program = (std::uint8_t)k;
        v.wave.rom = false;
        v.wave.waveId = 0;
        v.wave.fs = (std::uint16_t)(k == 0 ? 8000 : 12000);
        v.wave.mode = 0;
        v.wave.loop = (std::uint16_t)(k == 0 ? 2000 : 100);
        v.wave.end = (std::uint16_t)(k == 0 ? 7999 : 3000);
        const int index = addVoice(s, v);
        s.channels[(std::size_t)k].voice = VoiceRef::song(index);
        Note n;
        n.start = 0;
        n.length = 480;
        n.key = 60;
        addNote(editPart(s, 0, k), n);
    }
    const Song opened = importSmaf(ByteSpan(exportSmaf(s, SmafExportOptions(), nullptr)), SmafImportOptions(), nullptr);
    int wi = -1;
    for (int i = 0; i < (int)opened.samples.size(); i++)
        if (opened.samples[(std::size_t)i]->use == Sample::Use::VoiceWave) wi = i;
    REQUIRE(wi >= 0);
    // import gives the sample the first voice's loop
    REQUIRE(opened.samples[(std::size_t)wi]->sound.loops.size() == 1);
    CHECK(opened.samples[(std::size_t)wi]->sound.loops[0].start == 2000);
    CHECK(opened.samples[(std::size_t)wi]->sound.loops[0].end == 7999);
    auto wavesOf = [](const Song& song, std::vector<WaveData>* out, std::size_t* frames) {
        out->clear();
        for (const auto& v : song.voices)
            if (v && v->kind == VoiceKind::Wave) out->push_back(v->wave);
        for (const auto& x : song.samples)
            if (x->use == Sample::Use::VoiceWave) *frames = x->sound.frames();
    };
    std::vector<WaveData> waves;
    std::size_t frames = 0;
    // louder only: the same length, so every voice keeps its own points
    {
        Song louder = opened;
        Sample& e = editSample(louder, wi);
        for (std::int16_t& v : e.sound.samples) v = (std::int16_t)(v + v / 4);
        e.fileWave.clear();
        e.fileHeader.clear();
        wavesOf(importSmaf(ByteSpan(exportSmaf(louder, SmafExportOptions(), nullptr)), SmafImportOptions(), nullptr), &waves, &frames);
        REQUIRE(waves.size() == 2);
        CHECK(waves[0].loop == 2000);
        CHECK(waves[0].end == 7999);
        CHECK(waves[1].loop == 100);
        CHECK(waves[1].end == 3000);
    }
    // cut to its first 4000 frames: the loop is gone with the cut, and no point lies past the new end
    {
        Song cut = opened;
        Sample& e = editSample(cut, wi);
        audio::trim(e.sound, 0, 4000);
        e.fileWave.clear();
        e.fileHeader.clear();
        wavesOf(importSmaf(ByteSpan(exportSmaf(cut, SmafExportOptions(), nullptr)), SmafImportOptions(), nullptr), &waves, &frames);
        REQUIRE(waves.size() == 2);
        CHECK(frames <= 4100);
        for (const WaveData& d : waves) {
            CHECK(d.end <= frames);
            CHECK(d.loop <= d.end);
        }
        CHECK(waves[1].loop == 100);
        CHECK(waves[1].end == 3000);
    }
    // a new loop set in the sample: every voice plays it
    {
        Song looped = opened;
        Sample& e = editSample(looped, wi);
        e.sound.loops.assign(1, audio::Loop{1000, 5000});
        e.fileWave.clear();
        e.fileHeader.clear();
        wavesOf(importSmaf(ByteSpan(exportSmaf(looped, SmafExportOptions(), nullptr)), SmafImportOptions(), nullptr), &waves, &frames);
        REQUIRE(waves.size() == 2);
        for (const WaveData& d : waves) {
            CHECK(d.loop == 1000);
            CHECK(d.end == 5000);
        }
    }
    // asked for 16000 Hz: resampled, so each voice's rate and points double
    {
        Song faster = opened;
        Sample& e = editSample(faster, wi);
        e.rate = 16000;
        e.fileWave.clear();
        e.fileHeader.clear();
        wavesOf(importSmaf(ByteSpan(exportSmaf(faster, SmafExportOptions(), nullptr)), SmafImportOptions(), nullptr), &waves, &frames);
        REQUIRE(waves.size() == 2);
        CHECK(waves[0].fs == 16000);
        CHECK(waves[1].fs == 24000);
        CHECK(waves[1].loop == 200);
        CHECK(waves[1].end == 6000);
        CHECK(waves[0].end <= frames);
    }
}

TEST_CASE("review 6, 4: a corpus ringtone with a note added keeps the bytes of every sound it had") {
    // the bytes of a sound go back only where they fit the chip (smaf_export.cpp fileBytesFit); Yamaha's own files
    // must all fit their own chip, or an edit elsewhere would encode their sounds again
    std::vector<std::string> files;
    mediatest::findFiles(mediatest::corpusRoot(), ".mmf", &files);
    if (files.empty()) {
        MESSAGE("no corpus; skipped");
        return;
    }
    std::sort(files.begin(), files.end());
    std::size_t tried = 0, sounds = 0, kept = 0;
    std::string firstLost;
    for (std::size_t i = 0; i < files.size(); i++) {
        if (!mediatest::longTests() && i % 8 != 0) continue;
        Bytes b;
        if (!mediatest::readBytes(files[i], &b) || b.size() > 512 * 1024) continue;
        const Song s = importSmaf(ByteSpan(b));
        std::vector<const Sample*> withBytes;
        for (const auto& x : s.samples)
            if (x && !x->fileWave.empty() && (x->use == Sample::Use::StreamWave || x->use == Sample::Use::VoiceWave)) withBytes.push_back(x.get());
        if (withBytes.empty() || s.channels.empty()) continue;
        int ch = -1;
        for (int c = 0; c < (int)s.channels.size() && ch < 0; c++)
            if (s.channels[(std::size_t)c].role == ChannelRole::Melody) ch = c;
        if (ch < 0) continue;
        Song edited = s;
        Note n;
        n.start = 0;
        n.length = 10;
        n.key = 60;
        n.velocity = 1;
        addNote(editPart(edited, 0, ch), n);
        Findings f;
        const Song back = importSmaf(ByteSpan(exportSmaf(edited, SmafExportOptions(), &f)));
        tried++;
        for (const Sample* x : withBytes) {
            sounds++;
            bool same = false;
            for (const auto& y : back.samples)
                if (y && y->use == x->use && y->waveNumber == x->waveNumber && y->fileWave == x->fileWave) same = true;
            // the middleware's test files of what the chip refuses are meant not to fit: 08.WaveTypeError (a stereo
            // wave on MA-3) and the load test's waves at 25000 Hz, past the 24000 Hz the engines play (smaf-audio.md
            // 3.1: they skip such a wave)
            if (same || files[i].find("Error") != std::string::npos || files[i].find("25000Hz") != std::string::npos) kept++;
            else if (firstLost.size() < 2000) firstLost += "\n  " + files[i] + ", wave " + std::to_string(x->waveNumber) + " (" + std::string(x->use == Sample::Use::StreamWave ? "stream" : "wavetable") + ", " + std::to_string(x->fileDescription.rate) + " Hz, " + std::to_string(x->fileDescription.channels) + " ch, " + std::to_string(x->fileWave.size()) + " bytes, " + chipName(s.target.chip) + ")";
        }
    }
    MESSAGE(tried << " ringtones with sounds edited, " << kept << " of " << sounds << " sounds kept their bytes (or are of a test file of what the chip refuses)" << (firstLost.empty() ? std::string() : "; not:" + firstLost)
                  << std::string(mediatest::longTests() ? "" : " (every eighth file; EDIFON_LONG_TESTS=1 for all)"));
    CHECK(kept == sounds);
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
