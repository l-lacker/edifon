// Fitting a song to a chip (core/convert/fit.h).
#include "doctest.h"

#include <set>
#include <string>
#include <vector>

#include "core/check/check.h"
#include "core/convert/fit.h"
#include "core/model/compare.h"
#include "core/model/edit.h"

using namespace edifon::core;

namespace {

Target targetOf(Chip chip, int mode = 0) {
    Target t;
    t.chip = chip;
    t.fmMode = (std::uint8_t)mode;
    return t;
}

// Every target a test runs on: each chip, each mode.
std::vector<Target> allTargets() {
    return {targetOf(Chip::MA1), targetOf(Chip::MA2), targetOf(Chip::MA3, 0), targetOf(Chip::MA3, 1), targetOf(Chip::MA5, 0),
            targetOf(Chip::MA5, 1), targetOf(Chip::MA5, 2), targetOf(Chip::MA7)};
}

std::string targetName(const Target& t) {
    std::string s = chipName(t.chip);
    if (modeCount(t.chip) > 1) s += std::string(" ") + modeName(t.chip, t.fmMode);
    return s;
}

// A song at 125 beats per minute, where one tick is one millisecond.
Song emptySong(Chip chip, int mode = 0) {
    Song s = makeEmptySong(targetOf(chip, mode));
    s.time.setTempoBpm(0, 125.0);
    return s;
}

void put(Song& s, int channel, Tick start, Tick length, int key, int velocity = 100) {
    Note n;
    n.start = start;
    n.length = length;
    n.key = (std::uint8_t)key;
    n.velocity = (std::uint8_t)velocity;
    addNote(editPart(s, 0, channel), n);
}

void control(Song& s, int channel, ControlId id, Tick tick, int value) { setControl(editPart(s, 0, channel), id, tick, value); }

void voiceChange(Song& s, int channel, Tick tick, const VoiceRef& v) {
    Part& p = editPart(s, 0, channel);
    VoiceChange c;
    c.tick = tick;
    c.voice = v;
    p.voiceChanges.push_back(c);
    normalize(p);
}

std::string listChanges(const std::vector<Change>& changes) {
    std::string s;
    for (const Change& c : changes) s += "  " + c.code + ": " + changeText(c) + "\n";
    return s;
}

const Change* findChange(const std::vector<Change>& changes, const std::string& code) {
    for (const Change& c : changes)
        if (c.code == code) return &c;
    return nullptr;
}

std::vector<const Change*> allOf(const std::vector<Change>& changes, const std::string& code) {
    std::vector<const Change*> v;
    for (const Change& c : changes)
        if (c.code == code) v.push_back(&c);
    return v;
}

// The Errors after fitting that a fit step should have removed.
std::string responsibleErrors(const Song& song) {
    std::string s;
    for (const Issue& i : checkSong(song)) {
        if (i.severity != CheckSeverity::Error) continue;
        for (const std::string& prefix : fitResponsibleFor())
            if (i.code.compare(0, prefix.size(), prefix) == 0) {
                s += "  " + i.code + ": " + issueText(i) + "\n";
                break;
            }
    }
    return s;
}

// --- songs that break many rules at once --------------------------------------------------------------------------

// 24 channels with notes (more than any chip but MA-7 has), drums on channel 10.
Song tooManyChannels() {
    Song s = emptySong(Chip::MA7);
    for (int ch = 0; ch < 24; ch++) {
        if (ch == 9) continue;
        for (int i = 0; i <= ch; i++) put(s, ch, 200 + i * 300, 250, 48 + ch, 90);
    }
    s.channels[9].role = ChannelRole::Drums;
    for (int i = 0; i < 16; i++) put(s, 9, 200 + i * 250, 100, i % 2 ? 38 : 36, 110);
    return s;
}

// 64 notes at once on one channel, of every velocity.
Song bigChord() {
    Song s = emptySong(Chip::MA7);
    for (int k = 0; k < 64; k++) put(s, 0, 500, 2000, 30 + k, 20 + k * 3 / 2);
    put(s, 1, 1000, 500, 72, 100);
    return s;
}

// Keys 0 and 127 on a melody channel, a channel that lies mostly below every range, drum keys far out.
Song extremeKeys() {
    Song s = emptySong(Chip::MA7);
    put(s, 0, 200, 200, 0);
    put(s, 0, 500, 200, 127);
    put(s, 0, 800, 200, 64);
    for (int i = 0; i < 10; i++) put(s, 1, 200 + i * 220, 200, 2 + i);  // keys 2 to 11
    put(s, 1, 2600, 200, 60);
    s.channels[9].role = ChannelRole::Drums;
    put(s, 9, 200, 100, 5, 100);
    put(s, 9, 400, 100, 36, 100);
    put(s, 9, 600, 100, 120, 100);
    return s;
}

// A drum channel on channel 3, without a bank: only channel 10 is a drum channel by itself.
Song drumsOnChannel3() {
    Song s = emptySong(Chip::MA3);
    s.channels[2].role = ChannelRole::Drums;
    for (int i = 0; i < 8; i++) put(s, 2, 200 + i * 250, 100, i % 2 ? 38 : 42);
    put(s, 0, 200, 1000, 60);
    return s;
}

// Tempos of 2 and 5000 beats per minute.
Song wildTempo() {
    Song s = emptySong(Chip::MA5);
    s.time.setTempoBpm(0, 2.0);
    s.time.setTempoBpm(1920, 5000.0);
    s.time.setTempoBpm(3840, 125.0);
    put(s, 0, 0, 480, 60);
    put(s, 0, 1920, 480, 62);
    put(s, 0, 3840, 480, 64);
    return s;
}

// 10,000 notes on twelve channels: chords, a melody, drums, recorded sound, speech, every kind of controller, voice
// changes while notes sound, notes of two minutes, banks of other synthesizers, quiet velocities.
Song tenThousandNotes() {
    Song s = emptySong(Chip::MA7);
    s.channels[9].role = ChannelRole::Drums;
    s.channels[10].role = ChannelRole::Audio;
    s.channels[11].role = ChannelRole::Speech;
    s.channels[3].voice = VoiceRef::preset(8, 3, 25);     // a GS variation
    s.channels[4].voice = VoiceRef::preset(124, 5, 40);   // a user bank
    s.channels[5].voice = VoiceRef::preset(125, 0, 0);    // a drum kit on a melody channel
    s.channels[6].bendRange = 48;
    // built in parts of its own and put into the pattern once: adding notes one by one through editPart would copy
    // the whole part for every note
    std::vector<Part> parts(12);
    auto add = [&](int ch, Tick start, Tick length, int key, int velocity) {
        Note n;
        n.start = start;
        n.length = length;
        n.key = (std::uint8_t)key;
        n.velocity = (std::uint8_t)velocity;
        parts[(size_t)ch].notes.push_back(n);
    };
    int count = 0;
    unsigned seed = 12345;
    auto rnd = [&](unsigned n) { seed = seed * 1103515245u + 12345u; return (seed >> 16) % n; };
    for (Tick t = 100; count < 10000; t += 120) {
        add(0, t, 110, 60 + (int)rnd(24), 60 + (int)rnd(60));  // a melody line
        count++;
        if ((t / 120) % 4 == 0)  // chords of six on channels 1 and 2
            for (int k = 0; k < 6 && count < 10000; k++) {
                add(1 + k % 2, t, 480, 40 + k * 5 + (int)rnd(3), 1 + (int)rnd(127));
                count++;
            }
        for (int ch = 3; ch <= 8 && count < 10000; ch++) {  // bass, pads and a busy part, some far out of range
            if (rnd(3) != 0) continue;
            add(ch, t + (Tick)rnd(10), 100 + (Tick)rnd(900), ch == 7 ? (int)rnd(10) : 20 + (int)rnd(100), 1 + (int)rnd(127));
            count++;
        }
        if (count < 10000) { add(9, t, 60, (int)rnd(128), 100); count++; }
        if (count < 10000 && rnd(8) == 0) { add(10, t, 300 + (Tick)rnd(400), (int)rnd(128), 100); count++; }
        if (count < 10000 && rnd(16) == 0) { add(11, t, 50, (int)rnd(128), 100); count++; }
    }
    add(8, 50, 120000, 50, 100);  // two minutes long
    for (Tick t = 100; t < 600000; t += 960) {
        setControl(parts[0], kControlVolume, t, 90 + (int)(t % 30));  // on note starts
        setControl(parts[1], kControlExpression, t + 5, 100);
        setControl(parts[2], kControlPan, t, (int)(t % 128));
        setControl(parts[3], kControlPitchBend, t + 10, -9000 + (int)(t % 18000));
        setControl(parts[4], kControlHold, t, 127);
        setControl(parts[6], kControlBendRange, t, 30);
        setControl(parts[7], kControlFineTune, t, 100);
        setControl(parts[9], kControlPitchBend, t, 200);
        setControl(parts[10], kControlVolume, t, 80);
        setControl(parts[11], kControlModulation, t, 64);
    }
    for (Tick t = 1000; t < 500000; t += 7777) parts[1].voiceChanges.push_back(VoiceChange{t, VoiceRef::preset(0, 0, (int)(t % 128))});
    for (Tick t = 1000; t < 500000; t += 9999) parts[9].voiceChanges.push_back(VoiceChange{t, VoiceRef::preset(125, 0, 1)});
    Pattern& p = editPattern(s, 0);
    p.parts.resize(parts.size());
    for (size_t ch = 0; ch < parts.size(); ch++) {
        normalize(parts[ch]);
        p.parts[ch] = std::make_shared<const Part>(parts[ch]);
    }
    return s;
}

struct Named {
    const char* name;
    Song song;
};

std::vector<Named> awkwardSongs() {
    return {{"too many channels", tooManyChannels()}, {"a chord of 64 notes", bigChord()}, {"keys 0 and 127", extremeKeys()},
            {"drums on channel 3", drumsOnChannel3()}, {"wild tempo", wildTempo()}, {"10,000 notes", tenThousandNotes()}};
}

// A tune that breaks no rule any fit step looks at on MA-3 and MA-5: a melody, a bass, drums on channel 10 with
// their own bank, controllers well ahead of their notes, a voice change in a pause.
Song tidyTune(Chip chip, int mode = 0) {
    Song s = emptySong(chip, mode);
    s.channels[9].role = ChannelRole::Drums;
    s.channels[9].voice = VoiceRef::preset(125, 0, 0);
    s.channels[1].voice = VoiceRef::preset(124, 0, 33);
    for (int i = 0; i < 32; i++) {
        put(s, 0, 400 + i * 240, 200, 60 + (i * 7) % 12, 70 + (i * 13) % 50);
        if (i % 2 == 0) put(s, 1, 400 + i * 240, 400, 36 + (i * 5) % 12, 100);
        put(s, 9, 400 + i * 240, 60, i % 4 == 2 ? 38 : 36, 110);
    }
    control(s, 0, kControlVolume, 100, 100);
    control(s, 0, kControlPan, 100, 40);
    control(s, 1, kControlExpression, 300, 110);
    control(s, 0, kControlPitchBend, 1500, 2000);
    voiceChange(s, 1, 9000, VoiceRef::preset(124, 0, 35));
    put(s, 1, 9200, 400, 40, 100);
    return s;
}

}  // namespace

