#ifndef GL_DEBUG_H
#define GL_DEBUG_H

#include <cstdio>
#include <cstdarg>

static bool gl_debug_en = false;
// Shared debug log file for OpenGL module.  stderr is invisible in Windows GUI
// apps, so all error/diagnostic output goes here for post-mortem analysis.
inline FILE* gl_debug_file() {
    if(!gl_debug_en)
        return nullptr;
    static FILE* f = nullptr;
    if (!f) f = fopen("glconv_debug.log", "a");
    return f;
}

inline void gl_log(const char* fmt, ...) {
    FILE* f = gl_debug_file();
    if (!f) return;
    va_list args;
    va_start(args, fmt);
    vfprintf(f, fmt, args);
    va_end(args);
    fflush(f);
}

#endif // GL_DEBUG_H
