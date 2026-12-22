// Edifon on Linux and macOS: program entry, the main window (SDL 2), OpenGL and the frame loop. The counterpart of
// ../main.cpp, which is the same for Windows; the command line is described in run_options.h.
//
// The window has no system frame here either: the interface draws the title bar, and SDL asks hitTest() at every press
// whether it grabs the window. OpenGL 2 draws, which every graphics card and driver since about 2005 has; where there
// is no OpenGL, the software renderer does (soft_render.h), shown through the window's surface.
//
// One running copy: as on Windows, but the copies talk over a socket (platform/instance.h).
#include <SDL.h>
#include <SDL_opengl.h>

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <functional>
#include <string>
#include <vector>

#include "app/posix/file_chooser.h"
#include "app/files.h"
#include "app/recovery.h"
#include "app/run_options.h"
#include "app/script_run.h"
#include "app/sdl/desktop.h"
#include "app/settings.h"
#include "app/shell.h"
#include "app/soft_render.h"
#include "core/version.h"
#include "imgui.h"
#include "imgui_impl_opengl2.h"
#include "imgui_impl_sdl2.h"
#include "platform/arguments.h"
#include "platform/crash.h"
#include "platform/dialogs.h"
#include "platform/file.h"
#include "platform/instance.h"
#include "platform/path.h"
#include "platform/stall.h"
#include "platform/time.h"
#include "ui/i18n.h"
#include "ui/script_items.h"
#include "ui/theme.h"
#include "ui/widgets.h"

// of the SDL 2 backend; it has no declaration in its header
ImGuiKey ImGui_ImplSDL2_KeyEventToImGuiKey(SDL_Keycode keycode, SDL_Scancode scancode);

