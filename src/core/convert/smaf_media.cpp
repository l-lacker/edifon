#include "core/convert/smaf_media.h"

#include "core/gfx/gtr.h"
#include "core/hv/mthv.h"
#include "core/hv/romaji.h"
#include "core/model/script.h"

namespace edifon::core {

namespace {

int speechChannelOf(const Song& song) {
    for (std::size_t c = 0; c < song.channels.size(); c++)
        if (song.channels[c].role == ChannelRole::Speech) return (int)c;
    return -1;
}

}  // namespace

void importSmafMedia(const smaf::File& file, Song* song, Findings* f, const SourceFile* source) {
    song->scripts.clear();
    song->graphics.reset();
    // the score tracks with speech, and the one whose scripts the song shows
    // only the score tracks the score import used: not those of another generation, nor the earlier copy of a track
    // number that a later one replaces (review 6), whose scripts the file does not play
    std::vector<std::size_t> withHv;
    for (std::size_t i = 0; i < file.chunks.size(); i++) {
        const smaf::Chunk& track = file.chunks[i];
        if (!track.hasPrefix(smaf::id::kScoreTrack) || !track.container || track.lastChild(smaf::id::kHv) == nullptr) continue;
        bool used = source == nullptr || source->tracks.empty();
        if (source != nullptr)
            for (const SourceTrack& t : source->tracks) used = used || t.chunkIndex == i;
        if (used) withHv.push_back(i);
    }
    std::size_t chosen = withHv.empty() ? file.chunks.size() : withHv.front();
    const int speech = speechChannelOf(*song);
    if (source != nullptr && speech >= 0)
        for (const SourceTrack& t : source->tracks)
            if (speech >= t.firstChannel && speech < t.firstChannel + t.channelCount && t.chunkIndex < file.chunks.size() &&
                file.chunks[t.chunkIndex].container && file.chunks[t.chunkIndex].lastChild(smaf::id::kHv) != nullptr)
                chosen = t.chunkIndex;
    if (withHv.size() > 1 && f != nullptr)
        f->note("convert.media.hv_tracks", std::to_string(withHv.size()) + " score tracks have speech; the scripts of " +
                                               smaf::chunkIdText(file.chunks[chosen].id) + " are shown, the others are kept as they are");
    if (chosen < file.chunks.size()) {
        const smaf::Chunk& track = file.chunks[chosen];
        Findings hf;
        const hv::HvData data = hv::decodeMthv(track.lastChild(smaf::id::kHv)->body(), &hf);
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
    // a track with speech of its own that is not the song's speech track keeps its chunk: the song's scripts are
    // another track's, and its start events count in its own list
    if (speech < 0 && source != nullptr && speechChannelOf(song) >= 0) return *source;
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
