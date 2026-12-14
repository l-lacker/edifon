// The file the player speaks a script with (speechFile in player_compile.h). docs/spec/hv-script.md gives the
// chunks, docs/spec/smaf-sequence.md the score track.
#include "app/player_compile.h"

#include "core/hv/hvscript.h"
#include "core/hv/mthv.h"
#include "core/hv/romaji.h"
#include "core/model/script.h"
#include "core/smaf/container.h"
#include "core/smaf/sequence.h"
#include "core/smaf/views.h"

namespace edifon::app {

namespace {

namespace smaf = core::smaf;

smaf::Chunk leaf(smaf::ChunkId id, const std::vector<std::uint8_t>& data) {
    smaf::Chunk c;
    c.id = id;
    c.data = data;
    return c;
}

smaf::Chunk box(smaf::ChunkId id, const std::vector<std::uint8_t>& header) {
    smaf::Chunk c;
    c.id = id;
    c.container = true;
    c.data = header;
    return c;
}

smaf::Event controller(std::uint8_t channel, std::uint8_t number, std::uint8_t value) {
    smaf::Event e;
    e.kind = smaf::EventKind::Controller;
    e.channel = channel;
    e.number = number;
    e.value = value;
    return e;
}

}  // namespace

SpeechProgram speechFile(const core::Song& song, int scriptIndex) {
    SpeechProgram out;
    if (scriptIndex < 0 || scriptIndex >= (int)song.scripts.size() || !song.scripts[(std::size_t)scriptIndex]) return out;
    core::Script script = *song.scripts[(std::size_t)scriptIndex];
    if (script.dialect == core::ScriptDialect::Global) {
        // the engines take only kana: speak the kana the romaji stand for
        core::Findings ignored;
        script.text = core::hv::globalToJapanese(script.text, &ignored);
        script.dialect = core::ScriptDialect::Japanese;
        script.fileBytes.clear();
    }
    const std::vector<std::uint8_t> text = core::hv::scriptToBytes(script);
    if (text.empty()) return out;
    const std::int32_t number = script.number < 0 ? 0 : (script.number > 63 ? 63 : script.number);

    // the speech channel of the song, with its volume and pan
    int channel = 15;
    std::uint8_t volume = 100, pan = 64, expression = 127;
    for (std::size_t i = 0; i < song.channels.size() && i < 16; i++)
        if (song.channels[i].role == core::ChannelRole::Speech) {
            channel = (int)i;
            volume = song.channels[i].volume;
            pan = song.channels[i].pan;
            expression = song.channels[i].expression;
            break;
        }

    const core::hv::Timing timing = core::hv::estimate(core::hv::tokenize(core::ByteSpan(text)), script.dialect);
    out.lengthMs = timing.totalMs;
    out.ma7 = song.target.chip == core::Chip::MA7;

    // the sequence: the channel's state, the trigger, and the end after the script and half a second (4 ms ticks)
    smaf::Sequence seq;
    seq.format = out.ma7 ? smaf::kFormatMa7 : smaf::kFormatMobile;
    const std::uint8_t ch = (std::uint8_t)channel;
    seq.events.push_back(controller(ch, 7, (std::uint8_t)(volume & 0x7F)));
    seq.events.push_back(controller(ch, 11, (std::uint8_t)(expression & 0x7F)));
    seq.events.push_back(controller(ch, 10, (std::uint8_t)(pan & 0x7F)));
    smaf::Event trigger;
    trigger.kind = smaf::EventKind::ChannelPressure;
    trigger.channel = ch;
    trigger.value = (std::uint8_t)number;
    seq.events.push_back(trigger);
    smaf::Event end;
    end.kind = smaf::EventKind::EndOfSequence;
    end.duration = (std::uint32_t)((out.lengthMs + 500) / 4 + 1);
    end.tick = end.duration;
    seq.events.push_back(end);
    seq.ended = true;

    // the voice's chunk: its channel, the voice block of the script's file, the script
    smaf::Chunk hv = box(smaf::chunkId('M', 't', 'h', 'v'), {});
    hv.children.push_back(leaf(smaf::chunkId('M', 'h', 'v', 's'), {'C', 'H', 0, 1, ch}));
    if (!script.voiceBlock.empty()) hv.children.push_back(leaf(smaf::chunkId('H', 'V', 'P', 0), script.voiceBlock));
    smaf::Chunk scripts = box(smaf::chunkId('M', 'h', 's', 'c'), {});
    scripts.children.push_back(leaf(smaf::chunkId3("Msc", (std::uint8_t)number), text));
    hv.children.push_back(scripts);

    // the score track: format, sequence type 0, time bases of 4 ms, no channel status
    std::vector<std::uint8_t> header = {seq.format, 0, 0x02, 0x02};
    header.resize(header.size() + (out.ma7 ? 32 : 16), 0);
    smaf::Chunk track = box(smaf::chunkId3("MTR", out.ma7 ? 7 : 6), header);
    track.children.push_back(leaf(smaf::chunkId('M', 't', 's', 'q'), smaf::encodeSequence(seq)));
    track.children.push_back(hv);

    smaf::File file;
    file.valid = true;
    // contents information: class 0, type 0x35 (MA-5) or 0x39 (MA-7), Latin-1 text, copying allowed
    file.chunks.push_back(leaf(smaf::chunkId('C', 'N', 'T', 'I'), {0x00, (std::uint8_t)(out.ma7 ? 0x39 : 0x35), 0x01, 0xFD, 0x00}));
    // the play range the MA-5 and MA-7 loaders insist on (smaf-container.md 5.2): no phrases, from 0 to the end
    std::vector<std::uint8_t> range;
    auto be32 = [&range](std::uint32_t v) {
        for (int s = 24; s >= 0; s -= 8) range.push_back((std::uint8_t)(v >> s));
    };
    be32(0);
    be32(0);
    be32(end.duration);
    smaf::Chunk optional = box(smaf::chunkId('O', 'P', 'D', 'A'), {});
    optional.children.push_back(leaf(smaf::chunkId3("Pro", 5), range));
    file.chunks.push_back(optional);
    file.chunks.push_back(track);
    out.bytes = smaf::writeFresh(file);
    return out;
}

}  // namespace edifon::app
