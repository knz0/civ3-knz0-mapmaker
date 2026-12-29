/*
 * A map maker for Civilization III: Conquests that needs no game to run.
 *
 * Two windows at most: the program and, if asked for, the map in a window of its own that can stay open without it. Each
 * has its own drawing context. They draw when something happens, and otherwise the program sleeps.
 */
#define WIN32_LEAN_AND_MEAN
#define UNICODE
#include <windows.h>
#include <windowsx.h>
#include <d3d9.h>
#include <objbase.h>

#include <atomic>

/* words that old Windows headers take */
#undef near
#undef far
#undef small

#include "app.h"
#include "imgui_impl_dx9.h"
#include "imgui_impl_win32.h"
#include "imgui_internal.h"

extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND, UINT, WPARAM, LPARAM);
extern const unsigned int Roboto_compressed_size;
extern const unsigned char Roboto_compressed_data[];

static const wchar_t* const CLASS = L"Civ3MapMaker";
static IDirect3D9* d3d;
static App* app;

struct Window {
    HWND h = nullptr;
    IDirect3DDevice9* dev = nullptr;
    D3DPRESENT_PARAMETERS pp{};
    ImGuiContext* context = nullptr;
    bool popout, close = false, sizing = false, lost = false;
    int frames = 3;                                 /* how many are still to be drawn */
    float k = 1;

    explicit Window(bool popout) : popout(popout) {}
    bool open(int show);
    ~Window();
    void draw();
    void resize(int w, int h);
    void remember();
};
static Window *main_window, *popout_window;
static std::atomic<HWND> main_handle, popout_handle;
static bool drawing;
HWND wake_window() { const HWND h = main_handle; return h ? h : popout_handle.load(); }
HWND owner_window() { return main_handle; }

static LRESULT CALLBACK handle(HWND h, UINT m, WPARAM wp, LPARAM lp) {
    if (m == WM_NCCREATE) SetWindowLongPtrW(h, GWLP_USERDATA, (LONG_PTR)((CREATESTRUCTW*)lp)->lpCreateParams);
    Window* w = (Window*)GetWindowLongPtrW(h, GWLP_USERDATA);
    if (!w || !w->context) return DefWindowProcW(h, m, wp, lp);
    ImGuiContext* const was = ImGui::GetCurrentContext();
    ImGui::SetCurrentContext(w->context);
    const LRESULT taken = ImGui_ImplWin32_WndProcHandler(h, m, wp, lp);
    ImGui::SetCurrentContext(was);
    if ((m >= WM_MOUSEFIRST && m <= WM_MOUSELAST) || (m >= WM_KEYFIRST && m <= WM_KEYLAST) || m == WM_MOUSELEAVE || m == WM_SETFOCUS || m == WM_KILLFOCUS || m == WM_IME_COMPOSITION || m == WM_SHOWWINDOW) w->frames = 3;
    if (taken) return taken;
    switch (m) {
        case WM_APP:
            for (Window* q : {main_window, popout_window}) if (q) { q->frames = 3; if (w->sizing) q->draw(); }
            return 0;
        case WM_SIZE:
            if (wp != SIZE_MINIMIZED) { w->resize(LOWORD(lp), HIWORD(lp)); w->draw(); }
            return 0;
        case WM_ENTERSIZEMOVE: w->sizing = true; return 0;
        case WM_EXITSIZEMOVE: w->sizing = false; w->frames = 3; return 0;
        case WM_PAINT: ValidateRect(h, nullptr); w->frames = std::max(w->frames, 1); if (w->sizing) w->draw(); return 0;
        case WM_ERASEBKGND: return 1;
        case WM_ACTIVATE: if (LOWORD(wp) != WA_INACTIVE && app && !w->popout) app->focused(); break;
        case WM_DPICHANGED: {
            const RECT* r = (const RECT*)lp;
            w->k = HIWORD(wp) / 96.f;
            SetWindowPos(h, nullptr, r->left, r->top, r->right - r->left, r->bottom - r->top, SWP_NOZORDER | SWP_NOACTIVATE);
            w->frames = 3;
            return 0;
        }
        case WM_GETMINMAXINFO: {
            MINMAXINFO* i = (MINMAXINFO*)lp;
            i->ptMinTrackSize = {(LONG)((w->popout ? 420 : 940) * w->k), (LONG)((w->popout ? 260 : 480) * w->k)};
            return 0;
        }
        case WM_SYSCOMMAND: if ((wp & 0xfff0) == SC_KEYMENU) return 0; break;       /* Alt alone does not stop the window */
        case WM_CLOSE: w->close = true; return 0;
        case WM_ENDSESSION: if (wp && app) app->close(); return 0;
        default: break;
    }
    return DefWindowProcW(h, m, wp, lp);
}

