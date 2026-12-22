// What an engine host does with the commands of protocol.h and how it fills the ring, the same for the host program that
// drives Yamaha's DLLs (host/main.cpp) and for the SoundFont engine inside the program (local_host.cpp).
#pragma once
#include <cstdint>
#include <string>

#include "engine/core.h"
#include "engine/protocol.h"
#include "engine/ring.h"

namespace edifon::engine {

template <class Engine>
class HostCommands {
public:
    HostCommands(Engine& engine, Ring& ring) : engine_(engine), ring_(ring) {}

    Mode mode() const { return (Mode)ring_.header()->mode.load(std::memory_order_relaxed); }

    // True when the ring is to be filled further: ahead of what the reader will play. Blocks made stale by a flush do
    // not count, so a host that no reader takes from yet (a second player host getting ready) still renders its lead
    // after a start or a seek.
    bool wantsBlock() const {
        const Mode m = mode();
        if (m == Mode::Idle || !engine_.isOpen()) return false;
        std::uint32_t lead = ring_.header()->lead.load(std::memory_order_relaxed);
        if (m == Mode::Render || lead > ring_.capacity()) lead = ring_.capacity();
        if (lead < 1) lead = 1;
        return ring_.fresh() < lead && !ring_.full();
    }

    void renderOne() {
        BlockRecord* b = ring_.slot();
        BlockStatus st;
        engine_.render(b->pcm, &st);
        b->index = blockIndex_++;
        b->lamp = st.lamp;
        b->motor = st.motor;
        b->playing = st.playing;
        b->reserved = 0;
        b->positionMs = st.positionMs;
        b->peakLeft = st.peakLeft;
        b->peakRight = st.peakRight;
        b->railSamples = st.railSamples;
        b->flushCount = flushes_;
        ring_.commit();
    }

    void beforeLoad() {
        setMode(Mode::Idle);
        flush();
    }
    void loadReply(const LoadResult& r, Reply* reply) const {
        reply->result = r.ok ? 0 : r.code;
        reply->value = r.lengthMs;
        reply->stage = r.stage;
        reply->kind = (std::uint8_t)r.kind;
        reply->text = r.message;
    }

    // Every command but Hello and Load, whose ways differ. False when the host is to end.
    bool run(const Request& q, Reply* reply) {
        bool keepGoing = true;
        std::string error;
        switch (q.command) {
            case Command::Start:
                flush();
                reply->result = engine_.start(q.a, q.b);
                setMode(reply->result == 0 ? (q.c == (int)Mode::Render ? Mode::Render : Mode::Play) : Mode::Idle);
                break;
            case Command::Stop:
                reply->result = engine_.stop();
                setMode(Mode::Idle);
                flush();
                break;
            case Command::Seek:
                reply->result = engine_.seek(q.a);
                flush();
                break;
            case Command::SetVolume: reply->result = engine_.setVolume(q.a); break;
            case Command::SetTempo: reply->result = engine_.setTempo(q.a); break;
            case Command::SetKey: reply->result = engine_.setKey(q.a); break;
            case Command::Midi: reply->result = engine_.midiMessage(q.bytes.data(), q.bytes.size()); break;
            case Command::StartLive:
                flush();
                reply->result = engine_.startLive();
                if (reply->result == 0) setMode(Mode::Play);
                break;
            case Command::Unload:
                engine_.unload();
                setMode(Mode::Idle);
                flush();
                break;
            case Command::Reinit:
                setMode(Mode::Idle);
                flush();
                if (!engine_.reinit(&error)) {
                    reply->result = kNotOpen;
                    reply->text = error;
                }
                break;
            case Command::SetMode:
                if (q.a < 0 || q.a > 2) reply->result = kBadArgument;
                else setMode((Mode)q.a);
                break;
            case Command::SetLead:
                if (q.a < 1 || q.a > (int)ring_.capacity()) reply->result = kBadArgument;
                else ring_.header()->lead.store((std::uint32_t)q.a);
                break;
            case Command::GetLength:
                reply->value = engine_.getLengthMs();
                reply->result = reply->value < 0 ? reply->value : 0;
                break;
            case Command::Quit: keepGoing = false; break;
            default:
                reply->result = kBadArgument;
                reply->text = "an unknown command";
                break;
        }
        switch (q.command) {
            case Command::Start: case Command::Stop: case Command::Seek: case Command::StartLive: case Command::Unload: case Command::Reinit:
                reply->value = flushes_;
                break;
            default: break;
        }
        return keepGoing;
    }

private:
    void setMode(Mode m) { ring_.header()->mode.store((std::uint32_t)m, std::memory_order_release); }
    // The sound of what was rendered ahead belongs to the state before this command: the client skips it.
    void flush() {
        ring_.flushAll();
        flushes_++;
    }

    Engine& engine_;
    Ring& ring_;
    std::uint32_t blockIndex_ = 0;
    std::uint16_t flushes_ = 0;
};

}  // namespace edifon::engine
