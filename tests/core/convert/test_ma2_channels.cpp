// The notes of a song laid over the 16 channels of an MA-2 file (core/convert/ma2_channels.h, conversion.md 2.3a).
#include "doctest.h"

#include <algorithm>
#include <vector>

#include "core/check/check.h"
#include "core/convert/ma2_channels.h"
#include "core/convert/smaf_export.h"
#include "core/convert/smaf_import.h"
#include "core/model/edit.h"
#include "core/model/voice.h"
#include "core/smaf/container.h"
#include "core/voicefile/vma.h"

using namespace edifon::core;

namespace {

// 125 beats per minute, where one tick is one millisecond
Song ma2Song() {
    Target t;
    t.chip = Chip::MA2;
    Song s = makeEmptySong(t);
    s.time.setTempoBpm(0, 125.0);
    return s;
}

void put(Song& s, int channel, Tick start, Tick length, int key, int velocity = 127) {
    Note n;
    n.start = start;
    n.length = length;
    n.key = (std::uint8_t)key;
    n.velocity = (std::uint8_t)velocity;
    addNote(editPart(s, 0, channel), n);
}

Ma2Layout layOut(const Song& s) {
    return layOutMa2(
        s, flatten(s), [&](int g) { return s.channels[(std::size_t)g].role == ChannelRole::Drums; },
        [](int, int key) {
            Ma2Drum d;
            d.voice = VoiceRef::preset(0x80, 0, key);
            d.key = key + 20;
            d.silent = key > 84;
            return d;
        },
        [](Tick t) { return (std::int64_t)((t + 2) / 4); });
}

int channelsUsed(const Ma2Layout& l) {
    int n = 0;
    for (const FlatChannel& f : l.flat) n += f.notes.empty() ? 0 : 1;
    return n;
}

// Every channel of the file plays one note at a time.
void checkOneAtATime(const Ma2Layout& l) {
    for (const FlatChannel& f : l.flat)
        for (std::size_t i = 1; i < f.notes.size(); i++) CHECK(f.notes[i].start >= f.notes[i - 1].end());
}

std::vector<Voice> defaultSet() {
    std::vector<Voice> v;
    for (int p = 0; p < 128; p++) {
        Voice m = makeVoice(Chip::MA2, VoiceKind::Fm, 2);
        m.place = VoicePlace();
        m.place.bankMsb = 0;
        m.place.program = (std::uint8_t)p;
        v.push_back(m);
    }
    for (int key = 24; key <= 84; key++) {
        Voice d = makeVoice(Chip::MA2, VoiceKind::Fm, 2);
        d.place = VoicePlace();
        d.place.bankMsb = 0x80;
        d.place.program = (std::uint8_t)key;
        d.fm.drumKey = (std::uint8_t)(key + 3);
        v.push_back(d);
    }
    return v;
}

}  // namespace

TEST_CASE("MA-2 channels: a chord gets a channel for each note, a line keeps one") {
    Song s = ma2Song();
    for (int bar = 0; bar < 4; bar++)
        for (int key : {60, 64, 67}) put(s, 0, bar * 500, 500, key + bar);
    for (int i = 0; i < 8; i++) put(s, 1, i * 250, 250, 72 + i);
    const Ma2Layout l = layOut(s);
    CHECK(channelsUsed(l) == 4);
    CHECK(l.from[0] == 0);  // each on its own number first, the rest where the song has none
    CHECK(l.from[1] == 1);
    checkOneAtATime(l);
    std::size_t notes = 0;
    for (const FlatChannel& f : l.flat) notes += f.notes.size();
    CHECK(notes == 20);
    CHECK(l.cut == 0);
    for (const FlatChannel& f : l.flat) CHECK(f.voiceChanges.empty());
}

TEST_CASE("MA-2 channels: a drum has a channel of its own and sounds at the key of its voice") {
    Song s = ma2Song();
    s.channels[9].role = ChannelRole::Drums;
    for (int i = 0; i < 8; i++) {
        put(s, 9, i * 250, 100, i % 2 == 0 ? 36 : 38);
        put(s, 9, i * 250, 50, 42);
    }
    put(s, 9, 0, 100, 90);
    const Ma2Layout l = layOut(s);
    CHECK(channelsUsed(l) == 3);
    CHECK(l.silentDrums == 1);
    checkOneAtATime(l);
    for (std::size_t k = 0; k < l.flat.size(); k++)
        for (const Note& n : l.flat[k].notes) CHECK((int)n.key == l.channels[k].voice.program + 20);
}

TEST_CASE("MA-2 channels: more parts than channels take turns, more notes than channels are cut and counted") {
    Song s = ma2Song();
    for (int c = 0; c < 16; c++) {
        s.channels[(std::size_t)c].voice = VoiceRef::preset(0, 0, c);
        put(s, c, c * 100, 100, 60);
        put(s, c, c * 100 + 1600, 100, 64);
        put(s, c, c * 100 + 1600, 100, 67);
    }
    Ma2Layout l = layOut(s);
    checkOneAtATime(l);
    CHECK(l.cut == 0);
    std::size_t notes = 0, changes = 0;
    for (std::size_t k = 0; k < l.flat.size(); k++) {
        // the voice a note plays is that of its channel in the song: told by its place in time
        VoiceRef now = l.channels[k].voice;
        std::size_t next = 0;
        for (const Note& n : l.flat[k].notes) {
            while (next < l.flat[k].voiceChanges.size() && l.flat[k].voiceChanges[next].tick <= n.start) now = l.flat[k].voiceChanges[next++].voice;
            CHECK((int)now.program == (int)(n.start / 100) % 16);
            notes++;
        }
        changes += l.flat[k].voiceChanges.size();
    }
    CHECK(notes == 48);
    CHECK(changes > 0);

    Song thick = ma2Song();
    for (int k = 0; k < 20; k++) put(thick, 0, k, 1000, 40 + k);
    l = layOut(thick);
    checkOneAtATime(l);
    CHECK(l.cut == 4);
}

