#include "glheadless.h"
#include "gl_debug.h"
#include <glad/glad.h>
#include <GLFW/glfw3.h>
#include <cstdio>
#include <mutex>

static bool g_initialized = false;
static GLFWwindow* g_window = nullptr;
static std::once_flag g_glfwInitFlag;

static void glfw_error_callback(int error, const char* description) {
    gl_log("GLFW Error %d: %s\n", error, description);
}

int glInitHeadless() {
    if (g_initialized)
        return 0;

    // Thread-safe one-time GLFW initialization
    std::call_once(g_glfwInitFlag, []() {
        glfwSetErrorCallback(glfw_error_callback);
        if (!glfwInit()) {
            gl_log("glInitHeadless: glfwInit failed\n");
        }
    });

    // Request OpenGL 3.3 Core Profile
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    glfwWindowHint(GLFW_VISIBLE, GLFW_FALSE);
    glfwWindowHint(GLFW_DOUBLEBUFFER, GLFW_FALSE);

    g_window = glfwCreateWindow(1, 1, "GLHeadless", nullptr, nullptr);
    if (!g_window) {
        // Fallback: try legacy context
        glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 1);
        glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 0);
        glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_ANY_PROFILE);
        g_window = glfwCreateWindow(1, 1, "GLHeadless", nullptr, nullptr);
        if (!g_window) {
            gl_log("glInitHeadless: glfwCreateWindow failed\n");
            return 1;
        }
        gl_log("glInitHeadless: 3.3 core unavailable, using legacy context\n");
    }

    glfwMakeContextCurrent(g_window);

    if (gladLoadGL() == 0) {
        gl_log("glInitHeadless: gladLoadGL failed\n");
        glfwDestroyWindow(g_window);
        g_window = nullptr;
        return 1;
    }
    // glad2 may produce stray GL errors during initialization
    for (int i = 0; i < 16 && glGetError() != GL_NO_ERROR; i++) {}

    // Release context so worker threads can acquire it
    glfwMakeContextCurrent(nullptr);
    g_initialized = true;
    return 0;
}

bool glHasHeadlessContext() {
    return g_initialized;
}

bool glMakeHeadlessCurrent() {
    if (!g_initialized || !g_window)
        return false;
    glfwMakeContextCurrent(g_window);
    return true;
}

void glMakeHeadlessNotCurrent() {
    glfwMakeContextCurrent(nullptr);
}

void glShutdownHeadless() {
    if (g_window) {
        glfwDestroyWindow(g_window);
        g_window = nullptr;
    }
    // NOTE: Do NOT call glfwTerminate() here — it is process-wide and would
    // destroy any other GLFW windows (e.g. the Linux app's main window).
    // Process exit handles GLFW cleanup.
    g_initialized = false;
}