// One loop for three promises, so that the slow songs are fitted as few times as possible: no Error of a rule a
// step answers for is left, the same input gives the same output, and a fitted song fits.
TEST_CASE("fit: on every target and awkward song no responsible Error is left, the result is the same every time, and it fits") {
    std::set<std::string> seen;
    for (const Named& n : awkwardSongs())
        for (const Target& t : allTargets()) {
            INFO(std::string(n.name) << " to " << targetName(t));
            const FitResult a = fitSong(n.song, t);
            CHECK(a.song.target.chip == t.chip);
            CHECK((int)a.song.channels.size() == channelCount(t));
            const std::string errors = responsibleErrors(a.song);
            CHECK_MESSAGE(errors.empty(), "errors left:\n" << errors << "changes:\n" << listChanges(a.changes));
            for (const Change& c : a.changes) {
                seen.insert(c.code);
                CHECK(c.code.compare(0, 4, "fit.") == 0);
                CHECK(changeText(c).find('{') == std::string::npos);  // every argument filled in
            }
            const FitResult b = fitSong(n.song, t);
            CHECK(songsEqual(a.song, b.song));
            REQUIRE(a.changes.size() == b.changes.size());
            for (size_t i = 0; i < a.changes.size(); i++) CHECK(changeText(a.changes[i]) == changeText(b.changes[i]));
            const FitResult again = fitSong(a.song, t);
            CHECK_MESSAGE(again.changes.empty(), "a second fit changed:\n" << listChanges(again.changes));
            CHECK_MESSAGE(songsEqual(again.song, a.song), describeDifference(again.song, a.song));
        }
    // the awkward songs between them make every step work
    for (const char* code : {"fit.channels.moved", "fit.channels.dropped", "fit.roles.no_speech", "fit.roles.no_stream", "fit.roles.drums", "fit.keys.channel_octave",
                             "fit.keys.note_octave", "fit.keys.dropped", "fit.lengths.long_note", "fit.voices.preset", "fit.voices.drum_kit",
                             "fit.voices.drum_changes_dropped", "fit.voices.changes_dropped", "fit.voices.notes_end_at_change", "fit.polyphony.over",
                             "fit.polyphony.mono", "fit.controls.unsupported", "fit.controls.role", "fit.controls.clamped", "fit.controls.bend_range",
                             "fit.controls.tempo", "fit.gaps.moved", "fit.velocity.silent"})
        CHECK_MESSAGE(seen.count(code) == 1, code);
}

