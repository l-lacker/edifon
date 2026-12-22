// What the window wants to know from the desktop and SDL 2 does not tell.
#pragma once

struct SDL_Window;

namespace edifon::app {

// The scale the desktop draws its programs at: 1 for 96 dots per inch. On macOS always 1, the system scales there.
float desktopScale();

// The program's icon (src/app/edifon.ico, carried inside). Nothing on macOS, where it comes with the bundle.
void setWindowIcon(SDL_Window* window);

// Whether startWindowMove() works on the display at hand (X11). SDL's own way asks the window manager to move the window
// at the press already; when the button is up again before the manager has taken the mouse, as on a busy machine, the
// window hangs on the pointer until the next click. So here the move starts when the mouse has moved.
bool canStartWindowMove(SDL_Window* window);
// Hands the window to the window manager, to be moved with the mouse button that is down. x, y: the pointer on the
// screen. SDL is told that the button is up: the release goes to the manager.
void startWindowMove(SDL_Window* window, int x, int y);

}  // namespace edifon::app
