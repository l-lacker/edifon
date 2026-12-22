// MIDI tunes (Target::midi): a MIDI file read and written again says the same, and the way to and from the chips.
#include "doctest.h"

#include <algorithm>
#include <map>
#include <tuple>

#include "core/check/check.h"
#include "core/convert/fit.h"
#include "core/convert/midi_file.h"
#include "core/convert/text.h"
#include "core/model/edit.h"
#include "core/presets.h"
#include "core/project/project.h"

using namespace edifon::core;

namespace {

smf::Event sx(std::uint64_t tick, std::vector<std::uint8_t> body) { return smf::sysEx(tick, 0xF0, body); }

smf::File fileOf(std::vector<smf::Event> events) {
    smf::File f;
    f.format = 0;
    f.division = smf::Division::perQuarter(480);
    std::stable_sort(events.begin(), events.end(), [](const smf::Event& a, const smf::Event& b) { return a.tick < b.tick; });
    events.push_back(smf::endOfTrack(events.back().tick));
    f.tracks.resize(1);
    f.tracks[0].events = events;
    return f;
}

Song tuneOf(const smf::File& f, Findings* findings = nullptr) {
    SmfImportOptions o;
    o.target = Target::midi();
    return importSmf(f, o, findings);
}

// every channel message, system message and text of a file with its time, in the order of time
std::vector<std::tuple<std::uint64_t, int, int, int>> channelMessages(const smf::File& f, int type, int number = -1) {
    std::vector<std::tuple<std::uint64_t, int, int, int>> out;
    for (const smf::Track& t : f.tracks)
        for (const smf::Event& e : t.events)
            if (e.isChannel() && (e.status & 0xF0) == type && (number < 0 || e.data1 == number)) out.push_back(std::make_tuple(e.tick, (int)e.channel(), (int)e.data1, (int)e.data2));
    std::stable_sort(out.begin(), out.end());
    return out;
}

int countSysex(const smf::File& f, const std::vector<std::uint8_t>& body) {
    int n = 0;
    for (const smf::Track& t : f.tracks)
        for (const smf::Event& e : t.events) n += e.isSysEx() && e.bytes == body;
    return n;
}

}  // namespace

TEST_CASE("midi tune: a new one has General MIDI's levels and drums on channel 10") {
    const Song s = makeEmptySong(Target::midi());
    CHECK(s.channels.size() == 16);
    CHECK(s.masterVolume == 127);
    CHECK(s.channels[9].role == ChannelRole::Drums);
    CHECK(s.channels[8].role == ChannelRole::Melody);
    const smf::File f = exportSmf(s);
    for (const smf::Track& t : f.tracks)
        for (const smf::Event& e : t.events) CHECK_FALSE(e.isSysEx());  // nothing a plain player would trip over
    CHECK(std::string(chipName(s.target.chip)) == "MIDI");
    CHECK(limitsOf(s.target).totalVoices == kUnknown);
    CHECK(checkSong(s, CheckOptions()).size() <= 1);  // that it has no notes
}

TEST_CASE("midi tune: controllers, NRPNs, key pressure and wide bends survive a round trip in their order") {
    std::vector<smf::Event> ev = {
        smf::programChange(0, 0, 30), smf::controller(0, 0, 91, 70), smf::controller(0, 0, 93, 20), smf::controller(0, 0, 7, 90),
        smf::controller(10, 0, 101, 0), smf::controller(10, 0, 100, 0), smf::controller(10, 0, 6, 48),
        smf::noteOn(480, 0, 60, 100), smf::noteOff(960, 0, 60),
        smf::controller(600, 0, 99, 1), smf::controller(600, 0, 98, 8), smf::controller(600, 0, 6, 80),
        smf::keyPressure(700, 0, 60, 55), smf::controller(720, 0, 74, 10), smf::controller(730, 0, 5, 33),
        smf::controller(740, 0, 101, 0), smf::controller(740, 0, 100, 5), smf::controller(740, 0, 6, 2),
        smf::controller(800, 0, 121, 0),
    };
    Findings findings;
    const Song song = tuneOf(fileOf(ev), &findings);
    CHECK_FALSE(findings.has("convert.smf.controllers_dropped"));
    CHECK(song.channels[0].bendRange == 48);
    CHECK(song.channels[0].volume == 90);
    const smf::File out = exportSmf(song);
    CHECK(channelMessages(out, 0xB0, 91) == channelMessages(fileOf(ev), 0xB0, 91));
    CHECK(channelMessages(out, 0xB0, 74) == channelMessages(fileOf(ev), 0xB0, 74));
    CHECK(channelMessages(out, 0xB0, 5) == channelMessages(fileOf(ev), 0xB0, 5));
    CHECK(channelMessages(out, 0xB0, 121).size() == 1);
    CHECK(channelMessages(out, 0xA0) == channelMessages(fileOf(ev), 0xA0));
    // the NRPN's three messages stand together and in order
    std::vector<int> at600;
    for (const smf::Track& t : out.tracks)
        for (const smf::Event& e : t.events)
            if (e.isController() && e.tick == 600) at600.push_back(e.data1);
    CHECK(at600 == std::vector<int>{99, 98, 6});
    // and once more: nothing moves any further
    const smf::File again = exportSmf(tuneOf(out));
    CHECK(smf::write(again) == smf::write(out));
}