TEST_CASE("fit: a song that already fits comes back unchanged with no changes") {
    for (const Target& t : allTargets()) {
        INFO(targetName(t));
        Song s = emptySong(t.chip, t.fmMode);
        put(s, 0, 400, 400, 60);
        put(s, 0, 1200, 400, 64);
        const FitResult r = fitSong(s, t);
        CHECK_MESSAGE(r.changes.empty(), listChanges(r.changes));
        CHECK(songsEqual(r.song, s));
    }
    for (Chip chip : {Chip::MA3, Chip::MA5, Chip::MA7}) {
        const Song s = tidyTune(chip);
        const FitResult r = fitSong(s, s.target);
        CHECK_MESSAGE(r.changes.empty(), chipName(chip) << ":\n" << listChanges(r.changes));
        CHECK(songsEqual(r.song, s));
    }
}

TEST_CASE("fit: MA-3 to MA-5 and back gives the same song when nothing had to change") {
    const Song ma3 = tidyTune(Chip::MA3);
    const FitResult up = fitSong(ma3, targetOf(Chip::MA5));
    CHECK_MESSAGE(up.changes.empty(), listChanges(up.changes));
    const FitResult down = fitSong(up.song, targetOf(Chip::MA3));
    CHECK_MESSAGE(down.changes.empty(), listChanges(down.changes));
    CHECK_MESSAGE(songsEqual(down.song, ma3), describeDifference(down.song, ma3));
    // and through MA-7, which has 32 channels: the extra channels come and go empty
    const FitResult seven = fitSong(ma3, targetOf(Chip::MA7));
    CHECK(seven.song.channels.size() == 32);
    const FitResult back = fitSong(seven.song, targetOf(Chip::MA3));
    CHECK_MESSAGE(songsEqual(back.song, ma3), describeDifference(back.song, ma3));
}

