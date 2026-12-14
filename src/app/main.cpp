// Edifon: program entry, the main window, the Direct3D 9 device and the frame loop.
//
// Command line (for development and automated checks):
//   --shot <file.png>   draw a few frames, save the picture of the window's contents, quit
//   --frames <n>        how many frames to draw before the shot (default 8)
//   --size <w>x<h>      client size of the window in pixels
//   --scale <s>         total interface scale (instead of the display's scale times the user's setting)
//   --mouse <x>,<y>     pretend the mouse is at this client position (to look at hover states)
//   --hidden            do not show the window
//   --gallery           open the control gallery
//   --demo              start with the demo tune open
//   --theme <name>      slate, graphite, olive or silver
//   --font <name>       segoe or tahoma
//   --uiscale <s>       the user's interface scale (1 = 100 %)
#include <windows.h>

#include <d3d9.h>
#include <shellapi.h>

#include <cstdio>
#include <cstdlib>
#include <cwchar>
#include <string>
#include <vector>

#include "app/shell.h"
#include "imgui.h"
#include "imgui_impl_dx9.h"
#include "imgui_impl_win32.h"
#include "platform/win32_util.h"
#include "ui/theme.h"
#include "ui/widgets.h"

#define STB_IMAGE_WRITE_IMPLEMENTATION
#define STBIW_WINDOWS_UTF8
#include "stb_image_write.h"

extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam);

