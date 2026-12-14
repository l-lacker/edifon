// Tests of the channel rack's decisions (src/app/windows/channel_rack/rack_model.cpp).
//
// The app module is an executable, not a library, so the test program does not link it. The rack's model depends
// on core alone; it is compiled into the tests by including its source here, once.
#include "doctest.h"

#include "app/document.h"
#include "app/windows/channel_rack/rack_model.cpp"

using namespace edifon::core;
using namespace edifon::app::rack;

namespace {

Note note(Tick start, Tick length, int key, int velocity = 100) {
    Note n;
    n.start = start;
    n.length = length;
    n.key = (std::uint8_t)key;
    n.velocity = (std::uint8_t)velocity;
    return n;
}

const Part* partOf(const Song& s, int pattern, int channel) {
    return s.patterns[(std::size_t)pattern]->part(channel);
}

}  // namespace

TEST_CASE("rack: a channel is in use when it has a name or a part") {
    Song s = makeEmptySong(Target());
    CHECK(channelsInUse(s).empty());
    CHECK(unusedChannels(s).size() == 16);
    s.channels[3].name = "Lead";
    editPart(s, 0, 5);  // an empty part counts: the user added the channel
    const std::vector<int> used = channelsInUse(s);
    REQUIRE(used.size() == 2);
    CHECK(used[0] == 3);
    CHECK(used[1] == 5);
    CHECK(unusedChannels(s).size() == 14);
    CHECK_FALSE(channelInUse(s, -1));
    CHECK_FALSE(channelInUse(s, 16));
}

TEST_CASE("rack: the steps of a pattern are its length in sixteenths") {
    Song s = makeEmptySong(Target());
    CHECK(patternSteps(s, 0) == 16);  // an empty pattern is one bar of 4/4
    editPattern(s, 0).length = 2 * 1920;
    CHECK(patternSteps(s, 0) == 32);
    editPattern(s, 0).length = 1920 + 1;
    CHECK(patternSteps(s, 0) == 17);
    CHECK(patternSteps(s, 7) == 0);
}

TEST_CASE("rack: steps or miniature") {
    Part p;
    CHECK(fitsSteps(nullptr, 16));
    CHECK(fitsSteps(&p, 16));
    CHECK_FALSE(fitsSteps(&p, 0));
    CHECK_FALSE(fitsSteps(&p, kMaxSteps + 1));
    addNote(p, note(0, 110, 36));
    addNote(p, note(480, 120, 36));
    CHECK(fitsSteps(&p, 16));
    SUBCASE("a note off the grid") {
        addNote(p, note(130, 60, 36));
        CHECK_FALSE(fitsSteps(&p, 16));
    }
    SUBCASE("a second key") {
        addNote(p, note(240, 60, 38));
        CHECK_FALSE(fitsSteps(&p, 16));
    }
    SUBCASE("a note longer than a step") {
        addNote(p, note(240, 121, 36));
        CHECK_FALSE(fitsSteps(&p, 16));
    }
    SUBCASE("two notes on one step") {
        addNote(p, note(480, 60, 36));
        CHECK_FALSE(fitsSteps(&p, 16));
    }
    SUBCASE("a note past the last step") {
        addNote(p, note(16 * kStepTicks, 60, 36));
        CHECK_FALSE(fitsSteps(&p, 16));
        CHECK(fitsSteps(&p, 32));
    }
    SUBCASE("controller curves do not matter") {
        setControl(p, kControlVolume, 7, 90);
        CHECK(fitsSteps(&p, 16));
    }
}

TEST_CASE("rack: the demo's melody shows as a miniature") {
    Part lead;
    for (int i = 0; i < 8; i++) addNote(lead, note(i * 240, 220, 60 + i));
    CHECK_FALSE(fitsSteps(&lead, 16));
}

