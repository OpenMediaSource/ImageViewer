#include "glheadless.h"
#include "glfuncs.h"
#include <cstdio>

#ifdef _WIN32
// ============================================================================
// Windows: hidden window + WGL context
// ============================================================================
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

static HWND  g_hwnd  = nullptr;
static HDC   g_hdc   = nullptr;
static HGLRC g_hglrc = nullptr;

int glInitHeadless() {
    // Register a minimal window class
    WNDCLASSEXA wc = {};
    wc.cbSize        = sizeof(WNDCLASSEXA);
    wc.style         = CS_OWNDC;
    wc.lpfnWndProc   = DefWindowProcA;
    wc.hInstance     = GetModuleHandleA(nullptr);
    wc.lpszClassName = "GLHeadlessWnd";
    if (!RegisterClassExA(&wc)) {
        std::fprintf(stderr, "glInitHeadless: RegisterClassExA failed\n");
        return 1;
    }

    // Create an invisible 1x1 window
    g_hwnd = CreateWindowExA(0, "GLHeadlessWnd", "", WS_POPUP,
                             0, 0, 1, 1, nullptr, nullptr, wc.hInstance, nullptr);
    if (!g_hwnd) {
        std::fprintf(stderr, "glInitHeadless: CreateWindowExA failed\n");
        return 1;
    }

    g_hdc = GetDC(g_hwnd);
    if (!g_hdc) {
        std::fprintf(stderr, "glInitHeadless: GetDC failed\n");
        return 1;
    }

    // Set pixel format
    PIXELFORMATDESCRIPTOR pfd = {};
    pfd.nSize      = sizeof(pfd);
    pfd.nVersion   = 1;
    pfd.dwFlags    = PFD_DRAW_TO_WINDOW | PFD_SUPPORT_OPENGL;
    pfd.iPixelType = PFD_TYPE_RGBA;
    pfd.cColorBits = 32;
    int pf = ChoosePixelFormat(g_hdc, &pfd);
    if (pf == 0) {
        std::fprintf(stderr, "glInitHeadless: ChoosePixelFormat failed\n");
        return 1;
    }
    if (!SetPixelFormat(g_hdc, pf, &pfd)) {
        std::fprintf(stderr, "glInitHeadless: SetPixelFormat failed\n");
        return 1;
    }

    // Create and activate WGL context
    g_hglrc = wglCreateContext(g_hdc);
    if (!g_hglrc) {
        std::fprintf(stderr, "glInitHeadless: wglCreateContext failed\n");
        return 1;
    }
    if (!wglMakeCurrent(g_hdc, g_hglrc)) {
        std::fprintf(stderr, "glInitHeadless: wglMakeCurrent failed\n");
        return 1;
    }

    // Load OpenGL function pointers
    if (!glLoadFunctions()) {
        std::fprintf(stderr, "glInitHeadless: glLoadFunctions failed\n");
        return 1;
    }

    return 0;
}

void glShutdownHeadless() {
    if (g_hglrc) {
        wglMakeCurrent(nullptr, nullptr);
        wglDeleteContext(g_hglrc);
        g_hglrc = nullptr;
    }
    if (g_hdc && g_hwnd) {
        ReleaseDC(g_hwnd, g_hdc);
        g_hdc = nullptr;
    }
    if (g_hwnd) {
        DestroyWindow(g_hwnd);
        g_hwnd = nullptr;
    }
}

#else // Linux / Unix
// ============================================================================
// Linux: hidden X11 window + GLX context (requires X11 development headers)
// ============================================================================
#ifdef HAS_X11
#include <GL/glx.h>
#include <X11/Xlib.h>

static Display*    g_dpy = nullptr;
static Window      g_win = 0;
static GLXContext  g_ctx = nullptr;

int glInitHeadless() {
    g_dpy = XOpenDisplay(nullptr);
    if (!g_dpy) {
        std::fprintf(stderr, "glInitHeadless: XOpenDisplay failed (is DISPLAY set?)\n");
        return 1;
    }

    int screen = DefaultScreen(g_dpy);

    // Choose a visual
    int attribs[] = {
        GLX_RGBA,
        GLX_RED_SIZE,   8,
        GLX_GREEN_SIZE, 8,
        GLX_BLUE_SIZE,  8,
        GLX_DEPTH_SIZE, 0,
        None
    };
    XVisualInfo* vi = glXChooseVisual(g_dpy, screen, attribs);
    if (!vi) {
        std::fprintf(stderr, "glInitHeadless: glXChooseVisual failed\n");
        return 1;
    }

    // Create a hidden 1x1 window
    Colormap cmap = XCreateColormap(g_dpy, RootWindow(g_dpy, screen),
                                    vi->visual, AllocNone);
    XSetWindowAttributes swa = {};
    swa.colormap = cmap;
    // Save Visual pointer before freeing vi
    Visual* visual = vi->visual;
    g_win = XCreateWindow(g_dpy, RootWindow(g_dpy, screen),
                          0, 0, 1, 1, 0, vi->depth, InputOutput, visual,
                          CWColormap, &swa);

    // Create GLX context (must be before XFree)
    g_ctx = glXCreateContext(g_dpy, vi, nullptr, /*direct*/ True);
    XFree(vi);
    if (!g_ctx) {
        std::fprintf(stderr, "glInitHeadless: glXCreateContext failed\n");
        return 1;
    }

    if (!glXMakeCurrent(g_dpy, g_win, g_ctx)) {
        std::fprintf(stderr, "glInitHeadless: glXMakeCurrent failed\n");
        return 1;
    }

    // Load OpenGL function pointers
    if (!glLoadFunctions()) {
        std::fprintf(stderr, "glInitHeadless: glLoadFunctions failed\n");
        return 1;
    }

    return 0;
}

void glShutdownHeadless() {
    if (g_ctx) {
        glXMakeCurrent(g_dpy, None, nullptr);
        glXDestroyContext(g_dpy, g_ctx);
        g_ctx = nullptr;
    }
    if (g_win) {
        XDestroyWindow(g_dpy, g_win);
        g_win = 0;
    }
    if (g_dpy) {
        XCloseDisplay(g_dpy);
        g_dpy = nullptr;
    }
}

#else  // !HAS_X11 — no X11 development headers available

int glInitHeadless() {
    std::fprintf(stderr, "glInitHeadless: X11 not available, cannot create GL context\n");
    return 1;
}
void glShutdownHeadless() {}

#endif // HAS_X11

#endif // _WIN32
