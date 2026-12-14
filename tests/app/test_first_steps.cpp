// Tests of the first steps card's rules (src/app/first_steps.h).
#include "doctest.h"

#include "app/first_steps.h"
#include "core/model/edit.h"

using namespace edifon;
using namespace edifon::app::firststeps;

namespace {

Observation from(const core::Song& song) {
    Observation o;
    o.notes = countNotes(song);
    o.voices = voicesPrint(song);
    return o;
}

}  // namespace

TEST_CASE("first steps: only a tune that was just made starts the card") {
    core::Song s = core::makeEmptySong(core::Target());
    CHECK(isFreshTune(s, false, false));
    CHECK_FALSE(isFreshTune(s, true, false));   // opened from a file
    CHECK_FALSE(isFreshTune(s, false, true));   // already changed
    core::Note n;
    n.length = 100;
    core::addNote(core::editPart(s, 0, 0), n);
    CHECK_FALSE(isFreshTune(s, false, false));  // an imported tune comes with notes
}

TEST_CASE("first steps: each step is ticked off by what the program reports") {
    core::Song s = core::makeEmptySong(core::Target());
    State st;
    CHECK_FALSE(observe(&st, from(s)));  // not begun: nothing happens
    begin(&st, from(s));
    CHECK(st.active);
    CHECK_FALSE(observe(&st, from(s)));
    CHECK_FALSE(allDone(st));

    core::Note n;
    n.length = 100;
    core::addNote(core::editPart(s, 0, 0), n);
    CHECK(observe(&st, from(s)));
    CHECK(st.done[StepNotes]);

    Observation o = from(s);
    o.playing = true;
    CHECK(observe(&st, o));
    CHECK(st.done[StepPlay]);
    o.playing = false;
    CHECK_FALSE(observe(&st, o));
    CHECK(st.done[StepPlay]);  // a step stays done

    s.channels[0].voice = core::VoiceRef::preset(0, 0, 40);
    CHECK(observe(&st, from(s)));
    CHECK(st.done[StepVoice]);

    o = from(s);
    o.exportDialog = true;
    CHECK(observe(&st, o));
    CHECK(allDone(st));
}

TEST_CASE("first steps: the Voice window counts once it is opened after the card began") {
    core::Song s = core::makeEmptySong(core::Target());
    State st;
    Observation o = from(s);
    o.voiceWindow = true;  // it was open already
    begin(&st, o);
    observe(&st, o);
    CHECK_FALSE(st.done[StepVoice]);
    o.voiceWindow = false;
    observe(&st, o);
    o.voiceWindow = true;  // closed and opened again
    observe(&st, o);
    CHECK(st.done[StepVoice]);
}
