// What the recovery copies need of the interface: opening one, and the question before "Revert to saved".
#pragma once
#include <string>

#include "app/app.h"

namespace edifon::app {

// Opens the recovery copy as the document: an untitled tune that counts as changed and remembers where it was saved, so that
// Save as starts there. The copy stays and goes on being kept up to date. False (with the problem box raised) when it cannot be read.
bool openRecovered(App& app, const std::string& id);

// The file "Revert to saved" would load: the document's own, or for a recovered tune the one it was saved as; empty when there is none.
std::string revertPath(const App& app);
// Asks to revert; revertBox, called once a frame, shows the question and does it when confirmed.
void requestRevert();
void revertBox(App& app);

}  // namespace edifon::app