TEST_CASE("midi tune: a fade made of master volume messages stays one, and does not silence the tune") {
    std::vector<smf::Event> ev = {smf::noteOn(0, 0, 60, 100), smf::noteOff(1920, 0, 60)};
    for (int i = 0; i <= 4; i++) ev.push_back(sx(960 + (std::uint64_t)i * 100, {0x7F, 0x7F, 0x04, 0x01, 0x00, (std::uint8_t)(120 - 30 * i), 0xF7}));
    const Song song = tuneOf(fileOf(ev));
    CHECK(song.masterVolume == 127);
    const smf::File out = exportSmf(song);
    for (int i = 0; i <= 4; i++) CHECK(countSysex(out, {0x7F, 0x7F, 0x04, 0x01, 0x00, (std::uint8_t)(120 - 30 * i), 0xF7}) == 1);
    // one before the first note is the tune's
    ev.push_back(sx(0, {0x7F, 0x7F, 0x04, 0x01, 0x00, 80, 0xF7}));
    std::rotate(ev.begin(), ev.end() - 1, ev.end());
    CHECK(tuneOf(fileOf(ev)).masterVolume == 80);
}

TEST_CASE("midi tune: resets, drum parts and setup messages come before the channels they change") {
    const std::vector<std::uint8_t> gs = {0x41, 0x10, 0x42, 0x12, 0x40, 0x00, 0x7F, 0x00, 0x41, 0xF7};
    const std::vector<std::uint8_t> drums11 = {0x41, 0x10, 0x42, 0x12, 0x40, 0x1A, 0x15, 0x01, 0x10, 0xF7};
    const std::vector<std::uint8_t> other = {0x41, 0x10, 0x42, 0x12, 0x40, 0x01, 0x30, 0x04, 0x0B, 0xF7};
    std::vector<smf::Event> ev = {sx(0, gs), sx(20, drums11), sx(40, other), smf::programChange(60, 10, 8), smf::controller(60, 10, 7, 80),
                                  smf::noteOn(480, 10, 38, 100), smf::noteOff(500, 10, 38), smf::noteOn(480, 0, 60, 90), smf::noteOff(500, 0, 60)};
    const Song song = tuneOf(fileOf(ev));
    CHECK(song.midiSystem == MidiSystem::Gs);
    CHECK(song.channels[10].role == ChannelRole::Drums);
    CHECK_FALSE(song.channels[10].followsKey);
    CHECK(channelVoiceLabel(song, 10, song.channels[10].voice) == "Room kit");
    CHECK(voiceLabel(song, song.channels[0].voice) == "Acoustic Grand Piano");
    const smf::File out = exportSmf(song);
    CHECK(countSysex(out, gs) == 1);
    CHECK(countSysex(out, drums11) == 1);
    CHECK(countSysex(out, other) == 1);
    std::uint64_t resetAt = 99, partAt = 99, otherAt = 0, programAt = 0;
    for (const smf::Track& t : out.tracks)
        for (const smf::Event& e : t.events) {
            if (e.isSysEx() && e.bytes == gs) resetAt = e.tick;
            if (e.isSysEx() && e.bytes == drums11) partAt = e.tick;
            if (e.isSysEx() && e.bytes == other) otherAt = e.tick;
            if (e.isProgramChange() && e.channel() == 10) programAt = e.tick;
        }
    CHECK(resetAt == 0);
    CHECK(partAt == 0);
    CHECK(otherAt == 40);
    CHECK(programAt >= otherAt);  // a message that sets a part up may reset its program
    const Song back = tuneOf(out);
    CHECK(back.channels[10].role == ChannelRole::Drums);
    CHECK(back.channels[10].voice == song.channels[10].voice);
    CHECK(back.midiSystem == MidiSystem::Gs);
}

