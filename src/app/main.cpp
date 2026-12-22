// Edifon: program entry, the main window, the Direct3D 9 device and the frame loop.
//
// The command line is described in run_options.h.
//
// One running copy: a normal start claims a named mutex. When another copy holds it, the file of the command line
// (or nothing, which only brings that copy to the front) goes to its window with WM_COPYDATA and this copy ends;
// the running copy opens it through requestOpen, so it asks about unsaved changes as File, Open does. Hidden and
// scripted runs never take part.
#include <windows.h>

#include <d3d9.h>
#include <shellapi.h>

#include <cstdio>
#include <cstdlib>
#include <cwchar>
#include <functional>
#include <string>
#include <vector>

#include "app/files.h"
#include "app/recovery.h"
#include "app/run_options.h"
#include "app/script_run.h"
#include "core/version.h"
#include "app/settings.h"
#include "app/shell.h"
#include "app/soft_render.h"
#include "imgui.h"
#include "imgui_impl_dx9.h"
#include "imgui_impl_win32.h"
#include "platform/arguments.h"
#include "platform/crash.h"
#include "platform/file.h"
#include "platform/stall.h"
#include "platform/dialogs.h"
#include "platform/instance.h"
#include "platform/path.h"
#include "platform/time.h"
#include "platform/win32_util.h"
#include "ui/i18n.h"
#include "ui/script_items.h"
#include "ui/theme.h"
#include "ui/widgets.h"

extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam);