TEST_CASE("rack: toggling steps") {
    Part p;
    CHECK(setStep(p, 4, true, 38));
    REQUIRE(p.notes.size() == 1);
    CHECK(p.notes[0].start == 4 * kStepTicks);
    CHECK(p.notes[0].length == kStepNoteLength);
    CHECK(p.notes[0].length < kStepTicks);
    CHECK(p.notes[0].key == 38);
    CHECK(p.notes[0].velocity == kStepVelocity);
    CHECK_FALSE(setStep(p, 4, true, 38));  // already on: nothing changes
    CHECK(p.notes.size() == 1);
    CHECK(setStep(p, 0, true, 38));
    CHECK(p.notes[0].start == 0);  // the order of the model is kept
    const std::vector<bool> on = stepStates(&p, 16);
    REQUIRE(on.size() == 16);
    CHECK(on[0]);
    CHECK(on[4]);
    CHECK_FALSE(on[1]);
    CHECK(setStep(p, 4, false, 38));
    CHECK(p.notes.size() == 1);
    CHECK_FALSE(setStep(p, 4, false, 38));
    CHECK_FALSE(setStep(p, -1, true, 38));
    CHECK(setStep(p, 2, true, 200));  // a key out of range is clamped, not wrapped
    CHECK(p.notes.back().key == 127);
}

TEST_CASE("rack: filling steps replaces the notes") {
    Part p;
    addNote(p, note(3 * kStepTicks, 60, 40));
    fillSteps(p, 16, 4, 36);
    REQUIRE(p.notes.size() == 4);
    for (int i = 0; i < 4; i++) {
        CHECK(p.notes[(std::size_t)i].start == i * 4 * kStepTicks);
        CHECK(p.notes[(std::size_t)i].key == 36);
    }
    fillSteps(p, 32, 2, 36);
    CHECK(p.notes.size() == 16);
    CHECK(fitsSteps(&p, 32));
    fillSteps(p, 16, 0, 36);
    CHECK(p.notes.empty());
}

TEST_CASE("rack: the key of a new step") {
    Song s = makeEmptySong(Target());
    CHECK(stepKey(s, 0, 0) == 60);
    s.channels[9].role = ChannelRole::Drums;
    CHECK(stepKey(s, 0, 9) == 36);
    const int second = addPattern(s, "Pattern 2");
    addNote(editPart(s, 0, 9), note(0, 60, 42));
    CHECK(stepKey(s, second, 9) == 42);  // from the nearest other pattern
    addNote(editPart(s, second, 9), note(0, 60, 46));
    CHECK(stepKey(s, second, 9) == 46);  // its own notes first
}

TEST_CASE("rack: adding and removing a channel") {
    Song s = makeEmptySong(Target());
    addChannel(s, 0, 9);
    CHECK(channelInUse(s, 9));
    CHECK(s.channels[9].role == ChannelRole::Drums);
    CHECK_FALSE(s.channels[9].followsKey);
    addChannel(s, 0, 2);
    CHECK(s.channels[2].role == ChannelRole::Melody);
    addChannel(s, 5, 3);  // no such pattern: nothing happens
    CHECK_FALSE(channelInUse(s, 3));

    s.channels[2].volume = 50;
    addNote(editPart(s, 0, 2), note(0, 60, 60));
    CHECK(hasNotes(s, 2));
    CHECK_FALSE(removeChannel(s, 2));  // it has notes
    CHECK(channelInUse(s, 2));
    clearNotes(editPart(s, 0, 2));
    CHECK(removeChannel(s, 2));
    CHECK_FALSE(channelInUse(s, 2));
    CHECK(s.channels[2].volume == 100);
    CHECK(channelInUse(s, 9));  // the other channel stays
}

TEST_CASE("rack: removing a channel leaves the song it came from alone") {
    Song before = makeEmptySong(Target());
    addChannel(before, 0, 4);
    Song after = before;
    CHECK(removeChannel(after, 4));
    CHECK(partOf(before, 0, 4) != nullptr);
    CHECK(partOf(after, 0, 4) == nullptr);
}

TEST_CASE("rack: mute and solo") {
    Song s = makeEmptySong(Target());
    for (int c : {0, 1, 9}) addChannel(s, 0, c);
    toggleMute(s, 1);
    CHECK(s.channels[1].muted);
    toggleMute(s, 1);
    CHECK_FALSE(s.channels[1].muted);

    toggleSolo(s, 9);
    CHECK(s.channels[9].solo);
    CHECK_FALSE(s.channels[9].muted);
    CHECK(s.channels[0].muted);
    CHECK(s.channels[1].muted);
    CHECK_FALSE(s.channels[5].muted);  // channels not in use are left alone

    toggleSolo(s, 0);  // another channel alone
    CHECK(s.channels[0].solo);
    CHECK_FALSE(s.channels[9].solo);
    CHECK_FALSE(s.channels[0].muted);
    CHECK(s.channels[9].muted);

    toggleSolo(s, 0);  // again: everything on
    CHECK_FALSE(s.channels[0].solo);
    for (int c : {0, 1, 9}) CHECK_FALSE(s.channels[(std::size_t)c].muted);

    toggleSolo(s, 1);
    toggleMute(s, 0);  // a plain click ends the solo
    CHECK_FALSE(s.channels[1].solo);
    CHECK_FALSE(s.channels[0].muted);
}

