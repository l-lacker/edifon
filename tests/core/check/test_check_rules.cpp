#include "doctest.h"

#include "core/model/sample.h"

#include "check_test_util.h"

using namespace checktest;

TEST_CASE("a song that breaks no rule has no issues, on every target") {
    const struct { Chip chip; int mode; } targets[] = {{Chip::MA1, 0}, {Chip::MA2, 0}, {Chip::MA3, 0}, {Chip::MA3, 1}, {Chip::MA5, 0}, {Chip::MA5, 1}, {Chip::MA5, 2}, {Chip::MA7, 0}};
    for (const auto& t : targets) {
        const Song s = cleanSong(t.chip, t.mode);
        const std::vector<Issue> issues = checkSong(s);
        INFO(chipName(t.chip) << " mode " << t.mode << ": " << listCodes(issues));
        CHECK(issues.empty());
    }
}

TEST_CASE("an empty song gets one piece of advice") {
    const std::vector<Issue> issues = checkSong(emptySong(Chip::MA3));
    REQUIRE(issues.size() == 1);
    CHECK(issues[0].code == "check.song.no_notes");
    CHECK(issues[0].severity == CheckSeverity::Advice);
}

TEST_CASE("rules are switched off by code prefix") {
    Song s = cleanSong(Chip::MA3);
    put(s, 0, 2000, 400, 120);  // outside the keys
    CHECK(has(checkSong(s), "check.key.range"));
    CheckOptions o;
    o.disabled.push_back("check.key");
    CHECK_FALSE(has(checkSong(s, o), "check.key.range"));
}

TEST_CASE("messages have their arguments in and none left over") {
    Song s = cleanSong(Chip::MA3);
    put(s, 0, 2000, 400, 120);
    const std::vector<Issue> issues = checkSong(s);
    const Issue* i = find(issues, "check.key.range");
    REQUIRE(i != nullptr);
    const std::string text = issueText(*i);
    CHECK(text.find('{') == std::string::npos);
    CHECK(text.find("Channel 1 has notes outside the keys MA-3 can play on a melody channel (0 to 114): 1 in all, the first at bar 2, beat 1.") == 0);
    CHECK(i->message.find("{0}") != std::string::npos);  // the template stays for translation
    CHECK(i->place.channel == 0);
    CHECK(i->place.tick == 2000);
    CHECK(i->place.key == 120);
    CHECK(i->place.pattern == 0);
    CHECK(i->found == 1);
}

TEST_CASE("every issue of a messy song is a finished sentence") {
    Song s = emptySong(Chip::MA2, 0, 5);
    s.channels.resize(20);
    put(s, 0, 1, 2, 3);
    put(s, 17, 0, 100, 60);
    s.channels[1].role = ChannelRole::Audio;
    put(s, 1, 0, 100, 5);
    put(s, 1, 50, 100, 6);
    s.channels[4].lamp = true;
    control(s, 0, kControlExpression, 0, 5);
    s.markers.start = 500;
    s.markers.stop = 100;
    for (const Issue& i : checkSong(s)) {
        INFO(i.code << ": " << i.message);
        const std::string text = issueText(i);
        CHECK(text.find('{') == std::string::npos);
        CHECK(text.find('}') == std::string::npos);
        CHECK(text.back() == '.');
        CHECK(text.find("\xE2\x80\x94") == std::string::npos);
        for (size_t k = 0; k < 8; k++) {
            const std::string mark = "{" + std::to_string(k) + "}";
            if (i.message.find(mark) != std::string::npos) CHECK(k < i.args.size());
        }
    }
}

// --- file level ------------------------------------------------------------------------------------------------

TEST_CASE("timebase: MA-7 takes 4 ms only") {
    Song s = emptySong(Chip::MA7, 0, 5);
    put(s, 0, 400, 400, 60);
    const std::vector<Issue> issues = checkSong(s);
    const Issue* i = find(issues, "check.timebase.not_allowed");
    REQUIRE(i != nullptr);
    CHECK(i->severity == CheckSeverity::Error);
    CHECK_FALSE(has(checkSong(i->fix.apply(s)), "check.timebase.not_allowed"));
    CHECK(i->fix.apply(s).target.timebaseMs == 4);
}

