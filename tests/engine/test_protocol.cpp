// The engine protocol, packed and unpacked without processes.
#include "doctest.h"

#include "engine/protocol.h"

using namespace edifon;
using namespace edifon::engine;

namespace {

bool roundTripHeader(const std::vector<std::uint8_t>& msg, MessageHeader* h, std::string* error) {
    return unpackHeader(core::ByteSpan(msg.data(), msg.size() < kHeaderBytes ? msg.size() : kHeaderBytes), h, error);
}

core::ByteSpan payloadOf(const std::vector<std::uint8_t>& msg) { return core::ByteSpan(msg.data() + kHeaderBytes, msg.size() - kHeaderBytes); }

}  // namespace

TEST_CASE("engine protocol: a request survives packing and unpacking") {
    Request q;
    q.command = Command::Start;
    q.seq = 77;
    q.a = 3;
    q.b = -1;
    q.c = 2;
    q.bytes = {0xF0, 0x43, 0x79, 0xF7};
    q.text = "Local\\edifon-file-1";
    const std::vector<std::uint8_t> msg = packRequest(q);
    MessageHeader h;
    std::string error;
    REQUIRE(roundTripHeader(msg, &h, &error));
    CHECK(h.magic == kMessageMagic);
    CHECK(h.version == kProtocolVersion);
    CHECK(h.command == Command::Start);
    CHECK(h.seq == 77);
    CHECK(h.length == msg.size() - kHeaderBytes);
    Request back;
    REQUIRE(unpackRequest(h, payloadOf(msg), &back, &error));
    CHECK(back.a == 3);
    CHECK(back.b == -1);
    CHECK(back.c == 2);
    CHECK(back.bytes == q.bytes);
    CHECK(back.text == q.text);
}

TEST_CASE("engine protocol: a reply survives packing and unpacking, little-endian on the wire") {
    Reply p;
    p.seq = 0x01020304;
    p.result = -2017;
    p.value = 32000;
    p.stage = 2;
    p.kind = 1;
    p.text = "the file was refused at load";
    const std::vector<std::uint8_t> msg = packReply(p);
    CHECK(msg[0] == 0x45);  // 'E' of "EDFN": the magic is little-endian
    CHECK(msg[8] == 0x04);  // and so is the sequence number
    MessageHeader h;
    std::string error;
    REQUIRE(roundTripHeader(msg, &h, &error));
    Reply back;
    REQUIRE(unpackReply(h, payloadOf(msg), &back, &error));
    CHECK(back.seq == p.seq);
    CHECK(back.result == -2017);
    CHECK(back.value == 32000);
    CHECK(back.stage == 2);
    CHECK(back.kind == 1);
    CHECK(back.text == p.text);
}

TEST_CASE("engine protocol: another version, another magic or a huge length is refused with a sentence") {
    Request q;
    std::vector<std::uint8_t> msg = packRequest(q);
    MessageHeader h;
    std::string error;
    msg[4] = (std::uint8_t)(kProtocolVersion + 1);
    CHECK_FALSE(roundTripHeader(msg, &h, &error));
    CHECK(error.find("protocol version") != std::string::npos);

    msg = packRequest(q);
    msg[0] ^= 0xFF;
    CHECK_FALSE(roundTripHeader(msg, &h, &error));
    CHECK(error.find("does not speak") != std::string::npos);

    msg = packRequest(q);
    msg[15] = 0x7F;  // length near 2 GB
    CHECK_FALSE(roundTripHeader(msg, &h, &error));

    CHECK_FALSE(unpackHeader(core::ByteSpan(msg.data(), 7), &h, &error));
}

TEST_CASE("engine protocol: every cut of a message is refused without reading past it") {
    Request q;
    q.command = Command::Midi;
    q.bytes.assign(40, 0x55);
    q.text = "text";
    const std::vector<std::uint8_t> msg = packRequest(q);
    MessageHeader h;
    std::string error;
    REQUIRE(roundTripHeader(msg, &h, &error));
    const core::ByteSpan full = payloadOf(msg);
    for (std::size_t n = 0; n < full.size; n++) {
        Request back;
        // a copy of exactly n bytes, so that a read past it would be a read past the allocation
        const std::vector<std::uint8_t> cut(full.data, full.data + n);
        CHECK_FALSE(unpackRequest(h, core::ByteSpan(cut), &back, &error));
    }
    Reply r;
    CHECK_FALSE(unpackReply(h, full, &r, &error));  // a command is not a reply
}