TEST_CASE("rack: what sounds at the play position") {
    Song s = makeEmptySong(Target());
    addNote(editPart(s, 0, 2), note(480, 240, 60));
    CHECK_FALSE(soundingAt(s, false, 0, 2, 479));
    CHECK(soundingAt(s, false, 0, 2, 480));
    CHECK(soundingAt(s, false, 0, 2, 719));
    CHECK_FALSE(soundingAt(s, false, 0, 2, 720));
    CHECK_FALSE(soundingAt(s, false, 0, 3, 600));
    CHECK_FALSE(soundingAt(s, false, 4, 2, 600));
    // the song places the pattern twice: at 0 and at 1920
    Clip c;
    c.start = 1920;
    addClip(s, c);
    CHECK(soundingAt(s, true, 0, 2, 600));
    CHECK(soundingAt(s, true, 0, 2, 1920 + 600));
    CHECK_FALSE(soundingAt(s, true, 0, 2, 1920 + 100));
    s.playlist[1].muted = true;
    CHECK_FALSE(soundingAt(s, true, 0, 2, 1920 + 600));
}

TEST_CASE("rack: duplicating a channel copies its settings and notes into a free channel") {
    Song s = makeEmptySong(Target());
    for (int c : {0, 1}) addChannel(s, 0, c);
    s.channels[1].volume = 70;
    s.channels[1].solo = true;
    addNote(editPart(s, 0, 1), note(0, 120, 40));
    const int second = addPattern(s, "Pattern 2");
    addNote(editPart(s, second, 1), note(480, 120, 43));
    s.channels[1].drumLines = {56};
    const int to = duplicateChannel(s, 1, "Bass 2");
    CHECK(to == 2);
    CHECK(s.channels[2].drumLines == std::vector<std::uint8_t>{56});  // the added lines go with the copy
    CHECK(s.channels[2].volume == 70);
    CHECK(s.channels[2].name == "Bass 2");
    CHECK_FALSE(s.channels[2].solo);
    REQUIRE(partOf(s, 0, 2) != nullptr);
    CHECK(partOf(s, 0, 2)->notes.size() == 1);
    REQUIRE(partOf(s, second, 2) != nullptr);
    CHECK(partOf(s, second, 2)->notes[0].key == 43);
    // the drum channel is left for drums
    for (int c = 3; c < 16; c++)
        if (c != 9) addChannel(s, 0, c);
    CHECK(duplicateChannel(s, 0, "") == -1);
    s.channels[1].role = ChannelRole::Drums;
    CHECK(duplicateChannel(s, 1, "") == 9);
    CHECK(duplicateChannel(s, 1, "") == -1);
    CHECK(duplicateChannel(s, 40, "") == -1);
}

TEST_CASE("rack model: the clip under the play position, for Follow in Song mode") {
    Song s = makeEmptySong(Target());
    const int drums = addPattern(s, "Drums");
    addNote(editPart(s, 0, 0), Note{0, 480, 60, 100});
    addNote(editPart(s, drums, 9), Note{0, 120, 36, 100});
    editPattern(s, 0).length = 1920;
    editPattern(s, drums).length = 1920;
    s.playlist.clear();
    Clip a;
    a.pattern = drums;
    a.start = 0;
    a.row = 1;
    addClip(s, a);
    Clip b;
    b.pattern = 0;
    b.start = 0;
    b.row = 0;
    addClip(s, b);
    Clip later;
    later.pattern = 0;
    later.start = 3840;
    later.offset = 480;
    later.length = 960;
    addClip(s, later);
    // channel 1 plays in pattern 0, so its clip is taken although the drum clip is under the tick too
    PlayedClip pc = clipUnder(s, 0, 100);
    CHECK(pc.pattern == 0);
    CHECK(pc.within == 100);
    // the drum channel follows the drum clip
    CHECK(clipUnder(s, 9, 100).pattern == drums);
    // a channel in neither: the first clip under the tick
    CHECK(clipUnder(s, 5, 100).pattern >= 0);
    // between the clips nothing plays
    CHECK(clipUnder(s, 0, 2500).pattern == -1);
    // the offset counts, and the clip ends after its own length
    pc = clipUnder(s, 0, 3840 + 10);
    CHECK(pc.pattern == 0);
    CHECK(pc.within == 490);
    CHECK(clipUnder(s, 0, 3840 + 960).pattern == -1);
    // a muted clip does not play
    s.playlist[s.playlist.size() - 1].muted = true;
    CHECK(clipUnder(s, 0, 3850).pattern == -1);
}