TEST_CASE("channels the target does not have, and kinds of channel it cannot play") {
    Song s = emptySong(Chip::MA3);
    s.channels.resize(20);
    put(s, 17, 400, 400, 60);
    const std::vector<Issue> iIssues = checkSong(s);
    const Issue* i = find(iIssues, "check.channel.missing");
    REQUIRE(i != nullptr);
    CHECK(i->severity == CheckSeverity::Error);
    CHECK(i->found == 18);
    CHECK(i->allowed == 16);

    Song speech = emptySong(Chip::MA3);
    speech.channels[2].role = ChannelRole::Speech;
    put(speech, 2, 400, 400, 5);
    CHECK(has(checkSong(speech), "check.channel.role"));
    Song ma5 = emptySong(Chip::MA5, 2);  // 64 voice mode has no streams and no speech
    ma5.channels[2].role = ChannelRole::Audio;
    put(ma5, 2, 400, 400, 5);
    CHECK(has(checkSong(ma5), "check.channel.role"));
    ma5 = emptySong(Chip::MA5, 0);
    ma5.channels[2].role = ChannelRole::Speech;
    put(ma5, 2, 400, 400, 5);
    CHECK_FALSE(has(checkSong(ma5), "check.channel.role"));
}

TEST_CASE("a drum kit on a melody channel, and the reverse") {
    Song s = cleanSong(Chip::MA5);
    s.channels[0].voice = VoiceRef::preset(125, 0, 2);
    CHECK(has(checkSong(s), "check.voice.drums_on_melody"));
    CHECK(checkSong(fixed(s, "check.voice.drums_on_melody")).empty());
    Song d = cleanSong(Chip::MA5);
    d.channels[0].role = ChannelRole::Drums;
    d.channels[0].voice = VoiceRef::preset(124, 0, 0);
    d.channels[0].role = ChannelRole::Drums;
    // keys 60 and 64 are inside the drum range 13..91
    CHECK(has(checkSong(d), "check.voice.melody_on_drums"));
    CHECK_FALSE(has(checkSong(fixed(d, "check.voice.melody_on_drums")), "check.voice.melody_on_drums"));
}

// --- notes -----------------------------------------------------------------------------------------------------

TEST_CASE("keys out of range, per chip and channel kind") {
    Song s = cleanSong(Chip::MA3);
    put(s, 0, 2000, 400, 120);
    put(s, 0, 2400, 400, 118);
    const std::vector<Issue> issues = checkSong(s);
    const Issue* i = find(issues, "check.key.range");
    REQUIRE(i != nullptr);
    CHECK(i->severity == CheckSeverity::Warning);
    CHECK(i->found == 2);
    const Song f = i->fix.apply(s);
    CHECK(f.channels.size() == s.channels.size());
    CHECK(checkSong(f).empty());
    const std::vector<FlatChannel> flat = flatten(f);
    CHECK(flat[0].notes.back().key == 106);  // 118 down an octave

    Song ma2 = cleanSong(Chip::MA2);
    put(ma2, 0, 2000, 400, 5);  // the MA-2 plays melody from key 13
    CHECK(find(checkSong(ma2), "check.key.range")->severity == CheckSeverity::Error);

    Song drums = cleanSong(Chip::MA3);
    drums.channels[0].role = ChannelRole::Drums;
    put(drums, 0, 2000, 400, 5);
    const std::vector<Issue> dIssues = checkSong(drums);
    const Issue* d = find(dIssues, "check.key.range");
    REQUIRE(d != nullptr);
    CHECK_FALSE(d->fix.valid());  // moving a drum by an octave plays another drum

    Song audio = emptySong(Chip::MA3);
    audio.channels[3].role = ChannelRole::Audio;
    put(audio, 3, 400, 400, 5);
    put(audio, 3, 1200, 400, 50);  // between the two ranges of stream keys
    CHECK(find(checkSong(audio), "check.key.range")->found == 1);
}

TEST_CASE("the same key sounding twice in one channel") {
    Song s = emptySong(Chip::MA5);
    put(s, 0, 400, 400, 60);
    put(s, 0, 600, 400, 60);
    const std::vector<Issue> iIssues = checkSong(s);
    const Issue* i = find(iIssues, "check.overlap.same_key");
    REQUIRE(i != nullptr);
    CHECK(i->place.tick == 600);
    CHECK(checkSong(i->fix.apply(s)).empty());
    CHECK(flatten(i->fix.apply(s))[0].notes[0].length == 200);
}