bool Window::open(int show) {
    /* where it was the last time, if that is still on a screen; a second copy goes a little to the side */
    const Ints& at = app->window(popout);
    const POINT mouse = [] { POINT p; GetCursorPos(&p); return p; }();
    RECT r{0, 0, 0, 0};
    bool known = at.size() == 4 && at[2] >= 200 && at[3] >= 150;
    if (known) {
        const int off = !popout && FindWindowW(CLASS, nullptr) ? 36 : 0;
        r = {at[0] + off, at[1] + off, at[0] + off + at[2], at[1] + off + at[3]};
        known = MonitorFromRect(&r, MONITOR_DEFAULTTONULL) != nullptr;
    }
    k = ImGui_ImplWin32_GetDpiScaleForMonitor(known ? MonitorFromRect(&r, MONITOR_DEFAULTTONEAREST) : MonitorFromPoint(mouse, MONITOR_DEFAULTTOPRIMARY));
    int width = (int)((popout ? 900 : 1360) * k), height = (int)((popout ? 560 : 860) * k);
    if (known) { width = r.right - r.left; height = r.bottom - r.top; }
    else {
        MONITORINFO i{};
        i.cbSize = sizeof i;
        GetMonitorInfoW(MonitorFromPoint(mouse, MONITOR_DEFAULTTOPRIMARY), &i);
        width = std::min(width, (int)(i.rcWork.right - i.rcWork.left));
        height = std::min(height, (int)(i.rcWork.bottom - i.rcWork.top));
    }
    h = CreateWindowExW(0, CLASS, popout ? L"Civ 3 Map Maker: map" : L"Civ 3 Map Maker", WS_OVERLAPPEDWINDOW, known ? r.left : CW_USEDEFAULT, known ? r.top : CW_USEDEFAULT, width, height, nullptr, nullptr, GetModuleHandleW(nullptr), this);
    if (!h) return false;
    /* a title bar as dark as the rest, where Windows has that */
    if (const HMODULE dwm = LoadLibraryW(L"dwmapi.dll")) {
        using Set = HRESULT(WINAPI*)(HWND, DWORD, LPCVOID, DWORD);
        const BOOL yes = TRUE;
        if (const Set set = (Set)(void*)GetProcAddress(dwm, "DwmSetWindowAttribute")) set(h, 20, &yes, sizeof yes);
    }
    pp.Windowed = TRUE;
    pp.SwapEffect = D3DSWAPEFFECT_DISCARD;
    pp.BackBufferFormat = D3DFMT_UNKNOWN;
    pp.PresentationInterval = D3DPRESENT_INTERVAL_ONE;
    pp.hDeviceWindow = h;
    D3DDISPLAYMODE mode{};
    d3d->GetAdapterDisplayMode(D3DADAPTER_DEFAULT, &mode);
    for (const D3DMULTISAMPLE_TYPE smooth : {D3DMULTISAMPLE_4_SAMPLES, D3DMULTISAMPLE_NONE}) {
        if (smooth && FAILED(d3d->CheckDeviceMultiSampleType(D3DADAPTER_DEFAULT, D3DDEVTYPE_HAL, mode.Format, TRUE, smooth, nullptr))) continue;
        pp.MultiSampleType = smooth;
        for (const DWORD how : {D3DCREATE_HARDWARE_VERTEXPROCESSING, D3DCREATE_SOFTWARE_VERTEXPROCESSING})
            if (!dev && FAILED(d3d->CreateDevice(D3DADAPTER_DEFAULT, D3DDEVTYPE_HAL, h, how | D3DCREATE_FPU_PRESERVE, &pp, &dev))) dev = nullptr;
        if (dev) break;
    }
    if (!dev) return false;
    ImGuiContext* const was = ImGui::GetCurrentContext();
    context = ImGui::CreateContext();
    ImGui::SetCurrentContext(context);
    ImGuiIO& io = ImGui::GetIO();
    io.IniFilename = io.LogFilename = nullptr;
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
    io.ConfigInputTextCursorBlink = true;
    ImFontConfig f;
    f.FontDataOwnedByAtlas = false;
    io.Fonts->AddFontFromMemoryCompressedTTF(Roboto_compressed_data, (int)Roboto_compressed_size, 15, &f);
    ImGui_ImplWin32_Init(h);
    ImGui_ImplDX9_Init(dev);
    ImGui::SetCurrentContext(was);
    (popout ? popout_handle : main_handle) = h;
    ShowWindow(h, show);
    return true;
}
void Window::remember() {
    WINDOWPLACEMENT p;
    p.length = sizeof p;
    if (h && !IsIconic(h) && GetWindowPlacement(h, &p)) {
        /* placements count from the corner of the work area, windows from that of the screen */
        MONITORINFO i{};
        i.cbSize = sizeof i;
        GetMonitorInfoW(MonitorFromWindow(h, MONITOR_DEFAULTTONEAREST), &i);
        const RECT& r = p.rcNormalPosition;
        app->window(popout) = {(int)(r.left + i.rcWork.left - i.rcMonitor.left), (int)(r.top + i.rcWork.top - i.rcMonitor.top), (int)(r.right - r.left), (int)(r.bottom - r.top)};
    }
}
Window::~Window() {
    (popout ? popout_handle : main_handle) = nullptr;
    if (context) {
        ImGui::SetCurrentContext(context);
        if (!popout) app->forget_pictures();
        ImGui_ImplDX9_Shutdown();
        ImGui_ImplWin32_Shutdown();
        ImGui::DestroyContext(context);
        context = nullptr;
    }
    if (dev) dev->Release();
    if (h) DestroyWindow(h);
}
void Window::resize(int w, int hh) {
    if (!dev || !w || !hh || (pp.BackBufferWidth == (UINT)w && pp.BackBufferHeight == (UINT)hh && !lost) || drawing) return;
    pp.BackBufferWidth = (UINT)w;
    pp.BackBufferHeight = (UINT)hh;
    ImGuiContext* const was = ImGui::GetCurrentContext();
    ImGui::SetCurrentContext(context);
    ImGui_ImplDX9_InvalidateDeviceObjects();
    lost = FAILED(dev->Reset(&pp));
    ImGui::SetCurrentContext(was);
}
void Window::draw() {
    if (drawing || IsIconic(h)) { frames = 0; return; }
    if (lost) {
        /* the screen was locked, or its driver changed */
        const HRESULT r = dev->TestCooperativeLevel();
        if (r == D3DERR_DEVICELOST) return;
        RECT c;
        GetClientRect(h, &c);
        resize(c.right, c.bottom);
        if (lost) return;
    }
    drawing = true;
    if (frames > 0) frames--;
    ImGuiContext* const was = ImGui::GetCurrentContext();
    ImGui::SetCurrentContext(context);
    if (ImGui::GetStyle().FontScaleDpi != k || ImGui::GetStyle().FontSizeBase != 15) App::style(k);
    app->poll();
    ImGui_ImplDX9_NewFrame();
    ImGui_ImplWin32_NewFrame();
    ImGui::NewFrame();
    if (popout) app->draw_popout(k); else app->draw_main(k);
    ImGui::Render();
    dev->Clear(0, nullptr, D3DCLEAR_TARGET, D3DCOLOR_XRGB(0x10, 0x20, 0x2b), 1, 0);
    if (SUCCEEDED(dev->BeginScene())) { ImGui_ImplDX9_RenderDrawData(ImGui::GetDrawData()); dev->EndScene(); }
    if (dev->Present(nullptr, nullptr, nullptr, nullptr) == D3DERR_DEVICELOST) lost = true;
    ImGui::SetCurrentContext(was);
    drawing = false;
}