TEST_CASE("fit: channels the target lacks move to free channels, the least used are left out") {
    Song s = emptySong(Chip::MA7);
    put(s, 0, 200, 100, 60);
    put(s, 20, 200, 100, 62);
    s.channels[20].name = "Lead";
    s.channels[20].lamp = true;
    FitResult r = fitSong(s, targetOf(Chip::MA3));
    const Change* moved = findChange(r.changes, "fit.channels.moved");
    REQUIRE(moved != nullptr);
    CHECK(moved->fromChannel == 20);
    CHECK(moved->channel == 1);  // the first free channel
    CHECK(changeText(*moved) == "Channel 21 moved to channel 2, which was free: MA-3 has 16 channels.");
    CHECK(r.song.channels[1].name == "Lead");
    CHECK(r.song.channels[1].lamp);
    REQUIRE(r.song.patterns[0]->part(1) != nullptr);
    CHECK(r.song.patterns[0]->part(1)->notes.front().key == 62);

    // all 16 channels taken: of the channels beyond, the busier one takes the place of a free one; here none is
    // free, so both are left out, and each is listed
    Song full = emptySong(Chip::MA7);
    for (int ch = 0; ch < 16; ch++) put(full, ch, 200, 100, 60);
    for (int i = 0; i < 5; i++) put(full, 16, 200 + i * 200, 100, 64);
    put(full, 17, 200, 100, 65);
    r = fitSong(full, targetOf(Chip::MA3));
    const std::vector<const Change*> dropped = allOf(r.changes, "fit.channels.dropped");
    REQUIRE(dropped.size() == 2);
    CHECK(dropped[0]->fromChannel == 16);  // the one with more notes is tried first
    CHECK(dropped[0]->count == 5);
    CHECK(dropped[1]->fromChannel == 17);

    // MA-1 has four channels: one free channel takes the busiest of the others
    Song five = emptySong(Chip::MA3);
    for (int ch = 0; ch < 3; ch++) put(five, ch, 200, 100, 60);
    put(five, 5, 200, 100, 60);
    for (int i = 0; i < 3; i++) put(five, 7, 200 + i * 200, 100, 62);
    r = fitSong(five, targetOf(Chip::MA1));
    REQUIRE(findChange(r.changes, "fit.channels.moved") != nullptr);
    CHECK(findChange(r.changes, "fit.channels.moved")->fromChannel == 7);
    CHECK(findChange(r.changes, "fit.channels.dropped")->fromChannel == 5);
}

