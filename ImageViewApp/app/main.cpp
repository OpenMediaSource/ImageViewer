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

static GLFWwindow*  g_Window = nullptr;
static int          g_Width  = 1280;
static int          g_Height = 800;

static void glfw_error_callback(int error, const char* description)
{
    fprintf(stderr, "GLFW Error %d: %s\n", error, description);
}

static void glfw_drop_callback(GLFWwindow* window, int count, const char** paths)
{
    (void)window;
    std::vector<std::string> pathList;
    pathList.reserve(count);
    for (int i = 0; i < count; i++)
        pathList.push_back(paths[i]);
    Application::HandleDropFiles(pathList);
}

int main(int, char**)
{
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
    g_Window = glfwCreateWindow(1280, 800, "ImageViewer", nullptr, nullptr);
    if (g_Window == nullptr)
        return 1;
    glfwMakeContextCurrent(g_Window);
    glfwSwapInterval(1); // Enable vsync

    // Register drop callback for drag-and-drop file/folder support
    glfwSetDropCallback(g_Window, glfw_drop_callback);

    float main_scale = 1.0f;
    bool show_demo_window = false;

    // Setup Dear ImGui context
    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO(); (void)io;
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableGamepad;

    // Setup Dear ImGui style
    ImGui::StyleColorsDark();
    ImGuiStyle& style = ImGui::GetStyle();
    style.ScaleAllSizes(main_scale);

    // Setup Platform/Renderer backends
    ImGui_ImplGlfw_InitForOpenGL(g_Window, true);
    ImGui_ImplOpenGL3_Init(glsl_version);

    // Initialize application
    ImVec4 clear_color = ImVec4(0.45f, 0.55f, 0.60f, 1.00f);
    Application::Initial();

    // Main loop
    bool done = false;
    while (!done)
    {
        // Poll and handle events
        glfwPollEvents();
        if (glfwWindowShouldClose(g_Window))
            done = true;

        // Update framebuffer size
        glfwGetFramebufferSize(g_Window, &g_Width, &g_Height);

        // Start the Dear ImGui frame
        ImGui_ImplOpenGL3_NewFrame();
        ImGui_ImplGlfw_NewFrame();
        ImGui::NewFrame();

        if (show_demo_window)
            ImGui::ShowDemoWindow(&show_demo_window);
#ifndef NDEBUG
        if(0)
        {
            static float f = 0.0f;
            static int counter = 0;
            ImGui::Begin("Hello, world!");                          // Create a window called "Hello, world!" and append into it.
            ImGui::Text("This is some useful text.");               // Display some text (you can use a format strings too)
            ImGui::Checkbox("Demo Window", &show_demo_window);      // Edit bools storing our window open/close state
            ImGui::End();
        }
#endif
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
    }

    // Cleanup
    Application::CleanUp();

    ImGui_ImplOpenGL3_Shutdown();
    ImGui_ImplGlfw_Shutdown();
    ImGui::DestroyContext();

    glfwDestroyWindow(g_Window);
    glfwTerminate();

    return 0;
}
