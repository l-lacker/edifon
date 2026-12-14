// The first steps card: a small raised card at the lower right of the workspace for someone who has just made a
// new tune, with four lines that tick themselves off (see app/first_steps.h). Not modal; it never covers the
// toolbar, and goes away for good once all four are done or "Got it" is pressed.
#pragma once
#include "app/app.h"

namespace edifon::app {

// Draws the card when it is due; call once a frame after the windows.
void firstStepsCard(App& app);
// Help, Show first steps: the card comes back for the tune that is open.
void showFirstSteps(App& app);

}  // namespace edifon::app
