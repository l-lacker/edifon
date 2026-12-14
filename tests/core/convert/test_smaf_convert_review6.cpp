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
#include "core/gfx/gtr.h"
#include "core/gfx/gtr_edit.h"
#include "core/model/edit.h"
#include "core/model/sample.h"
#include "core/smaf/container.h"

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

}  // namespace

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
