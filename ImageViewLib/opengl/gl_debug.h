#ifndef GL_DEBUG_H
#define GL_DEBUG_H

#include <cstdio>
#include <cstdarg>

inline bool& GlDebugEnabledRef() {
    static bool enabled = false;
    return enabled;
}

inline void GlSetDebugEnabled(bool enabled) {
    GlDebugEnabledRef() = enabled;
}

inline bool GlIsDebugEnabled() {
    return GlDebugEnabledRef();
}

// Shared debug log file for OpenGL module.  stderr is invisible in Windows GUI
// apps, so all error/diagnostic output goes here for post-mortem analysis.
inline FILE* GlDebugFile() {
    if (!GlDebugEnabledRef())
        return nullptr;
    static FILE* f = nullptr;
    if (!f) f = fopen("gl_debug.log", "a");
    return f;
}

inline void GlLog(const char* fmt, ...) {
    FILE* f = GlDebugFile();
    if (!f) return;
    va_list args;
    va_start(args, fmt);
    vfprintf(f, fmt, args);
    va_end(args);
    fflush(f);
}

#endif // GL_DEBUG_H
