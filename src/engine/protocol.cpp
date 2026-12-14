#include "engine/protocol.h"

namespace edifon::engine {

namespace {

void header(core::ByteWriter& w, Command command, std::uint32_t seq) {
    w.u32le(kMessageMagic);
    w.u16le(kProtocolVersion);
    w.u16le((std::uint32_t)command);
    w.u32le(seq);
    w.u32le(0);  // length, patched below
}

void patchLength(std::vector<std::uint8_t>& out) {
    const std::uint32_t n = (std::uint32_t)(out.size() - kHeaderBytes);
    out[12] = (std::uint8_t)n;
    out[13] = (std::uint8_t)(n >> 8);
    out[14] = (std::uint8_t)(n >> 16);
    out[15] = (std::uint8_t)(n >> 24);
}

void putText(core::ByteWriter& w, const std::string& s) {
    w.u32le((std::uint32_t)s.size());
    w.text(s);
}

bool getBlob(core::ByteReader& r, std::size_t* size, core::ByteSpan* out) {
    *size = r.u32le();
    if (r.failed() || *size > r.remaining()) return false;
    *out = r.bytes(*size);
    return !r.failed();
}

}  // namespace

std::vector<std::uint8_t> packRequest(const Request& q) {
    core::ByteWriter w;
    header(w, q.command, q.seq);
    w.u32le((std::uint32_t)q.a);
    w.u32le((std::uint32_t)q.b);
    w.u32le((std::uint32_t)q.c);
    w.u32le((std::uint32_t)q.bytes.size());
    w.bytes(q.bytes.data(), q.bytes.size());
    putText(w, q.text);
    patchLength(w.buffer());
    return w.buffer();
}

std::vector<std::uint8_t> packReply(const Reply& p) {
    core::ByteWriter w;
    header(w, Command::Reply, p.seq);
    w.u32le((std::uint32_t)p.result);
    w.u32le((std::uint32_t)p.value);
    w.u32le((std::uint32_t)p.stage);
    w.u8(p.kind);
    putText(w, p.text);
    patchLength(w.buffer());
    return w.buffer();
}

bool unpackHeader(core::ByteSpan bytes, MessageHeader* out, std::string* error) {
    core::ByteReader r(bytes);
    MessageHeader h;
    h.magic = r.u32le();
    h.version = r.u16le();
    h.command = (Command)r.u16le();
    h.seq = r.u32le();
    h.length = r.u32le();
    if (r.failed()) {
        if (error) *error = "the message is shorter than its header";
        return false;
    }
    if (h.magic != kMessageMagic) {
        if (error) *error = "the other side does not speak the engine protocol";
        return false;
    }
    if (h.version != kProtocolVersion) {
        if (error)
            *error = "the engine host speaks protocol version " + std::to_string(h.version) + ", this program version " +
                     std::to_string(kProtocolVersion) + ": they come from different builds";
        return false;
    }
    if (h.length > kMaxPayload) {
        if (error) *error = "a message announces " + std::to_string(h.length) + " bytes, more than the protocol allows";
        return false;
    }
    *out = h;
    return true;
}

bool unpackRequest(const MessageHeader& h, core::ByteSpan payload, Request* out, std::string* error) {
    core::ByteReader r(payload);
    Request q;
    q.command = h.command;
    q.seq = h.seq;
    q.a = (std::int32_t)r.u32le();
    q.b = (std::int32_t)r.u32le();
    q.c = (std::int32_t)r.u32le();
    std::size_t n = 0;
    core::ByteSpan blob;
    bool ok = !r.failed() && getBlob(r, &n, &blob);
    if (ok) q.bytes = blob.copy();
    ok = ok && getBlob(r, &n, &blob);
    if (ok) q.text.assign((const char*)blob.data, blob.size);
    if (!ok || h.command == Command::Reply) {
        if (error) *error = "a command message is damaged";
        return false;
    }
    *out = q;
    return true;
}

bool unpackReply(const MessageHeader& h, core::ByteSpan payload, Reply* out, std::string* error) {
    core::ByteReader r(payload);
    Reply p;
    p.seq = h.seq;
    p.result = (std::int32_t)r.u32le();
    p.value = (std::int32_t)r.u32le();
    p.stage = (std::int32_t)r.u32le();
    p.kind = r.u8();
    std::size_t n = 0;
    core::ByteSpan blob;
    const bool ok = !r.failed() && h.command == Command::Reply && getBlob(r, &n, &blob);
    if (!ok) {
        if (error) *error = "a reply message is damaged";
        return false;
    }
    p.text.assign((const char*)blob.data, blob.size);
    *out = p;
    return true;
}

std::size_t sharedMemoryBytes(std::uint32_t capacity) { return sizeof(RingHeader) + (std::size_t)capacity * sizeof(BlockRecord); }

}  // namespace edifon::engine
