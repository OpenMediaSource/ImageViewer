#include "log.h"
#include <string.h>

LOG_LEVEL defaultLevel = LOG_LEVEL_DEBUG;
LOG_OUTPUT_MODE defaultOutputMode = LOG_OUTPUT_FILE;

static LogCallback s_log_callback = nullptr;
static char s_log_path[512] = "app_debug.log";
static FILE* s_log_file = nullptr;

static FILE* get_log_file() {
    if (!s_log_file) {
        s_log_file = fopen(s_log_path, "a");
    }
    return s_log_file;
}

void set_log_output_mode(LOG_OUTPUT_MODE mode) {
    defaultOutputMode = mode;
}

LOG_OUTPUT_MODE get_log_output_mode() {
    return defaultOutputMode;
}

void set_log_file(const char* path) {
    strncpy(s_log_path, path, sizeof(s_log_path) - 1);
    s_log_path[sizeof(s_log_path) - 1] = '\0';
    // Close old file handle so it gets re-opened on next write
    if (s_log_file) {
        fclose(s_log_file);
        s_log_file = nullptr;
    }
}

void set_log_callback(LogCallback cb) {
    s_log_callback = cb;
}

void slog(const char* tag, const char* file, int line, const char* msg, ...)
{
    char buf[4096];
    int pos = snprintf(buf, sizeof(buf), "[%s@L%d]: ", file, line);

    va_list args;
    va_start(args, msg);
    vsnprintf(buf + pos, sizeof(buf) - pos, msg, args);
    va_end(args);

    // File output
    if (defaultOutputMode & LOG_OUTPUT_FILE) {
        FILE* f = get_log_file();
        if (f) {
            fprintf(f, "%s\n", buf);
            fflush(f);
        }
    }

    // Console output (stderr)
    if (defaultOutputMode & LOG_OUTPUT_CONSOLE) {
        fprintf(stderr, "%s\n", buf);
        fflush(stderr);
    }

    // Callback for in-app log viewer (independent of output mode)
    if (s_log_callback) {
        s_log_callback(buf);
    }
}

void set_log_level(LOG_LEVEL level) {
    defaultLevel = level;
}