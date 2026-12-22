// The SoundFont engine: FluidSynth inside this process, driven offline like Yamaha's emulators in core.h (time moves
// only when render() is called) and with the same operations, so that the player, the previews and the exports work with
// it as with them. It plays Standard MIDI Files (also in a RIFF, with a sound bank of their own) and live MIDI.
//
// What FluidSynth leaves out is done here: the master volume messages of GM, GS and XG, part volumes and pans set by
// GS and XG messages, the vibrator channel of SP-MIDI ringtones, a limiter in place of clipping, seeking with every
// controller and held note put back, and loops. Why each is as it is: docs/dev/soundfont-player.md.
//
// Any number of SynthCores may live at once, each used by one thread at a time.
#pragma once
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "core/bytes.h"
#include "engine/core.h"

namespace edifon::engine {

struct SynthOptions {
    std::string bank;       // an SF2, SF3 or DLS file; empty: findSoundBank()
    bool reverb = false;    // the synthesizer's reverb; off, the reverb sends of a tune go nowhere
    bool chorus = true;     // the same for the chorus
    int volumePercent = 100;  // of the engine's own level, 10 to 200; the limiter follows it
    std::shared_ptr<const std::vector<std::uint8_t>> own;  // for live notes: a tune's own bank, asked before the other

    bool operator==(const SynthOptions& o) const {
        return own == o.own && bank == o.bank && reverb == o.reverb && chorus == o.chorus && volumePercent == o.volumePercent;
    }
    bool operator!=(const SynthOptions& o) const { return !(*this == o); }
};

// The bank that is used when none is named: $EDIFON_SOUNDFONT, else GeneralUser-GS.sf3 (or .sf2), else the first bank,
// of the folder "soundfonts" beside the program (../share/edifon, ../Resources elsewhere). Empty when there is none.
// *searched gets the folders looked in.
std::string findSoundBank(std::string* searched = nullptr);
// Every bank in those folders, the usual one first.
std::vector<std::string> listSoundBanks();

// One instrument of a bank, for lists.
struct BankPreset {
    int bank = 0;      // 0..127 melodic, 128 drum kits
    int program = 0;
    std::string name;
};

class SynthCore {
public:
    SynthCore();
    ~SynthCore();
    SynthCore(const SynthCore&) = delete;
    SynthCore& operator=(const SynthCore&) = delete;

    // Makes the synthesizer and loads the bank.
    bool open(const SynthOptions& options, std::string* error);
    bool isOpen() const;
    // The bank in use.
    const std::string& bankPath() const;
    bool reinit(std::string* error);
    // The instruments of the bank, sorted by bank and program.
    std::vector<BankPreset> presets() const;

    // The operations of engine::Core, with the same results.
    LoadResult load(core::ByteSpan data);
    bool loaded() const;
    void unload();
    int start(int passes, int positionMs = -1);
    int stop();
    int seek(int positionMs);
    int setVolume(int volume);   // 0..127
    int setTempo(int percent);   // 25..400
    int setKey(int semitones);   // -12..12, drums stay
    int getLengthMs();
    int startLive();
    bool liveActive() const;
    int midiMessage(const std::uint8_t* bytes, std::size_t size);
    void render(std::int16_t* interleaved, BlockStatus* status);

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

// What a bank holds, sorted by bank and program; empty with *error when it cannot be read.
std::vector<BankPreset> listBankPresets(const std::string& path, std::string* error);

}  // namespace edifon::engine
