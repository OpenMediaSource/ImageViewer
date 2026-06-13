// Dear ImGui: cross-platform application for Windows (Win32+OpenGL) and Linux (GLFW+OpenGL3)

#include "imgui.h"
#include "imgui_impl_opengl3.h"

#ifdef _WIN32
// =========================================================================
// Windows backend: Win32 + WGL + OpenGL
// =========================================================================
#include "imgui_impl_win32.h"
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <shellapi.h>
#include <tchar.h>

#include "glfuncs.h"

// Data stored per platform window
struct WGL_WindowData { HDC hDC; };

// Data
static HGLRC            g_hRC;
static WGL_WindowData   g_MainWindow;
static int              g_Width;
static int              g_Height;

// Forward declarations of helper functions
bool CreateDeviceWGL(HWND hWnd, WGL_WindowData* data);
void CleanupDeviceWGL(HWND hWnd, WGL_WindowData* data);
LRESULT WINAPI WndProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam);

#else
// =========================================================================
// Linux backend: GLFW + OpenGL3
// =========================================================================
#include "imgui_impl_glfw.h"
#include <GLFW/glfw3.h>
#include <cstdio>

static GLFWwindow*  g_Window = nullptr;
static int          g_Width  = 1280;
static int          g_Height = 800;

// GLFW error callback
static void glfw_error_callback(int error, const char* description)
{
    fprintf(stderr, "GLFW Error %d: %s\n", error, description);
}

// GLFW drop callback — forward declaration (implemented after Application header)
static void glfw_drop_callback(GLFWwindow* window, int count, const char** paths);

#endif // _WIN32 / Linux

#include "app.h"

// Forward declaration of ImGui's GL function pointer getter
// (from imgui_impl_opengl3_loader.h — we don't include it here to avoid macro conflicts)
typedef void (*GL3WglProc)(void);
extern "C" GL3WglProc imgl3wGetProcAddress(const char* proc);

// =========================================================================
// Main code — platform-independent parts
// =========================================================================
int main(int, char**)
{
#ifdef _WIN32
    // =====================================================================
    // Windows: DPI awareness, Win32 window, WGL OpenGL context
    // =====================================================================
    ImGui_ImplWin32_EnableDpiAwareness();
    float main_scale = ImGui_ImplWin32_GetDpiScaleForMonitor(
        ::MonitorFromPoint(POINT{ 0, 0 }, MONITOR_DEFAULTTOPRIMARY));
    const char* glsl_version = "#version 130";

    // Create application window
    WNDCLASSEXW wc = { sizeof(wc), CS_OWNDC, WndProc, 0L, 0L,
        GetModuleHandle(nullptr), nullptr, nullptr, nullptr, nullptr,
        L"ImGui Example", nullptr };
    ::RegisterClassExW(&wc);
    HWND hwnd = ::CreateWindowW(wc.lpszClassName,
        L"ImageViewer",
        WS_OVERLAPPEDWINDOW, 100, 100,
        (int)(1280 * main_scale), (int)(800 * main_scale),
        nullptr, nullptr, wc.hInstance, nullptr);

    // Initialize OpenGL
    if (!CreateDeviceWGL(hwnd, &g_MainWindow))
    {
        CleanupDeviceWGL(hwnd, &g_MainWindow);
        ::DestroyWindow(hwnd);
        ::UnregisterClassW(wc.lpszClassName, wc.hInstance);
        return 1;
    }
    wglMakeCurrent(g_MainWindow.hDC, g_hRC);

    // Show the window
    ::ShowWindow(hwnd, SW_SHOWDEFAULT);
    ::UpdateWindow(hwnd);

    // Enable drag-and-drop file/folder support
    ::DragAcceptFiles(hwnd, TRUE);

#else
    // =====================================================================
    // Linux: GLFW window + OpenGL3 context
    // =====================================================================
    glfwSetErrorCallback(glfw_error_callback);
    if (!glfwInit())
        return 1;

    // GLSL version
#if defined(__APPLE__)
    const char* glsl_version = "#version 150";
#else
    const char* glsl_version = "#version 130";
#endif
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 0);

    // Create window with graphics context
    g_Window = glfwCreateWindow(1280, 800, "ImageViewer",
                                 nullptr, nullptr);
    if (g_Window == nullptr)
        return 1;
    glfwMakeContextCurrent(g_Window);
    glfwSwapInterval(1); // Enable vsync

    // Register drop callback
    glfwSetDropCallback(g_Window, glfw_drop_callback);

    float main_scale = 1.0f;