namespace {

using namespace edifon;

SDL_Window* g_window = nullptr;
SDL_GLContext g_gl = nullptr;
bool g_useSoft = false;
app::SoftRenderer g_soft;
int g_wakeFrames = 0;  // frames still to draw before the loop may sleep

float g_captionHeight = 0.0f, g_captionDragLeft = 0.0f, g_captionDragRight = 0.0f;
bool g_captionClicked = false;
bool g_windowActive = true;
float g_frameScale = 1.0f;  // for the width of the resize border
std::vector<std::string> g_droppedFiles;
bool g_closeRequested = false;  // the user asked to close the window: the shell decides (unsaved changes)
bool g_inFrame = false;
std::function<void()> g_modalFrame;  // draws one frame while the system resizes the window and holds the loop

// The last press on the title bar, for a double click: SDL hands such presses to the window manager, and no mouse
// event arrives.
Uint32 g_captionPressTime = 0;
SDL_Point g_captionPress = {-100, -100};
// Where the press on the title bar arrives here (startWindowMove), and the move starts once the mouse has moved.
bool g_ownMove = false;
bool g_captionHeld = false;

// Where the window stands when it is not maximised.
struct Placement {
    int x = 0, y = 0, w = 0, h = 0;
} g_normal;

bool isMaximized() { return g_window != nullptr && (SDL_GetWindowFlags(g_window) & (SDL_WINDOW_MAXIMIZED | SDL_WINDOW_FULLSCREEN_DESKTOP)) != 0; }

void toggleMaximize() {
    if (isMaximized()) SDL_RestoreWindow(g_window);
    else SDL_MaximizeWindow(g_window);
    g_wakeFrames = 3;
}

bool inCaption(const SDL_Point& p) {
    return (float)p.y < g_captionHeight && (float)p.x >= g_captionDragLeft && (float)p.x < g_captionDragRight;
}

bool secondCaptionPress(const SDL_Point& p) {
    return SDL_GetTicks() - g_captionPressTime < 400 && std::abs(p.x - g_captionPress.x) < 5 && std::abs(p.y - g_captionPress.y) < 5;
}

SDL_HitTestResult hitTest(SDL_Window* window, const SDL_Point* p, void*) {
    int w = 0, h = 0;
    SDL_GetWindowSize(window, &w, &h);
    if (!isMaximized()) {
        int border = (int)(5.0f * g_frameScale + 0.5f);
        if (border < 4) border = 4;
        const int corner = border * 3;
        const bool left = p->x < border, right = p->x >= w - border;
        const bool top = p->y < border - 1, bottom = p->y >= h - border;
        const bool nearLeft = p->x < corner, nearRight = p->x >= w - corner, nearTop = p->y < corner, nearBottom = p->y >= h - corner;
        if ((top && nearLeft) || (left && nearTop)) return SDL_HITTEST_RESIZE_TOPLEFT;
        if ((top && nearRight) || (right && nearTop)) return SDL_HITTEST_RESIZE_TOPRIGHT;
        if ((bottom && nearLeft) || (left && nearBottom)) return SDL_HITTEST_RESIZE_BOTTOMLEFT;
        if ((bottom && nearRight) || (right && nearBottom)) return SDL_HITTEST_RESIZE_BOTTOMRIGHT;
        if (left) return SDL_HITTEST_RESIZE_LEFT;
        if (right) return SDL_HITTEST_RESIZE_RIGHT;
        if (top) return SDL_HITTEST_RESIZE_TOP;
        if (bottom) return SDL_HITTEST_RESIZE_BOTTOM;
    }
    // the second press of a double click comes to the loop as an ordinary one, which maximises the window
    if (g_ownMove) return SDL_HITTEST_NORMAL;
    if (inCaption(*p)) return secondCaptionPress(*p) ? SDL_HITTEST_NORMAL : SDL_HITTEST_DRAGGABLE;
    return SDL_HITTEST_NORMAL;
}

void rememberPlacement() {
    if (g_window == nullptr || isMaximized() || (SDL_GetWindowFlags(g_window) & (SDL_WINDOW_MINIMIZED | SDL_WINDOW_HIDDEN)) != 0) return;
    SDL_GetWindowPosition(g_window, &g_normal.x, &g_normal.y);
    SDL_GetWindowSize(g_window, &g_normal.w, &g_normal.h);
}

// A Russian layout (or any that has no Latin letters) gives its own letters as key codes, and Ctrl+Z would be nothing:
// such a key counts as the Latin letter at its place, as Windows has it.
void latinKey(SDL_Keysym* key) {
    const SDL_Scancode s = key->scancode;
    if (key->sym <= 0x7F || (key->sym & SDLK_SCANCODE_MASK) != 0) return;
    if (s >= SDL_SCANCODE_A && s <= SDL_SCANCODE_Z) key->sym = 'a' + (s - SDL_SCANCODE_A);
    else if (s >= SDL_SCANCODE_1 && s <= SDL_SCANCODE_9) key->sym = '1' + (s - SDL_SCANCODE_1);
    else if (s == SDL_SCANCODE_0) key->sym = '0';
    else key->sym = SDLK_UNKNOWN;  // the backend goes by the place then
}

void handleEvent(SDL_Event& e) {
    // SDL reports a second or so of its own housekeeping too; only what a person or the desktop did wakes the drawing
    g_wakeFrames = e.type == SDL_MOUSEMOTION ? 10 : 40;
    switch (e.type) {
        case SDL_QUIT:
            g_closeRequested = true;
            return;
        case SDL_WINDOWEVENT:
            switch (e.window.event) {
                case SDL_WINDOWEVENT_CLOSE: g_closeRequested = true; return;
                case SDL_WINDOWEVENT_FOCUS_GAINED: g_windowActive = true; break;
                case SDL_WINDOWEVENT_FOCUS_LOST: g_windowActive = false; break;
                case SDL_WINDOWEVENT_MOVED:
                case SDL_WINDOWEVENT_SIZE_CHANGED: rememberPlacement(); break;
                case SDL_WINDOWEVENT_HIT_TEST: {
                    SDL_Point p;
                    int x = 0, y = 0;
                    SDL_GetGlobalMouseState(&p.x, &p.y);
                    SDL_GetWindowPosition(g_window, &x, &y);
                    p.x -= x;
                    p.y -= y;
                    if (inCaption(p)) {
                        g_captionClicked = true;
                        g_captionPressTime = SDL_GetTicks();
                        g_captionPress = p;
                    }
                    break;
                }
                default: break;
            }
            break;
        case SDL_MOUSEBUTTONDOWN: {
            const SDL_Point p = {e.button.x, e.button.y};
            if (e.button.button == SDL_BUTTON_LEFT && inCaption(p) && secondCaptionPress(p)) {
                g_captionPress.x = -100;
                g_captionClicked = true;
                g_captionHeld = false;
                toggleMaximize();
                return;
            }
            if (g_ownMove && e.button.button == SDL_BUTTON_LEFT && inCaption(p)) {
                g_captionClicked = true;
                g_captionHeld = true;
                g_captionPressTime = SDL_GetTicks();
                g_captionPress = p;
                return;
            }
            break;
        }
        case SDL_MOUSEBUTTONUP:
            if (e.button.button == SDL_BUTTON_LEFT) g_captionHeld = false;
            break;
        case SDL_MOUSEMOTION:
            if (g_captionHeld && (std::abs(e.motion.x - g_captionPress.x) > 3 || std::abs(e.motion.y - g_captionPress.y) > 3)) {
                g_captionHeld = false;
                g_captionPressTime = 0;
                int x = 0, y = 0;
                SDL_GetWindowPosition(g_window, &x, &y);
                app::startWindowMove(g_window, x + g_captionPress.x, y + g_captionPress.y);
            }
            break;
        case SDL_KEYDOWN:
        case SDL_KEYUP: latinKey(&e.key.keysym); break;
        case SDL_DROPFILE:
            if (e.drop.file != nullptr) {
                g_droppedFiles.push_back(e.drop.file);
                SDL_free(e.drop.file);
            }
            return;
        default: break;
    }
    ImGui_ImplSDL2_ProcessEvent(&e);
}

// A key pressed with Ctrl, Alt or Shift. What follows it waits for the next frame: when a frame takes long, the letting
// go of Ctrl comes in the same batch, and the interface would see the letter without it and miss the shortcut.
bool chordPressed(const SDL_Event& e) {
    if (e.type != SDL_KEYDOWN || e.key.repeat != 0) return false;
    const SDL_Scancode s = e.key.keysym.scancode;
    if (s >= SDL_SCANCODE_LCTRL && s <= SDL_SCANCODE_RGUI) return false;
    return (e.key.keysym.mod & (KMOD_CTRL | KMOD_ALT | KMOD_SHIFT | KMOD_GUI)) != 0;
}

// Handles what has arrived. Also called while a dialog of another program is open: the desktop sees a window that
// answers, and what a person does to it meanwhile is not kept for later.
void pumpBehindDialog() {
    SDL_Event e;
    while (SDL_PollEvent(&e))
        if (e.type == SDL_WINDOWEVENT) ImGui_ImplSDL2_ProcessEvent(&e);
        else if (e.type == SDL_DROPFILE) SDL_free(e.drop.file);
    platform::stallBeat();
}

// On macOS the loop stands still while the window is resized: the frames are drawn from here then.
int SDLCALL whileResizing(void*, SDL_Event* e) {
#if defined(__APPLE__)
    if (e->type == SDL_WINDOWEVENT && e->window.event == SDL_WINDOWEVENT_SIZE_CHANGED && !g_inFrame && g_modalFrame) g_modalFrame();
#else
    (void)e;
#endif
    return 1;
}

SDL_Window* makeWindow(int x, int y, int w, int h, Uint32 more) {
    return SDL_CreateWindow("Edifon", x, y, w, h, SDL_WINDOW_BORDERLESS | SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIDDEN | SDL_WINDOW_ALLOW_HIGHDPI | more);
}

// What was just drawn, as 3 bytes a pixel from the top down.
bool readBackBuffer(std::vector<unsigned char>* rgb, int* width, int* height) {
    int w = 0, h = 0;
    SDL_GL_GetDrawableSize(g_window, &w, &h);
    if (w <= 0 || h <= 0) return false;
    std::vector<unsigned char> up((std::size_t)w * (std::size_t)h * 3);
    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    glReadPixels(0, 0, w, h, GL_RGB, GL_UNSIGNED_BYTE, up.data());
    if (glGetError() != GL_NO_ERROR) return false;
    rgb->resize(up.size());
    const std::size_t row = (std::size_t)w * 3;
    for (int y = 0; y < h; y++) std::copy(up.begin() + (std::ptrdiff_t)((std::size_t)(h - 1 - y) * row), up.begin() + (std::ptrdiff_t)((std::size_t)(h - y) * row), rgb->begin() + (std::ptrdiff_t)((std::size_t)y * row));
    *width = w;
    *height = h;
    return true;
}

bool saveBackBuffer(const std::string& path) {
    if (g_useSoft) return app::writePng(path, g_soft.rgb(), g_soft.width(), g_soft.height());
    std::vector<unsigned char> rgb;
    int w = 0, h = 0;
    return readBackBuffer(&rgb, &w, &h) && app::writePng(path, rgb, w, h);
}

// Shows the software renderer's picture in the window.
void presentSoft() {
    SDL_Surface* target = SDL_GetWindowSurface(g_window);  // made anew by SDL after a change of size
    if (target == nullptr || g_soft.width() <= 0) return;
    SDL_Surface* picture = SDL_CreateRGBSurfaceWithFormatFrom((void*)g_soft.pixels(), g_soft.width(), g_soft.height(), 32, g_soft.width() * 4, SDL_PIXELFORMAT_RGBA32);
    if (picture == nullptr) return;
    SDL_SetSurfaceBlendMode(picture, SDL_BLENDMODE_NONE);
    if (picture->w == target->w && picture->h == target->h) SDL_BlitSurface(picture, nullptr, target, nullptr);
    else SDL_BlitScaled(picture, nullptr, target, nullptr);
    SDL_FreeSurface(picture);
    SDL_UpdateWindowSurface(g_window);
}

void drawPicture(ImDrawData* data, const ImVec4& clear) {
    if (g_useSoft) {
        g_soft.resize((int)data->DisplaySize.x, (int)data->DisplaySize.y);
        g_soft.clear((std::uint8_t)(clear.x * 255.0f), (std::uint8_t)(clear.y * 255.0f), (std::uint8_t)(clear.z * 255.0f));
        g_soft.render(data);
        return;
    }
    glViewport(0, 0, (int)(data->DisplaySize.x * data->FramebufferScale.x), (int)(data->DisplaySize.y * data->FramebufferScale.y));
    glDisable(GL_SCISSOR_TEST);
    glClearColor(clear.x, clear.y, clear.z, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT);
    ImGui_ImplOpenGL2_RenderDrawData(data);
}

void startBackends() {
    if (g_useSoft) {
        ImGui_ImplSDL2_InitForOther(g_window);
        g_soft.init();
    } else {
        ImGui_ImplSDL2_InitForOpenGL(g_window, g_gl);
        ImGui_ImplOpenGL2_Init();
    }
}

void endBackends() {
    if (g_useSoft) g_soft.shutdown();
    else ImGui_ImplOpenGL2_Shutdown();
    ImGui_ImplSDL2_Shutdown();
}

void setMinimumSize(float scale) {
    // 640 by 420 at 100 %, more on a display of a larger scale; never more than the screen has
    SDL_Rect r = {0, 0, 0, 0};
    const int display = SDL_GetWindowDisplayIndex(g_window);
    int w = (int)(640.0f * scale), h = (int)(420.0f * scale);
    if (SDL_GetDisplayUsableBounds(display < 0 ? 0 : display, &r) == 0 && r.w > 0 && r.h > 0) {
        if (w > r.w) w = r.w;
        if (h > r.h) h = r.h;
    }
    SDL_SetWindowMinimumSize(g_window, w, h);
}

// The part of a saved window that is still on a screen decides whether it is put back there.
bool onSomeScreen(int x, int y, int w, int h) {
    const SDL_Rect window = {x, y, w, h};
    for (int i = 0; i < SDL_GetNumVideoDisplays(); i++) {
        SDL_Rect r, both;
        if (SDL_GetDisplayBounds(i, &r) == 0 && SDL_IntersectRect(&window, &r, &both) && both.w >= 60 && both.h >= 30) return true;
    }
    return false;
}

// A dialog in the program's own window, for a system without a program that shows them. It has a Dear ImGui context
// of its own: the call comes from the middle of a frame.
bool ownDialog(const platform::DialogRequest& request, std::vector<std::string>* paths) {
    ImGuiContext* outer = ImGui::GetCurrentContext();
    const ImGuiStyle style = ImGui::GetStyle();
    const ui::Fonts fonts = ui::theme().f;
    ImGuiContext* inner = ImGui::CreateContext();
    ImGui::SetCurrentContext(inner);
    ImGui::GetIO().IniFilename = nullptr;
    ImGui::GetIO().ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
    app::SoftRenderer outerSoft;
    if (g_useSoft) std::swap(g_soft, outerSoft);
    startBackends();
    ImGui::GetStyle() = style;
    ui::reloadFonts();
    app::FileChooser chooser(request);
    const std::function<void()> modal = g_modalFrame;
    g_modalFrame = nullptr;
    bool open = true;
    while (open) {
        SDL_Event e;
        if (SDL_WaitEventTimeout(&e, 30)) {
            do {
                if (e.type == SDL_QUIT || (e.type == SDL_WINDOWEVENT && e.window.event == SDL_WINDOWEVENT_CLOSE)) open = false;
                else if (e.type == SDL_DROPFILE) SDL_free(e.drop.file);
                else {
                    if (e.type == SDL_KEYDOWN || e.type == SDL_KEYUP) latinKey(&e.key.keysym);
                    ImGui_ImplSDL2_ProcessEvent(&e);
                }
            } while (SDL_PollEvent(&e));
        }
        platform::stallBeat();
        if (!g_useSoft) ImGui_ImplOpenGL2_NewFrame();
        ImGui_ImplSDL2_NewFrame();
        ImGui::NewFrame();
        if (!chooser.frame()) open = false;
        ImGui::Render();
        drawPicture(ImGui::GetDrawData(), ImGui::ColorConvertU32ToFloat4(ui::theme().c.workspace));
        if (g_useSoft) presentSoft();
        else SDL_GL_SwapWindow(g_window);
    }
    endBackends();
    ImGui::DestroyContext(inner);
    if (g_useSoft) std::swap(g_soft, outerSoft);
    ImGui::SetCurrentContext(outer);
    ui::theme().f = fonts;
    // the buttons and keys that were let go while the dialog was open
    ImGui::GetIO().ClearInputKeys();
    ImGui::GetIO().ClearInputMouse();
    g_modalFrame = modal;
    g_wakeFrames = 3;
    if (chooser.accepted()) *paths = chooser.paths();
    return chooser.accepted();
}

}  // namespace

