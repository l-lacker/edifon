// Tests of core/convert/smaf_media.h: the speech and the pictures of SMAF files into the song and back.
#include <set>

#include "../media_test_util.h"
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
    importSmafMedia(r.song.source->file, &r.song, &f);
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