namespace {

IDirect3D9* g_d3d = nullptr;
IDirect3DDevice9* g_device = nullptr;
D3DPRESENT_PARAMETERS g_present;
bool g_deviceLost = false;
bool g_useSoft = false;  // an unattended run without a Direct3D device draws with the software renderer
edifon::app::SoftRenderer g_soft;
UINT g_resizeWidth = 0, g_resizeHeight = 0;
float g_pendingDpiScale = 0.0f;
int g_wakeFrames = 0;  // frames still to draw before the loop may sleep

// The window has no system frame: the whole of it is client area, and the title bar is drawn by the interface.
HWND g_hwnd = nullptr;
float g_captionHeight = 0.0f, g_captionDragLeft = 0.0f, g_captionDragRight = 0.0f;
bool g_captionClicked = false;
bool g_windowActive = true;
float g_frameScale = 1.0f;  // for the width of the resize border
std::vector<std::string> g_droppedFiles;
const UINT_PTR kModalTimer = 1;
bool g_inFrame = false;               // a frame is being drawn: a window message it causes must not start another
std::function<void()> g_modalFrame;   // draws one frame from inside Windows' own message loops
bool g_closeRequested = false;  // the user asked to close the window: the shell decides (unsaved changes)

// The last CreateDevice result, for the message when the device cannot be made.
HRESULT g_createResult = S_OK;

bool createDevice(HWND hwnd) {
    g_d3d = Direct3DCreate9(D3D_SDK_VERSION);
    g_createResult = E_FAIL;
    if (g_d3d == nullptr) return false;
    ZeroMemory(&g_present, sizeof g_present);
    g_present.Windowed = TRUE;
    g_present.SwapEffect = D3DSWAPEFFECT_DISCARD;
    g_present.BackBufferFormat = D3DFMT_UNKNOWN;
    g_present.EnableAutoDepthStencil = FALSE;
    g_present.PresentationInterval = D3DPRESENT_INTERVAL_ONE;
    // FPU_PRESERVE: Direct3D must not switch this thread to single precision behind our back
    const DWORD common = D3DCREATE_FPU_PRESERVE;
    if (g_d3d->CreateDevice(D3DADAPTER_DEFAULT, D3DDEVTYPE_HAL, hwnd, common | D3DCREATE_HARDWARE_VERTEXPROCESSING, &g_present, &g_device) >= 0) return true;
    g_createResult = g_d3d->CreateDevice(D3DADAPTER_DEFAULT, D3DDEVTYPE_HAL, hwnd, common | D3DCREATE_SOFTWARE_VERTEXPROCESSING, &g_present, &g_device);
    return g_createResult >= 0;
}

void destroyDevice() {
    if (g_device != nullptr) { g_device->Release(); g_device = nullptr; }
    if (g_d3d != nullptr) { g_d3d->Release(); g_d3d = nullptr; }
}

// Gives the device the window's size again. A reset fails while the device is lost (a locked screen, a remote session
// taking over): recoverDevice tries again.
void resetDevice() {
    ImGui_ImplDX9_InvalidateDeviceObjects();
    g_deviceLost = FAILED(g_device->Reset(&g_present));
    if (!g_deviceLost) ImGui_ImplDX9_CreateDeviceObjects();
}

// From here on the frames are drawn in memory, and shown with GDI where there is somebody to see them. The textures
// of the device are made again.
void switchToSoftware() {
    ImGui_ImplDX9_Shutdown();
    destroyDevice();
    g_soft.init();
    g_useSoft = true;
    g_deviceLost = false;
}

int g_failedResets = 0;

// A lost device: waits for it, resets it, and makes a new one when it cannot be reset (a driver that was updated or
// restarted, a graphics card that went away). Without any device the software renderer takes over. True when frames
// can be drawn.
bool recoverDevice(HWND hwnd) {
    const HRESULT hr = g_device->TestCooperativeLevel();
    if (hr == D3DERR_DEVICELOST) return false;  // still away
    if (hr == D3DERR_DEVICENOTRESET || hr == D3D_OK) {
        resetDevice();
        if (!g_deviceLost) {
            g_failedResets = 0;
            return true;
        }
        if (++g_failedResets < 20) return false;
    }
    g_failedResets = 0;
    const D3DPRESENT_PARAMETERS size = g_present;
    ImGui_ImplDX9_Shutdown();
    destroyDevice();
    if (createDevice(hwnd)) {
        ImGui_ImplDX9_Init(g_device);
        g_deviceLost = false;
        if (size.BackBufferWidth != 0) g_present = size;
        return true;
    }
    destroyDevice();
    g_soft.init();
    g_useSoft = true;
    g_deviceLost = false;
    return true;
}

// Shows the software renderer's picture in the window.
void presentSoft(HWND hwnd) {
    const int w = g_soft.width(), h = g_soft.height();
    if (w <= 0 || h <= 0) return;
    struct { BITMAPINFOHEADER head; DWORD masks[3]; } info;
    ZeroMemory(&info, sizeof info);
    info.head.biSize = sizeof info.head;
    info.head.biWidth = w;
    info.head.biHeight = -h;  // from the top down
    info.head.biPlanes = 1;
    info.head.biBitCount = 32;
    info.head.biCompression = BI_BITFIELDS;
    info.masks[0] = 0x000000FF;  // red first in memory
    info.masks[1] = 0x0000FF00;
    info.masks[2] = 0x00FF0000;
    HDC dc = GetDC(hwnd);
    if (dc == nullptr) return;
    SetDIBitsToDevice(dc, 0, 0, (DWORD)w, (DWORD)h, 0, 0, 0, (UINT)h, g_soft.pixels(), (const BITMAPINFO*)&info, DIB_RGB_COLORS);
    ReleaseDC(hwnd, dc);
}

// What was just drawn (the back buffer) as 3 bytes a pixel, or nothing.
bool readBackBuffer(std::vector<unsigned char>* rgb, int* width, int* height) {
    if (g_device == nullptr) return false;
    IDirect3DSurface9* back = nullptr;
    if (g_device->GetBackBuffer(0, 0, D3DBACKBUFFER_TYPE_MONO, &back) < 0) return false;
    D3DSURFACE_DESC desc;
    back->GetDesc(&desc);
    IDirect3DSurface9* copy = nullptr;
    bool ok = false;
    if (g_device->CreateOffscreenPlainSurface(desc.Width, desc.Height, desc.Format, D3DPOOL_SYSTEMMEM, &copy, nullptr) >= 0) {
        D3DLOCKED_RECT lr;
        // The windowed back buffer takes the desktop's format: 32 bits a pixel as a rule, but 16 on a 16-bit desktop
        // (XP's Remote Desktop), where reading 4 bytes a pixel ran past the end of each row and of the surface.
        const bool fourBytes = desc.Format == D3DFMT_X8R8G8B8 || desc.Format == D3DFMT_A8R8G8B8;
        const bool sixteen = desc.Format == D3DFMT_R5G6B5 || desc.Format == D3DFMT_X1R5G5B5 || desc.Format == D3DFMT_A1R5G5B5;
        if ((fourBytes || sixteen) && g_device->GetRenderTargetData(back, copy) >= 0 && copy->LockRect(&lr, nullptr, D3DLOCK_READONLY) >= 0) {
            const UINT bytesPerPixel = fourBytes ? 4 : 2;
            if ((UINT)lr.Pitch < desc.Width * bytesPerPixel) {
                copy->UnlockRect();
                copy->Release();
                back->Release();
                return false;
            }
            rgb->assign((size_t)desc.Width * desc.Height * 3, 0);
            for (UINT y = 0; y < desc.Height; y++) {
                const unsigned char* src = (const unsigned char*)lr.pBits + (size_t)y * lr.Pitch;
                unsigned char* dst = &(*rgb)[(size_t)y * desc.Width * 3];
                for (UINT x = 0; x < desc.Width; x++) {
                    if (fourBytes) {  // X8R8G8B8 is B, G, R, X in memory
                        dst[x * 3 + 0] = src[x * 4 + 2];
                        dst[x * 3 + 1] = src[x * 4 + 1];
                        dst[x * 3 + 2] = src[x * 4 + 0];
                    } else {  // 5-6-5 or 1-5-5-5, little-endian
                        const unsigned v = src[x * 2] | src[x * 2 + 1] << 8;
                        const bool r565 = desc.Format == D3DFMT_R5G6B5;
                        const unsigned r = r565 ? (v >> 11) & 31 : (v >> 10) & 31;
                        const unsigned g = r565 ? (v >> 5) & 63 : (v >> 5) & 31;
                        const unsigned b = v & 31;
                        dst[x * 3 + 0] = (unsigned char)(r * 255 / 31);
                        dst[x * 3 + 1] = (unsigned char)(r565 ? g * 255 / 63 : g * 255 / 31);
                        dst[x * 3 + 2] = (unsigned char)(b * 255 / 31);
                    }
                }
            }
            copy->UnlockRect();
            *width = (int)desc.Width;
            *height = (int)desc.Height;
            ok = true;
        }
        copy->Release();
    }
    back->Release();
    return ok;
}

// Saves what was just drawn as a PNG: the back buffer, or the software renderer's picture.
bool saveBackBuffer(const std::string& path) {
    if (g_useSoft) return edifon::app::writePng(path, g_soft.rgb(), g_soft.width(), g_soft.height());
    std::vector<unsigned char> rgb;
    int w = 0, h = 0;
    return readBackBuffer(&rgb, &w, &h) && edifon::app::writePng(path, rgb, w, h);
}

// Draws the frame again with the software renderer beside the Direct3D picture just drawn, saves both in the folder
// and says how far they are apart, per colour channel.
void compareRenderers(const std::string& folder, ImDrawData* data, const ImVec4& clear) {
    std::vector<unsigned char> direct;
    int w = 0, h = 0;
    if (!readBackBuffer(&direct, &w, &h)) {
        std::fprintf(stderr, "edifon: compare-renderers: the Direct3D picture could not be read\n");
        return;
    }
    g_soft.resize(w, h);
    g_soft.clear((std::uint8_t)(clear.x * 255.0f), (std::uint8_t)(clear.y * 255.0f), (std::uint8_t)(clear.z * 255.0f));
    g_soft.draw(data);
    const std::vector<unsigned char> soft = g_soft.rgb();
    std::string error;
    edifon::platform::makeDirs(folder, &error);  // what fails shows as the pictures that cannot be written
    edifon::app::writePng(edifon::platform::join(folder, "direct3d.png"), direct, w, h);
    edifon::app::writePng(edifon::platform::join(folder, "software.png"), soft, w, h);
    long long sum[3] = {0, 0, 0};
    int worst[3] = {0, 0, 0};
    const size_t pixels = (size_t)w * (size_t)h;
    for (size_t i = 0; i < pixels; i++)
        for (int c = 0; c < 3; c++) {
            const int d = std::abs((int)direct[i * 3 + c] - (int)soft[i * 3 + c]);
            sum[c] += d;
            if (d > worst[c]) worst[c] = d;
        }
    std::printf("compare-renderers: %dx%d, largest difference r %d g %d b %d, mean r %.3f g %.3f b %.3f\n", w, h, worst[0], worst[1], worst[2],
                pixels ? (double)sum[0] / (double)pixels : 0.0, pixels ? (double)sum[1] / (double)pixels : 0.0, pixels ? (double)sum[2] / (double)pixels : 0.0);
    std::fflush(stdout);
}

// A maximised window that covers the whole monitor leaves an auto-hide taskbar no pixel to wake up on, so it could
// never be shown again. When the work area is the whole monitor, give back one pixel on the edge where such a bar
// lives.
void leaveRoomForAutoHideBar(HMONITOR monitor, const MONITORINFO& mi, RECT* r) {
    if (!EqualRect(&mi.rcWork, &mi.rcMonitor)) return;
    APPBARDATA state;
    ZeroMemory(&state, sizeof state);
    state.cbSize = sizeof state;
    if ((SHAppBarMessage(ABM_GETSTATE, &state) & ABS_AUTOHIDE) == 0) return;
    const UINT kGetAutoHideBarEx = 0x0000000B;  // ABM_GETAUTOHIDEBAREX, Windows 8 and later; older ones answer null
    const UINT edges[4] = {ABE_BOTTOM, ABE_TOP, ABE_LEFT, ABE_RIGHT};
    for (UINT edge : edges) {
        APPBARDATA q;
        ZeroMemory(&q, sizeof q);
        q.cbSize = sizeof q;
        q.uEdge = edge;
        q.rc = mi.rcMonitor;
        HWND bar = (HWND)SHAppBarMessage(kGetAutoHideBarEx, &q);
        if (bar == nullptr) bar = (HWND)SHAppBarMessage(ABM_GETAUTOHIDEBAR, &q);  // the primary monitor's only
        if (bar == nullptr || MonitorFromWindow(bar, MONITOR_DEFAULTTONEAREST) != monitor) continue;
        if (edge == ABE_BOTTOM) r->bottom -= 1;
        else if (edge == ABE_TOP) r->top += 1;
        else if (edge == ABE_LEFT) r->left += 1;
        else r->right -= 1;
        return;
    }
}

LRESULT hitTest(HWND hwnd, LPARAM lParam) {
    POINT pt = {(int)(short)LOWORD(lParam), (int)(short)HIWORD(lParam)};
    ScreenToClient(hwnd, &pt);
    RECT rc;
    GetClientRect(hwnd, &rc);
    if (!IsZoomed(hwnd)) {
        int border = (int)(5.0f * g_frameScale + 0.5f);
        if (border < 4) border = 4;
        const int corner = border * 3;
        const bool left = pt.x < border, right = pt.x >= rc.right - border;
        const bool top = pt.y < border - 1, bottom = pt.y >= rc.bottom - border;
        if (top && (pt.x < corner)) return HTTOPLEFT;
        if (top && (pt.x >= rc.right - corner)) return HTTOPRIGHT;
        if (bottom && (pt.x < corner)) return HTBOTTOMLEFT;
        if (bottom && (pt.x >= rc.right - corner)) return HTBOTTOMRIGHT;
        if (left && pt.y < corner) return HTTOPLEFT;
        if (right && pt.y < corner) return HTTOPRIGHT;
        if (left && pt.y >= rc.bottom - corner) return HTBOTTOMLEFT;
        if (right && pt.y >= rc.bottom - corner) return HTBOTTOMRIGHT;
        if (left) return HTLEFT;
        if (right) return HTRIGHT;
        if (top) return HTTOP;
        if (bottom) return HTBOTTOM;
    }
    if ((float)pt.y < g_captionHeight && (float)pt.x >= g_captionDragLeft && (float)pt.x < g_captionDragRight) return HTCAPTION;
    return HTCLIENT;
}

LRESULT WINAPI wndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    // The frame comes first: Dear ImGui must not take a click that grabs the title bar or a border.
    switch (msg) {
        case WM_NCCALCSIZE:
            if (wParam == TRUE) {
                // The whole window is client area. A maximised window hangs over the screen's edges by the width of
                // the frame it would have had: keep it to the work area instead.
                if (IsZoomed(hwnd)) {
                    NCCALCSIZE_PARAMS* p = (NCCALCSIZE_PARAMS*)lParam;
                    MONITORINFO mi;
                    ZeroMemory(&mi, sizeof mi);
                    mi.cbSize = sizeof mi;
                    const HMONITOR monitor = MonitorFromWindow(hwnd, MONITOR_DEFAULTTONEAREST);
                    if (GetMonitorInfoW(monitor, &mi)) {
                        p->rgrc[0] = mi.rcWork;
                        leaveRoomForAutoHideBar(monitor, mi, &p->rgrc[0]);
                    }
                }
                return 0;
            }
            break;
        case WM_NCHITTEST:
            return hitTest(hwnd, lParam);
        case WM_NCACTIVATE:
            g_windowActive = wParam != FALSE;
            g_wakeFrames = 3;
            return DefWindowProcW(hwnd, msg, wParam, -1);  // -1: do not repaint a frame that is not there
        case WM_SETTEXT: {
            // without themes the system draws its own title bar over the window here, unless it takes it for hidden
            const LONG style = GetWindowLongW(hwnd, GWL_STYLE);
            if ((style & WS_VISIBLE) != 0) SetWindowLongW(hwnd, GWL_STYLE, style & ~WS_VISIBLE);
            const LRESULT r = DefWindowProcW(hwnd, msg, wParam, lParam);
            if ((style & WS_VISIBLE) != 0) SetWindowLongW(hwnd, GWL_STYLE, style);
            return r;
        }
        case WM_NCLBUTTONDOWN:
            if (wParam == HTCAPTION) g_captionClicked = true;
            break;
        case WM_CLOSE:
            g_closeRequested = true;
            g_wakeFrames = 3;
            return 0;
        case WM_COPYDATA: {
            // a file opened while this copy runs (from Explorer, say): open it as File, Open would
            std::string path;
            if (!edifon::platform::readForwardedPath((const void*)lParam, &path)) break;
            if (!path.empty()) edifon::app::requestOpenForwarded(path);  // checked off this thread: a share may not answer
            if (IsIconic(hwnd)) ShowWindow(hwnd, SW_RESTORE);
            SetForegroundWindow(hwnd);
            g_wakeFrames = 3;
            return TRUE;
        }
        case WM_DROPFILES: {
            HDROP drop = (HDROP)wParam;
            const UINT count = DragQueryFileW(drop, 0xFFFFFFFF, nullptr, 0);
            for (UINT i = 0; i < count; i++) {
                const UINT len = DragQueryFileW(drop, i, nullptr, 0);
                std::wstring path(len + 1, L'\0');
                DragQueryFileW(drop, i, &path[0], len + 1);
                path.resize(len);
                g_droppedFiles.push_back(edifon::platform::narrow(path));
            }
            DragFinish(drop);
            g_wakeFrames = 3;
            return 0;
        }
    }
    if (ImGui_ImplWin32_WndProcHandler(hwnd, msg, wParam, lParam)) return true;
    switch (msg) {
        // While the window is moved or resized (or its title bar is only held) Windows runs its own message loop: the
        // frames are drawn from a timer then, so that the playhead and the meters go on.
        case WM_ENTERSIZEMOVE:
            SetTimer(hwnd, kModalTimer, 15, nullptr);
            return 0;
        case WM_EXITSIZEMOVE:
            KillTimer(hwnd, kModalTimer);
            g_wakeFrames = 3;
            return 0;
        case WM_TIMER:
            if (wParam == kModalTimer) {
                if (g_modalFrame && !g_inFrame) g_modalFrame();
                return 0;
            }
            break;
        case WM_PAINT:
            g_wakeFrames = g_wakeFrames < 2 ? 2 : g_wakeFrames;  // uncovered: draw it again (DefWindowProc validates it)
            break;
        case WM_SIZE:
            if (wParam == SIZE_MINIMIZED) return 0;
            g_resizeWidth = (UINT)LOWORD(lParam);
            g_resizeHeight = (UINT)HIWORD(lParam);
            return 0;
        case WM_GETMINMAXINFO: {
            // 640 by 420 at 100 %, more on a display of a larger scale, where the same layout needs more pixels
            MINMAXINFO* mm = (MINMAXINFO*)lParam;
            float dpi = ImGui_ImplWin32_GetDpiScaleForHwnd(hwnd);
            if (dpi < 1.0f) dpi = 1.0f;
            LONG minW = (LONG)(640.0f * dpi), minH = (LONG)(420.0f * dpi);
            MONITORINFO mi;
            ZeroMemory(&mi, sizeof mi);
            mi.cbSize = sizeof mi;
            if (GetMonitorInfoW(MonitorFromWindow(hwnd, MONITOR_DEFAULTTONEAREST), &mi)) {
                // never more than the screen has: a small screen at a large scale must still take the window
                if (minW > mi.rcWork.right - mi.rcWork.left) minW = mi.rcWork.right - mi.rcWork.left;
                if (minH > mi.rcWork.bottom - mi.rcWork.top) minH = mi.rcWork.bottom - mi.rcWork.top;
            }
            mm->ptMinTrackSize.x = minW;
            mm->ptMinTrackSize.y = minH;
            return 0;
        }
        case 0x02E0: {  // WM_DPICHANGED: the window moved to a display with another scale
            g_pendingDpiScale = (float)HIWORD(wParam) / 96.0f;
            const RECT* r = (const RECT*)lParam;
            SetWindowPos(hwnd, nullptr, r->left, r->top, r->right - r->left, r->bottom - r->top, SWP_NOZORDER | SWP_NOACTIVATE);
            return 0;
        }
        case WM_SYSCOMMAND:
            // Alt alone must not open the system menu (our menu bar takes it); Alt+Space still does
            if ((wParam & 0xfff0) == SC_KEYMENU && lParam != VK_SPACE) return 0;
            break;
        case WM_DESTROY:
            PostQuitMessage(0);
            return 0;
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

// The Dear ImGui key the Win32 backend reports for a virtual key, for the keys the typing keyboard uses.
ImGuiKey imguiKeyOf(UINT vk) {
    if (vk >= 'A' && vk <= 'Z') return (ImGuiKey)(ImGuiKey_A + (int)(vk - 'A'));
    if (vk >= '0' && vk <= '9') return (ImGuiKey)(ImGuiKey_0 + (int)(vk - '0'));
    switch (vk) {
        case VK_OEM_COMMA: return ImGuiKey_Comma;
        case VK_OEM_PERIOD: return ImGuiKey_Period;
        case VK_OEM_2: return ImGuiKey_Slash;
        case VK_OEM_1: return ImGuiKey_Semicolon;
        case VK_OEM_7: return ImGuiKey_Apostrophe;
        case VK_OEM_4: return ImGuiKey_LeftBracket;
        case VK_OEM_6: return ImGuiKey_RightBracket;
        case VK_OEM_MINUS: return ImGuiKey_Minus;
        case VK_OEM_PLUS: return ImGuiKey_Equal;
        case VK_OEM_5: return ImGuiKey_Backslash;
        case VK_OEM_3: return ImGuiKey_GraveAccent;
        case VK_OEM_102: return ImGuiKey_Oem102;
        default: return ImGuiKey_None;
    }
}

// Asks the desktop compositor (Vista and later) to keep the window's shadow although it has no frame of its own.
void keepShadow(HWND hwnd) {
    struct Margins { int left, right, top, bottom; };
    typedef HRESULT(WINAPI* ExtendFn)(HWND, const Margins*);
    HMODULE dwm = LoadLibraryW(L"dwmapi.dll");
    if (dwm == nullptr) return;
    ExtendFn extend = (ExtendFn)(void*)GetProcAddress(dwm, "DwmExtendFrameIntoClientArea");
    if (extend != nullptr) {
        const Margins m = {0, 0, 0, 1};
        extend(hwnd, &m);
    }
}

}  // namespace

namespace edifon::app {

void frameSetCaption(float height, float dragLeft, float dragRight) {
    g_captionHeight = height;
    g_captionDragLeft = dragLeft;
    g_captionDragRight = dragRight;
}
void frameMinimize() { ShowWindow(g_hwnd, SW_MINIMIZE); }
void frameToggleMaximize() { ShowWindow(g_hwnd, IsZoomed(g_hwnd) ? SW_RESTORE : SW_MAXIMIZE); }
void frameClose() { PostMessageW(g_hwnd, WM_CLOSE, 0, 0); }
void frameSetTitle(const std::string& title) {
    static std::string shown = "Edifon";
    if (title == shown || g_hwnd == nullptr) return;
    shown = title;
    SetWindowTextW(g_hwnd, platform::widen(title).c_str());
}
bool frameIsMaximized() { return g_hwnd != nullptr && IsZoomed(g_hwnd) != FALSE; }
bool frameIsActive() { return g_windowActive; }
bool frameTakeCaptionClick() {
    const bool was = g_captionClicked;
    g_captionClicked = false;
    return was;
}
void* frameNativeWindow() { return g_hwnd; }
bool frameIsVisible() { return g_hwnd != nullptr && IsWindowVisible(g_hwnd) != FALSE; }
int frameKeyAt(unsigned scanCode) { return (int)imguiKeyOf(MapVirtualKeyW(scanCode, 1 /* MAPVK_VSC_TO_VK */)); }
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

// A key pressed with Ctrl, Alt or Shift. What follows it waits for the next frame: when a frame takes long, the letting
// go of Ctrl comes in the same batch, and the interface would see the letter without it and miss the shortcut.
static bool chordPressed(const MSG& msg) {
    if ((msg.message != WM_KEYDOWN && msg.message != WM_SYSKEYDOWN) || (msg.lParam & (1L << 30)) != 0) return false;
    if (msg.wParam == VK_CONTROL || msg.wParam == VK_SHIFT || msg.wParam == VK_MENU) return false;
    return GetKeyState(VK_CONTROL) < 0 || GetKeyState(VK_SHIFT) < 0 || GetKeyState(VK_MENU) < 0;
}

int WINAPI WinMain(HINSTANCE instance, HINSTANCE, LPSTR, int) {
    const edifon::app::RunOptions options = edifon::app::parseRunOptions(edifon::platform::programArguments(0, nullptr));
    const bool shot = !options.shotPath.empty();
    // A run that only takes pictures or plays back a script neither reads nor writes the user's settings.
    const bool automated = shot || !options.script.empty() || options.hidden;
    if (automated) edifon::platform::noErrorDialogs();  // a failure there goes to standard error, not to a box
    if (options.hidden) edifon::platform::refuseDialogs(true);  // nobody would see an Open dialog, nor answer it
    else {
        // A crash in a run a person watches leaves a report (and a minidump) in %APPDATA%\Edifon\crashes, runs the
        // recovery hook, and says so in one box.
        const std::string data = edifon::platform::appDataDir();
        const std::string base = data.empty() ? edifon::platform::tempDir() : data;
        edifon::platform::installCrashHandler(edifon::platform::join(base, data.empty() ? "edifon-crashes" : "crashes"), edifon::core::versionString());
        // the tune's last recovery copy is written once more before the box, so that the next start can offer it
        edifon::platform::setCrashHook(edifon::app::writeRecoveryNow);
    }
    static edifon::platform::InstanceLock singleCopy;
    if (!automated && !options.newInstance && !singleCopy.claim("Local\\Edifon.Workstation")) {
        // Another copy runs: it opens the file. Should it not answer (still starting, or hung), this one runs.
        // The path is made whole here: the other copy has another current folder.
        const std::string open = options.openPath.empty() ? std::string() : edifon::platform::absolutePath(options.openPath);
        if (edifon::platform::forwardToInstance("EdifonMainWindow", open, 5000)) return 0;
    }
    edifon::app::Settings& settings = edifon::app::settings();
    std::string settingsFile;
    if (!automated) settingsFile = edifon::app::loadSettings();

    WNDCLASSEXW wc;
    ZeroMemory(&wc, sizeof wc);
    wc.cbSize = sizeof wc;
    wc.style = CS_CLASSDC;
    wc.lpfnWndProc = wndProc;
    wc.hInstance = instance;
    wc.hCursor = LoadCursorW(nullptr, (LPCWSTR)IDC_ARROW);
    // the icon of src/app/edifon.rc, at the sizes the title of the taskbar and Alt+Tab ask for
    wc.hIcon = (HICON)LoadImageW(instance, MAKEINTRESOURCEW(1), IMAGE_ICON, GetSystemMetrics(SM_CXICON), GetSystemMetrics(SM_CYICON), 0);
    wc.hIconSm = (HICON)LoadImageW(instance, MAKEINTRESOURCEW(1), IMAGE_ICON, GetSystemMetrics(SM_CXSMICON), GetSystemMetrics(SM_CYSMICON), 0);
    wc.lpszClassName = L"EdifonMainWindow";
    RegisterClassExW(&wc);

    const DWORD style = WS_OVERLAPPEDWINDOW;
    int x = CW_USEDEFAULT, y = CW_USEDEFAULT, w = CW_USEDEFAULT, h = CW_USEDEFAULT;
    bool restorePlacement = false;
    if (options.width > 0 && options.height > 0) {
        w = options.width;   // the window has no frame: its size is the client size
        h = options.height;
        x = 40;
        y = 40;
    } else if (settings.windowWidth >= 640 && settings.windowHeight >= 420) {
        // where it was last time, if that place is still on a screen
        RECT r = {settings.windowX, settings.windowY, settings.windowX + settings.windowWidth, settings.windowY + settings.windowHeight};
        restorePlacement = MonitorFromRect(&r, MONITOR_DEFAULTTONULL) != nullptr;
    }
    HWND hwnd = CreateWindowExW(0, wc.lpszClassName, L"Edifon", style, x, y, w, h, nullptr, nullptr, instance, nullptr);
    if (hwnd == nullptr) return 1;
    g_hwnd = hwnd;
    if (singleCopy.held()) edifon::platform::markInstanceWindow(hwnd);
    if (restorePlacement) {
        // The saved rectangle came from GetWindowPlacement, in workspace coordinates: they differ from screen
        // coordinates by a taskbar at the top or the left, and given to CreateWindow they moved the window by the
        // taskbar's size at every start. SetWindowPlacement reads them as they were written.
        WINDOWPLACEMENT wp;
        ZeroMemory(&wp, sizeof wp);
        wp.length = sizeof wp;
        wp.showCmd = SW_HIDE;  // shown below, maximised or not
        wp.rcNormalPosition.left = settings.windowX;
        wp.rcNormalPosition.top = settings.windowY;
        wp.rcNormalPosition.right = settings.windowX + settings.windowWidth;
        wp.rcNormalPosition.bottom = settings.windowY + settings.windowHeight;
        SetWindowPlacement(hwnd, &wp);
    }
    keepShadow(hwnd);
    SetWindowPos(hwnd, nullptr, 0, 0, 0, 0, SWP_FRAMECHANGED | SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);

    g_useSoft = options.software;
    if (!g_useSoft && !createDevice(hwnd)) {
        destroyDevice();
        // A locked or disconnected session, a virtual machine or a broken display driver has no Direct3D device to
        // give: the frames are drawn in memory instead, which is slower and looks the same.
        std::fprintf(stderr, "edifon: Direct3D 9 could not be started (CreateDevice 0x%08lX; the session may be locked or disconnected); drawing with the software renderer\n", (unsigned long)g_createResult);
        g_useSoft = true;
    }
    DragAcceptFiles(hwnd, TRUE);
    if (!options.hidden && !(automated && g_useSoft)) {
        ShowWindow(hwnd, shot ? SW_SHOWNOACTIVATE : (settings.windowMaximized ? SW_SHOWMAXIMIZED : SW_SHOWDEFAULT));
        UpdateWindow(hwnd);
    }

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard | ImGuiConfigFlags_DockingEnable;
    io.ConfigWindowsMoveFromTitleBarOnly = true;
    io.ConfigDockingWithShift = false;
    io.IniFilename = nullptr;  // settings get their own place later
    ImGui_ImplWin32_Init(hwnd);
    if (g_useSoft) g_soft.init();
    else ImGui_ImplDX9_Init(g_device);
    // where the windows were docked, kept beside edifon.ini (not for pictures and scripts)
    if (!options.layoutFile.empty()) edifon::app::shellLoadLayout(options.layoutFile);
    else if (!automated && !settingsFile.empty()) edifon::app::shellLoadLayout(edifon::platform::join(edifon::platform::dirName(settingsFile), "edifon-layout.ini"));

    if (!options.language.empty()) settings.language = options.language;
    edifon::ui::setLanguage(settings.language.c_str());
    edifon::ui::requestLook(edifon::app::lookOf(options, settings.look));
    float scale = options.scale > 0.0f ? options.scale : ImGui_ImplWin32_GetDpiScaleForHwnd(hwnd);
    edifon::ui::applyPendingLook(scale);

    const edifon::app::ShellOptions shell = edifon::app::shellOptionsOf(options, automated);
    const std::int64_t idleStart = edifon::platform::monotonicMicros();
    int idleFrames = 0;

    edifon::app::ScriptState script;
    script.titleBar = [hwnd](bool twice) {
        SendMessageW(hwnd, WM_NCLBUTTONDOWN, HTCAPTION, 0);
        if (twice) SendMessageW(hwnd, WM_SYSCOMMAND, IsZoomed(hwnd) ? SC_RESTORE : SC_MAXIMIZE, 0);
    };
    if (!options.script.empty()) {
        script.lines = edifon::app::loadScript(options.script);
        script.active = true;
        edifon::ui::scriptItemsEnable(true);
    }
    int frame = 0;
    bool done = false;
    g_wakeFrames = 3;
    std::int64_t lastPresent = edifon::platform::monotonicMicros();
    int lostWaits = 0;  // how long the display has been gone, in waits of 10 ms
    // Draws one frame. -1: nothing was drawn (the device is away); above 0: the program ends with that code.
    auto drawFrameNow = [&]() -> int {
        if (g_deviceLost && !g_useSoft && !recoverDevice(hwnd)) {
            // The screen is locked, the session disconnected or the display asleep. A person's window waits for
            // them to come back; a run without a person would wait for ever, so it gives up after five seconds.
            if (automated && ++lostWaits > 500) {
                std::fprintf(stderr, "edifon: the display is not available (the session may be locked or disconnected); drawing with the software renderer\n");
                switchToSoftware();
            } else {
                Sleep(10);
            }
            return -1;
        }
        lostWaits = 0;
        if (g_resizeWidth != 0 && g_resizeHeight != 0) {
            g_present.BackBufferWidth = g_resizeWidth;
            g_present.BackBufferHeight = g_resizeHeight;
            g_resizeWidth = g_resizeHeight = 0;
            if (!g_useSoft) resetDevice();
            if (g_deviceLost) return -1;
        }
        if (g_pendingDpiScale > 0.0f) {
            if (options.scale <= 0.0f) scale = g_pendingDpiScale;
            g_pendingDpiScale = 0.0f;
        }
        edifon::ui::applyPendingLook(scale);  // a look chosen in the menu, or another display scale
        g_frameScale = edifon::ui::theme().scale;

        if (options.haveMouse) io.AddMousePosEvent(options.mouseX, options.mouseY);
        if (script.active) {
            edifon::ui::scriptItemsNewFrame();  // the items of the frame just drawn are the ones scripts find
            edifon::app::scriptFrame(script, frame, io);
        }
        if (!g_useSoft) ImGui_ImplDX9_NewFrame();
        ImGui_ImplWin32_NewFrame();
        if (script.active) io.DeltaTime = 1.0f / 60.0f;  // a script's frames are a steady sixtieth of a second apart
        if (options.haveMouse) io.MousePos = ImVec2(options.mouseX, options.mouseY);
        ImGui::NewFrame();
        edifon::ui::hintsNewFrame();
        if (!edifon::app::shellFrame(shell, (double)io.DeltaTime)) done = true;
        if (edifon::app::shellWantsFrames()) g_wakeFrames = 2;
        ImGui::EndFrame();
        edifon::app::shellSaveLayout(false);

        const ImVec4 clear = ImGui::ColorConvertU32ToFloat4(edifon::ui::theme().c.workspace);
        const bool lastFrame = shot && frame + 1 >= options.frames;
        if (g_useSoft) {
            // an unattended run rasterises only the frames that are saved; the others still answer the texture requests
            ImGui::Render();
            ImDrawData* data = ImGui::GetDrawData();
            if (!script.shots.empty() || lastFrame || !automated) {
                g_soft.resize((int)data->DisplaySize.x, (int)data->DisplaySize.y);
                g_soft.clear((std::uint8_t)(clear.x * 255.0f), (std::uint8_t)(clear.y * 255.0f), (std::uint8_t)(clear.z * 255.0f));
                g_soft.render(data);
            } else {
                g_soft.updateTextures(data, true);
            }
        } else {
            g_device->SetRenderState(D3DRS_ZENABLE, FALSE);
            g_device->SetRenderState(D3DRS_ALPHABLENDENABLE, FALSE);
            g_device->SetRenderState(D3DRS_SCISSORTESTENABLE, FALSE);
            g_device->Clear(0, nullptr, D3DCLEAR_TARGET, D3DCOLOR_RGBA((int)(clear.x * 255.0f), (int)(clear.y * 255.0f), (int)(clear.z * 255.0f), 255), 1.0f, 0);
            if (g_device->BeginScene() >= 0) {
                ImGui::Render();
                ImDrawData* data = ImGui::GetDrawData();
                const bool compare = lastFrame && !options.compareDir.empty();
                // beside Direct3D the software renderer only keeps its copies of the textures up to date
                if (!options.compareDir.empty()) g_soft.updateTextures(data, false);
                ImGui_ImplDX9_RenderDrawData(data);
                g_device->EndScene();
                if (compare) compareRenderers(options.compareDir, data, clear);
            }
        }
        for (const std::string& name : script.shots) saveBackBuffer(name);
        if (script.quit) done = true;
        frame++;
        if (shot && frame >= options.frames) {
            const bool ok = saveBackBuffer(options.shotPath);
            done = true;
            if (!ok) {
                if (g_useSoft) g_soft.shutdown(); else ImGui_ImplDX9_Shutdown();
                ImGui_ImplWin32_Shutdown();
                ImGui::DestroyContext();
                destroyDevice();
                return 2;
            }
        }
        if (!g_useSoft) {
            // lost, not reset yet, or an error inside the driver: recoverDevice finds out
            if (FAILED(g_device->Present(nullptr, nullptr, nullptr, nullptr))) g_deviceLost = true;
        } else if (!automated) {
            presentSoft(hwnd);
        }
        return 0;
    };
    auto drawFrame = [&]() -> int {
        g_inFrame = true;
        const int state = drawFrameNow();
        g_inFrame = false;
        return state;
    };
    if (!automated) {
        g_modalFrame = [&]() { drawFrame(); };
        // when the window stands still for seconds, a note of where it did goes beside the crash reports
        const std::string data = edifon::platform::appDataDir();
        if (!data.empty()) edifon::platform::watchStalls(hwnd, edifon::platform::join(data, "crashes"), edifon::core::versionString());
    }
    while (!done) {
        // Sleep while nothing happens: wake for input, and a few times a second for blinking carets and timers.
        if (g_wakeFrames <= 0 && !shot && !script.active) MsgWaitForMultipleObjects(0, nullptr, FALSE, 250, QS_ALLINPUT);
        MSG msg;
        while (PeekMessageW(&msg, nullptr, 0U, 0U, PM_REMOVE)) {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
            if (msg.message == WM_QUIT) done = true;
            g_wakeFrames = 40;
            if (chordPressed(msg)) break;
        }
        if (done) break;

        const int state = drawFrame();
        if (state < 0) continue;
        if (state > 0) return state;
        // Present waits for the display only where it can. A minimised window, a remote session or a driver that
        // ignores the interval returns at once, and while something plays the loop would take a whole core. Such
        // frames are held to about 125 a second, which a display with vertical sync never notices.
        if (!shot && !script.active) {
            const std::int64_t left = 8000 - (edifon::platform::monotonicMicros() - lastPresent);
            if (left > 1000) MsgWaitForMultipleObjects(0, nullptr, FALSE, (DWORD)(left / 1000), QS_ALLINPUT);
            lastPresent = edifon::platform::monotonicMicros();
        }
        if (g_wakeFrames > 0) g_wakeFrames--;
        if (options.idleSeconds > 0.0) {
            idleFrames++;
            if ((double)(edifon::platform::monotonicMicros() - idleStart) > options.idleSeconds * 1e6) {
                std::fprintf(stderr, "frames %d in %.1f s\n", idleFrames, options.idleSeconds);
                std::fflush(stderr);
                done = true;
            }
        }
    }

    g_modalFrame = nullptr;
    edifon::platform::stopWatchingStalls();
    if (!automated) {
        // remember the look, the language and where the window stood
        WINDOWPLACEMENT wp;
        ZeroMemory(&wp, sizeof wp);
        wp.length = sizeof wp;
        if (GetWindowPlacement(hwnd, &wp)) {
            // closed while minimised from a maximised state, it comes back maximised
            settings.windowMaximized = wp.showCmd == SW_SHOWMAXIMIZED || (wp.showCmd == SW_SHOWMINIMIZED && (wp.flags & WPF_RESTORETOMAXIMIZED) != 0);
            settings.windowX = wp.rcNormalPosition.left;
            settings.windowY = wp.rcNormalPosition.top;
            settings.windowWidth = wp.rcNormalPosition.right - wp.rcNormalPosition.left;
            settings.windowHeight = wp.rcNormalPosition.bottom - wp.rcNormalPosition.top;
        }
        settings.look = edifon::ui::look();
        settings.language = edifon::ui::language();
        edifon::app::shellStoreSettings();
        edifon::app::saveSettings();
    }
    edifon::app::shellSaveLayout(true);  // nothing without a layout file
    if (g_useSoft) g_soft.shutdown();
    else ImGui_ImplDX9_Shutdown();
    ImGui_ImplWin32_Shutdown();
    ImGui::DestroyContext();
    destroyDevice();
    DestroyWindow(hwnd);
    edifon::app::shellShutdown();
    UnregisterClassW(wc.lpszClassName, instance);
    return 0;
}
