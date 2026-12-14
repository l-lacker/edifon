#include "app/app.h"
#include "app/tr.h"

#include <cstdio>

#include "core/model/edit.h"
#include "core/presets.h"
#include "imgui.h"
#include "ui/theme.h"

namespace edifon::app {

App& app() {
    static App instance;
    return instance;
}

void Player::advance(const core::Song& song, bool songMode, int pattern, double seconds) {
    if (!playing_) return;
    const core::Tick length = songMode ? core::songLength(song) : core::patternLength(song, pattern);
    if (length <= 0) return;
    const std::int64_t now = song.time.ticksToMicros(position_) + (std::int64_t)((seconds + carry_) * 1e6);
    carry_ = 0.0;
    core::Tick next = song.time.microsToTicks(now);
    if (next >= length) next %= length;  // loop
    position_ = next;
}

std::string channelLabel(const core::Song& song, int channel) {
    if (channel >= 0 && channel < (int)song.channels.size()) {
        const core::Channel& ch = song.channels[(std::size_t)channel];
        if (!ch.name.empty()) return ch.name;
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
    s.channels[0].name = "Square Lead";
    s.channels[0].lamp = true;
    s.channels[1].name = "Fretless Bass";
    s.channels[2].name = "Bright Piano";
    s.channels[2].volume = 80;
    s.channels[9].name = "Standard Kit";
    s.channels[9].role = ChannelRole::Drums;
    s.channels[9].followsKey = false;
    s.channels[9].motor = true;
    setControl(editPart(s, p, 0), kControlVolume, 0, 100);
    setControl(editPart(s, p, 0), kControlPan, 0, 64);
    return s;
}

}  // namespace edifon::app
