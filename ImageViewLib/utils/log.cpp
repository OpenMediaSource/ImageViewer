#include "log.h"
#include <string.h>

LogLevel g_defaultLogLevel = LOG_LEVEL_DEBUG;
LogOutputMode g_defaultOutputMode = LOG_OUTPUT_FILE;

static LogCallback s_log_callback = nullptr;
static char s_log_path[512] = "app_debug.log";
static FILE* s_log_file = nullptr;

static FILE* GetLogFile() {
    if (!s_log_file) {
        s_log_file = fopen(s_log_path, "a");
    }
    return s_log_file;
}

void SetLogOutputMode(LogOutputMode mode) {
    g_defaultOutputMode = mode;
}

LogOutputMode GetLogOutputMode() {
    return g_defaultOutputMode;
}

void SetLogFile(const char* path) {
    strncpy(s_log_path, path, sizeof(s_log_path) - 1);
    s_log_path[sizeof(s_log_path) - 1] = '\0';
    // Close old file handle so it gets re-opened on next write
    if (s_log_file) {
        fclose(s_log_file);
        s_log_file = nullptr;
    }
}

void SetLogCallback(LogCallback cb) {
    s_log_callback = cb;
}

void SLog(const char* tag, const char* file, int line, const char* msg, ...)
{
    char buf[4096];
    int pos = snprintf(buf, sizeof(buf), "[%s@L%d]: ", file, line);

    va_list args;
    va_start(args, msg);
    vsnprintf(buf + pos, sizeof(buf) - pos, msg, args);
    va_end(args);

    // File output
    if (g_defaultOutputMode & LOG_OUTPUT_FILE) {
        FILE* f = GetLogFile();
        if (f) {
            fprintf(f, "%s\n", buf);
            fflush(f);
        }
    }

    // Console output (stderr)
    if (g_defaultOutputMode & LOG_OUTPUT_CONSOLE) {
        fprintf(stderr, "%s\n", buf);
        fflush(stderr);
    }

    // Callback for in-app log viewer (independent of output mode)
    if (s_log_callback) {
        s_log_callback(buf);
    }
}

void SetLogLevel(LogLevel level) {
    g_defaultLogLevel = level;
}