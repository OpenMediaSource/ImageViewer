#include "glheadless.h"
#include "glbackend.h"
#include "gl_debug.h"
#include <glad/glad.h>
#include <GLFW/glfw3.h>
#include <cstdio>
#include <cstring>
#include <mutex>

namespace ImageGL
{

static bool g_initialized = false;
static GLFWwindow* g_window = nullptr;
static std::once_flag g_glfwInitFlag;
static std::mutex g_contextMutex;
static std::recursive_mutex g_contextUseMutex;
static thread_local int g_contextHoldDepth = 0;
static thread_local GLFWwindow* g_previousContext = nullptr;
static int g_glMajor = 0;
static int g_glMinor = 0;
static GlContextShutdownHook g_contextShutdownHook = nullptr;

static void glfw_error_callback(int error, const char* description) {
    GlLog("GLFW Error %d: %s\n", error, description);
}

int GlInitHeadless() {
    if (!GlGpuEnabled())
        return 1;
    std::lock_guard<std::mutex> lock(g_contextMutex);
    if (g_initialized)
        return 0;

    // Thread-safe one-time GLFW initialization
    std::call_once(g_glfwInitFlag, []() {
        glfwSetErrorCallback(glfw_error_callback);
        if (!glfwInit()) {
            GlLog("GlInitHeadless: glfwInit failed\n");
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
            GlLog("GlInitHeadless: glfwCreateWindow failed\n");
            return 1;
        }
        GlLog("GlInitHeadless: 3.3 core unavailable, using legacy context\n");
    }

    GLFWwindow* previous = glfwGetCurrentContext();
    glfwMakeContextCurrent(g_window);

    if (gladLoadGL() == 0) {
        GlLog("GlInitHeadless: gladLoadGL failed\n");
        glfwDestroyWindow(g_window);
        g_window = nullptr;
        glfwMakeContextCurrent(previous);
        return 1;
    }
    // glad2 may produce stray GL errors during initialization
    for (int i = 0; i < 16 && glGetError() != GL_NO_ERROR; i++) {}

    g_glMajor = 0;
    g_glMinor = 0;
    const GLubyte* version = glGetString(GL_VERSION);
    if (version) {
        std::sscanf(reinterpret_cast<const char*>(version), "%d.%d",
                    &g_glMajor, &g_glMinor);
    }

    // Release the headless context so worker threads can acquire it.
    glfwMakeContextCurrent(previous);
    g_initialized = true;
    return 0;
}

void GlShutdownHeadless() {
    std::lock_guard<std::mutex> lock(g_contextMutex);
    if (!g_initialized)
        return;

    if (g_contextHoldDepth > 0) {
        GlLog("GlShutdownHeadless: context is still held by the calling thread\n");
        return;
    }

    std::unique_lock<std::recursive_mutex> useLock(g_contextUseMutex,
                                                   std::try_to_lock);
    if (!useLock.owns_lock()) {
        GlLog("GlShutdownHeadless: context is in use by another thread\n");
        return;
    }

    if (g_window) {
        GLFWwindow* previous = glfwGetCurrentContext();
        glfwMakeContextCurrent(g_window);
        if (g_contextShutdownHook != nullptr) {
            g_contextShutdownHook();
        }
        glfwMakeContextCurrent(previous == g_window ? nullptr : previous);
        glfwDestroyWindow(g_window);
        g_window = nullptr;
    }
    // NOTE: Do NOT call glfwTerminate() here �?it is process-wide and would
    // destroy any other GLFW windows (e.g. the Linux app's main window).
    // Process exit handles GLFW cleanup.
    g_initialized = false;
    g_glMajor = 0;
    g_glMinor = 0;
}

bool GlHasHeadlessContext() {
    std::lock_guard<std::mutex> lock(g_contextMutex);
    return g_initialized;
}

bool GlMakeHeadlessCurrent() {
    if (!GlGpuEnabled())
        return false;
    g_contextUseMutex.lock();
    std::lock_guard<std::mutex> lock(g_contextMutex);
    if (!g_initialized || !g_window) {
        g_contextUseMutex.unlock();
        return false;
    }
    if (g_contextHoldDepth == 0) {
        g_previousContext = glfwGetCurrentContext();
    }
    glfwMakeContextCurrent(g_window);
    if (glfwGetCurrentContext() != g_window) {
        if (g_contextHoldDepth == 0) {
            g_previousContext = nullptr;
        }
        g_contextUseMutex.unlock();
        return false;
    }
    ++g_contextHoldDepth;
    return true;
}

void GlMakeHeadlessNotCurrent() {
    std::lock_guard<std::mutex> lock(g_contextMutex);
    if (g_contextHoldDepth <= 0)
        return;
    --g_contextHoldDepth;
    if (g_contextHoldDepth == 0) {
        glfwMakeContextCurrent(g_previousContext);
        g_previousContext = nullptr;
    }
    g_contextUseMutex.unlock();
}

bool GlIsHeadlessCurrent() {
    return g_contextHoldDepth > 0;
}

bool GlHeadlessSupportsGL33() {
    std::lock_guard<std::mutex> lock(g_contextMutex);
    return g_initialized &&
           (g_glMajor > 3 || (g_glMajor == 3 && g_glMinor >= 3));
}

GlHeadlessScope::GlHeadlessScope()
    : valid_(false)
{
    if (GlInitHeadless() == 0 && GlMakeHeadlessCurrent())
        valid_ = true;
}

GlHeadlessScope::~GlHeadlessScope()
{
    if (valid_)
        GlMakeHeadlessNotCurrent();
}

bool GlRegisterContextShutdownHook(GlContextShutdownHook hook)
{
    std::lock_guard<std::mutex> lock(g_contextMutex);
    if (hook != nullptr && g_contextShutdownHook != nullptr &&
        g_contextShutdownHook != hook) {
        return false;
    }
    g_contextShutdownHook = hook;
    return true;
}

} // namespace ImageGL
