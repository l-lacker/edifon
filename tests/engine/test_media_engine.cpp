// The speech of corpus tunes through the model and back sounds the same on the emulator: the Mthv chunk is written
// afresh from the song's scripts (no layout of the source, every script's text encoded again) and the tune rendered
// before and after. Needs the engines (EDIFON_ENGINES_DIR or tools\fetch-engines.cmd) and the corpus.
#include "doctest.h"

#include "../core/media_test_util.h"
#include "core/convert/smaf_import.h"
#include "core/convert/smaf_media.h"
#include "core/convert/smaf_source.h"
#include "core/model/edit.h"
#include "core/model/script.h"
#include "core/smaf/container.h"
#include "engine_test_support.h"

using namespace enginetest;

TEST_CASE("smaf media: speech written afresh from the song sounds as the file did") {
    if (!haveEngine(Chip::Ma5)) return;
    std::vector<std::string> all = mediatest::sortedFiles(mediatest::corpusRoot(), ".mmf");
    std::vector<std::string> withSpeech;
    for (const std::string& p : all) {
        mediatest::Bytes b;
        if (mediatest::readBytes(p, &b) && mediatest::contains(b, "Mthv")) withSpeech.push_back(p);
    }
    if (withSpeech.empty()) {
        MESSAGE("no corpus file with speech; skipped");
        return;
    }
    const std::vector<std::string> files = mediatest::longTests() ? withSpeech : mediatest::sample(withSpeech, 8);
    Client ma5, ma7;
    std::string error;
    int compared = 0, differing = 0;
    for (const std::string& path : files) {
        mediatest::Bytes b;
        if (!mediatest::readBytes(path, &b)) continue;
        core::Findings f;
        core::Song song = core::importSmaf(core::ByteSpan(b), core::SmafImportOptions(), &f);
        if (f.hasErrors() || !song.source) {
            MESSAGE("not imported: " << path);
            continue;
        }
        core::importSmafMedia(song.source->file, &song, &f);
        // every script encoded again from its text
        for (std::size_t i = 0; i < song.scripts.size(); i++) core::editScript(song, (int)i).fileBytes.clear();
        core::smaf::File file = song.source->file;
        bool replaced = false;
        for (const core::SourceTrack& t : song.source->tracks) {
            core::smaf::Chunk& track = file.chunks[t.chunkIndex];
            core::smaf::Chunk* hv = track.container ? track.child(core::smaf::id::kHv) : nullptr;
            if (hv == nullptr) continue;
            const std::vector<std::uint8_t> fresh = core::hvChunkData(song, t.firstChannel, t.channelCount, nullptr);
            if (fresh.empty()) continue;
            hv->container = false;
            hv->children.clear();
            hv->tail.clear();
            hv->data = fresh;
            replaced = true;
        }
        if (!replaced) {
            MESSAGE("no speech chunk written for " << path);
            continue;
        }
        const std::vector<std::uint8_t> after = core::smaf::writeFresh(file);
        const bool seven = song.target.chip == core::Chip::MA7;
        Client& c = seven ? ma7 : ma5;
        if (!c.started() && !c.start(seven ? Chip::Ma7 : Chip::Ma5, ClientOptions(), &error)) {
            MESSAGE("engine did not start: " << error);
            continue;
        }
        const std::string before = renderLine(c, b, 12);
        const std::string now = renderLine(c, after, 12);
        CHECK_MESSAGE(now == before, path);
        compared++;
        // the control: the same tune with its scripts saying something else must not sound alike, else the
        // comparison above would prove nothing
        core::Song other = song;
        for (std::size_t i = 0; i < other.scripts.size(); i++) {
            core::Script& w = core::editScript(other, (int)i);
            w.text = w.dialect == core::ScriptDialect::Chinese ? "HV#Cma1ma1ma1ma1." : "HV#J\xE3\x81\xBE\xE3\x81\xBE\xE3\x81\xBE\xE3\x81\xBE";
            w.fileBytes.clear();
        }
        core::smaf::File changed = song.source->file;
        for (const core::SourceTrack& t : song.source->tracks) {
            core::smaf::Chunk& track = changed.chunks[t.chunkIndex];
            core::smaf::Chunk* hv = track.container ? track.child(core::smaf::id::kHv) : nullptr;
            if (hv == nullptr) continue;
            const std::vector<std::uint8_t> fresh = core::hvChunkData(other, t.firstChannel, t.channelCount, nullptr);
            if (fresh.empty()) continue;
            hv->container = false;
            hv->children.clear();
            hv->tail.clear();
            hv->data = fresh;
        }
        if (renderLine(c, core::smaf::writeFresh(changed), 12) != before) differing++;
    }
    CHECK(differing > 0);
    MESSAGE(compared << " tunes with speech rendered before and after (" << differing << " sound otherwise with other words; " << withSpeech.size() << " in the corpus, all with EDIFON_LONG_TESTS=1)");
}
