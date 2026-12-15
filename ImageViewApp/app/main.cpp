// Dear ImGui: standalone example application for GLFW + OpenGL3
// Cross-platform: Windows and Linux both use GLFW + OpenGL3

#include "imgui.h"
#include "imgui_impl_glfw.h"
#include "imgui_impl_opengl3.h"
#include "imgui_impl_opengl3_loader.h"
#include <GLFW/glfw3.h>
#include <cstdio>
#include <vector>
#include <string>

#include "app.h"
#include "version.h"

static GLFWwindow*  g_window = nullptr;
static int          g_width  = 1280;
static int          g_height = 800;

static void GlfwErrorCallback(int error, const char* description)
{
    fprintf(stderr, "GLFW Error %d: %s\n", error, description);
}

// Workspace backdrop follows the selected UI theme (Settings > Background).
// Dark keeps the original color so the default look is unchanged.
static ImVec4 ClearColorForTheme(Application::AppTheme theme)
{
    switch (theme)
    {
    case Application::THEME_LIGHT:   return ImVec4(0.90f, 0.91f, 0.93f, 1.00f);
    case Application::THEME_CLASSIC: return ImVec4(0.75f, 0.75f, 0.75f, 1.00f);
    case Application::THEME_DARK:
    default:                         return ImVec4(0.45f, 0.55f, 0.60f, 1.00f);
    }
}

static void GlfwDropCallback(GLFWwindow* window, int count, const char** paths)
{
    // Capture the drop point so compare mode can route a single file to the
    // pane under the cursor instead of relying on the previous frame's mouse.
    double cursorX = 0.0;
    double cursorY = 0.0;
    if (window != nullptr)
        glfwGetCursorPos(window, &cursorX, &cursorY);

    std::vector<std::string> pathList;
    pathList.reserve(count);
    for (int i = 0; i < count; i++)
        pathList.push_back(paths[i]);
    Application::HandleDropFiles(pathList, (float)cursorX, (float)cursorY);
}

int main(int, char**)
{
    glfwSetErrorCallback(GlfwErrorCallback);
    if (!glfwInit())
        return 1;

    // GLSL version / context. macOS exposes only legacy 2.1 and core 3.2+
    // profiles: a 3.0 context request fails, and ImGui's VAO/buffer calls need
    // a core profile. Other platforms keep the 3.0 context the app has used.
#if defined(__APPLE__)
    const char* glslVersion = "#version 150";
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 2);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, GLFW_TRUE);
#else
    const char* glslVersion = "#version 130";
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 0);
#endif

    // Create window with graphics context
    // Title carries the version so screenshots and taskbar entries identify the
    // build (see app/version.h for the single source of that number).
    char windowTitle[64];
    snprintf(windowTitle, sizeof(windowTitle), "ImageViewer %s",
        IMAGEVIEWER_VERSION_STRING);
    g_window = glfwCreateWindow(1280, 800, windowTitle, nullptr, nullptr);
    if (g_window == nullptr)
        return 1;
    glfwMakeContextCurrent(g_window);
    glfwSwapInterval(1); // Enable vsync

    // Register drop callback for drag-and-drop file/folder support
    glfwSetDropCallback(g_window, GlfwDropCallback);

    float mainScale = 1.0f;
    bool showDemoWindow = false;

    // Setup Dear ImGui context
    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO(); (void)io;
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableGamepad;

    // Setup Dear ImGui style
    ImGui::StyleColorsDark();
    ImGuiStyle& style = ImGui::GetStyle();
    style.ScaleAllSizes(mainScale);

    // Setup Platform/Renderer backends
    ImGui_ImplGlfw_InitForOpenGL(g_window, true);
    ImGui_ImplOpenGL3_Init(glslVersion);

    // Initialize application
    Application::Initialize();

    // Main loop
    bool done = false;
    while (!done)
    {
        // Poll and handle events
        glfwPollEvents();
        if (glfwWindowShouldClose(g_window))
            done = true;

        // Update framebuffer size
        glfwGetFramebufferSize(g_window, &g_width, &g_height);

        // Start the Dear ImGui frame
        ImGui_ImplOpenGL3_NewFrame();
        ImGui_ImplGlfw_NewFrame();
        ImGui::NewFrame();

        if (showDemoWindow)
            ImGui::ShowDemoWindow(&showDemoWindow);
#ifndef NDEBUG
        if(0)
        {
            static float f = 0.0f;
            static int counter = 0;
            ImGui::Begin("Hello, world!");                          // Create a window called "Hello, world!" and append into it.
            ImGui::Text("This is some useful text.");               // Display some text (you can use a format strings too)
            ImGui::Checkbox("Demo Window", &showDemoWindow);      // Edit bools storing our window open/close state
            ImGui::End();
        }
#endif
        if (Application::RenderUi() == Application::AppStatus::STATUS_QUIT)
            done = true;

        // Rendering
        ImGui::Render();
        glViewport(0, 0, g_width, g_height);
        ImVec4 clearColor = ClearColorForTheme(Application::GetTheme());
        glClearColor(clearColor.x, clearColor.y, clearColor.z, clearColor.w);
        glClear(GL_COLOR_BUFFER_BIT);
        ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());

        // Present
        glfwSwapBuffers(g_window);
    }

    // Cleanup
    Application::CleanUp();

    ImGui_ImplOpenGL3_Shutdown();
    ImGui_ImplGlfw_Shutdown();
    ImGui::DestroyContext();

    glfwDestroyWindow(g_window);
    glfwTerminate();

    return 0;
}