TEST_CASE("MA-2 channels: velocity and expression become one value, and only what sounds moves") {
    Song s = ma2Song();
    put(s, 0, 0, 400, 60, 127);
    put(s, 0, 500, 400, 60, 64);
    Part& p = editPart(s, 0, 0);
    setControl(p, kControlExpression, 200, 60);
    setControl(p, kControlExpression, 450, 10);  // in the pause: heard by nobody
    setControl(p, kControlExpression, 480, 127);
    setControl(p, kControlHold, 0, 127);
    const Ma2Layout l = layOut(s);
    CHECK(l.deafControls == 1);
    const FlatChannel& f = l.flat[0];
    CHECK(l.channels[0].expression == 127);
    REQUIRE(f.lanes.size() == 1);
    CHECK(f.lanes[0].control == kControlExpression);
    REQUIRE(f.lanes[0].points.size() == 1);  // 60 inside the first note; the second note's 64 is the same step
    CHECK(f.lanes[0].points[0].tick == 200);
    CHECK(f.lanes[0].points[0].value == 63);
    for (const Note& n : f.notes) CHECK((int)n.velocity == 127);
}

TEST_CASE("MA-2 channels: a pitch is the block and F-number that Yamaha's tool writes") {
    CHECK(ma2PitchOf(45).block == 2);  // A2, 110 Hz: 580 in LMI-MA2.mmf
    CHECK(ma2PitchOf(45).fnum == 580);
    CHECK(ma2PitchOf(60).block == 4);
    CHECK(ma2PitchOf(60).fnum == 345);
    for (double k = 0.0; k <= 127.0; k += 0.25) {
        CHECK(ma2PitchOf(k).fnum <= 1023);
        CHECK(ma2PitchOf(k).block <= 7);
    }
}

TEST_CASE("MA-2 file: chords, drums at their pitch, bends after their note") {
    Song s = ma2Song();
    s.channels[0].voice = VoiceRef::preset(0, 0, 5);
    s.channels[9].role = ChannelRole::Drums;
    s.channels[9].voice = VoiceRef::preset(123, 0, 0);
    for (int key : {60, 64, 67}) put(s, 0, 0, 400, key);
    put(s, 9, 0, 100, 36);
    put(s, 9, 0, 100, 42);
    put(s, 1, 0, 400, 72);
    setControl(editPart(s, 0, 1), kControlPitchBend, 0, 4096);  // from its start on: one semitone up
    setControl(editPart(s, 0, 1), kControlPitchBend, 200, 0);
    const std::vector<Voice> defaults = defaultSet();
    SmafExportOptions o;
    o.defaultVoices = &defaults;
    Findings f;
    const std::vector<std::uint8_t> file = exportSmaf(s, o, &f);
    REQUIRE(!f.hasErrors());
    CHECK(!f.has("convert.smaf.dropped"));
    const Song back = importSmaf(ByteSpan(file), SmafImportOptions(), nullptr);
    std::vector<int> keys;
    std::size_t bends = 0;
    for (const FlatChannel& c : flatten(back)) {
        CHECK(c.notes.size() <= 1);
        for (const Note& n : c.notes) keys.push_back(n.key);
        for (const RawEvent& r : c.raw)
            if (r.bytes.size() == 7 && r.bytes[1] == 0x43 && r.bytes[2] == 0x03 && r.bytes[3] == 0x90) bends++;
    }
    std::sort(keys.begin(), keys.end());
    CHECK(keys == std::vector<int>{39, 45, 60, 64, 67, 72});
    CHECK(bends == 3);  // block and F-number, then the F-number alone: the block is the same
    CHECK(exportSmaf(back, SmafExportOptions(), nullptr) == file);  // a file of ours is a file like any other
    CHECK(exportSmaf(s, o, nullptr) == file);
}

TEST_CASE("MA-2: a chord on one channel of an opened file is told") {
    Song s = ma2Song();
    put(s, 0, 0, 400, 60);
    const std::vector<Voice> defaults = defaultSet();
    SmafExportOptions o;
    o.defaultVoices = &defaults;
    Song back = importSmaf(ByteSpan(exportSmaf(s, o, nullptr)), SmafImportOptions(), nullptr);
    auto told = [](const Song& song) {
        int n = 0;
        for (const Issue& i : checkSong(song)) n += i.code == "check.polyphony.channel" ? 1 : 0;
        return n;
    };
    CHECK(told(back) == 0);
    put(back, 0, 0, 400, 64);
    CHECK(told(back) == 1);
    put(s, 0, 0, 400, 64);  // a new tune: the writer finds the channels
    CHECK(told(s) == 0);
}

TEST_CASE("MA-2 voice bank: the key a drum sounds at is read and written") {
    voicefile::VmaFmBank bank;
    voicefile::VmaFmVoice v;
    v.voice = makeDrumVoice(Chip::MA2, VoiceKind::Fm, 36, 2);
    v.voice.fm.drumKey = 39;
    bank.voices.push_back(v);
    const std::vector<std::uint8_t> bytes = voicefile::writeVmaFm(bank);
    const voicefile::VmaFmBank back = voicefile::readVmaFm(ByteSpan(bytes));
    REQUIRE(back.voices.size() == 1);
    CHECK((int)back.voices[0].voice.fm.drumKey == 39);
    CHECK((int)voiceParam(back.voices[0].voice, VoiceParam::DrumKey, 0) == 39);
}