TEST_CASE("notes shorter than the timebase, longer than the MA-2 gate, and off the grid") {
    Song s = emptySong(Chip::MA3);
    put(s, 0, 400, 2, 60);
    const std::vector<Issue> iIssues = checkSong(s);
    const Issue* i = find(iIssues, "check.timing.short_note");
    REQUIRE(i != nullptr);
    CHECK(checkSong(i->fix.apply(s)).empty());

    Song g = emptySong(Chip::MA2);
    put(g, 0, 400, 66044 + 4, 60);
    CHECK(has(checkSong(g), "check.timing.long_note"));
    Song g2 = emptySong(Chip::MA2);
    put(g2, 0, 400, 66044, 60);
    CHECK_FALSE(has(checkSong(g2), "check.timing.long_note"));

    Song off = emptySong(Chip::MA5, 0, 20);
    put(off, 0, 410, 400, 60);  // 410 is 10 ms from the 20 ms grid
    const std::vector<Issue> aIssues = checkSong(off);
    const Issue* a = find(aIssues, "check.timing.off_grid");
    REQUIRE(a != nullptr);
    CHECK(a->severity == CheckSeverity::Advice);
    CHECK(a->found == 10);
}

// --- voices ----------------------------------------------------------------------------------------------------

TEST_CASE("polyphony: FM notes at once") {
    Song s = emptySong(Chip::MA3, 0);
    for (int k = 0; k < 17; k++) put(s, 0, 400 + k * 4, 2000, 40 + k);
    const std::vector<Issue> issues = checkSong(s);
    const Issue* i = find(issues, "check.polyphony.fm");
    REQUIRE(i != nullptr);
    CHECK(i->severity == CheckSeverity::Warning);
    CHECK(i->found == 17);
    CHECK(i->allowed == 16);
    CHECK(i->place.tick == 464);
    CHECK_FALSE(has(checkSong(i->fix.apply(s)), "check.polyphony.fm"));

    Song ok = emptySong(Chip::MA3, 0);
    for (int k = 0; k < 16; k++) put(ok, 0, 400, 2000, 40 + k);
    CHECK_FALSE(has(checkSong(ok), "check.polyphony.fm"));

    Song fm32 = emptySong(Chip::MA3, 1);  // FM32 allows 32 FM notes
    for (int k = 0; k < 32; k++) put(fm32, k % 16, 400, 2000, 40 + k);
    CHECK_FALSE(has(checkSong(fm32), "check.polyphony.fm"));
    put(fm32, 5, 400, 2000, 100);
    CHECK(has(checkSong(fm32), "check.polyphony.fm"));
}

TEST_CASE("polyphony: the fix shortens as many notes as it takes") {
    Song s = emptySong(Chip::MA3, 0);
    for (int k = 0; k < 20; k++) put(s, 0, 400 + k, 2000, 40 + k);  // 20 notes that start one tick apart
    put(s, 1, 600, 2000, 80);
    const std::vector<Issue> issues = checkSong(s);
    const Issue* i = find(issues, "check.polyphony.fm");
    REQUIRE(i != nullptr);
    CHECK(i->found == 17);  // the first moment over the limit: the 17th note starts
    const Song f = i->fix.apply(s);
    CHECK_FALSE(has(checkSong(f), "check.polyphony.fm"));
}

TEST_CASE("polyphony: notes that all start together cannot be shortened away, so there is no fix") {
    Song s = emptySong(Chip::MA3, 0);
    for (int k = 0; k < 17; k++) put(s, 0, 400, 2000, 40 + k);
    const std::vector<Issue> issues = checkSong(s);
    const Issue* i = find(issues, "check.polyphony.fm");
    REQUIRE(i != nullptr);
    CHECK_FALSE(i->fix.valid());
    // an earlier note that can give way makes the same overflow fixable
    Song t = emptySong(Chip::MA3, 0);
    for (int k = 0; k < 16; k++) put(t, 0, 400, 2000, 40 + k);
    put(t, 1, 100, 1000, 90);
    const std::vector<Issue> ti = checkSong(t);
    const Issue* j = find(ti, "check.polyphony.fm");
    REQUIRE(j != nullptr);
    REQUIRE(j->fix.valid());
    CHECK_FALSE(has(checkSong(j->fix.apply(t)), "check.polyphony.fm"));
}

TEST_CASE("polyphony: a note that ends where another starts does not sound with it") {
    Song s = emptySong(Chip::MA3, 0);
    for (int k = 0; k < 16; k++) put(s, 0, 400, 400, 40 + k);
    for (int k = 0; k < 16; k++) put(s, 0, 800, 400, 40 + k);
    CHECK_FALSE(has(checkSong(s), "check.polyphony.fm"));
}