#endif

    // =====================================================================
    // Shared: Dear ImGui setup
    // =====================================================================
    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO(); (void)io;
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableGamepad;

    // Setup Dear ImGui style
    ImGui::StyleColorsDark();

    // Setup scaling
    ImGuiStyle& style = ImGui::GetStyle();
    style.ScaleAllSizes(main_scale);
    style.FontScaleDpi = main_scale;

    // Setup Platform/Renderer backends
#ifdef _WIN32
    ImGui_ImplWin32_InitForOpenGL(hwnd);
#else
    ImGui_ImplGlfw_InitForOpenGL(g_Window, true);
#endif
    ImGui_ImplOpenGL3_Init(glsl_version);

    // Load OpenGL function pointers for ImageGL format converter.
    // Register ImGui's loader callback first so we reuse its already-loaded pointers.
    glSetGetProcCallback((GLGetProcCallback)imgl3wGetProcAddress);
    glLoadFunctions();

    // Initialize application
    ImVec4 clear_color = ImVec4(0.45f, 0.55f, 0.60f, 1.00f);
    Application::Initial();

    // =====================================================================
    // Shared: Main loop
    // =====================================================================
    bool done = false;
    while (!done)
    {
#ifdef _WIN32
        // Poll and handle Win32 messages
        MSG msg;
        while (::PeekMessage(&msg, nullptr, 0U, 0U, PM_REMOVE))
        {
            ::TranslateMessage(&msg);
            ::DispatchMessage(&msg);
            if (msg.message == WM_QUIT)
                done = true;
        }
        if (done) break;
        if (::IsIconic(hwnd))
        {
            ::Sleep(10);
            continue;
        }

        // Start the Dear ImGui frame
        ImGui_ImplOpenGL3_NewFrame();
        ImGui_ImplWin32_NewFrame();
        ImGui::NewFrame();

        if (Application::RenderUi() == Application::APPStatus::STATUS_QUIT)
            done = true;

        // Rendering
        ImGui::Render();
        glViewport(0, 0, g_Width, g_Height);
        glClearColor(clear_color.x, clear_color.y, clear_color.z, clear_color.w);
        glClear(GL_COLOR_BUFFER_BIT);
        ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());

        // Present
        ::SwapBuffers(g_MainWindow.hDC);

#else
        // Poll and handle GLFW events
        glfwPollEvents();
        if (glfwWindowShouldClose(g_Window))
            done = true;

        // Update window size
        glfwGetFramebufferSize(g_Window, &g_Width, &g_Height);

        // Start the Dear ImGui frame
        ImGui_ImplOpenGL3_NewFrame();
        ImGui_ImplGlfw_NewFrame();
        ImGui::NewFrame();

        if (Application::RenderUi() == Application::APPStatus::STATUS_QUIT)
            done = true;

        // Rendering
        ImGui::Render();
        glViewport(0, 0, g_Width, g_Height);
        glClearColor(clear_color.x, clear_color.y, clear_color.z, clear_color.w);
        glClear(GL_COLOR_BUFFER_BIT);
        ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());

        // Present
        glfwSwapBuffers(g_Window);
#endif
    }

    // =====================================================================
    // Shared: Cleanup
    // =====================================================================
    Application::CleanUp();

    ImGui_ImplOpenGL3_Shutdown();
