// Tests of the channel rack's drum grid (src/app/windows/channel_rack/drum_grid.h).
#include "doctest.h"

#include <algorithm>

#include "app/windows/channel_rack/drum_grid.h"
#include "app/windows/channel_rack/rack_model.h"
#include "core/model/edit.h"
#include "core/model/voice.h"

using namespace edifon;
using namespace edifon::app::rack;

namespace {

core::Note note(core::Tick start, int key, int velocity = 100) {
    core::Note n;
    n.start = start;
    n.length = 60;
    n.key = (std::uint8_t)key;
    n.velocity = (std::uint8_t)velocity;
    return n;
}

core::Song drumSong() {
    core::Song s = core::makeEmptySong(core::Target());  // MA-3
    s.channels[9].role = core::ChannelRole::Drums;
    s.channels[9].voice = core::VoiceRef::preset(125, 0, 0);
    return s;
}

}  // namespace

TEST_CASE("drum grid: the lines are the usual sounds with the kit's names, then the ones the part uses") {
    core::Song s = drumSong();
    CHECK(channelKit(s, 9) == 0);
    CHECK(drumSoundName(s, 9, 36) == "Bass Drum H");
    core::Part p;
    core::addNote(p, note(0, 36));
    core::addNote(p, note(0, 56));  // a cowbell, not among the usual ones
    const std::vector<int> lines = drumLines(s, 9, &p, {70});
    REQUIRE(lines.size() == usualDrumKeys().size() + 2);
    for (std::size_t i = 0; i < usualDrumKeys().size(); i++) CHECK(lines[i] == usualDrumKeys()[i]);
    CHECK(lines[lines.size() - 2] == 56);
    CHECK(lines.back() == 70);
    const std::vector<int> more = moreDrumSounds(s, 9, lines);
    CHECK(std::find(more.begin(), more.end(), 36) == more.end());
    CHECK(std::find(more.begin(), more.end(), 56) == more.end());
    CHECK_FALSE(more.empty());
    for (int key : more) CHECK_FALSE(drumSoundName(s, 9, key).empty());
    // a user kit names nothing: the usual keys are offered all the same
    s.channels[9].voice = core::VoiceRef::preset(125, 0, 5);
    CHECK(drumSoundName(s, 9, 36).empty());
    CHECK(drumLines(s, 9, nullptr, {}).size() == usualDrumKeys().size());
    CHECK(moreDrumSounds(s, 9, {}).size() == 61);
    s.channels[9].voice = core::VoiceRef::preset(0, 0, 0);  // no bank named: the chip's ROM kit
    CHECK(channelKit(s, 9) == 10);
    CHECK(drumSoundName(s, 9, 36) == "Bass Drum H");
    s.channels[9].voice = core::VoiceRef::song(0);
    CHECK(channelKit(s, 9) == -1);
}

TEST_CASE("drum grid: steps from notes, with velocities and off-grid hits apart") {
    core::Part p;
    core::addNote(p, note(0, 36, 100));
    core::addNote(p, note(4 * kStepTicks, 36, 50));
    core::addNote(p, note(4 * kStepTicks + 30, 38, 90));  // off the grid
    core::addNote(p, note(20 * kStepTicks, 36));            // past 16 steps
    const std::vector<int> v = stepVelocities(&p, 36, 16);
    REQUIRE(v.size() == 16);
    CHECK(v[0] == 100);
    CHECK(v[4] == 50);
    CHECK(v[1] == 0);
    CHECK(stepVelocities(&p, 38, 16)[4] == 0);
    const std::vector<core::Tick> off = offGridHits(&p, 38, 16);
    REQUIRE(off.size() == 1);
    CHECK(off[0] == 4 * kStepTicks + 30);
    CHECK(offGridHits(&p, 36, 16).empty());
    CHECK(stepVelocities(nullptr, 36, 8).size() == 8);
}