TEST_CASE("polyphony: MA-2 refuses, and counts operators") {
    Song s = emptySong(Chip::MA2);
    for (int k = 0; k < 17; k++) put(s, 0, 400, 2000, 40 + k);
    CHECK(find(checkSong(s), "check.polyphony.fm")->severity == CheckSeverity::Error);

    Song four = emptySong(Chip::MA2);
    four.channels[0].voice = VoiceRef::preset(122, 1, 0);  // 4 operator voice
    for (int k = 0; k < 9; k++) put(four, 0, 400, 2000, 40 + k);
    const std::vector<Issue> issues = checkSong(four);
    CHECK(has(issues, "check.polyphony.four_op"));
    CHECK(has(issues, "check.polyphony.operators"));
    CHECK(find(issues, "check.polyphony.operators")->found == 36);
    Song eight = emptySong(Chip::MA2);
    eight.channels[0].voice = VoiceRef::preset(122, 1, 0);
    for (int k = 0; k < 8; k++) put(eight, 0, 400, 2000, 40 + k);
    CHECK(checkSong(eight).empty());
}

TEST_CASE("polyphony: sampled, stream and speech notes, and the total") {
    Song d = emptySong(Chip::MA5, 2);
    d.channels[9].role = ChannelRole::Drums;
    for (int k = 0; k < 33; k++) put(d, 9, 400, 2000, 20 + k);
    CHECK(has(checkSong(d), "check.polyphony.pcm"));
    Song d2 = emptySong(Chip::MA5, 2);
    d2.channels[9].role = ChannelRole::Drums;
    for (int k = 0; k < 32; k++) put(d2, 9, 400, 2000, 20 + k);
    CHECK_FALSE(has(checkSong(d2), "check.polyphony.pcm"));

    Song st = emptySong(Chip::MA3);
    st.channels[3].role = ChannelRole::Audio;
    for (int k = 0; k < 3; k++) put(st, 3, 400, 2000, k);
    CHECK(has(checkSong(st), "check.polyphony.stream"));

    Song hv = emptySong(Chip::MA5);
    hv.channels[3].role = ChannelRole::Speech;
    put(hv, 3, 400, 2000, 1);
    put(hv, 3, 600, 2000, 2);
    const std::vector<Issue> issues = checkSong(hv);
    CHECK(has(issues, "check.polyphony.hv"));

    Song total = emptySong(Chip::MA1);  // four notes at once, the MA-1's total
    for (int k = 0; k < 5; k++) put(total, k % 4, 400, 2000, 40 + k);
    CHECK(has(checkSong(total), "check.polyphony.total"));
}

TEST_CASE("voices of one song") {
    Song s = emptySong(Chip::MA3);
    put(s, 0, 0, 100, 60);
    for (int i = 0; i < 129; i++) {
        VoiceChange v;
        v.tick = 400 + i * 4;
        v.voice = VoiceRef::preset(124, i / 128, i % 128);
        editPart(s, 0, 0).voiceChanges.push_back(v);
    }
    const std::vector<Issue> iIssues = checkSong(s);
    const Issue* i = find(iIssues, "check.voices.count");
    REQUIRE(i != nullptr);
    CHECK(i->severity == CheckSeverity::Error);
    CHECK(i->found == 130);  // the first voice and 129 changes
    CHECK(i->allowed == 128);
}

TEST_CASE("a voice change while a note sounds") {
    Song s = emptySong(Chip::MA3);
    put(s, 0, 400, 1000, 60);
    VoiceChange v;
    v.tick = 800;
    v.voice = VoiceRef::preset(124, 1, 5);
    editPart(s, 0, 0).voiceChanges.push_back(v);
    const std::vector<Issue> iIssues = checkSong(s);
    const Issue* i = find(iIssues, "check.voices.change_while_sounding");
    REQUIRE(i != nullptr);
    CHECK(i->severity == CheckSeverity::Error);
    CHECK(i->place.tick == 800);
    Song after = emptySong(Chip::MA3);
    put(after, 0, 400, 300, 60);
    editPart(after, 0, 0).voiceChanges.push_back(v);
    CHECK_FALSE(has(checkSong(after), "check.voices.change_while_sounding"));

    Song ma7 = emptySong(Chip::MA7);
    put(ma7, 0, 400, 1000, 60);
    editPart(ma7, 0, 0).voiceChanges.push_back(v);
    CHECK(find(checkSong(ma7), "check.voices.change_while_sounding")->severity == CheckSeverity::Warning);

    Song ma1 = emptySong(Chip::MA1);
    put(ma1, 0, 400, 200, 60);
    editPart(ma1, 0, 0).voiceChanges.push_back(v);
    CHECK(has(checkSong(ma1), "check.voices.change_ignored"));

    Song ma2 = emptySong(Chip::MA2);
    ma2.channels[9].role = ChannelRole::Drums;
    put(ma2, 9, 400, 200, 40);
    editPart(ma2, 0, 9).voiceChanges.push_back(v);
    CHECK(has(checkSong(ma2), "check.voices.drum_change"));
}