TEST_CASE("midi tune: the drum banks of XG and GM2 make drum channels, and only in their systems") {
    auto roleOf = [](std::vector<std::uint8_t> reset, int msb) {
        std::vector<smf::Event> ev;
        if (!reset.empty()) ev.push_back(sx(0, reset));
        ev.push_back(smf::controller(10, 3, 0, msb));
        ev.push_back(smf::programChange(10, 3, 0));
        ev.push_back(smf::noteOn(480, 3, 38, 100));
        ev.push_back(smf::noteOff(500, 3, 38));
        return tuneOf(fileOf(ev)).channels[3].role;
    };
    const std::vector<std::uint8_t> xg = {0x43, 0x10, 0x4C, 0x00, 0x00, 0x7E, 0x00, 0xF7}, gm2 = {0x7E, 0x7F, 0x09, 0x03, 0xF7};
    CHECK(roleOf(xg, 127) == ChannelRole::Drums);
    CHECK(roleOf(gm2, 120) == ChannelRole::Drums);
    CHECK(roleOf({}, 127) == ChannelRole::Melody);
}

TEST_CASE("midi tune: lyrics, markers and names stay, in the letters they were typed in") {
    std::vector<smf::Event> ev = {smf::textEvent(0, smf::meta::kTrackName, "\xCF\xE5\xF1\xED\xFF"),  // "Песня" in Windows-1251
                                  smf::textEvent(480, smf::meta::kLyric, "la"), smf::textEvent(960, smf::meta::kMarker, "Chorus"),
                                  smf::keySignature(0, -3, true), smf::noteOn(0, 0, 60, 100), smf::noteOff(1920, 0, 60)};
    Song song = tuneOf(fileOf(ev));
    CHECK(song.info.title == "Песня");
    CHECK((song.graphics == nullptr));  // no phone screen in a MIDI tune
    const smf::File out = exportSmf(song);
    int lyric = 0, marker = 0, key = 0, start = 0;
    for (const smf::Track& t : out.tracks)
        for (const smf::Event& e : t.events) {
            lyric += e.isMeta(smf::meta::kLyric) && e.text() == "la" && e.tick == 480;
            marker += e.isMarker() && e.text() == "Chorus" && e.tick == 960;
            key += e.isMeta(smf::meta::kKeySignature);
            start += e.isCuePoint();
        }
    CHECK(lyric == 1);
    CHECK(marker == 1);
    CHECK(key == 1);
    CHECK(start == 0);
    CHECK(tuneOf(out).info.title == "Песня");
    CHECK(midiTextToUtf8({'C', 'a', 'f', 0xE9}) == "Café");
    CHECK(utf8ToMidiText("Café") == std::vector<std::uint8_t>{'C', 'a', 'f', 0xE9});
    // what is silenced for listening keeps its system messages
    song.channels[0].muted = true;
    SmfExportOptions quiet;
    quiet.skipMuted = true;
    int markers = 0;
    for (const smf::Track& t : exportSmf(song, quiet).tracks)
        for (const smf::Event& e : t.events) markers += e.isMarker();
    CHECK(markers == 1);
}

TEST_CASE("midi tune: ports give more than sixteen channels") {
    smf::File f;
    f.format = 1;
    f.division = smf::Division::perQuarter(480);
    f.tracks.resize(2);
    f.tracks[0].events = {smf::noteOn(0, 0, 60, 100), smf::noteOff(480, 0, 60), smf::endOfTrack(480)};
    f.tracks[1].events = {smf::metaEvent(0, smf::meta::kPort, {1}), smf::noteOn(0, 9, 38, 100), smf::noteOff(480, 9, 38), smf::endOfTrack(480)};
    const Song song = tuneOf(f);
    REQUIRE(song.channels.size() == 32);
    CHECK(song.channels[25].role == ChannelRole::Drums);
    CHECK(flatten(song)[25].notes.size() == 1);
    CHECK(flatten(tuneOf(exportSmf(song)))[25].notes.size() == 1);
}