TEST_CASE("drum grid: setting and clearing hits, off-grid hits snapped only when clicked") {
    core::Part p;
    core::addNote(p, note(2 * kStepTicks + 40, 42, 77));  // an off-grid hat
    CHECK(setHit(p, 36, 0, true, 100));
    CHECK_FALSE(setHit(p, 36, 0, true, 100));  // already set: nothing changes
    CHECK(stepVelocities(&p, 36, 4)[0] == 100);
    CHECK(p.notes[0].length == kStepNoteLength);
    CHECK(offGridHits(&p, 42, 16).size() == 1);  // untouched by other edits
    CHECK(setHit(p, 42, 2, true, 100));          // its step clicked: it moves onto the step, keeping its velocity
    CHECK(offGridHits(&p, 42, 16).empty());
    CHECK(stepVelocities(&p, 42, 4)[2] == 77);
    CHECK(setHit(p, 42, 2, false, 0));
    CHECK_FALSE(setHit(p, 42, 2, false, 0));
    core::addNote(p, note(3 * kStepTicks + 10, 38));
    CHECK(setHit(p, 38, 3, false, 0));  // a right click clears an off-grid hit in its step too
    CHECK(offGridHits(&p, 38, 16).empty());
    CHECK_FALSE(setHit(p, 36, -1, true, 100));
}

TEST_CASE("drum grid: velocities") {
    core::Part p;
    setHit(p, 36, 1, true, 100);
    CHECK(setHitVelocity(p, 36, 1, 64));
    CHECK(stepVelocities(&p, 36, 4)[1] == 64);
    CHECK_FALSE(setHitVelocity(p, 36, 1, 64));
    CHECK_FALSE(setHitVelocity(p, 36, 2, 64));  // no hit there
    CHECK(setHitVelocity(p, 36, 1, 500));
    CHECK(stepVelocities(&p, 36, 4)[1] == 127);
    CHECK(nudgeVelocity(120, 16) == 127);
    CHECK(nudgeVelocity(5, -16) == 1);
    CHECK(nudgeVelocity(64, 8) == 72);
}

TEST_CASE("drum grid: the hits of a window of steps, without the rest of a long pattern") {
    core::Part p;
    core::Note n;
    n.length = 60;
    n.key = 36;
    n.velocity = 90;
    n.start = 0;
    p.notes.push_back(n);
    n.start = 130 * kStepTicks;  // step 130
    p.notes.push_back(n);
    n.start = 131 * kStepTicks + 7;  // off the grid in step 131
    p.notes.push_back(n);
    const std::vector<int> v = stepVelocitiesIn(&p, 36, 128, 16);
    REQUIRE(v.size() == 16);
    CHECK(v[2] == 90);
    CHECK(v[0] == 0);
    CHECK(stepVelocitiesIn(&p, 36, 0, 4)[0] == 90);
    CHECK(stepVelocitiesIn(&p, 36, 129, 1)[0] == 0);
    const std::vector<core::Tick> off = offGridHitsIn(&p, 36, 128, 16);
    REQUIRE(off.size() == 1);
    CHECK(off[0] == 131 * kStepTicks + 7);
    CHECK(offGridHitsIn(&p, 36, 0, 128).empty());
    CHECK(offGridHitsIn(&p, 36, 131, 1).size() == 1);
    // the whole-pattern forms are the window from step 0
    CHECK(stepVelocities(&p, 36, 140) == stepVelocitiesIn(&p, 36, 0, 140));
    CHECK(stepVelocitiesIn(nullptr, 36, 5, 3).size() == 3);
}

TEST_CASE("drum grid: a channel that plays one drum has a line for each pitch and no kit to add from") {
    core::Song s = drumSong();
    core::Voice hat = core::makeDrumVoice(core::Chip::MA3, core::VoiceKind::Fm, 42);
    s.channels[9].voice = core::VoiceRef::song(core::addVoice(s, hat));
    CHECK(drumLines(s, 9, nullptr, {}) == std::vector<int>{60});
    core::Part p;
    core::addNote(p, note(0, 74));
    core::addNote(p, note(480, 71));
    CHECK(drumLines(s, 9, &p, {}) == std::vector<int>{71, 74});
    CHECK(moreDrumSounds(s, 9, {}).empty());
}
