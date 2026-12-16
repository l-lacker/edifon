// Tests of core/convert/smaf_media.h: the speech and the pictures of SMAF files into the song and back.
#include <set>

#include "../media_test_util.h"
#include "core/convert/smaf_export.h"
#include "core/convert/smaf_import.h"
#include "core/convert/smaf_media.h"
#include "core/convert/smaf_source.h"
#include "core/gfx/gtr.h"
#include "core/gfx/gtr_edit.h"
#include "core/hv/mthv.h"
#include "core/model/edit.h"
#include "core/model/script.h"
#include "doctest.h"

using namespace edifon::core;
using namespace mediatest;

namespace {

struct Imported {
    Song song;
    bool ok = false;
};

Imported importWithMedia(const Bytes& b) {
    Imported r;
    Findings f;
    r.song = importSmaf(ByteSpan(b), SmafImportOptions(), &f);
    if (f.hasErrors() || !r.song.source) return r;
    importSmafMedia(r.song.source->file, &r.song, &f, r.song.source.get());
    r.ok = true;
    return r;
}

}  // namespace

TEST_CASE("smaf media: every speech and graphics track of the corpus comes back unchanged and edits read back") {
    std::vector<std::string> files = sortedFiles(corpusRoot(), ".mmf");
    if (files.empty()) {
        MESSAGE("corpus not found; skipped");
        return;
    }
    std::size_t hvFiles = 0, hvSame = 0, gtrFiles = 0, gtrSame = 0, edited = 0, scripts = 0, starts = 0;
    std::set<Bytes> seen;
    for (const std::string& path : files) {
        Bytes b;
        if (!readBytes(path, &b) || (!contains(b, "Mthv") && !contains(b, "GTR"))) continue;
        if (!seen.insert(b).second) continue;
        const Imported im = importWithMedia(b);
        if (!im.ok) continue;
        const Song& s = im.song;
        const SourceFile& src = *s.source;
        // speech: the Mthv chunk of each score track
        for (const SourceTrack& t : src.tracks) {
            const smaf::Chunk& track = src.file.chunks[t.chunkIndex];
            const smaf::Chunk* hvc = track.container ? track.child(smaf::id::kHv) : nullptr;
            if (hvc == nullptr) continue;
            const Bytes original = hvc->body();
            hvFiles++;
            const Bytes again = hvChunkData(s, t.firstChannel, t.channelCount, &original);
            CHECK_MESSAGE(again == original, path);
            hvSame += again == original ? 1 : 0;
            scripts += s.scripts.size();
            // the tune starts its scripts with pressure events on the speech channel
            const std::vector<FlatChannel> flat = flatten(s);
            for (int c = t.firstChannel; c < t.firstChannel + t.channelCount && c < (int)flat.size(); c++) {
                if (s.channels[(std::size_t)c].role != ChannelRole::Speech) continue;
                for (const ControlLane& l : flat[(std::size_t)c].lanes)
                    if (l.control == kControlChannelPressure) starts += l.points.size();
            }
            // an edit: the first script says something else, the others keep their bytes
            if (!s.scripts.empty()) {
                Song e = s;
                Script& w = editScript(e, 0);
                w.text = w.dialect == ScriptDialect::Chinese ? "HV#Cni3hao3." : "HV#J\xE3\x81\x82\xE3\x81\x84\xE3\x81\x86";
                const Bytes changed = hvChunkData(e, t.firstChannel, t.channelCount, &original);
                Findings f;
                const hv::HvData back = hv::decodeMthv(changed, &f);
                REQUIRE(back.scripts.size() == s.scripts.size());
                CHECK(back.scripts[0].text == w.text);
                for (std::size_t i = 1; i < s.scripts.size(); i++) CHECK(back.scripts[i].fileBytes == s.scripts[i]->fileBytes);
                CHECK(back.channel + t.firstChannel >= t.firstChannel);
                edited++;
            }
        }
        // graphics
        if (const smaf::Chunk* g = src.file.findPrefix(smaf::id::kGraphicsTrack)) {
            gtrFiles++;
            REQUIRE(s.graphics.get() != nullptr);
            const bool same = graphicsChunkData(s) == g->body();
            CHECK_MESSAGE(same, path);
            gtrSame += same ? 1 : 0;
            if (s.graphics->headerOk) {
                Song e = s;
                gfx::GtrTrack& tr = editGraphics(e);
                gfx::TextSettings ts;
                ts.utf8 = "Edited";
                bool lossy = false;
                gfx::addEvent(tr, gfx::sequenceFor(tr, 0x20), 5, 0x40, gfx::textEventBody(tr, ts, &lossy));
                Findings f;
                const gfx::GtrTrack back = gfx::decodeGtr(graphicsChunkData(e), &f);
                CHECK(gfx::encodeGtr(back) == gfx::encodeGtr(*e.graphics));
            }
        }
    }
    MESSAGE("speech: " << hvSame << " of " << hvFiles << " Mthv chunks unchanged, " << edited << " edited, " << scripts << " scripts, "
            << starts << " starts; graphics: " << gtrSame << " of " << gtrFiles << " tracks unchanged");
    CHECK(hvFiles >= 33);
    CHECK(hvSame == hvFiles);
    CHECK(gtrFiles >= 45);
    CHECK(gtrSame == gtrFiles);
}

