// The DLL driver: one of Yamaha's emulator pairs inside this process, driven offline. Time moves only when render()
// is called; nothing reaches a sound device. Used by the engine host (edifon-engine.exe); one Core per process,
// because the DLLs keep their state in globals. How the DLLs are driven and why: docs/spec/engine-dll-api.md.
#pragma once
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "core/bytes.h"
#include "engine/file_kind.h"
#include "engine/manifest.h"

namespace edifon::engine {

// The engines: Yamaha's emulators of two chips, and the SoundFont synthesizer (synth_core.h), which is no chip but is
// driven the same way.
enum class Chip : std::uint8_t { Synth = 1, Ma5 = 5, Ma7 = 7 };

const char* chipName(Chip chip);           // "ma5", "ma7", "synth"
const char* engineTitle(Chip chip);        // for messages: "MA-5", "MA-7", "SoundFont"
bool chipFromName(const std::string& name, Chip* chip);

constexpr unsigned kSampleRate = 48000;
constexpr unsigned kBlockFrames = 480;     // 10 ms, the emulators' own unit

// Results of the operations: 0 is success, a negative number from -1 to -99 is Yamaha's own code (masound.h), and
// these are Edifon's.
constexpr int kNotAvailable = -1001;       // the operation does not exist for this engine or file kind
constexpr int kNothingLoaded = -1002;
constexpr int kBadArgument = -1003;
constexpr int kNotOpen = -1004;            // the DLLs are not loaded or not initialised
constexpr int kWrongState = -1005;         // for example live MIDI while a file is loaded
constexpr int kHostGone = -1006;           // the engine host process ended or stopped answering
constexpr int kTimeout = -1007;            // the host did not answer in time (it is then stopped)

// What was going on in one block of 480 frames.
struct BlockStatus {
    bool lamp = false;
    bool motor = false;
    bool playing = false;          // the sequence was still running at the end of the block
    std::int32_t positionMs = 0;   // the sequence position after the block, as the DLL reports it
    std::int16_t peakLeft = 0;     // largest magnitude in the block
    std::int16_t peakRight = 0;
    std::uint16_t railSamples = 0; // samples at or beyond the 16-bit rails (clipped)
};

struct LoadResult {
    bool ok = false;
    FileKind kind = FileKind::Unknown;
    int stage = 0;        // where a refusal came: 1 create, 2 load, 3 open, 4 standby; 0 before the DLL saw it
    int code = 0;         // Yamaha's code (or one of Edifon's above) when not ok
    int lengthMs = 0;     // the length the DLL reports for one pass
    std::string message;  // the reason in plain English when not ok
};

// The reference renderer's way of reporting a refusal: -(stage * 1000 + |code|).
inline int loadErrorNumber(const LoadResult& r) { return -(r.stage * 1000 + (r.code < 0 ? -r.code : r.code)); }

struct DllInfo {
    std::string file;      // name in the folder
    std::string version;   // "2.0.1.4" from the version resource
    std::string sha256;
    bool inManifest = false;
};

struct OpenOptions {
    const std::vector<ManifestEntry>* manifest = nullptr;  // null: the one built into the program
    bool acceptUnknown = false;   // load DLLs whose hash is not in the manifest (for experiments)
    // DLLs the user agreed to play though they are not in the manifest, by SHA-256 (consent.h): loaded when the hash
    // taken here matches, never a build known to be unsteady
    std::vector<std::string> acceptedHashes;
    int user = 2;                 // MaSound_EmuInitialize's USER (spec 1.6); 2 is the reference
};

class Core {
public:
    Core();
    ~Core();
    Core(const Core&) = delete;
    Core& operator=(const Core&) = delete;

    // Checks the DLL files of the folder, loads them, finds the pump, installs the SetEvent guard and initialises
    // the emulator. On the MA-7 this sets the working directory of the process to the folder (spec 1.7).
    bool open(Chip chip, const std::string& folder, const OpenOptions& options, std::string* error);
    bool isOpen() const;
    Chip chip() const;
    const std::vector<DllInfo>& dlls() const;
    unsigned pumpRva() const;

    // Terminates and initialises the emulator again: what a tone needs to sound as in a fresh process (spec 5.2).
    // load() does it by itself when something was loaded before.
    bool reinit(std::string* error);

    // Loads a SMAF or a Standard MIDI File (or RIFF MIDI) from memory. The data is copied.
    LoadResult load(core::ByteSpan data);
    bool loaded() const;
    void unload();

    // Starts the loaded sequence with this many passes (0: endless) at positionMs, or with -1 where the last seek
    // while stopped pointed (0 after a load).
    int start(int passes, int positionMs = -1);
    int stop();
    // Jumps to a position. While playing the sound goes on from there at once; while stopped the next start
    // begins there.
    int seek(int positionMs);
    int setVolume(int volume);     // 0..127, the reference uses 127
    int setTempo(int percent);     // 70..130 on SMAF, 25..400 on MA-7 MIDI
    int setKey(int semitones);     // -12..12
    int getLengthMs();

    // Live MIDI (MA-5 only, spec section 4): a realtime sequence instead of a file. Messages take effect in the next
    // rendered block. kNotAvailable on the MA-7, kWrongState while a file is loaded.
    int startLive();
    bool liveActive() const;
    int midiMessage(const std::uint8_t* bytes, std::size_t size);

    // Renders one block: kBlockFrames frames of interleaved 16-bit stereo.
    void render(std::int16_t* interleaved, BlockStatus* status);

    // SetEvent calls of the middleware swallowed during render (the guard of spec 2.3).
    static unsigned swallowedEvents();

private:
    struct Impl;
    Impl* impl_;
};

}  // namespace edifon::engine