// --- controllers -----------------------------------------------------------------------------------------------

TEST_CASE("controllers the chip does not keep, or the channel cannot use") {
    Song s = cleanSong(Chip::MA2);
    control(s, 0, kControlExpression, 100, 50);  // the writer joins it with the velocity
    CHECK(checkSong(s).empty());
    control(s, 0, kControlChannelPressure, 100, 50);
    const std::vector<Issue> iIssues = checkSong(s);
    const Issue* i = find(iIssues, "check.controls.unsupported");
    REQUIRE(i != nullptr);
    CHECK(i->severity == CheckSeverity::Error);
    CHECK(checkSong(i->fix.apply(s)).empty());

    Song m1 = cleanSong(Chip::MA1);
    control(m1, 0, kControlVolume, 100, 50);
    CHECK(find(checkSong(m1), "check.controls.unsupported")->severity == CheckSeverity::Warning);

    Song a = emptySong(Chip::MA3);
    a.channels[3].role = ChannelRole::Audio;
    put(a, 3, 400, 400, 5);
    control(a, 3, kControlVolume, 100, 50);
    const std::vector<Issue> rIssues = checkSong(a);
    const Issue* r = find(rIssues, "check.controls.invalid_on_role");
    REQUIRE(r != nullptr);
    CheckOptions noSounds;  // the sound channel here has no recorded sound to start (check.samples.missing)
    noSounds.disabled.push_back("check.samples");
    CHECK(checkSong(r->fix.apply(a), noSounds).empty());
}

TEST_CASE("pitch bend range beyond 24 semitones") {
    Song s = cleanSong(Chip::MA5);
    s.channels[0].bendRange = 30;
    const std::vector<Issue> iIssues = checkSong(s);
    const Issue* i = find(iIssues, "check.bend.range");
    REQUIRE(i != nullptr);
    CHECK(i->found == 30);
    CHECK(checkSong(i->fix.apply(s)).empty());
    Song l = cleanSong(Chip::MA7);
    control(l, 0, kControlBendRange, 100, 36);
    CHECK(has(checkSong(l), "check.bend.range"));
    CHECK(checkSong(fixed(l, "check.bend.range")).empty());
}

TEST_CASE("a volume change right before a note") {
    Song s = emptySong(Chip::MA3);
    put(s, 0, 400, 400, 60);
    control(s, 0, kControlVolume, 392, 80);  // 8 ms before the note: closer than 22
    const std::vector<Issue> iIssues = checkSong(s);
    const Issue* i = find(iIssues, "check.controls.too_close");
    REQUIRE(i != nullptr);
    CHECK(i->allowed == 22);
    CHECK(i->place.tick == 392);
    const Song f = i->fix.apply(s);
    CHECK(checkSong(f).empty());
    CHECK(flatten(f)[0].lanes[0].points[0].tick == 378);

    Song far = emptySong(Chip::MA3);
    put(far, 0, 400, 400, 60);
    control(far, 0, kControlVolume, 376, 80);  // 24 ms before
    CHECK_FALSE(has(checkSong(far), "check.controls.too_close"));

    Song ma7 = emptySong(Chip::MA7);  // MA-7: only the same moment is ruled out
    put(ma7, 0, 400, 400, 60);
    control(ma7, 0, kControlPan, 400, 20);
    CHECK(has(checkSong(ma7), "check.controls.too_close"));
    Song ma7b = emptySong(Chip::MA7);
    put(ma7b, 0, 400, 400, 60);
    control(ma7b, 0, kControlPan, 392, 20);
    CHECK_FALSE(has(checkSong(ma7b), "check.controls.too_close"));
}