TEST_CASE("fit: on MA-7 recorded sound lives on the audio tracks and melodies on the MIDI channels") {
    Song s = emptySong(Chip::MA3);
    s.channels[3].role = ChannelRole::Audio;
    put(s, 3, 200, 300, 1);
    put(s, 0, 200, 300, 60);
    FitResult r = fitSong(s, targetOf(Chip::MA7));
    const Change* c = findChange(r.changes, "fit.channels.moved_to_track");
    REQUIRE(c != nullptr);
    CHECK(c->channel == 16);
    CHECK(r.song.channels[16].role == ChannelRole::Audio);
    // and back: MA-3 has no audio tracks, the sound channel moves into the 16 channels
    r = fitSong(r.song, targetOf(Chip::MA3));
    REQUIRE(findChange(r.changes, "fit.channels.moved") != nullptr);
    CHECK(r.song.channels[1].role == ChannelRole::Audio);
}

TEST_CASE("fit: recorded sound and speech on a chip without them lose their notes, a drum kit makes a drum channel") {
    Song s = emptySong(Chip::MA5);
    s.channels[2].role = ChannelRole::Audio;
    s.channels[3].role = ChannelRole::Speech;
    put(s, 2, 200, 300, 1);
    put(s, 3, 200, 300, 4);
    s.channels[4].voice = VoiceRef::preset(125, 0, 0);
    put(s, 4, 200, 100, 36);
    const FitResult r = fitSong(s, targetOf(Chip::MA3));
    CHECK(findChange(r.changes, "fit.roles.no_speech") != nullptr);
    CHECK(findChange(r.changes, "fit.roles.no_stream") == nullptr);  // MA-3 has streams
    CHECK(r.song.patterns[0]->part(3)->notes.empty());
    CHECK(r.song.channels[4].role == ChannelRole::Drums);
    const FitResult all64 = fitSong(s, targetOf(Chip::MA5, 2));
    CHECK(findChange(all64.changes, "fit.roles.no_stream") != nullptr);  // ALL64 mode has no streams
}

TEST_CASE("fit: keys move by octaves, the whole channel when most of it is out of range") {
    Song s = emptySong(Chip::MA3);
    for (int i = 0; i < 8; i++) put(s, 0, 200 + i * 200, 100, 120 + i % 3);  // all above 114
    put(s, 0, 2000, 100, 100);                                               // in range
    put(s, 1, 200, 100, 60);
    put(s, 1, 400, 100, 118);  // one note above
    FitResult r = fitSong(s, targetOf(Chip::MA3));
    const Change* whole = findChange(r.changes, "fit.keys.channel_octave");
    REQUIRE(whole != nullptr);
    CHECK(whole->channel == 0);
    CHECK(changeText(*whole) == "The whole of channel 1 (9 notes) moved 1 octave down: most of its notes lay outside the keys MA-3 plays (0 to 114).");
    const std::vector<Note>& n0 = r.song.patterns[0]->part(0)->notes;
    for (const Note& n : n0) CHECK(n.key <= 114);
    CHECK(n0.back().key == 88);  // the one that was in range moved with the others
    const Change* single = findChange(r.changes, "fit.keys.note_octave");
    REQUIRE(single != nullptr);
    CHECK(single->channel == 1);
    CHECK(single->count == 1);
    CHECK(r.song.patterns[0]->part(1)->notes[1].key == 106);
    CHECK(r.song.patterns[0]->part(1)->notes[0].key == 60);  // untouched

    // drum keys outside 13 to 91 name no drum and go
    Song d = emptySong(Chip::MA5);
    d.channels[9].role = ChannelRole::Drums;
    put(d, 9, 200, 100, 5);
    put(d, 9, 300, 100, 36);
    put(d, 9, 400, 100, 100);
    r = fitSong(d, targetOf(Chip::MA5));
    const Change* gone = findChange(r.changes, "fit.keys.dropped");
    REQUIRE(gone != nullptr);
    CHECK(gone->count == 2);
    CHECK(r.song.patterns[0]->part(9)->notes.size() == 1);
}

