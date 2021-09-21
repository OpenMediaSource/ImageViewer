#include "log.h"

LOG_LEVEL defaultLevel=LOG_LEVEL_DEBUG;

void slog(const char* tag, const char* msg, ...) {
    va_list args;
    va_start(args, msg);
    fprintf(stdout, "[%s] ", tag);
    vfprintf(stdout, msg, args);
    va_end(args);
}
void set_log_level(LOG_LEVEL level){
    defaultLevel=level;
}