TEST_CASE("controllers at the very start are the tune's setup, not changes") {
    Song s = emptySong(Chip::MA3);
    put(s, 0, 0, 400, 60);
    control(s, 0, kControlVolume, 0, 100);
    control(s, 0, kControlPan, 0, 64);
    CHECK_FALSE(has(checkSong(s), "check.controls.too_close"));
}

TEST_CASE("hold and mono mode timing") {
    Song s = emptySong(Chip::MA3);
    put(s, 0, 400, 400, 60);
    control(s, 0, kControlHold, 792, 127);  // 8 ms before the note ends, closer than 10
    CHECK(has(checkSong(s), "check.controls.damper_late"));
    Song ok = emptySong(Chip::MA3);
    put(ok, 0, 400, 400, 60);
    control(ok, 0, kControlHold, 700, 127);
    CHECK_FALSE(has(checkSong(ok), "check.controls.damper_late"));

    Song m = emptySong(Chip::MA5);
    put(m, 0, 400, 400, 60);
    control(m, 0, kControlMono, 800, 1);
    CHECK(has(checkSong(m), "check.mono.late"));
    Song e = emptySong(Chip::MA5);
    put(e, 0, 400, 400, 60);
    control(e, 0, kControlMono, 0, 1);
    CHECK_FALSE(has(checkSong(e), "check.mono.late"));
}

// --- the song as a whole ---------------------------------------------------------------------------------------

TEST_CASE("tempo outside the chip's range") {
    Song s = cleanSong(Chip::MA5);
    s.time.setTempoBpm(0, 5.0);
    const std::vector<Issue> iIssues = checkSong(s);
    const Issue* i = find(iIssues, "check.tempo.range");
    REQUIRE(i != nullptr);
    CHECK(i->allowed == 10);
    CHECK_FALSE(has(checkSong(i->fix.apply(s)), "check.tempo.range"));
    Song f = cleanSong(Chip::MA3);
    f.time.setTempoBpm(0, 1200.0);
    CHECK(has(checkSong(f), "check.tempo.range"));
    CHECK_FALSE(has(checkSong(fixed(f, "check.tempo.range")), "check.tempo.range"));
    Song m1 = cleanSong(Chip::MA1);
    m1.time.setTempoBpm(0, 500.0);
    CHECK(has(checkSong(m1), "check.tempo.range"));
    Song m2 = cleanSong(Chip::MA2);
    m2.time.setTempoBpm(0, 5.0);
    CHECK_FALSE(has(checkSong(m2), "check.tempo.range"));  // not stated for the MA-2
}

TEST_CASE("total length") {
    Song s = emptySong(Chip::MA5);
    put(s, 0, 0, 16, 60);
    CHECK(has(checkSong(s), "check.length.short"));
    Song ok = emptySong(Chip::MA5);
    put(ok, 0, 0, 24, 60);
    CHECK_FALSE(has(checkSong(ok), "check.length.short"));
    Song l = emptySong(Chip::MA5);
    put(l, 0, 2100000, 400, 60);
    const std::vector<Issue> iIssues = checkSong(l);
    const Issue* i = find(iIssues, "check.length.long");
    REQUIRE(i != nullptr);
    CHECK(i->allowed == 2000000);
    Song l3 = emptySong(Chip::MA3);  // no upper limit is known for the MA-3
    put(l3, 0, 2100000, 400, 60);
    CHECK_FALSE(has(checkSong(l3), "check.length.long"));
}

TEST_CASE("lamp and motor on a channel that never plays") {
    Song s = cleanSong(Chip::MA5);
    s.channels[4].lamp = true;
    s.channels[5].motor = true;
    const std::vector<Issue> issues = checkSong(s);
    CHECK(has(issues, "check.lamp.silent"));
    CHECK(checkSong(fixed(fixed(s, "check.lamp.silent"), "check.lamp.silent")).empty());
    s.channels[0].lamp = true;  // this one plays
    s.channels[4].lamp = false;
    s.channels[5].motor = false;
    CHECK(checkSong(s).empty());
    Song m1 = cleanSong(Chip::MA1);
    m1.channels[3].lamp = true;  // the MA-1 documents say nothing about lamps
    CHECK_FALSE(has(checkSong(m1), "check.lamp.silent"));
}