TEST_CASE("fit: polyphony policies") {
    // 20 notes at once on MA-3 in FM16 mode, which has 16 FM voices; velocity rises with the key
    Song s = emptySong(Chip::MA3);
    for (int k = 0; k < 20; k++) put(s, 0, 1000, 1000, 40 + k, 20 + k * 5);
    put(s, 1, 0, 3000, 30, 127);  // a long bass note that started earlier
    FitOptions o;

    o.polyphonyPolicy = PolyphonyPolicy::ShortenOldest;
    FitResult r = fitSong(s, targetOf(Chip::MA3), o);
    CHECK(responsibleErrors(r.song).empty());
    CHECK(r.song.patterns[0]->part(1)->notes.front().end() == 1000);  // the oldest note ends where the chord starts
    CHECK(r.song.patterns[0]->part(0)->notes.size() == 16);
    CHECK(r.song.patterns[0]->part(0)->notes.front().key == 44);      // then the quietest of the chord give way

    o.polyphonyPolicy = PolyphonyPolicy::DropQuietest;
    r = fitSong(s, targetOf(Chip::MA3), o);
    CHECK(r.song.patterns[0]->part(1)->notes.front().end() == 3000);  // the loud bass stays
    CHECK(r.song.patterns[0]->part(0)->notes.size() == 15);
    CHECK(r.song.patterns[0]->part(0)->notes.front().key == 45);

    // ThinChannels: channel 3 carries a melody, channel 4 a quiet pad; the pad gives way
    Song t = emptySong(Chip::MA3);
    for (int i = 0; i < 12; i++) put(t, 2, i * 200, 180, 72 + i % 5, 100);
    for (int k = 0; k < 16; k++) put(t, 3, 0, 3000, 40 + k, 40);
    o.polyphonyPolicy = PolyphonyPolicy::ThinChannels;
    r = fitSong(t, targetOf(Chip::MA3), o);
    CHECK(r.song.patterns[0]->part(2)->notes.size() == 12);
    for (const Note& n : r.song.patterns[0]->part(2)->notes) CHECK(n.length == 180);
    CHECK(findChange(r.changes, "fit.polyphony.over")->channel == 3);
    CHECK(responsibleErrors(r.song).empty());

    // MA-1 plays one note at a time on a channel: the earlier note ends where the next begins
    Song m = emptySong(Chip::MA1);
    put(m, 0, 0, 500, 60);
    put(m, 0, 300, 500, 64);
    r = fitSong(m, targetOf(Chip::MA1));
    const Change* mono = findChange(r.changes, "fit.polyphony.mono");
    REQUIRE(mono != nullptr);
    CHECK(r.song.patterns[0]->part(0)->notes[0].end() == 300);
}