TEST_CASE("smaf media: a new song's speech") {
    Target t;
    t.chip = Chip::MA5;
    Song s = makeEmptySong(t);
    CHECK(hvChunkData(s, 0, 16, nullptr).empty());  // no speech channel, no script
    s.channels[15].role = ChannelRole::Speech;
    CHECK(hvChunkData(s, 0, 16, nullptr).empty());  // no script
    Script a;
    a.number = 3;
    a.text = "HV#Gkonnnitiha.";
    a.dialect = ScriptDialect::Global;
    addScript(s, a);
    const Bytes data = hvChunkData(s, 0, 16, nullptr);
    Findings f;
    const hv::HvData hv = hv::decodeMthv(data, &f);
    CHECK(f.empty());
    CHECK(hv.channel == 15);
    REQUIRE(hv.scripts.size() == 1);
    CHECK(hv.scripts[0].number == 3);
    CHECK(hv.scripts[0].dialect == ScriptDialect::Japanese);  // romaji is written as kana
    CHECK(hv.scripts[0].text.compare(0, 4, "HV#J") == 0);
    CHECK(hvChunkData(s, 0, 8, nullptr).empty());  // the speech channel is not in this track
    CHECK(graphicsChunkData(s).empty());
    setGraphics(s, std::make_shared<const gfx::GtrTrack>(gfx::newTrack(120, 130)));
    CHECK(graphicsChunkData(s) == gfx::encodeGtr(gfx::newTrack(120, 130)));
}

namespace {

smaf::Chunk leafChunk(smaf::ChunkId id, const std::vector<std::uint8_t>& data) {
    smaf::Chunk c;
    c.id = id;
    c.data = data;
    return c;
}

// A score track holding an Mthv chunk with one script, for song channels of its own.
smaf::Chunk trackWithSpeech(std::uint8_t number, std::uint8_t channel, const std::string& script) {
    smaf::Chunk mhsc;
    mhsc.id = smaf::chunkId('M', 'h', 's', 'c');
    mhsc.container = true;
    mhsc.children.push_back(leafChunk(smaf::chunkId3("Msc", 0), std::vector<std::uint8_t>(script.begin(), script.end())));
    smaf::Chunk hv;
    hv.id = smaf::id::kHv;
    hv.container = true;
    hv.children.push_back(leafChunk(smaf::chunkId('M', 'h', 'v', 's'), {'C', 'H', 0, 1, channel}));
    hv.children.push_back(mhsc);
    smaf::Chunk track;
    track.id = smaf::chunkId3("MTR", number);
    track.container = true;
    track.data = {0x02, 0x00, 0x02, 0x02};
    track.data.resize(20, 0);
    track.children.push_back(hv);
    return track;
}

}  // namespace

TEST_CASE("smaf media: two score tracks with speech keep their own scripts (review 6)") {
    smaf::File file;
    file.valid = true;
    file.chunks.push_back(trackWithSpeech(5, 2, "HV#Cni3hao3."));
    file.chunks.push_back(trackWithSpeech(6, 4, "HV#Cxie4xie4."));
    SourceFile source;
    SourceTrack a, b;
    a.chunkIndex = 0;
    a.firstChannel = 0;
    a.channelCount = 16;
    b.chunkIndex = 1;
    b.firstChannel = 16;
    b.channelCount = 16;
    source.tracks = {a, b};
    Target t;
    t.chip = Chip::MA5;
    Song song = makeEmptySong(t);
    song.channels.resize(32);
    song.channels[20].role = ChannelRole::Speech;  // channel 4 of the second track
    Findings f;
    importSmafMedia(file, &song, &f, &source);
    CHECK(f.has("convert.media.hv_tracks"));
    REQUIRE(song.scripts.size() == 1);  // one track's list, not both joined
    CHECK(song.scripts[0]->text == "HV#Cxie4xie4.");
    // the first track keeps its speech as it was, also after the song's script is edited
    const std::vector<std::uint8_t> bodyA = file.chunks[0].lastChild(smaf::id::kHv)->body();
    const std::vector<std::uint8_t> bodyB = file.chunks[1].lastChild(smaf::id::kHv)->body();
    editScript(song, 0).text = "HV#Czai4jian4.";
    CHECK(hvChunkData(song, 0, 16, &bodyA) == bodyA);
    Findings d;
    const hv::HvData back = hv::decodeMthv(ByteSpan(hvChunkData(song, 16, 16, &bodyB)), &d);
    REQUIRE(back.scripts.size() == 1);
    CHECK(back.scripts[0].text == "HV#Czai4jian4.");
    CHECK(back.channel == 4);
    // without the tracks' channels the first track with speech is taken
    Song plain = makeEmptySong(t);
    importSmafMedia(file, &plain, nullptr);
    REQUIRE(plain.scripts.size() == 1);
    CHECK(plain.scripts[0]->text == "HV#Cni3hao3.");
}

