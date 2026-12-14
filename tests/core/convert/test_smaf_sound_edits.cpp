// Edits of the recorded sounds a ringtone brought (the converter's second round): they must reach the file, and a
// file of many small chunks must be written in reasonable time.
#include "doctest.h"

#include <cstring>

#include "core/convert/smaf_export.h"
#include "core/convert/smaf_import.h"
#include "core/media_test_util.h"
#include "core/model/edit.h"
#include "core/model/sample.h"
#include "core/smaf/container.h"

using namespace edifon::core;
using mediatest::Bytes;

namespace {

bool holds(const Bytes& b, const char* tag) {
    const std::size_t n = std::strlen(tag);
    for (std::size_t i = 0; i + n <= b.size(); i++)
        if (std::memcmp(&b[i], tag, n) == 0) return true;
    return false;
}

// The first corpus ringtones of a chip that import with sounds of a use.
std::vector<Bytes> withSounds(Chip chip, Sample::Use use, std::size_t want) {
    std::vector<std::string> files;
    mediatest::findFiles(mediatest::corpusRoot(), ".mmf", &files);
    std::vector<Bytes> out;
    for (const std::string& path : files) {
        if (out.size() >= want) break;
        Bytes b;
        if (!mediatest::readBytes(path, &b) || b.size() > 256 * 1024 || !holds(b, use == Sample::Use::AudioTrackWave ? "ATR" : "Mwa")) continue;
        const Song s = importSmaf(ByteSpan(b));
        if (s.target.chip != chip) continue;
        for (const auto& smp : s.samples)
            if (smp && smp->use == use) {
                out.push_back(b);
                break;
            }
    }
    return out;
}

}  // namespace

TEST_CASE("sound edits: removing every sound of an audio track is a change the file shows") {
    // the source ATR was left out without counting as a change: with nothing else changed the file came back as it
    // was, the removed sounds still in it
    std::size_t tried = 0;
    for (Chip chip : {Chip::MA2, Chip::MA1}) {
        for (const Bytes& in : withSounds(chip, Sample::Use::AudioTrackWave, 3)) {
            Song s = importSmaf(ByteSpan(in));
            for (int i = (int)s.samples.size() - 1; i >= 0; i--)
                if (s.samples[(std::size_t)i] && s.samples[(std::size_t)i]->use == Sample::Use::AudioTrackWave) removeSample(s, i);
            Findings f;
            SmafExportReport report;
            const Bytes out = exportSmaf(s, SmafExportOptions(), &f, &report);
            CHECK_FALSE(report.identical);
            const bool differs = out != in;
            CHECK(differs);
            tried++;
        }
    }
    if (tried == 0) MESSAGE("no corpus ringtone with an audio track; skipped");
}

TEST_CASE("sound edits: an edited sound of an MA-1 file is not taken for no change") {
    // the MA-1 check compared notes and voices but not sounds: the original bytes came back marked identical and the
    // edit was lost without a word (an MA-1 file can only be written unchanged, so the save must now refuse)
    const std::vector<Bytes> files = withSounds(Chip::MA1, Sample::Use::AudioTrackWave, 2);
    if (files.empty()) MESSAGE("no MA-1 corpus ringtone with sounds; skipped");
    for (const Bytes& in : files) {
        Song s = importSmaf(ByteSpan(in));
        for (std::size_t i = 0; i < s.samples.size(); i++)
            if (s.samples[i] && s.samples[i]->use == Sample::Use::AudioTrackWave && !s.samples[i]->sound.samples.empty()) {
                Sample& w = editSample(s, (int)i);
                w.sound.samples[0] = (std::int16_t)(w.sound.samples[0] ^ 0x4000);
                break;
            }
        Findings f;
        SmafExportReport report;
        exportSmaf(s, SmafExportOptions(), &f, &report);
        CHECK_FALSE(report.identical);
    }
}

TEST_CASE("sound edits: a file of very many small chunks is written and reported in reasonable time") {
    // every output chunk was compared with every source chunk for the report: 30,000 empty chunks were 9e8 compares
    std::vector<std::string> files;
    mediatest::findFiles(mediatest::corpusRoot(), ".mmf", &files);
    Bytes base;
    for (const std::string& path : files)
        if (mediatest::readBytes(path, &base) && base.size() < 20000 && importSmaf(ByteSpan(base)).target.chip == Chip::MA3) break;
    if (base.empty()) {
        MESSAGE("no corpus; skipped");
        return;
    }
    smaf::File file = smaf::read(ByteSpan(base));
    for (int i = 0; i < 30000; i++) {
        smaf::Chunk c;
        c.id = smaf::chunkId('X', 'X', 'X', 'X');
        file.chunks.push_back(c);
    }
    const Bytes big = smaf::writeFresh(file);
    const Song s = importSmaf(ByteSpan(big));
    Findings f;
    SmafExportReport report;
    const Bytes out = exportSmaf(s, SmafExportOptions(), &f, &report);
    CHECK(report.parts.size() >= 30000);
}