TEST_CASE("fit: voices become presets the target has") {
    Song s = emptySong(Chip::MA3);
    s.channels[0].voice = VoiceRef::preset(8, 3, 25);     // a GS variation bank
    s.channels[1].voice = VoiceRef::preset(124, 5, 40);   // a user bank, but the song defines no voice there
    s.channels[2].role = ChannelRole::Drums;              // drums on channel 3 need a drum bank
    s.channels[9].role = ChannelRole::Drums;              // drums on channel 10 do not
    for (int ch : {0, 1, 2, 9}) put(s, ch, 200, 100, 40);
    FitResult r = fitSong(s, targetOf(Chip::MA3));
    CHECK(r.song.channels[0].voice == VoiceRef::preset(0, 0, 25));
    CHECK(r.song.channels[1].voice == VoiceRef::preset(0, 0, 40));
    CHECK(r.song.channels[2].voice == VoiceRef::preset(125, 0, 0));
    CHECK(r.song.channels[9].voice == VoiceRef::preset(0, 0, 0));
    CHECK(allOf(r.changes, "fit.voices.preset").size() == 2);
    CHECK(findChange(r.changes, "fit.voices.drum_kit")->channel == 2);
    // MA-2 wants its drum bank even on channel 10
    r = fitSong(s, targetOf(Chip::MA2));
    CHECK(r.song.channels[9].voice == VoiceRef::preset(123, 0, 0));
    // a voice of the song that does not exist is no voice the chip can play
    Song v = emptySong(Chip::MA5);
    v.channels[0].voice = VoiceRef::song(3);
    put(v, 0, 200, 100, 60);
    r = fitSong(v, targetOf(Chip::MA5));
    CHECK(findChange(r.changes, "fit.voices.song_voice") != nullptr);
    CHECK(r.song.channels[0].voice.source == VoiceRef::Source::Preset);

    VoiceMapReason why = VoiceMapReason::None;
    const TargetLimits ma7 = limitsOf(targetOf(Chip::MA7));
    CHECK(mapVoice(v, VoiceRef::preset(124, 1, 5), ChannelRole::Melody, 0, ma7, &why) == VoiceRef::preset(124, 1, 5));
    CHECK(why == VoiceMapReason::None);
}

TEST_CASE("fit: voice changes the chip refuses") {
    Song s = emptySong(Chip::MA3);
    put(s, 0, 0, 1000, 60);
    voiceChange(s, 0, 500, VoiceRef::preset(0, 0, 10));  // while the note sounds
    s.channels[9].role = ChannelRole::Drums;
    put(s, 9, 0, 100, 36);
    voiceChange(s, 9, 600, VoiceRef::preset(125, 0, 1));
    FitResult r = fitSong(s, targetOf(Chip::MA3));
    CHECK(r.song.patterns[0]->part(0)->notes.front().end() == 500);
    CHECK(findChange(r.changes, "fit.voices.notes_end_at_change") != nullptr);
    r = fitSong(s, targetOf(Chip::MA2));
    CHECK(findChange(r.changes, "fit.voices.drum_changes_dropped") != nullptr);
    CHECK(r.song.patterns[0]->part(9)->voiceChanges.empty());
    r = fitSong(s, targetOf(Chip::MA1));
    CHECK(findChange(r.changes, "fit.voices.changes_dropped") != nullptr);
    // MA-7 does not say: left as it is
    r = fitSong(s, targetOf(Chip::MA7));
    CHECK(findChange(r.changes, "fit.voices.notes_end_at_change") == nullptr);
}

TEST_CASE("fit: controllers, bend range and tempo") {
    Song s = emptySong(Chip::MA5);
    put(s, 0, 500, 500, 60);
    control(s, 0, kControlExpression, 100, 90);
    control(s, 0, kControlVolume, 0, 70);
    control(s, 0, kControlPitchBend, 100, 9999);  // beyond 8191
    s.channels[0].bendRange = 40;
    control(s, 0, kControlChannelPressure, 100, 90);
    FitResult r = fitSong(s, targetOf(Chip::MA2));
    CHECK(findChange(r.changes, "fit.controls.unsupported") != nullptr);  // MA-2 keeps no pressure
    CHECK(r.song.patterns[0]->part(0)->lane(kControlChannelPressure) == nullptr);
    CHECK(r.song.patterns[0]->part(0)->lane(kControlExpression) != nullptr);
    CHECK(r.song.patterns[0]->part(0)->lane(kControlPitchBend)->points.front().value == 8191);
    CHECK(r.song.channels[0].bendRange == 24);
    CHECK(responsibleErrors(r.song).empty());
    // MA-1 keeps one volume per channel: the one at the first note
    r = fitSong(s, targetOf(Chip::MA1));
    CHECK(r.song.channels[0].volume == 70);
    CHECK(r.song.patterns[0]->part(0)->lane(kControlVolume) == nullptr);
    // tempo
    r = fitSong(wildTempo(), targetOf(Chip::MA5));
    const Change* t = findChange(r.changes, "fit.controls.tempo");
    REQUIRE(t != nullptr);
    CHECK(t->count == 2);
    CHECK(r.song.time.bpmAt(0) == doctest::Approx(10.0));
    CHECK(r.song.time.bpmAt(1920) == doctest::Approx(1000.0));
}