namespace edifon::app {

void frameSetCaption(float height, float dragLeft, float dragRight) {
    g_captionHeight = height;
    g_captionDragLeft = dragLeft;
    g_captionDragRight = dragRight;
}
void frameMinimize() { SDL_MinimizeWindow(g_window); }
void frameToggleMaximize() { toggleMaximize(); }
void frameClose() {
    g_closeRequested = true;
    g_wakeFrames = 3;
}
void frameSetTitle(const std::string& title) {
    static std::string shown = "Edifon";
    if (title == shown || g_window == nullptr) return;
    shown = title;
    SDL_SetWindowTitle(g_window, title.c_str());
}
bool frameIsMaximized() { return isMaximized(); }
bool frameIsActive() { return g_windowActive; }
bool frameTakeCaptionClick() {
    const bool was = g_captionClicked;
    g_captionClicked = false;
    return was;
}
void* frameNativeWindow() { return g_window; }
bool frameIsVisible() { return g_window != nullptr && (SDL_GetWindowFlags(g_window) & SDL_WINDOW_SHOWN) != 0; }
int frameKeyAt(unsigned scanCode) {
    // the places of the PC keyboard in the order of their codes, from 0x02
    static const SDL_Scancode places[] = {
        SDL_SCANCODE_1, SDL_SCANCODE_2, SDL_SCANCODE_3, SDL_SCANCODE_4, SDL_SCANCODE_5, SDL_SCANCODE_6, SDL_SCANCODE_7, SDL_SCANCODE_8,
        SDL_SCANCODE_9, SDL_SCANCODE_0, SDL_SCANCODE_MINUS, SDL_SCANCODE_EQUALS, SDL_SCANCODE_BACKSPACE, SDL_SCANCODE_TAB,
        SDL_SCANCODE_Q, SDL_SCANCODE_W, SDL_SCANCODE_E, SDL_SCANCODE_R, SDL_SCANCODE_T, SDL_SCANCODE_Y, SDL_SCANCODE_U, SDL_SCANCODE_I,
        SDL_SCANCODE_O, SDL_SCANCODE_P, SDL_SCANCODE_LEFTBRACKET, SDL_SCANCODE_RIGHTBRACKET, SDL_SCANCODE_RETURN, SDL_SCANCODE_LCTRL,
        SDL_SCANCODE_A, SDL_SCANCODE_S, SDL_SCANCODE_D, SDL_SCANCODE_F, SDL_SCANCODE_G, SDL_SCANCODE_H, SDL_SCANCODE_J, SDL_SCANCODE_K,
        SDL_SCANCODE_L, SDL_SCANCODE_SEMICOLON, SDL_SCANCODE_APOSTROPHE, SDL_SCANCODE_GRAVE, SDL_SCANCODE_LSHIFT, SDL_SCANCODE_BACKSLASH,
        SDL_SCANCODE_Z, SDL_SCANCODE_X, SDL_SCANCODE_C, SDL_SCANCODE_V, SDL_SCANCODE_B, SDL_SCANCODE_N, SDL_SCANCODE_M, SDL_SCANCODE_COMMA,
        SDL_SCANCODE_PERIOD, SDL_SCANCODE_SLASH,
    };
    SDL_Keysym key;
    SDL_zero(key);
    if (scanCode == 0x56) key.scancode = SDL_SCANCODE_NONUSBACKSLASH;
    else if (scanCode >= 2 && scanCode - 2 < sizeof places / sizeof places[0]) key.scancode = places[scanCode - 2];
    else return ImGuiKey_None;
    key.sym = SDL_GetKeyFromScancode(key.scancode);
    latinKey(&key);
    return (int)ImGui_ImplSDL2_KeyEventToImGuiKey(key.sym, key.scancode);
}
bool frameTakeCloseRequest() {
    const bool was = g_closeRequested;
    g_closeRequested = false;
    return was;
}
std::vector<std::string> frameTakeDroppedFiles() {
    std::vector<std::string> files;
    files.swap(g_droppedFiles);
    return files;
}

}  // namespace edifon::app