TEST_CASE("rack model: a drag paints only the steps that were under the hand, also when the steps shown move") {
    // the steps between the last and the present one, both included, either way
    CHECK(strokeSteps(3, 0, 6, 0) == std::vector<int>{3, 4, 5, 6});
    CHECK(strokeSteps(6, 0, 4, 0) == std::vector<int>{6, 5, 4});
    CHECK(strokeSteps(5, 0, 5, 0) == std::vector<int>{5});
    // just begun: the step now
    CHECK(strokeSteps(-1, -1, 9, 0) == std::vector<int>{9});
    // Follow (or the pager) moved the window from bar 9 back to bar 1 under a held button: the mouse was over step
    // 130 of the old window and is over step 2 of the new one; the 127 steps between were never touched
    CHECK(strokeSteps(130, 128, 2, 0) == std::vector<int>{2});
    CHECK(strokeSteps(3, 0, 130, 128) == std::vector<int>{130});
    CHECK(strokeSteps(3, 0, -1, 0).empty());
}

TEST_CASE("rack model: Ctrl+Z during a drag ends the drag without ending a gesture") {
    edifon::app::Document doc;
    doc.reset(makeEmptySong(Target()), std::string());
    const std::uint64_t mine = doc.beginGesture("Set drum hits");
    doc.gestureEdit([](Song& s) { addNote(editPart(s, 0, 9), Note{0, 100, 36, 100}); });
    CHECK(strokeState(true, mine, doc.gestureId()) == Stroke::GoesOn);
    CHECK(strokeState(false, mine, doc.gestureId()) == Stroke::Released);
    doc.undo();  // what Ctrl+Z does while the button is still held: the gesture is cancelled
    CHECK_FALSE(doc.inGesture());
    CHECK(strokeState(true, mine, doc.gestureId()) == Stroke::Undone);
    CHECK(strokeState(false, mine, doc.gestureId()) == Stroke::Undone);
    CHECK_FALSE(doc.canUndo());  // nothing was kept of the stroke
}

TEST_CASE("rack model: a drag that Ctrl+Z ended stays ended when a recording pass begins its own gesture") {
    // review 6: a live recording pass opens a new "Record notes" gesture in the same frame as the Ctrl+Z that
    // cancelled the drag's; the drag must not take that gesture for its own and paint into it
    edifon::app::Document doc;
    doc.reset(makeEmptySong(Target()), std::string());
    const std::uint64_t mine = doc.beginGesture("Set steps");
    doc.gestureEdit([](Song& s) { addNote(editPart(s, 0, 0), Note{0, 100, 60, 100}); });
    doc.undo();
    const std::uint64_t recording = doc.beginGesture("Record notes");
    CHECK(doc.inGesture());
    CHECK(recording != mine);
    CHECK(doc.gestureId() == recording);
    CHECK(strokeState(true, mine, doc.gestureId()) == Stroke::Undone);
    CHECK(strokeState(false, mine, doc.gestureId()) == Stroke::Undone);  // the recording's gesture is not ended for it
    CHECK(strokeState(true, recording, doc.gestureId()) == Stroke::GoesOn);
    // a drag that never began a gesture is never going on
    CHECK(strokeState(true, 0, 0) == Stroke::Undone);
}

TEST_CASE("rack model: a knob drag that Ctrl+Z took back is over, so its next moves are not undo steps of their own") {
    // review 6: the knob went on with doc.edit for every frame of the rest of the drag
    edifon::app::Document doc;
    doc.reset(makeEmptySong(Target()), std::string());
    const std::uint64_t knob = doc.beginGesture("Change pan");
    doc.gestureEdit([](Song& s) { s.channels[0].pan = 20; });
    doc.undo();
    CHECK(doc.gestureId() == 0);
    CHECK(strokeState(true, knob, doc.gestureId()) == Stroke::Undone);  // channelKnob stops listening to the drag
    CHECK(doc.song().channels[0].pan == 64);
    CHECK_FALSE(doc.canUndo());
}
