#include "doctest.h"

#include "app/windows/piano_roll/roll_chord.h"
#include "core/model/edit.h"

using namespace edifon;
using namespace edifon::app::roll;

namespace {

Note note(core::Tick start, core::Tick length, int key) {
    Note n;
    n.start = start;
    n.length = length;
    n.key = (std::uint8_t)key;
    n.velocity = 100;
    return n;
}

core::MusicKey key(int root, core::Scale scale) {
    core::MusicKey k;
    k.root = root;
    k.scale = scale;
    return k;
}

}  // namespace

TEST_CASE("chords: the plain shapes from the root up") {
    const core::MusicKey none;
    CHECK(chordKeys(60, Chord::Single, none, true) == std::vector<int>{60});
    CHECK(chordKeys(60, Chord::Major, none, true) == std::vector<int>{60, 64, 67});
    CHECK(chordKeys(60, Chord::Minor, none, false) == std::vector<int>{60, 63, 67});
    CHECK(chordKeys(60, Chord::Seventh, none, false) == std::vector<int>{60, 64, 67, 70});
    CHECK(chordKeys(60, Chord::MinorSeventh, none, false) == std::vector<int>{60, 63, 67, 70});
    CHECK(chordKeys(60, Chord::Suspended, none, false) == std::vector<int>{60, 65, 67});
    CHECK(chordKeys(60, Chord::Diminished, none, false) == std::vector<int>{60, 63, 66});
    CHECK(chordKeys(60, Chord::Power, none, false) == std::vector<int>{60, 67});
    CHECK(chordKeys(60, Chord::Octave, none, false) == std::vector<int>{60, 72});
    for (int c = 0; c < kChordCount; c++) {
        CHECK(chordName((Chord)c)[0] != 0);
        CHECK(chordExample((Chord)c)[0] != 0);
    }
}

TEST_CASE("chords: inside the key they become the key's own chords") {
    const core::MusicKey c = key(0, core::Scale::Major);
    CHECK(chordKeys(62, Chord::Major, c, true) == std::vector<int>{62, 65, 69});      // D F A
    CHECK(chordKeys(71, Chord::Major, c, true) == std::vector<int>{71, 74, 77});      // B D F
    CHECK(chordKeys(67, Chord::Seventh, c, true) == std::vector<int>{67, 71, 74, 77});  // G B D F
    CHECK(chordKeys(61, Chord::Major, c, true) == std::vector<int>{60, 64, 67});      // the root pulled down to C
    const core::MusicKey a = key(9, core::Scale::Minor);
    CHECK(chordKeys(65, Chord::MinorSeventh, a, true) == std::vector<int>{65, 69, 72, 76});  // F A C E
    CHECK(chordKeys(71, Chord::Power, a, true) == std::vector<int>{71, 77});                 // B F
    CHECK(chordKeys(65, Chord::Suspended, a, true) == std::vector<int>{65, 71, 72});         // F B C
    // C pentatonic major has no third on D: the key's note nearest to F#, G
    CHECK(chordKeys(62, Chord::Major, key(0, core::Scale::PentatonicMajor), true) == std::vector<int>{62, 67, 69});
    CHECK(chordKeys(62, Chord::Major, c, false) == std::vector<int>{62, 66, 69});     // not asked: left alone
    // every note of every chord on every root lands in the key, without doubles
    for (int s = 1; s < core::kScaleCount; s++)
        for (int ch = 0; ch < kChordCount; ch++)
            for (int root = 0; root < 128; root += 5) {
                const core::MusicKey k = key(root % 12, (core::Scale)s);
                const std::vector<int> keys = chordKeys(root, (Chord)ch, k, true);
                REQUIRE(!keys.empty());
                for (std::size_t i = 0; i < keys.size(); i++) {
                    CHECK(core::inKey(k, keys[i]));
                    CHECK(keys[i] <= 127);
                    if (i > 0) CHECK(keys[i] > keys[i - 1]);
                }
            }
}

TEST_CASE("chords: notes past the top key are left out") {
    const core::MusicKey none;
    CHECK(chordKeys(125, Chord::Major, none, false) == std::vector<int>{125});
    CHECK(chordKeys(300, Chord::Single, none, false) == std::vector<int>{127});
}

TEST_CASE("pulling onto the key moves only the flagged notes and keeps the order") {
    Notes n = withFlags({note(0, 10, 61), note(0, 10, 64), note(10, 10, 66)}, {kMoving, 0, kMoving});
    sortNotes(n);
    const Notes up = pullToKey(n, kMoving, key(0, core::Scale::Major), true);
    REQUIRE(up.notes.size() == 3);
    CHECK(up.notes[0].key == 62);
    CHECK(up.flags[0] == kMoving);
    CHECK(up.notes[1].key == 64);
    CHECK(up.notes[2].key == 67);
    const Notes down = pullToKey(n, kMoving, key(0, core::Scale::Major), false);
    CHECK(down.notes[0].key == 60);
    CHECK(down.notes[2].key == 65);
    // the order of the part after a pull that crosses another note
    Notes cross = withFlags({note(0, 10, 63), note(0, 10, 64)}, {kMoving, 0});
    sortNotes(cross);
    const Notes c = pullToKey(cross, kMoving, key(0, core::Scale::Major), true);
    CHECK(c.notes[0].key == 64);
    CHECK(c.notes[1].key == 64);
    const Notes same = pullToKey(n, kMoving, core::MusicKey(), true);
    CHECK(same.notes[0].key == 61);
}

TEST_CASE("the key is guessed from what sounds longest, on melody channels only") {
    core::Song s = core::makeEmptySong(core::Target());
    REQUIRE(s.channels.size() >= 2);
    // A minor: A C E held long, the other notes of the key short
    const int keys[] = {57, 60, 64, 59, 62, 65, 67};
    core::Part& p = core::editPart(s, 0, 0);
    for (int i = 0; i < 7; i++) core::addNote(p, note(i * 480, i < 3 ? 960 : 120, keys[i]));
    // a drum channel full of F#s does not count
    s.channels[1].role = core::ChannelRole::Drums;
    core::Part& d = core::editPart(s, 0, 1);
    for (int i = 0; i < 16; i++) core::addNote(d, note(i * 120, 2000, 42));
    double w[12];
    songPitchWeights(s, w);
    CHECK(w[6] == 0.0);
    CHECK(w[9] == 960.0);
    CHECK(core::guessKey(w) == key(9, core::Scale::Minor));
}
