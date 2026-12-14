#include "core/convert/smaf_media.h"

#include "core/gfx/gtr.h"
#include "core/hv/mthv.h"
#include "core/hv/romaji.h"
#include "core/model/script.h"

namespace edifon::core {

void importSmafMedia(const smaf::File& file, Song* song, Findings* f) {
    song->scripts.clear();
    song->graphics.reset();
    for (const smaf::Chunk& track : file.chunks) {
        if (!track.hasPrefix(smaf::id::kScoreTrack) || !track.container) continue;
        const smaf::Chunk* hv = track.child(smaf::id::kHv);
        if (hv == nullptr) continue;
        Findings hf;
        const hv::HvData data = hv::decodeMthv(hv->body(), &hf);
        if (hf.count(Severity::Warning) > 0 && f != nullptr)
            f->warn("convert.media.hv_damaged", "the speech chunk of " + smaf::chunkIdText(track.id) + " has parts that could not be read; they are kept as bytes");
        for (const Script& s : data.scripts) song->scripts.push_back(std::make_shared<const Script>(s));
    }
    if (const smaf::Chunk* g = file.findPrefix(smaf::id::kGraphicsTrack)) {
        Findings gf;
        gfx::GtrTrack track = gfx::decodeGtr(g->body(), &gf);
        if (!track.headerOk && f != nullptr) f->warn("convert.media.graphics_damaged", "the graphics track's header could not be read; its bytes are kept");
        song->graphics = std::make_shared<const gfx::GtrTrack>(std::move(track));
    }
}

std::vector<std::uint8_t> hvChunkData(const Song& song, int firstChannel, int channelCount, const std::vector<std::uint8_t>* source) {
    int speech = -1;
    for (int c = firstChannel; c < firstChannel + channelCount && c < (int)song.channels.size(); c++)
        if (song.channels[(std::size_t)c].role == ChannelRole::Speech) {
            speech = c;
            break;
        }
    bool anyScript = false;
    for (const auto& s : song.scripts) anyScript = anyScript || s != nullptr;
    if (!anyScript || (speech < 0 && source == nullptr)) return std::vector<std::uint8_t>();

    Findings ignore;
    hv::HvData hv = source != nullptr ? hv::decodeMthv(ByteSpan(*source), &ignore) : hv::HvData();
    // a track that had the voice keeps the channel it named when the song has no speech channel in it (a CH record
    // outside the track's channels, which import could not give a role)
    if (speech >= 0) hv.channel = speech - firstChannel;
    const std::vector<std::uint8_t> sourceBlock = hv.voiceBlock;
    const bool sourceHasBlock = hv.hasVoiceBlock;
    hv.scripts.clear();
    hv.hasVoiceBlock = false;
    hv.voiceBlock.clear();
    for (const auto& s : song.scripts) {
        if (!s) continue;
        Script w = *s;
        if (w.dialect == ScriptDialect::Global) {
            // the engines refuse romaji: the file gets the kana they stand for (hv-script.md 5)
            Findings lossy;
            w.text = hv::globalToJapanese(w.text, &lossy);
            w.dialect = ScriptDialect::Japanese;
            w.fileBytes.clear();
        }
        hv.scripts.push_back(w);
        // every script of a file carries the file's one voice block; the first that has one gives it
        if (!hv.hasVoiceBlock && !s->voiceBlock.empty()) {
            hv.voiceBlock = s->voiceBlock;
            hv.hasVoiceBlock = true;
        }
    }
    if (!hv.hasVoiceBlock && sourceHasBlock) {
        // no script carries one (new scripts): the extended voices of the file stay
        hv.voiceBlock = sourceBlock;
        hv.hasVoiceBlock = true;
    }
    return hv::encodeMthv(hv);
}

std::vector<std::uint8_t> graphicsChunkData(const Song& song) {
    if (!song.graphics) return std::vector<std::uint8_t>();
    return gfx::encodeGtr(*song.graphics);
}

}  // namespace edifon::core