TEST_CASE("start and stop markers") {
    Song s = cleanSong(Chip::MA5);
    s.markers.start = 1000;
    s.markers.stop = 500;
    const std::vector<Issue> iIssues = checkSong(s);
    const Issue* i = find(iIssues, "check.markers.order");
    REQUIRE(i != nullptr);
    CHECK(i->severity == CheckSeverity::Error);
    CHECK(checkSong(i->fix.apply(s)).empty());
    Song b = cleanSong(Chip::MA5);
    b.markers.start = 99999;
    CHECK(has(checkSong(b), "check.markers.start_beyond_end"));
    CHECK(checkSong(fixed(b, "check.markers.start_beyond_end")).empty());
    Song c = cleanSong(Chip::MA5);
    c.markers.stop = 99999;
    CHECK(has(checkSong(c), "check.markers.stop_beyond_end"));
    CHECK(checkSong(fixed(c, "check.markers.stop_beyond_end")).empty());
}

TEST_CASE("event density") {
    // 120 notes in one second then silence: 720 bytes per second on average over the first second
    Song avg = emptySong(Chip::MA3);
    for (int i = 0; i < 120; i++) put(avg, i % 16, 8 * i, 8, 60 + i % 12);
    const std::vector<Issue> a = checkSong(avg);
    const Issue* i = find(a, "check.density.average");
    REQUIRE(i != nullptr);
    CHECK(i->severity == CheckSeverity::Error);
    CHECK(i->found > 500);
    CHECK(i->allowed == 500);

    // 200 notes in a second, then ten seconds of one long note: average is low, the peak is not
    Song peak = emptySong(Chip::MA3);
    for (int k = 0; k < 200; k++) put(peak, k % 16, 4 * k, 4, 60 + k % 12);
    put(peak, 0, 12000, 400, 60);
    const std::vector<Issue> p = checkSong(peak);
    CHECK_FALSE(has(p, "check.density.average"));
    const Issue* pk = find(p, "check.density.peak");
    REQUIRE(pk != nullptr);
    CHECK(pk->severity == CheckSeverity::Warning);
    CHECK(pk->found == 1200);  // 200 notes of 6 bytes in a 1000 ms window
    CheckOptions narrow;
    narrow.densityWindowMs = 100;
    CHECK(find(checkSong(peak, narrow), "check.density.peak")->found > 1200);

    CHECK_FALSE(has(checkSong(cleanSong(Chip::MA2)), "check.density.average"));  // no rule is documented for the MA-2
}

TEST_CASE("numbers the exporter supplies: memory, file size, streams") {
    Song s = cleanSong(Chip::MA3);
    CheckOptions o;
    CHECK(checkSong(s, o).empty());
    o.voiceMemoryBytes = 8177;
    o.fileBytes = 256001;
    const std::vector<Issue> issues = checkSong(s, o);
    CHECK(find(issues, "check.memory.voices")->allowed == 8176);
    CHECK(find(issues, "check.size.file")->allowed == 256000);
    o.voiceMemoryBytes = 8176;
    o.fileBytes = 256000;
    CHECK(checkSong(s, o).empty());

    CheckOptions st;
    StreamUse a;
    a.start = 400;
    a.end = 900;
    a.bytesPerSecond = 5000;
    StreamUse b = a;
    b.bytesPerSecond = 4000;  // 9000 together; the MA-3 allows 8000
    st.streams.push_back(a);
    st.streams.push_back(b);
    const std::vector<Issue> si = checkSong(s, st);
    REQUIRE(has(si, "check.stream.bandwidth"));
    CHECK(find(si, "check.stream.bandwidth")->found == 9000);
    CHECK_FALSE(has(si, "check.stream.count"));
    st.streams.push_back(a);  // three at once
    CHECK(has(checkSong(s, st), "check.stream.count"));
    st.streams.clear();
    b.start = 900;  // one ends as the other starts
    b.end = 1400;
    st.streams.push_back(a);
    st.streams.push_back(b);
    CHECK(checkSong(s, st).empty());

    Song m7 = cleanSong(Chip::MA7);
    CheckOptions big;
    big.fileBytes = 10000000;
    CHECK(checkSong(m7, big).empty());  // the MA-7 file limit is not known
}

TEST_CASE("speech notes need 100 ms between them") {
    Song s = emptySong(Chip::MA5);
    s.channels[3].role = ChannelRole::Speech;
    put(s, 3, 400, 20, 1);
    put(s, 3, 450, 20, 2);
    const std::vector<Issue> iIssues = checkSong(s);
    const Issue* i = find(iIssues, "check.hv.spacing");
    REQUIRE(i != nullptr);
    CHECK(i->severity == CheckSeverity::Error);
    CHECK(i->allowed == 100);
    Song ok = emptySong(Chip::MA5);
    ok.channels[3].role = ChannelRole::Speech;
    put(ok, 3, 400, 20, 1);
    put(ok, 3, 500, 20, 2);
    CHECK_FALSE(has(checkSong(ok), "check.hv.spacing"));
}