static int fail(const wchar_t* t) { MessageBoxW(nullptr, t, L"Civ 3 Map Maker", MB_ICONERROR); return 1; }

int WINAPI WinMain(HINSTANCE inst, HINSTANCE, LPSTR, int show) {
    ImGui_ImplWin32_EnableDpiAwareness();
    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    d3d = Direct3DCreate9(D3D_SDK_VERSION);
    if (!d3d) return fail(L"The map maker could not start: Direct3D 9 is missing.");
    WNDCLASSEXW c{};
    c.cbSize = sizeof c;
    c.lpfnWndProc = handle;
    c.hInstance = inst;
    c.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    c.hIcon = LoadIconW(inst, MAKEINTRESOURCEW(1));
    c.lpszClassName = CLASS;
    RegisterClassExW(&c);
    {
        App a;
        app = &a;
        a.start();
        main_window = new Window(false);
        if (!main_window->open(show)) return fail(L"The map maker could not open its window. Its picture needs Direct3D 9, which comes with the graphics driver.");
        for (MSG m; main_window || popout_window;) {
            while (PeekMessageW(&m, nullptr, 0, 0, PM_REMOVE)) { TranslateMessage(&m); DispatchMessageW(&m); }
            if (popout_window && popout_window->close) { popout_window->remember(); a.popout = false; delete popout_window; popout_window = nullptr; }
            if (main_window && main_window->close) {
                /* the map stays, if it has a window */
                main_window->remember();
                if (popout_window) popout_window->remember();
                a.close();
                delete main_window;
                main_window = nullptr;
                continue;
            }
            if (a.popout) {
                a.popout = false;
                if (popout_window) { if (IsIconic(popout_window->h)) ShowWindow(popout_window->h, SW_RESTORE); SetForegroundWindow(popout_window->h); }
                else { popout_window = new Window(true); if (!popout_window->open(SW_SHOW)) { delete popout_window; popout_window = nullptr; } }
            }
            if (a.want_browse) { a.want_browse = false; a.browsed(platform::browse(a.browse_from())); platform::wake(); }
            bool drew = false, typing = false, away = false;
            for (Window* w : {main_window, popout_window}) {
                if (!w) continue;
                if (w->frames > 0) { w->draw(); drew = true; }
                typing = typing || w->context->IO.WantTextInput;
                away = away || w->lost;
            }
            if (drew && !away) continue;
            /* sleep until there is a message, or something changes by itself: a caret, or a time the program waits for */
            double wait = std::max(0., a.next_wake() - platform::now());
            if (typing) wait = std::min(wait, .3);
            if (away) wait = std::min(wait, .2);
            const DWORD ms = wait > 1e6 ? INFINITE : (DWORD)(wait * 1000) + 1;
            if (MsgWaitForMultipleObjectsEx(0, nullptr, ms, QS_ALLINPUT, MWMO_INPUTAVAILABLE) == WAIT_TIMEOUT) for (Window* w : {main_window, popout_window}) if (w) w->frames = std::max(w->frames, 1);
        }
        app = nullptr;
    }
    d3d->Release();
    CoUninitialize();
    return 0;
}
