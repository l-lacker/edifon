#include "core/convert/smaf_source.h"

#include <tuple>

#include "core/model/compare.h"

namespace edifon::core {

bool SourceEventKey::operator<(const SourceEventKey& o) const {
    return std::tie(tick, channel, kind, a, b) < std::tie(o.tick, o.channel, o.kind, o.a, o.b);
}

SourceEventKey sourceEventKey(const smaf::Event& e, int songChannel) {
    using smaf::EventKind;
    SourceEventKey k;
    k.tick = e.tick;
    k.channel = songChannel;
    k.kind = (int)e.kind;
    switch (e.kind) {
        case EventKind::Note: k.a = e.key & 0x7F; break;
        case EventKind::ProgramChange: k.a = e.value & 0x7F; break;
        case EventKind::BankSelect: k.a = e.value; break;
        case EventKind::Controller:
            k.a = e.number & 0x7F;
            k.b = e.value & 0x7F;
            break;
        case EventKind::PitchBend:
            k.a = e.number;
            k.b = e.value;
            break;
        case EventKind::ChannelPressure: k.a = e.value & 0x7F; break;
        case EventKind::Exclusive:
        case EventKind::Raw: {
            std::uint32_t h = 2166136261u;  // FNV-1a of the bytes
            for (std::uint8_t c : e.bytes) h = (h ^ c) * 16777619u;
            k.a = (int)h;
            k.b = (int)e.bytes.size();
            break;
        }
        default: break;
    }
    return k;
}

// Two source files are the same when they hold the same bytes: everything else in them is made from the bytes.
bool contentEqualSource(const SourceFile& a, const SourceFile& b) {
    return a.bytes == b.bytes;
}

}  // namespace edifon::core
