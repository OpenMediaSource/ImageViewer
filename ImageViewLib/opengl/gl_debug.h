#ifndef GL_DEBUG_H

// INTERNAL: library-internal, not part of the public API.
#define GL_DEBUG_H

#include <atomic>
#include <cstdio>
#include <cstdarg>
#include <mutex>

inline std::atomic<bool>& GlDebugEnabledRef() {
    static std::atomic<bool> enabled{ false };
    return enabled;
}

inline void GlSetDebugEnabled(bool enabled) {
    GlDebugEnabledRef().store(enabled);
}

inline bool GlIsDebugEnabled() {
    return GlDebugEnabledRef().load();
}

inline std::mutex& GlDebugMutex() {
    static std::mutex mutex;
    return mutex;
}

// Shared debug log file for OpenGL module.  stderr is invisible in Windows GUI
// apps, so all error/diagnostic output goes here for post-mortem analysis.
// Callers must hold GlDebugMutex() while using the returned file.
inline FILE* GlDebugFile() {
    static FILE* f = nullptr;
    if (!f) f = fopen("gl_debug.log", "w");
    return f;
}

inline void GlLog(const char* fmt, ...) {
    if (!GlIsDebugEnabled()) return;
    std::lock_guard<std::mutex> lock(GlDebugMutex());
    FILE* f = GlDebugFile();
    if (!f) return;
    va_list args;
    va_start(args, fmt);
    vfprintf(f, fmt, args);
    va_end(args);
    fflush(f);
}

#endif // GL_DEBUG_H
