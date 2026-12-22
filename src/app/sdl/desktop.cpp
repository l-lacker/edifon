#include "app/sdl/desktop.h"

#include <SDL.h>
#include <SDL_syswm.h>
#include <dlfcn.h>

#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <string>

#include "app/sdl/icon_data.h"

namespace edifon::app {

float desktopScale() {
#if defined(__APPLE__)
    return 1.0f;
#else
    float scale = 0.0f;
    // The X resource Xft.dpi is where every desktop writes the user's text size, also for XWayland. SDL 2 computes a
    // resolution from the size of the screen in millimetres instead, which many screens state wrongly.
    void* lib = dlopen("libX11.so.6", RTLD_LAZY | RTLD_LOCAL);
    if (lib != nullptr) {
        auto open = (void* (*)(const char*))dlsym(lib, "XOpenDisplay");
        auto resources = (char* (*)(void*))dlsym(lib, "XResourceManagerString");
        auto shut = (int (*)(void*))dlsym(lib, "XCloseDisplay");
        void* display = open != nullptr && resources != nullptr && shut != nullptr ? open(nullptr) : nullptr;
        if (display != nullptr) {
            const char* text = resources(display);
            const char* at = text != nullptr ? std::strstr(text, "Xft.dpi:") : nullptr;
            if (at != nullptr) scale = (float)std::atof(at + 8) / 96.0f;
            shut(display);
        }
    }
    const char* whole = std::getenv("GDK_SCALE");
    if (scale <= 1.0f && whole != nullptr && std::atoi(whole) > 1) scale = (float)std::atoi(whole);
    return scale >= 0.75f && scale <= 5.0f ? scale : 1.0f;
#endif
}

void setWindowIcon(SDL_Window* window) {
#if defined(__APPLE__)
    (void)window;
#else
    // The entry of 64 by 64: a bitmap of 32 bits a pixel, from the bottom up, as tools/dev/make_icon.py writes it.
    const unsigned char* ico = kIconFile;
    auto u16 = [&](unsigned at) { return at + 2 <= kIconFileSize ? (unsigned)ico[at] | (unsigned)ico[at + 1] << 8 : 0u; };
    auto u32 = [&](unsigned at) { return u16(at) | u16(at + 2) << 16; };
    for (unsigned i = 0; i < u16(4); i++) {
        const unsigned entry = 6 + 16 * i, from = u32(entry + 12);
        if (ico[entry] != 64 || u32(from) != 40 || from + 40 + 64 * 64 * 4 > kIconFileSize) continue;
        SDL_Surface* s = SDL_CreateRGBSurfaceWithFormat(0, 64, 64, 32, SDL_PIXELFORMAT_BGRA32);
        if (s == nullptr) return;
        for (unsigned y = 0; y < 64; y++) std::memcpy((char*)s->pixels + (std::size_t)y * (std::size_t)s->pitch, ico + from + 40 + (63 - y) * 64 * 4, 64 * 4);
        SDL_SetWindowIcon(window, s);
        SDL_FreeSurface(s);
        return;
    }
#endif
}

#if defined(SDL_VIDEO_DRIVER_X11) && !defined(__APPLE__)
namespace {

bool x11Window(SDL_Window* window, SDL_SysWMinfo* info) {
    SDL_VERSION(&info->version);
    return window != nullptr && SDL_GetWindowWMInfo(window, info) == SDL_TRUE && info->subsystem == SDL_SYSWM_X11;
}

// The functions of the X library SDL has loaded; the program itself is not linked with it.
struct Xlib {
    decltype(&XInternAtom) internAtom = nullptr;
    decltype(&XSendEvent) sendEvent = nullptr;
    decltype(&XUngrabPointer) ungrabPointer = nullptr;
    decltype(&XFlush) flush = nullptr;
    bool found = false;
    Xlib() {
        void* lib = dlopen("libX11.so.6", RTLD_LAZY | RTLD_LOCAL);
        if (lib == nullptr) return;
        internAtom = (decltype(internAtom))dlsym(lib, "XInternAtom");
        sendEvent = (decltype(sendEvent))dlsym(lib, "XSendEvent");
        ungrabPointer = (decltype(ungrabPointer))dlsym(lib, "XUngrabPointer");
        flush = (decltype(flush))dlsym(lib, "XFlush");
        found = internAtom != nullptr && sendEvent != nullptr && ungrabPointer != nullptr && flush != nullptr;
    }
};

const Xlib& xlib() {
    static const Xlib x;
    return x;
}

}  // namespace

bool canStartWindowMove(SDL_Window* window) {
    SDL_SysWMinfo info;
    return x11Window(window, &info) && xlib().found;
}

void startWindowMove(SDL_Window* window, int x, int y) {
    SDL_SysWMinfo info;
    if (!x11Window(window, &info) || !xlib().found) return;
    Display* display = info.info.x11.display;
    const Window root = RootWindow(display, DefaultScreen(display));
    int wx = 0, wy = 0;
    SDL_GetWindowPosition(window, &wx, &wy);
    XEvent up;
    std::memset(&up, 0, sizeof up);
    up.xbutton.type = ButtonRelease;
    up.xbutton.display = display;
    up.xbutton.window = info.info.x11.window;
    up.xbutton.root = root;
    up.xbutton.time = CurrentTime;
    up.xbutton.x = x - wx;
    up.xbutton.y = y - wy;
    up.xbutton.x_root = x;
    up.xbutton.y_root = y;
    up.xbutton.state = Button1Mask;
    up.xbutton.button = Button1;
    up.xbutton.same_screen = True;
    xlib().sendEvent(display, info.info.x11.window, False, ButtonReleaseMask, &up);
    // the freedesktop.org request: move (8) with button 1, asked by a program (1)
    xlib().ungrabPointer(display, CurrentTime);
    XEvent move;
    std::memset(&move, 0, sizeof move);
    move.xclient.type = ClientMessage;
    move.xclient.window = info.info.x11.window;
    move.xclient.message_type = xlib().internAtom(display, "_NET_WM_MOVERESIZE", False);
    move.xclient.format = 32;
    move.xclient.data.l[0] = x;
    move.xclient.data.l[1] = y;
    move.xclient.data.l[2] = 8;
    move.xclient.data.l[3] = Button1;
    move.xclient.data.l[4] = 1;
    xlib().sendEvent(display, root, False, SubstructureRedirectMask | SubstructureNotifyMask, &move);
    xlib().flush(display);
}
#else
bool canStartWindowMove(SDL_Window*) { return false; }
void startWindowMove(SDL_Window*, int, int) {}
#endif

}  // namespace edifon::app