TEST_CASE("midi tune: a project keeps it whole") {
    Song song = tuneOf(fileOf({sx(0, {0x43, 0x10, 0x4C, 0x00, 0x00, 0x7E, 0x00, 0xF7}), smf::noteOn(0, 0, 60, 100), smf::noteOff(480, 0, 60)}));
    song.soundBank = std::make_shared<const std::vector<std::uint8_t>>(std::vector<std::uint8_t>{'R', 'I', 'F', 'F', 1, 2, 3});
    Findings f;
    const Song back = loadProject(ByteSpan(saveProject(song, nullptr, &f)), &f);
    CHECK(f.empty());
    CHECK(back.target == song.target);
    CHECK(back.masterVolume == 127);
    CHECK(back.midiSystem == MidiSystem::Xg);
    REQUIRE((back.soundBank != nullptr));
    CHECK(*back.soundBank == *song.soundBank);
}

TEST_CASE("midi tune: a RIFF MIDI file holds the tune's own bank") {
    Song song = tuneOf(fileOf({smf::noteOn(0, 0, 60, 100), smf::noteOff(480, 0, 60)}));
    std::vector<std::uint8_t> bank = {'R', 'I', 'F', 'F', 5, 0, 0, 0, 'D', 'L', 'S', ' ', 9};
    song.soundBank = std::make_shared<const std::vector<std::uint8_t>>(bank);
    MidiFileOptions o;
    o.bank = true;
    const std::vector<std::uint8_t> file = writeMidiFile(song, o);
    CHECK(std::string(file.begin(), file.begin() + 4) == "RIFF");
    const Song back = readMidiTune(ByteSpan(file));
    REQUIRE((back.soundBank != nullptr));
    CHECK(*back.soundBank == bank);
    CHECK(flatten(back)[0].notes.size() == 1);
    const std::vector<std::uint8_t> plain = writeMidiFile(song);
    CHECK(std::string(plain.begin(), plain.begin() + 4) == "MThd");
}

TEST_CASE("midi tune: from a chip and to a chip") {
    Target ma3;
    Song ringtone = makeEmptySong(ma3);
    ringtone.channels[0].voice = VoiceRef::preset(124, 0, 40);
    ringtone.channels[9].role = ChannelRole::Drums;
    ringtone.channels[9].voice = VoiceRef::preset(125, 0, 0);
    ringtone.channels[0].lamp = true;
    Note n;
    n.length = 480;
    n.velocity = 32;
    editPart(ringtone, 0, 0).notes.push_back(n);
    const FitResult midi = fitSong(ringtone, Target::midi());
    CHECK(midi.song.target.isMidi());
    CHECK(midi.song.masterVolume == 127);
    CHECK(midi.song.channels[0].voice == VoiceRef::preset(0, 0, 40));
    CHECK(midi.song.channels[9].role == ChannelRole::Drums);
    CHECK(midi.song.channels[9].voice == VoiceRef());
    CHECK_FALSE(midi.song.channels[0].lamp);
    // MA-3 plays a velocity by 20 log, General MIDI by 40 log: the same loudness is a higher velocity
    CHECK((int)flatten(midi.song)[0].notes[0].velocity == 64);
    CHECK(fitSong(midi.song, Target::midi()).changes.empty());

    Song tune = tuneOf(fileOf({smf::controller(0, 0, 91, 40), smf::keyPressure(10, 0, 60, 4), smf::textEvent(5, smf::meta::kLyric, "la"), smf::noteOn(0, 0, 60, 100), smf::noteOff(480, 0, 60)}));
    const FitResult back = fitSong(tune, ma3);
    CHECK(back.song.target.chip == Chip::MA3);
    const std::vector<FlatChannel> flat = flatten(back.song);
    CHECK(flat[0].raw.empty());
    CHECK(flat[0].lanes.empty());
    CHECK(flat[0].notes.size() == 1);
    CHECK(std::any_of(back.changes.begin(), back.changes.end(), [](const Change& c) { return c.code == "fit.controls.midi"; }));
}