namespace {

struct Options {
    std::wstring shotPath;
    int frames = 8;
    int width = 0, height = 0;
    float scale = 0.0f;
    bool haveMouse = false;
    float mouseX = 0, mouseY = 0;
    bool hidden = false;
    bool gallery = false;
    bool demo = false;
    std::wstring theme, font;
    float userScale = 1.0f;
};

IDirect3D9* g_d3d = nullptr;
IDirect3DDevice9* g_device = nullptr;
D3DPRESENT_PARAMETERS g_present;
bool g_deviceLost = false;
UINT g_resizeWidth = 0, g_resizeHeight = 0;
float g_pendingDpiScale = 0.0f;
int g_wakeFrames = 0;  // frames still to draw before the loop may sleep

Options parseOptions() {
    Options o;
    int argc = 0;
    wchar_t** argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    for (int i = 1; argv != nullptr && i < argc; i++) {
        const std::wstring a = argv[i];
        const bool more = i + 1 < argc;
        if (a == L"--shot" && more) o.shotPath = argv[++i];
        else if (a == L"--frames" && more) o.frames = _wtoi(argv[++i]);
        else if (a == L"--size" && more) swscanf(argv[++i], L"%dx%d", &o.width, &o.height);
        else if (a == L"--scale" && more) o.scale = (float)_wtof(argv[++i]);
        else if (a == L"--mouse" && more) o.haveMouse = swscanf(argv[++i], L"%f,%f", &o.mouseX, &o.mouseY) == 2;
        else if (a == L"--hidden") o.hidden = true;
        else if (a == L"--gallery") o.gallery = true;
        else if (a == L"--demo") o.demo = true;
        else if (a == L"--theme" && more) o.theme = argv[++i];
        else if (a == L"--font" && more) o.font = argv[++i];
        else if (a == L"--uiscale" && more) o.userScale = (float)_wtof(argv[++i]);
    }
    if (argv != nullptr) LocalFree(argv);
    return o;
}

bool createDevice(HWND hwnd) {
    g_d3d = Direct3DCreate9(D3D_SDK_VERSION);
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
    if (g_d3d->CreateDevice(D3DADAPTER_DEFAULT, D3DDEVTYPE_HAL, hwnd, common | D3DCREATE_SOFTWARE_VERTEXPROCESSING, &g_present, &g_device) >= 0) return true;
    return false;
}

void destroyDevice() {
    if (g_device != nullptr) { g_device->Release(); g_device = nullptr; }
    if (g_d3d != nullptr) { g_d3d->Release(); g_d3d = nullptr; }
}

void resetDevice() {
    ImGui_ImplDX9_InvalidateDeviceObjects();
    const HRESULT hr = g_device->Reset(&g_present);
    if (hr == D3DERR_INVALIDCALL) IM_ASSERT(0);
    ImGui_ImplDX9_CreateDeviceObjects();
}

// Saves what was just drawn (the back buffer) as a PNG.
bool saveBackBuffer(const std::wstring& path) {
    IDirect3DSurface9* back = nullptr;
    if (g_device->GetBackBuffer(0, 0, D3DBACKBUFFER_TYPE_MONO, &back) < 0) return false;
    D3DSURFACE_DESC desc;
    back->GetDesc(&desc);
    IDirect3DSurface9* copy = nullptr;
    bool ok = false;
    if (g_device->CreateOffscreenPlainSurface(desc.Width, desc.Height, desc.Format, D3DPOOL_SYSTEMMEM, &copy, nullptr) >= 0) {
        D3DLOCKED_RECT lr;
        if (g_device->GetRenderTargetData(back, copy) >= 0 && copy->LockRect(&lr, nullptr, D3DLOCK_READONLY) >= 0) {
            std::vector<unsigned char> rgb((size_t)desc.Width * desc.Height * 3);
            for (UINT y = 0; y < desc.Height; y++) {
                const unsigned char* src = (const unsigned char*)lr.pBits + (size_t)y * lr.Pitch;
                unsigned char* dst = &rgb[(size_t)y * desc.Width * 3];
                for (UINT x = 0; x < desc.Width; x++) {  // X8R8G8B8 is B, G, R, X in memory
                    dst[x * 3 + 0] = src[x * 4 + 2];
                    dst[x * 3 + 1] = src[x * 4 + 1];
                    dst[x * 3 + 2] = src[x * 4 + 0];
                }
            }
            copy->UnlockRect();
            ok = stbi_write_png(edifon::platform::narrow(path).c_str(), (int)desc.Width, (int)desc.Height, 3, rgb.data(), (int)desc.Width * 3) != 0;
        }
        copy->Release();
    }
    back->Release();
    return ok;
}

LRESULT WINAPI wndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    if (ImGui_ImplWin32_WndProcHandler(hwnd, msg, wParam, lParam)) return true;
    switch (msg) {
        case WM_SIZE:
            if (wParam == SIZE_MINIMIZED) return 0;
            g_resizeWidth = (UINT)LOWORD(lParam);
            g_resizeHeight = (UINT)HIWORD(lParam);
            return 0;
        case WM_GETMINMAXINFO: {
            MINMAXINFO* mm = (MINMAXINFO*)lParam;
            mm->ptMinTrackSize.x = 640;
            mm->ptMinTrackSize.y = 420;
            return 0;
        }
        case 0x02E0: {  // WM_DPICHANGED: the window moved to a display with another scale
            g_pendingDpiScale = (float)HIWORD(wParam) / 96.0f;
            const RECT* r = (const RECT*)lParam;
            SetWindowPos(hwnd, nullptr, r->left, r->top, r->right - r->left, r->bottom - r->top, SWP_NOZORDER | SWP_NOACTIVATE);
            return 0;
        }
        case WM_SYSCOMMAND:
            if ((wParam & 0xfff0) == SC_KEYMENU) return 0;  // Alt alone must not open the system menu: our menu bar takes it
            break;
        case WM_DESTROY:
            PostQuitMessage(0);
            return 0;
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

}  // namespace

int WINAPI WinMain(HINSTANCE instance, HINSTANCE, LPSTR, int) {
    const Options options = parseOptions();
    const bool shot = !options.shotPath.empty();

    WNDCLASSEXW wc;
    ZeroMemory(&wc, sizeof wc);
    wc.cbSize = sizeof wc;
    wc.style = CS_CLASSDC;
    wc.lpfnWndProc = wndProc;
    wc.hInstance = instance;
    wc.hCursor = LoadCursorW(nullptr, (LPCWSTR)IDC_ARROW);
    wc.lpszClassName = L"EdifonMainWindow";
    RegisterClassExW(&wc);

    const DWORD style = WS_OVERLAPPEDWINDOW;
    int x = CW_USEDEFAULT, y = CW_USEDEFAULT, w = CW_USEDEFAULT, h = CW_USEDEFAULT;
    if (options.width > 0 && options.height > 0) {
        RECT r = {0, 0, options.width, options.height};
        AdjustWindowRect(&r, style, FALSE);
        w = r.right - r.left;
        h = r.bottom - r.top;
        x = 40;
        y = 40;
    }
    HWND hwnd = CreateWindowExW(0, wc.lpszClassName, L"Edifon", style, x, y, w, h, nullptr, nullptr, instance, nullptr);
    if (hwnd == nullptr) return 1;

    if (!createDevice(hwnd)) {
        destroyDevice();
        MessageBoxW(hwnd, L"Direct3D 9 could not be started on this computer.", L"Edifon", MB_OK | MB_ICONERROR);
        return 1;
    }
    if (!options.hidden) {
        ShowWindow(hwnd, shot ? SW_SHOWNOACTIVATE : SW_SHOWDEFAULT);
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
    ImGui_ImplDX9_Init(g_device);

    edifon::ui::Look look;
    if (options.theme == L"graphite") look.theme = edifon::ui::ThemeId::Graphite;
    else if (options.theme == L"olive") look.theme = edifon::ui::ThemeId::Olive;
    else if (options.theme == L"silver") look.theme = edifon::ui::ThemeId::Silver;
    if (options.font == L"tahoma") look.font = edifon::ui::FontId::Tahoma;
    look.userScale = options.userScale > 0.0f ? options.userScale : 1.0f;
    edifon::ui::requestLook(look);
    float scale = options.scale > 0.0f ? options.scale : ImGui_ImplWin32_GetDpiScaleForHwnd(hwnd);
    edifon::ui::applyPendingLook(scale);

    edifon::app::ShellOptions shell;
    shell.showGallery = options.gallery;
    shell.demoSong = options.demo;

    int frame = 0;
    bool done = false;
    g_wakeFrames = 3;
    while (!done) {
        // Sleep while nothing happens: wake for input, and a few times a second for blinking carets and timers.
        if (g_wakeFrames <= 0 && !shot) MsgWaitForMultipleObjects(0, nullptr, FALSE, 250, QS_ALLINPUT);
        MSG msg;
        while (PeekMessageW(&msg, nullptr, 0U, 0U, PM_REMOVE)) {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
            if (msg.message == WM_QUIT) done = true;
            g_wakeFrames = 40;
        }
        if (done) break;

        if (g_deviceLost) {
            const HRESULT hr = g_device->TestCooperativeLevel();
            if (hr == D3DERR_DEVICELOST) { Sleep(10); continue; }
            if (hr == D3DERR_DEVICENOTRESET) resetDevice();
            g_deviceLost = false;
        }
        if (g_resizeWidth != 0 && g_resizeHeight != 0) {
            g_present.BackBufferWidth = g_resizeWidth;
            g_present.BackBufferHeight = g_resizeHeight;
            g_resizeWidth = g_resizeHeight = 0;
            resetDevice();
        }
        if (g_pendingDpiScale > 0.0f) {
            if (options.scale <= 0.0f) scale = g_pendingDpiScale;
            g_pendingDpiScale = 0.0f;
        }
        edifon::ui::applyPendingLook(scale);  // a look chosen in the menu, or another display scale

        if (options.haveMouse) io.AddMousePosEvent(options.mouseX, options.mouseY);
        ImGui_ImplDX9_NewFrame();
        ImGui_ImplWin32_NewFrame();
        if (options.haveMouse) io.MousePos = ImVec2(options.mouseX, options.mouseY);
        ImGui::NewFrame();
        edifon::ui::hintsNewFrame();
        if (!edifon::app::shellFrame(shell, (double)io.DeltaTime)) done = true;
        if (edifon::app::shellWantsFrames()) g_wakeFrames = 2;
        ImGui::EndFrame();

        g_device->SetRenderState(D3DRS_ZENABLE, FALSE);
        g_device->SetRenderState(D3DRS_ALPHABLENDENABLE, FALSE);
        g_device->SetRenderState(D3DRS_SCISSORTESTENABLE, FALSE);
        const ImVec4 clear = ImGui::ColorConvertU32ToFloat4(edifon::ui::theme().c.workspace);
        g_device->Clear(0, nullptr, D3DCLEAR_TARGET, D3DCOLOR_RGBA((int)(clear.x * 255.0f), (int)(clear.y * 255.0f), (int)(clear.z * 255.0f), 255), 1.0f, 0);
        if (g_device->BeginScene() >= 0) {
            ImGui::Render();
            ImGui_ImplDX9_RenderDrawData(ImGui::GetDrawData());
            g_device->EndScene();
        }
        frame++;
        if (shot && frame >= options.frames) {
            const bool ok = saveBackBuffer(options.shotPath);
            done = true;
            if (!ok) { ImGui_ImplDX9_Shutdown(); ImGui_ImplWin32_Shutdown(); ImGui::DestroyContext(); destroyDevice(); return 2; }
        }
        const HRESULT result = g_device->Present(nullptr, nullptr, nullptr, nullptr);
        if (result == D3DERR_DEVICELOST) g_deviceLost = true;
        if (g_wakeFrames > 0) g_wakeFrames--;
    }

    ImGui_ImplDX9_Shutdown();
    ImGui_ImplWin32_Shutdown();
    ImGui::DestroyContext();
    destroyDevice();
    DestroyWindow(hwnd);
    UnregisterClassW(wc.lpszClassName, instance);
    return 0;
}
