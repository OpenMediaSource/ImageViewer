#ifndef GL_DEBUG_H
#define GL_DEBUG_H

#include <cstdio>
#include <cstdarg>

static bool g_glDebugEnabled = false;
// Shared debug log file for OpenGL module.  stderr is invisible in Windows GUI
// apps, so all error/diagnostic output goes here for post-mortem analysis.
inline FILE* GlDebugFile() {
    if(!g_glDebugEnabled)
        return nullptr;
    static FILE* f = nullptr;
    if (!f) f = fopen("glconv_debug.log", "a");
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