TEST_CASE("fit: controller changes move 22 ms ahead of their notes") {
    Song s = emptySong(Chip::MA3);
    put(s, 0, 1000, 200, 60);
    control(s, 0, kControlVolume, 990, 80);  // 10 ms before the note
    control(s, 0, kControlPan, 500, 30);     // well before: left alone
    const FitResult r = fitSong(s, targetOf(Chip::MA3));
    const Change* c = findChange(r.changes, "fit.gaps.moved");
    REQUIRE(c != nullptr);
    CHECK(c->count == 1);
    CHECK(r.song.patterns[0]->part(0)->lane(kControlVolume)->points.front().tick == 978);
    CHECK(r.song.patterns[0]->part(0)->lane(kControlPan)->points.front().tick == 500);
}

TEST_CASE("fit: velocities") {
    Song s = emptySong(Chip::MA3);
    put(s, 0, 200, 100, 60, 2);
    put(s, 0, 400, 100, 62, 100);
    put(s, 0, 600, 100, 64, 1);
    FitResult r = fitSong(s, targetOf(Chip::MA2));
    const Change* c = findChange(r.changes, "fit.velocity.silent");
    REQUIRE(c != nullptr);
    CHECK(c->count == 2);
    CHECK(r.song.patterns[0]->part(0)->notes[0].velocity == 4);
    CHECK(r.song.patterns[0]->part(0)->notes[1].velocity == 100);
    r = fitSong(s, targetOf(Chip::MA7));
    CHECK(r.song.patterns[0]->part(0)->notes[0].velocity == 2);
    CHECK(r.song.patterns[0]->part(0)->notes[2].velocity == 2);

    // rescaling between the curves, only when asked
    Song v = emptySong(Chip::MA3);
    put(v, 0, 200, 100, 60, 64);
    r = fitSong(v, targetOf(Chip::MA5));
    CHECK(r.song.patterns[0]->part(0)->notes[0].velocity == 64);
    FitOptions o;
    o.rescaleVelocity = true;
    r = fitSong(v, targetOf(Chip::MA5), o);
    CHECK(r.song.patterns[0]->part(0)->notes[0].velocity == 90);  // 127 x sqrt(64 / 127) = 90.2
    REQUIRE(findChange(r.changes, "fit.velocity.rescaled") != nullptr);
    r = fitSong(r.song, targetOf(Chip::MA3), o);
    CHECK(r.song.patterns[0]->part(0)->notes[0].velocity == 64);  // 127 x (90 / 127)^2 = 63.8
}

TEST_CASE("fit: the MA-2 recorded sound channel keeps its spacing") {
    Song s = emptySong(Chip::MA2);
    s.channels[5].role = ChannelRole::Audio;
    put(s, 5, 0, 100, 1);    // at the very start
    put(s, 5, 103, 100, 2);  // 3 ms after the end of the one before
    put(s, 5, 400, 100, 3);  // fine
    const FitResult r = fitSong(s, targetOf(Chip::MA2));
    CHECK(responsibleErrors(r.song).empty());
    const Change* c = findChange(r.changes, "fit.stream.spacing");
    REQUIRE(c != nullptr);
    const std::vector<Note>& n = r.song.patterns[0]->part(5)->notes;
    REQUIRE(n.size() == 3);
    CHECK(n[0].start == 4);    // one timebase of 4 ms after the start
    CHECK(n[0].end() == 95);   // two timebases before the next
    CHECK(n[1].start == 103);
}

TEST_CASE("fit: a timebase or a mode the chip lacks") {
    Target t = targetOf(Chip::MA7);
    t.timebaseMs = 20;
    Song s = emptySong(Chip::MA3);
    put(s, 0, 200, 100, 60);
    FitResult r = fitSong(s, t);
    CHECK(r.song.target.timebaseMs == 4);
    CHECK(findChange(r.changes, "fit.target.timebase") != nullptr);
    Target m = targetOf(Chip::MA2, 2);
    r = fitSong(s, m);
    CHECK(r.song.target.fmMode == 0);
    CHECK(findChange(r.changes, "fit.target.mode") != nullptr);
}

TEST_CASE("fit: a step that is switched off does nothing") {
    Song s = bigChord();
    FitOptions o;
    o.polyphony = false;
    const FitResult r = fitSong(s, targetOf(Chip::MA3), o);
    CHECK(findChange(r.changes, "fit.polyphony.over") == nullptr);
    CHECK(r.song.patterns[0]->part(0)->notes.size() == 64);
}
