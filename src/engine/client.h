// The workstation's side of an engine host: starts edifon-engine.exe for one of Yamaha's engines, or a thread of this
// process for the SoundFont engine (local_host.h), sends it commands, and reads the sound and status it writes into a
// ring of blocks.
//
// Threads: the commands (start, load, play, ...) belong to one thread, the interface's or a worker's. A command waits
// for the host's answer at most its timeout; a host that does not answer in time is stopped, and the call returns
// kHostGone or kTimeout. read() belongs to the audio device's thread: it never blocks and never allocates. status()
// may be called from any thread.
#pragma once
#include <atomic>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "core/bytes.h"
#include "engine/core.h"
#include "engine/protocol.h"
#include "engine/synth_core.h"

namespace edifon::engine {

struct ClientOptions {
    std::string folder;               // the engine folder; empty: findEngineFolder()
    std::string hostExe;              // empty: hostExecutable()
    bool acceptUnknown = false;       // run DLL builds that are not in the manifest
    unsigned leadBlocks = 6;          // how far the host renders ahead while playing: 60 ms
#if defined(_WIN32)
    unsigned startTimeoutMs = 15000;  // the host checks the DLLs' hashes and initialises them
#else
    unsigned startTimeoutMs = 90000;  // the very first start of Wine sets up its folder, which takes up to a minute
#endif
    unsigned commandTimeoutMs = 3000;
    unsigned loadTimeoutMs = 5000;
    SynthOptions synth;               // for Chip::Synth: the bank and the effects
};

struct HostInfo {
    Chip chip = Chip::Ma5;
    std::string folder;
    unsigned pumpRva = 0;
    std::vector<DllInfo> dlls;  // version and hash of each DLL as the host found them
    std::string bank;           // Chip::Synth: the sound bank it plays
    bool referenceBuilds = false;  // every DLL is in the manifest
    bool killedWithUs = false;     // the host is in this process's kill-on-close job (else only its own watchdog ends it)
};

// What is being heard: the status of the block that the audio thread is playing now, not of the one being
// rendered ahead.
struct PlayStatus {
    bool valid = false;        // a block has been played since the last flush
    bool lamp = false;
    bool motor = false;
    bool playing = false;
    std::int32_t positionMs = 0;
    std::int16_t peakLeft = 0, peakRight = 0;
    std::uint32_t blockIndex = 0;
    std::uint16_t flushCount = 0;      // the host's flush count when it rendered the block: compare with lastFlushCount()
    std::uint32_t clippedSamples = 0;  // since the last call of status()
    std::uint32_t underruns = 0;       // reads that found the ring empty while the host was playing, since start
};

class Client {
public:
    Client();
    ~Client();
    Client(const Client&) = delete;
    Client& operator=(const Client&) = delete;

    // Starts a host for the engine and waits until it has loaded and checked the DLLs. Starting again stops the
    // old host first.
    bool start(Chip chip, const ClientOptions& options, std::string* error);
    // Asks the host to end, waits a little, then stops it.
    void shutdown();
    // The host process runs and its loop moves. A host whose loop stands still for two seconds is stopped here.
    bool alive();
    bool started() const;
    const HostInfo& info() const;
    // What went wrong last, in a sentence.
    std::string lastError() const;

    LoadResult load(core::ByteSpan data);
    int play(int passes, int positionMs = -1);
    int stop();
    int seek(int positionMs);
    int setVolume(int volume);
    int setTempo(int percent);
    int setKey(int semitones);
    int startLive();
    int midi(const std::uint8_t* bytes, std::size_t size);
    int setLeadBlocks(unsigned blocks);
    int reinit();
    int unload();
    // The length of one pass in ms as the DLL reports it now, or a negative code.
    int lengthMs();
    // The host's flush count after the last play, render, stop, seek, startLive, unload or reinit. Blocks with this
    // count (PlayStatus::flushCount) were rendered after that command.
    std::uint16_t lastFlushCount() const;

    // ---- the audio thread ----
    // Fills frames of interleaved stereo. Silence where the ring is empty.
    void read(std::int16_t* out, std::uint32_t frames);
    // Where the sound of a read came from: from frame "frame" of the output on, the sequence position is "ms" and
    // moves on by msPerFrame a frame (about a 48th of a millisecond: a block runs from where the one before it ended
    // to its own reported end), up to the next mark. valid is false for silence (the ring was empty). A loop shows as
    // a mark whose position is lower than the one before.
    struct ReadMark {
        std::uint32_t frame = 0;
        double ms = 0.0;
        double msPerFrame = 0.0;
        bool valid = false;
    };
    // read() that also writes up to maxMarks marks and their number to *markCount (one per block touched, plus one
    // for silence). For the mixer, to put sounds of its own (the metronome) on the frames of the tune.
    void read(std::int16_t* out, std::uint32_t frames, ReadMark* marks, unsigned maxMarks, unsigned* markCount);
    // takeClips false leaves the clipped-sample count for the next caller (the meters), for a look from elsewhere.
    PlayStatus status(bool takeClips = true);
    // Blocks rendered since the last start, stop or seek that the reader has not taken yet.
    unsigned bufferedBlocks() const;

    // ---- export ----
    // Starts the sequence in render mode: the host fills the whole ring as fast as it can. positionMs as for play().
    int render(int passes, int positionMs = -1);
    // Switches a host that is rendering ahead (render) to playing in real time, keeping what it has rendered.
    int switchToPlay();
    // The next whole block, waiting at most timeoutMs. False when none came (see alive()).
    bool readBlock(BlockRecord* out, unsigned timeoutMs);

    // For tests: kills the host process as a crash would.
    void killHost();
    // The host's process id (0 when none runs), for measuring it from outside.
    unsigned long hostProcessId() const;

private:
    int send(Command command, int a = 0, int b = 0, int c = 0);
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

// Whether an engine could be started: its DLLs (or a sound bank) are there and a host can run. *searched: where it was looked.
bool engineAvailable(Chip chip, const SynthOptions& synth, std::string* searched = nullptr);

// Plays a file "as Yamaha's libraries decide": the MA-5 engine takes it if it can, the MA-7 engine what the MA-5
// refuses (an MA-7 file, a contents class it does not play). Either client may be null or not started.
struct AutoLoad {
    bool ok = false;
    Chip chip = Chip::Ma5;   // the engine that took the file
    LoadResult ma5, ma7;     // what each said (ma7 only when it was asked)
    std::string why;         // a sentence for the user
};
AutoLoad loadAuto(Client* ma5, Client* ma7, core::ByteSpan data);

}  // namespace edifon::engine
