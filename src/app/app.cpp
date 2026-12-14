#include "app/app.h"
#include "app/settings.h"
#include "app/windows/chips/chip_rows.h"
#include "app/tr.h"

#include <cstdio>

#include "app/windows/channel_rack/rack_model.h"
#include "core/model/edit.h"
#include "core/presets.h"
#include "core/target.h"
#include "imgui.h"
#include "ui/theme.h"

namespace edifon::app {

App& app() {
    static App instance;
    return instance;
}

std::string channelLabel(const core::Song& song, int channel) {
    if (channel >= 0 && channel < (int)song.channels.size()) {
        const core::Channel& ch = song.channels[(std::size_t)channel];
        if (!ch.name.empty()) return ch.name;
        if (ch.role == core::ChannelRole::Drums && ch.voice.source == core::VoiceRef::Source::Preset && ch.voice.bankMsb == 0 && ch.voice.bankLsb == 0) {
            // no bank chosen on a drum channel: the chip's preset kit of that number
            for (const core::PresetBank& k : core::drumKits(song.target.chip))
                if (k.kit == ch.voice.program) return TR(k.name);
            return TR("Drums");
        }
        const std::string voice = core::voiceLabel(song, ch.voice);
        if (!voice.empty()) return voice;
        if (ch.role == core::ChannelRole::Drums) return TR("Drums");
    }
    char buf[32];
    std::snprintf(buf, sizeof buf, TR("Channel %d"), channel + 1);
    return buf;
}

unsigned int channelInk(const core::Song& song, int channel) {
    if (channel >= 0 && channel < (int)song.channels.size() && song.channels[(std::size_t)channel].color != 0) {
        const std::uint32_t c = song.channels[(std::size_t)channel].color;  // 0xAARRGGBB, as the song keeps it
        return IM_COL32((c >> 16) & 0xFF, (c >> 8) & 0xFF, c & 0xFF, 0xFF);
    }
    return ui::channelColor(channel);
}

core::Song makeStarterSong() {
    using namespace core;
    // The chip the user chose in Settings, New tunes are written for.
    Song s = makeEmptySong(chips::retarget(Target(), (Chip)settings().newTuneChip));
    s.time.setTempoBpm(0, 120.0);
    // At 120 beats a minute a sixteenth is 125 ms: the 5 ms grid holds it exactly, the 4 ms grid does not, and a
    // tune that is written and opened again keeps its beat. So a new tune takes 5 ms where the chip allows it.
    if (core::timebaseAllowed(core::limitsOf(s.target), 5)) s.target.timebaseMs = 5;
    // Three channels to begin with, so that the first click already makes a sound: a melody, a bass and drums.
    // "Add a channel" in the rack gives more.
    rack::addChannel(s, 0, 0);
    rack::addChannel(s, 0, 1);
    rack::addChannel(s, 0, 9);
    s.channels[0].voice = VoiceRef::preset(0, 0, 0);   // a grand piano
    s.channels[1].voice = VoiceRef::preset(0, 0, 33);  // a fingered bass
    return s;
}

core::Song makeDemoSong() {
    using namespace core;
    Song s = makeEmptySong(Target());
    s.time.setTempoBpm(0, 120.0);
    s.info.title = "Demo";
    s.patterns.clear();
    const int p = addPattern(s, "Pattern 1");
    const Tick q = kTicksPerQuarter;
    auto put = [&](int channel, Tick start, Tick length, int key, int velocity) {
        Note n;
        n.start = start;
        n.length = length;
        n.key = (std::uint8_t)key;
        n.velocity = (std::uint8_t)velocity;
        addNote(editPart(s, p, channel), n);
    };
    // lead: a small phrase over two bars
    const int lead[] = {72, 76, 79, 76, 81, 79, 76, 72, 74, 77, 81, 77, 79, 77, 74, 71};
    for (int i = 0; i < 16; i++) put(0, i * q / 2, q / 2 - 20, lead[i], 90 + (i % 4 == 0 ? 20 : 0));
    // bass
    const int bass[] = {48, 48, 43, 43, 50, 50, 43, 43};
    for (int i = 0; i < 8; i++) put(1, i * q, q - 40, bass[i], 100);
    // chords
    const int chords[2][3] = {{60, 64, 67}, {62, 65, 69}};
    for (int bar = 0; bar < 2; bar++)
        for (int k = 0; k < 3; k++) put(2, bar * q * 4, q * 4 - 60, chords[bar][k], 70);
    // drums: kick, snare, hat
    for (int i = 0; i < 8; i++) {
        put(9, i * q, q / 4, i % 2 == 0 ? 36 : 38, 110);
        put(9, i * q, q / 8, 42, 70);
        put(9, i * q + q / 2, q / 8, 42, 60);
    }
    // General MIDI programs of the chip's preset bank; the channels are named after their voices
    s.channels[0].voice = VoiceRef::preset(0, 0, 80);  // a square lead
    s.channels[0].lamp = true;
    s.channels[1].voice = VoiceRef::preset(0, 0, 35);  // a fretless bass
    s.channels[2].voice = VoiceRef::preset(0, 0, 1);   // a bright piano
    s.channels[2].volume = 80;
    s.channels[9].role = ChannelRole::Drums;
    s.channels[9].followsKey = false;
    s.channels[9].motor = true;
    setControl(editPart(s, p, 0), kControlVolume, 0, 100);
    setControl(editPart(s, p, 0), kControlPan, 0, 64);
    return s;
}

}  // namespace edifon::app