TEST_CASE("the MA-2 ADPCM channel") {
    Song s = emptySong(Chip::MA2);
    s.channels[9].role = ChannelRole::Audio;
    put(s, 9, 0, 400, 3);       // starts at the very beginning
    put(s, 9, 200, 400, 4);     // overlaps the first
    put(s, 9, 604, 400, 5);     // 4 ms after the second ends: needs 8
    const std::vector<Issue> issues = checkSong(s);
    CHECK(has(issues, "check.adpcm.first"));
    CHECK(has(issues, "check.adpcm.overlap"));
    CHECK(has(issues, "check.adpcm.gap"));
    Song ok = emptySong(Chip::MA2);
    ok.channels[9].role = ChannelRole::Audio;
    put(ok, 9, 400, 400, 3);
    put(ok, 9, 808, 400, 4);
    CheckOptions noSounds;  // the channel has no recorded sound to start (check.samples.missing)
    noSounds.disabled.push_back("check.samples");
    CHECK(checkSong(ok, noSounds).empty());
    CHECK(has(checkSong(ok), "check.samples.missing"));
}

TEST_CASE("fixes work on the song they are given, after other edits") {
    Song s = cleanSong(Chip::MA3);
    put(s, 0, 2000, 400, 120);
    const std::vector<Issue> issues = checkSong(s);
    const Issue* i = find(issues, "check.key.range");
    REQUIRE(i != nullptr);
    Song edited = s;
    put(edited, 0, 3000, 400, 125);
    const Song f = i->fix.apply(edited);
    CHECK_FALSE(has(checkSong(f), "check.key.range"));  // the note added after the check is moved too
    CHECK(has(checkSong(s), "check.key.range"));          // the original is untouched
}

TEST_CASE("recorded sounds: the kind, the number, the rate and the notes that start them") {
    Song s = emptySong(Chip::MA3);
    s.channels[9].role = ChannelRole::Audio;
    put(s, 9, 400, 400, 0);  // wave 1
    put(s, 9, 900, 400, 1);  // wave 2: no sound
    Sample a;
    a.name = "Bell";
    a.sound.rate = 8000;
    a.sound.samples.assign(800, 1000);
    a.use = Sample::Use::StreamWave;
    a.waveNumber = 1;
    a.rate = 50000;  // more than the MA-3 plays
    addSample(s, a);
    Sample b = a;
    b.name = "Gong";
    b.rate = 0;
    addSample(s, b);  // the same wave number
    const std::vector<Issue> issues = checkSong(s);
    const Issue* rate = find(issues, "check.samples.rate");
    REQUIRE(rate != nullptr);
    CHECK_FALSE(has(checkSong(rate->fix.apply(s)), "check.samples.rate"));
    const Issue* number = find(issues, "check.samples.number");
    REQUIRE(number != nullptr);
    const Song renumbered = number->fix.apply(s);
    CHECK_FALSE(has(checkSong(renumbered), "check.samples.number"));
    CHECK_FALSE(has(checkSong(renumbered), "check.samples.missing"));  // wave 2 is now the gong
    CHECK(has(issues, "check.samples.missing"));
    // a stream sound on an MA-2 is not the audio track's
    Song m2 = s;
    m2.target.chip = Chip::MA2;
    const std::vector<Issue> m2Issues = checkSong(m2);
    const Issue* kind = find(m2Issues, "check.samples.kind");
    REQUIRE(kind != nullptr);
    CHECK(kind->fix.apply(m2).samples[0]->use == Sample::Use::AudioTrackWave);
}

TEST_CASE("a voice of the tune's own banks that the tune does not define") {
    Song s = emptySong(Chip::MA3);
    put(s, 0, 400, 400, 60);
    s.channels[0].voice = VoiceRef::preset(0x7C, 1, 52);
    const std::vector<Issue> issues = checkSong(s);
    const Issue* u = find(issues, "check.voices.undefined");
    REQUIRE(u != nullptr);
    CHECK_FALSE(has(checkSong(u->fix.apply(s)), "check.voices.undefined"));
    s.channels[0].voice = VoiceRef::preset(0x7C, 0, 52);  // the default set gives this one
    CHECK_FALSE(has(checkSong(s), "check.voices.undefined"));
}
