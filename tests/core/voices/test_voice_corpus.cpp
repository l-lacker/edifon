// Every exclusive message in the setup data of the corpus SMAF files decodes and encodes back to the same bytes.
#include "doctest.h"

#include <chrono>
#include <cstring>
#include <map>

#include "core/smaf/voice_msg.h"
#include "core/voicefile/m7p.h"
#include "voice_test_util.h"

using namespace edifon::core;
using namespace edifon::core::smaf;
using voicetest::Bytes;

namespace {

// TODO: replace with the chunk reader of core/smaf once the SMAF container module exists. This is the least
// needed here: MMMD, its chunks, the MTR chunks' fixed header and their Mtsu sub-chunks.
struct SetupBlock {
    int formatType = 0;
    ByteSpan data;
};

void chunks(ByteSpan data, std::vector<std::pair<std::string, ByteSpan>>* out) {
    std::size_t o = 0;
    while (data.size - o >= 8) {
        ByteReader r(data.sub(o + 4, 4));
        const std::uint32_t len = r.u32be();
        if (len > data.size - o - 8) break;
        out->push_back(std::make_pair(std::string((const char*)data.data + o, 4), data.sub(o + 8, len)));
        o += 8 + len;
    }
}

std::vector<SetupBlock> setupBlocks(const Bytes& file) {
    std::vector<SetupBlock> blocks;
    const ByteSpan all(file);
    if (all.size < 8 || std::memcmp(all.data, "MMMD", 4) != 0) return blocks;
    ByteReader r(all.sub(4, 4));
    std::vector<std::pair<std::string, ByteSpan>> top;
    chunks(all.sub(8, r.u32be()), &top);
    for (const auto& c : top) {
        if (c.first.compare(0, 3, "MTR") != 0 || c.second.size < 4) continue;
        const int format = c.second[0];
        const std::size_t status = format == 0 ? 2 : format == 3 ? 32 : (format == 1 || format == 2) ? 16 : 0;
        if (status == 0) continue;
        std::vector<std::pair<std::string, ByteSpan>> sub;
        chunks(c.second.sub(4 + status, c.second.size), &sub);
        for (const auto& s : sub)
            if (s.first == "Mtsu") {
                SetupBlock b;
                b.formatType = format;
                b.data = s.second;
                blocks.push_back(b);
            }
    }
    return blocks;
}

}  // namespace

TEST_CASE("corpus: the setup messages of SMAF files decode and encode back identical") {
    const std::vector<std::string> files = voicetest::referenceFiles({".mmf", ".m3h"});
    if (files.empty()) {
        MESSAGE("no SMAF corpus found; test skipped");
        return;
    }
    const auto started = std::chrono::steady_clock::now();
    std::map<std::string, int> counts;
    std::size_t withSetup = 0;
    for (const std::string& path : files) {
        Bytes data;
        REQUIRE_MESSAGE(voicetest::readAll(path, &data), path);
        const std::vector<SetupBlock> blocks = setupBlocks(data);
        if (!blocks.empty()) withSetup++;
        for (const SetupBlock& b : blocks) {
            Findings f;
            const SetupFormat format = b.formatType == 0 ? SetupFormat::HandyPhone : SetupFormat::MobileStandard;
            const std::vector<SetupMessage> msgs = splitSetup(b.data, format, &f);
            std::size_t at = 0;
            for (const SetupMessage& m : msgs) {
                CHECK(m.offset == at);
                at += m.size;
                const ByteSpan bytes = b.data.sub(m.offset, m.size);
                const Bytes original = bytes.copy();
                std::string key = setupKindName(m.kind);
                if (m.yamaha) key += std::string(" ") + chipName(m.chip);
                counts[key]++;
                if (m.kind == SetupKind::Voice) {
                    Voice v;
                    Findings vf;
                    const bool ok = decodeVoiceMessage(bytes, &v, &vf);
                    CHECK_MESSAGE(ok, path << " at " << m.offset);
                    if (!ok) continue;
                    CHECK_MESSAGE(encodeVoiceMessage(v) == original, path << " at " << m.offset);
                    if (v.kind == VoiceKind::Raw) counts["raw voice " + std::string(chipName(v.chip))]++;
                    CHECK_MESSAGE(v.kind != VoiceKind::Raw, path << " at " << m.offset);  // every layout of the corpus is known
                } else if (m.kind == SetupKind::Wave) {
                    WaveMessage w;
                    CHECK_MESSAGE(decodeWaveMessage(bytes, &w), path << " at " << m.offset);
                    CHECK_MESSAGE(encodeWaveMessage(w) == original, path << " at " << m.offset);
                } else if (m.kind == SetupKind::UserWaveform) {
                    UserWaveformMessage u;
                    CHECK_MESSAGE(decodeUserWaveformMessage(bytes, &u), path << " at " << m.offset);
                    CHECK(u.data.size() == 2048);
                    CHECK_MESSAGE(encodeUserWaveformMessage(u) == original, path << " at " << m.offset);
                } else if (m.kind == SetupKind::Unframed) {
                    MESSAGE("unframed setup bytes in " << path << " at " << m.offset << ", " << m.size << " bytes");
                }
            }
            CHECK(at == b.data.size);
            CHECK(!f.hasErrors());
        }
    }
    const auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - started).count();
    std::string summary;
    for (const auto& c : counts) summary += "\n  " + c.first + ": " + std::to_string(c.second);
    MESSAGE("SMAF files: " << files.size() << ", " << withSetup << " with setup data, " << ms << " ms" << summary);
}

// ATS-MA7's sample project and the file it made of it: every voice message of MA7_Sample.mmf is what core makes of
// the song voices of MA7_Sample.m7p (measured: the program numbers of the file are 7 higher than the project's, in the
// voice messages and the program changes alike; the project was changed after the export, assumed).
TEST_CASE("corpus: the voices of MA7_Sample.mmf come out of MA7_Sample.m7p") {
    const std::vector<std::string> mmfs = voicetest::referenceFiles({"MA7_Sample.mmf"});
    const std::vector<std::string> m7ps = voicetest::referenceFiles({"MA7_Sample.m7p"});
    if (mmfs.empty() || m7ps.empty()) {
        MESSAGE("MA7_Sample not found; test skipped");
        return;
    }
    Bytes mmf, project;
    REQUIRE(voicetest::readAll(mmfs[0], &mmf));
    REQUIRE(voicetest::readAll(m7ps[0], &project));
    std::vector<Bytes> made;
    for (const edifon::core::voicefile::M7pVoice& v : edifon::core::voicefile::m7pVoices(edifon::core::voicefile::readM7p(ByteSpan(project))))
        if (v.song)
            for (Voice z : v.zones) {
                z.place.program = (std::uint8_t)(z.place.program + 7);
                made.push_back(encodeVoiceMessage(z));
            }
    int messages = 0, found = 0;
    for (const SetupBlock& b : setupBlocks(mmf))
        for (const SetupMessage& m : splitSetup(b.data, SetupFormat::MobileStandard)) {
            if (m.kind != SetupKind::Voice) continue;
            messages++;
            const Bytes original = b.data.sub(m.offset, m.size).copy();
            for (const Bytes& x : made)
                if (x == original) found++;
        }
    CHECK(messages == 7);
    CHECK(found == messages);
}