int main(int argc, char** argv) {
    const app::RunOptions options = app::parseRunOptions(platform::programArguments(argc, argv));
    const bool shot = !options.shotPath.empty();
    // A run that only takes pictures or plays back a script neither reads nor writes the user's settings.
    const bool automated = shot || !options.script.empty() || options.hidden;
    const std::string data = platform::appDataDir();
    if (automated) platform::noErrorDialogs();
    if (options.hidden) platform::refuseDialogs(true);
    else {
        platform::installCrashHandler(platform::join(data.empty() ? platform::tempDir() : data, data.empty() ? "edifon-crashes" : "crashes"), core::versionString());
        platform::setCrashHook(app::writeRecoveryNow);
    }
    static platform::InstanceLock singleCopy;
    if (!automated && !options.newInstance && !singleCopy.claim("Local\\Edifon.Workstation")) {
        // Another copy runs: it opens the file. Should it not answer (still starting, or hung), this one runs.
        const std::string open = options.openPath.empty() ? std::string() : platform::absolutePath(options.openPath);
        if (platform::forwardToInstance("Local\\Edifon.Workstation", open, 5000)) return 0;
    }
    app::Settings& settings = app::settings();
    std::string settingsFile;
    if (!automated) settingsFile = app::loadSettings();

    SDL_SetHint("SDL_VIDEO_X11_WMCLASS", "edifon");  // the name of the .desktop file
    SDL_SetHint("SDL_APP_NAME", "Edifon");
    SDL_SetHint("SDL_IME_SHOW_UI", "1");
    SDL_SetHint("SDL_MOUSE_FOCUS_CLICKTHROUGH", "1");
    SDL_SetHint("SDL_VIDEO_X11_NET_WM_BYPASS_COMPOSITOR", "0");  // an editor is no game: the desktop's effects stay on
    SDL_SetHint("SDL_VIDEO_ALLOW_SCREENSAVER", "1");
    SDL_SetHint("SDL_NO_SIGNAL_HANDLERS", "0");
    if (SDL_Init(SDL_INIT_VIDEO) != 0) {
        const std::string why = SDL_GetError();
        // an unattended run needs no display
        if (!automated || SDL_setenv("SDL_VIDEODRIVER", "dummy", 1) != 0 || SDL_Init(SDL_INIT_VIDEO) != 0) {
            std::fprintf(stderr, "edifon: there is no display to open a window on: %s\n", why.c_str());
            return 1;
        }
    }
    const char* driver = SDL_GetCurrentVideoDriver();
    const bool noDisplay = driver != nullptr && std::string(driver) == "dummy";

    float scale = options.scale > 0.0f ? options.scale : app::desktopScale();
    int x = SDL_WINDOWPOS_CENTERED, y = SDL_WINDOWPOS_CENTERED, w = (int)(1280.0f * scale), h = (int)(800.0f * scale);
    bool maximized = false;
    if (options.width > 0 && options.height > 0) {
        w = options.width;
        h = options.height;
        x = y = 40;
    } else {
        SDL_Rect usable;
        if (SDL_GetDisplayUsableBounds(0, &usable) == 0 && usable.w > 200 && usable.h > 200) {
            if (w > usable.w * 9 / 10) w = usable.w * 9 / 10;
            if (h > usable.h * 9 / 10) h = usable.h * 9 / 10;
        }
        if (settings.windowWidth >= 640 && settings.windowHeight >= 420 &&
            onSomeScreen(settings.windowX, settings.windowY, settings.windowWidth, settings.windowHeight)) {
            x = settings.windowX;
            y = settings.windowY;
            w = settings.windowWidth;
            h = settings.windowHeight;
        }
        maximized = settings.windowMaximized;
    }

    g_useSoft = options.software || noDisplay;
    if (!g_useSoft) {
        SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);
        SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE, 0);
        SDL_GL_SetAttribute(SDL_GL_STENCIL_SIZE, 0);
        g_window = makeWindow(x, y, w, h, SDL_WINDOW_OPENGL);
        if (g_window != nullptr) g_gl = SDL_GL_CreateContext(g_window);
        if (g_gl == nullptr) {
            std::fprintf(stderr, "edifon: OpenGL could not be started (%s); drawing with the software renderer\n", SDL_GetError());
            if (g_window != nullptr) SDL_DestroyWindow(g_window);
            g_window = nullptr;
            g_useSoft = true;
        } else {
            SDL_GL_MakeCurrent(g_window, g_gl);
            SDL_GL_SetSwapInterval(automated ? 0 : 1);
        }
    }
    if (g_window == nullptr) g_window = makeWindow(x, y, w, h, 0);
    if (g_window == nullptr) {
        std::fprintf(stderr, "edifon: the window could not be made: %s\n", SDL_GetError());
        return 1;
    }
    g_normal.x = x;
    g_normal.y = y;
    g_normal.w = w;
    g_normal.h = h;
    app::setWindowIcon(g_window);
    g_ownMove = app::canStartWindowMove(g_window);
    SDL_SetWindowHitTest(g_window, hitTest, nullptr);
    SDL_EventState(SDL_DROPFILE, SDL_ENABLE);
    setMinimumSize(options.width > 0 ? 0.25f : scale);
    if (!options.hidden && !(automated && g_useSoft)) {
        SDL_ShowWindow(g_window);
        if (maximized) SDL_MaximizeWindow(g_window);
    }

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard | ImGuiConfigFlags_DockingEnable;
    io.ConfigWindowsMoveFromTitleBarOnly = true;
    io.ConfigDockingWithShift = false;
    io.IniFilename = nullptr;
    startBackends();
    if (!options.layoutFile.empty()) app::shellLoadLayout(options.layoutFile);
    else if (!automated && !settingsFile.empty()) app::shellLoadLayout(platform::join(platform::dirName(settingsFile), "edifon-layout.ini"));

    if (!options.language.empty()) settings.language = options.language;
    ui::setLanguage(settings.language.c_str());
    ui::requestLook(app::lookOf(options, settings.look));
    ui::applyPendingLook(scale);
    if (!automated) {
        platform::setDialogPump(pumpBehindDialog);
        platform::setDialogFallback(ownDialog);
    }

    const app::ShellOptions shell = app::shellOptionsOf(options, automated);
    const std::int64_t idleStart = platform::monotonicMicros();
    int idleFrames = 0;
    app::ScriptState script;
    script.titleBar = [](bool twice) {
        g_captionClicked = true;
        if (twice) toggleMaximize();
    };
    if (!options.script.empty()) {
        script.lines = app::loadScript(options.script);
        script.active = true;
        ui::scriptItemsEnable(true);
    }
    int frame = 0;
    bool done = false;
    bool failed = false;
    g_wakeFrames = 3;
    std::int64_t lastPresent = platform::monotonicMicros();
    auto drawFrame = [&]() {
        g_inFrame = true;
        ui::applyPendingLook(scale);  // a look chosen in the menu
        g_frameScale = ui::theme().scale;
        if (options.haveMouse) io.AddMousePosEvent(options.mouseX, options.mouseY);
        if (script.active) {
            ui::scriptItemsNewFrame();
            app::scriptFrame(script, frame, io);
        }
        if (!g_useSoft) ImGui_ImplOpenGL2_NewFrame();
        ImGui_ImplSDL2_NewFrame();
        if (script.active) io.DeltaTime = 1.0f / 60.0f;  // a script's frames are a steady sixtieth of a second apart
        if (options.haveMouse) io.MousePos = ImVec2(options.mouseX, options.mouseY);
        ImGui::NewFrame();
        ui::hintsNewFrame();
        if (!app::shellFrame(shell, (double)io.DeltaTime)) done = true;
        if (app::shellWantsFrames()) g_wakeFrames = 2;
        ImGui::EndFrame();
        app::shellSaveLayout(false);

        const ImVec4 clear = ImGui::ColorConvertU32ToFloat4(ui::theme().c.workspace);
        const bool lastFrame = shot && frame + 1 >= options.frames;
        ImGui::Render();
        ImDrawData* draw = ImGui::GetDrawData();
        // an unattended run rasterises only the frames that are saved; the others still answer the texture requests
        if (g_useSoft && automated && script.shots.empty() && !lastFrame) g_soft.updateTextures(draw, true);
        else drawPicture(draw, clear);
        for (const std::string& name : script.shots) saveBackBuffer(name);
        if (script.quit) done = true;
        frame++;
        if (shot && frame >= options.frames) {
            failed = !saveBackBuffer(options.shotPath);
            done = true;
        }
        if (!g_useSoft) SDL_GL_SwapWindow(g_window);
        else if (!automated) presentSoft();
        g_inFrame = false;
    };
    if (!automated) {
        g_modalFrame = drawFrame;
        SDL_AddEventWatch(whileResizing, nullptr);
        if (!data.empty()) platform::watchStalls(g_window, platform::join(data, "crashes"), core::versionString());
    }
    while (!done) {
        platform::stallBeat();
        SDL_Event e;
        bool chord = false;
        // Sleep while nothing happens: wake for input, and a few times a second for blinking carets and timers.
        if (g_wakeFrames <= 0 && !shot && !script.active && SDL_WaitEventTimeout(&e, 250)) {
            handleEvent(e);
            chord = chordPressed(e);
        }
        while (!chord && SDL_PollEvent(&e)) {
            handleEvent(e);
            chord = chordPressed(e);
        }
        std::string path;
        if (singleCopy.held() && platform::takeForwardedPath(&path)) {
            if (!path.empty()) app::requestOpenForwarded(path);
            if ((SDL_GetWindowFlags(g_window) & SDL_WINDOW_MINIMIZED) != 0) SDL_RestoreWindow(g_window);
            SDL_RaiseWindow(g_window);
            g_wakeFrames = 3;
        }
        drawFrame();
        // A minimised window or a driver that ignores the interval does not wait for the display, and while something
        // plays the loop would take a whole core: such frames are held to about 125 a second. A window nobody can see
        // needs no more than ten.
        if (!shot && !script.active) {
            const bool unseen = (SDL_GetWindowFlags(g_window) & (SDL_WINDOW_MINIMIZED | SDL_WINDOW_HIDDEN)) != 0 && !options.hidden;
            const std::int64_t left = (unseen ? 100000 : 8000) - (platform::monotonicMicros() - lastPresent);
            if (left > 1000) platform::sleepMs((unsigned)(left / 1000));
            lastPresent = platform::monotonicMicros();
        }
        if (g_wakeFrames > 0) g_wakeFrames--;
        if (options.idleSeconds > 0.0) {
            idleFrames++;
            if ((double)(platform::monotonicMicros() - idleStart) > options.idleSeconds * 1e6) {
                std::fprintf(stderr, "frames %d in %.1f s\n", idleFrames, options.idleSeconds);
                done = true;
            }
        }
    }

    g_modalFrame = nullptr;
    platform::stopWatchingStalls();
    if (!automated) {
        settings.windowMaximized = isMaximized();
        rememberPlacement();
        settings.windowX = g_normal.x;
        settings.windowY = g_normal.y;
        settings.windowWidth = g_normal.w;
        settings.windowHeight = g_normal.h;
        settings.look = ui::look();
        settings.language = ui::language();
        app::shellStoreSettings();
        app::saveSettings();
    }
    app::shellSaveLayout(true);
    endBackends();
    ImGui::DestroyContext();
    if (g_gl != nullptr) SDL_GL_DeleteContext(g_gl);
    SDL_DestroyWindow(g_window);
    g_window = nullptr;
    app::shellShutdown();
    SDL_Quit();
    return failed ? 2 : 0;
}
