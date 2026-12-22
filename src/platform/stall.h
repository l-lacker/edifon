// Notes about a window that stands still.
//
// A program that hangs for a few seconds and then goes on leaves nothing behind: no crash, no report, and it seldom
// does it where it was written. A thread asks the window once a second for a sign of life (a message without a
// meaning, which any message loop answers, a file dialog's too). When none comes for a second and a half it looks at
// what the window's thread is doing and, when the window is back, adds a few lines to a text file: when, how long, and
// where in the program (offsets that a build's map file or debugger turns into names). Nothing is sent anywhere.
#pragma once
#include <string>

namespace edifon::platform {

// Starts the watch over a window. The text file (stalls.txt in folder, made when the first stall happens) stops
// growing at 64 KB. Call from the thread that owns the window. window is a HWND, and
// not used elsewhere than on Windows.
void watchStalls(void* window, const std::string& folder, const char* version);
// Ends the watch; before the window is destroyed.
void stopWatchingStalls();
#if defined(_WIN32)
inline void stallBeat() {}
#else
// Elsewhere there is no message to ask the window with: its loop calls this at every turn, at least twice a second.
void stallBeat();
#endif

}  // namespace edifon::platform