TEST_CASE("smaf media: of two copies of a score track the scripts of the one the score import used are shown (review 6, 10)") {
    smaf::File file;
    file.valid = true;
    file.chunks.push_back(trackWithSpeech(6, 2, "HV#Cni3hao3."));   // an earlier copy the import drops
    file.chunks.push_back(trackWithSpeech(6, 2, "HV#Cxie4xie4."));  // the track the import read
    SourceFile source;
    SourceTrack used;
    used.chunkIndex = 1;
    used.firstChannel = 0;
    used.channelCount = 16;
    source.tracks = {used};
    Target t;
    t.chip = Chip::MA5;
    Song song = makeEmptySong(t);  // no speech channel: nothing tells the track by its channel
    Findings f;
    importSmafMedia(file, &song, &f, &source);
    CHECK(!f.has("convert.media.hv_tracks"));
    REQUIRE(song.scripts.size() == 1);
    CHECK(song.scripts[0]->text == "HV#Cxie4xie4.");
}

TEST_CASE("smaf media: an edited script is written into the source's speech chunk, its voice block and records kept") {
    // the exporter gave hvChunkData the Mthv chunk's own data, which is empty for a chunk read as a container, so an
    // edited script was written into a chunk made afresh (review 6)
    std::vector<std::string> files = sortedFiles(corpusRoot(), ".mmf");
    if (files.empty()) {
        MESSAGE("corpus not found; skipped");
        return;
    }
    int tried = 0;
    for (const std::string& path : files) {
        Bytes b;
        if (tried >= 6 || !readBytes(path, &b) || !contains(b, "Mthv")) continue;
        Findings f;
        Song song = importSmaf(ByteSpan(b), SmafImportOptions(), &f);
        if (f.hasErrors() || !song.source || song.scripts.empty()) continue;
        const smaf::Chunk* was = nullptr;
        for (const SourceTrack& t : song.source->tracks)
            if (const smaf::Chunk* h = song.source->file.chunks[t.chunkIndex].lastChild(smaf::id::kHv)) was = h;
        if (was == nullptr) continue;
        Findings d;
        const hv::HvData before = hv::decodeMthv(ByteSpan(was->body()), &d);
        if (!before.hasVoiceBlock) continue;
        Script& s = editScript(song, 0);
        s.text = s.dialect == ScriptDialect::Chinese ? "HV#Cni3hao3." : "HV#J\xE3\x81\x82\xE3\x81\x84";
        s.fileBytes.clear();
        const std::vector<std::uint8_t> out = exportSmaf(song);
        const smaf::File again = smaf::read(out);
        const smaf::Chunk* now = nullptr;
        for (const smaf::Chunk& c : again.chunks)
            if (c.hasPrefix(smaf::id::kScoreTrack) && c.container && c.lastChild(smaf::id::kHv) != nullptr) now = c.lastChild(smaf::id::kHv);
        REQUIRE_MESSAGE(now != nullptr, path);
        const hv::HvData after = hv::decodeMthv(ByteSpan(now->body()), &d);
        CHECK_MESSAGE(after.voiceBlock == before.voiceBlock, path);
        CHECK_MESSAGE(after.records.size() == before.records.size(), path);
        CHECK_MESSAGE(after.scripts.size() == before.scripts.size(), path);
        REQUIRE(!after.scripts.empty());
        CHECK(after.scripts[0].text == s.text);
        tried++;
    }
    MESSAGE(tried << " ringtones with speech saved with an edited script");
    CHECK(tried > 0);
}