#ifdef _WIN32
    ImGui_ImplWin32_Shutdown();
#else
    ImGui_ImplGlfw_Shutdown();
#endif
    ImGui::DestroyContext();

#ifdef _WIN32
    CleanupDeviceWGL(hwnd, &g_MainWindow);
    wglDeleteContext(g_hRC);
    ::DestroyWindow(hwnd);
    ::UnregisterClassW(wc.lpszClassName, wc.hInstance);
#else
    glfwDestroyWindow(g_Window);
    glfwTerminate();
#endif

    return 0;
}

// =========================================================================
// Platform-specific helper functions
// =========================================================================

#ifdef _WIN32
// --- Windows WGL helpers ---

bool CreateDeviceWGL(HWND hWnd, WGL_WindowData* data)
{
    HDC hDc = ::GetDC(hWnd);
    PIXELFORMATDESCRIPTOR pfd = { 0 };
    pfd.nSize = sizeof(pfd);
    pfd.nVersion = 1;
    pfd.dwFlags = PFD_DRAW_TO_WINDOW | PFD_SUPPORT_OPENGL | PFD_DOUBLEBUFFER;
    pfd.iPixelType = PFD_TYPE_RGBA;
    pfd.cColorBits = 32;

    const int pf = ::ChoosePixelFormat(hDc, &pfd);
    if (pf == 0)
        return false;
    if (::SetPixelFormat(hDc, pf, &pfd) == FALSE)
        return false;
    ::ReleaseDC(hWnd, hDc);

    data->hDC = ::GetDC(hWnd);
    if (!g_hRC)
        g_hRC = wglCreateContext(data->hDC);
    return true;
}

void CleanupDeviceWGL(HWND hWnd, WGL_WindowData* data)
{
    wglMakeCurrent(nullptr, nullptr);
    ::ReleaseDC(hWnd, data->hDC);
}

// Forward declare message handler from imgui_impl_win32.cpp
extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam);

// Win32 message handler
LRESULT WINAPI WndProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam)
{
    if (ImGui_ImplWin32_WndProcHandler(hWnd, msg, wParam, lParam))
        return true;

    switch (msg)
    {
    case WM_SIZE:
        if (wParam != SIZE_MINIMIZED)
        {
            g_Width = LOWORD(lParam);
            g_Height = HIWORD(lParam);
        }
        return 0;
    case WM_SYSCOMMAND:
        if ((wParam & 0xfff0) == SC_KEYMENU) // Disable ALT application menu
            return 0;
        break;
    case WM_DESTROY:
        ::PostQuitMessage(0);
        return 0;
    case WM_DROPFILES:
    {
        HDROP hDrop = (HDROP)wParam;
        UINT fileCount = ::DragQueryFileA(hDrop, 0xFFFFFFFF, NULL, 0);
        std::vector<std::string> paths;
        paths.reserve(fileCount);
        for (UINT i = 0; i < fileCount; i++)
        {
            char szFile[MAX_PATH];
            if (::DragQueryFileA(hDrop, i, szFile, MAX_PATH) > 0)
                paths.push_back(szFile);
        }
        ::DragFinish(hDrop);
        Application::HandleDropFiles(paths);
        return 0;
    }
    }
    return ::DefWindowProcW(hWnd, msg, wParam, lParam);
}

#endif // _WIN32

// =========================================================================
// GLFW drop callback implementation (Linux only)
// Defined after Application header so it can call HandleDropFiles.
// =========================================================================
#ifndef _WIN32
static void glfw_drop_callback(GLFWwindow* window, int count, const char** paths)
{
    (void)window;
    std::vector<std::string> pathList;
    pathList.reserve(count);
    for (int i = 0; i < count; i++)
        pathList.push_back(paths[i]);
    Application::HandleDropFiles(pathList);
}
#endif
