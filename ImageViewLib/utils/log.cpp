#include "log.h"

LOG_LEVEL defaultLevel = LOG_LEVEL_DEBUG;
static LogCallback s_log_callback = nullptr;

void set_log_callback(LogCallback cb) {
	s_log_callback = cb;
}

void slog(const char* tag,char*file,int line,const char* msg, ...)
{
	va_list args;
	va_start(args, msg);
	fprintf(stdout, "[%s@L%d]: ", file, line);
	vfprintf(stdout, msg, args);
	va_end(args);

	if (s_log_callback) {
		char buf[4096];
		int pos = snprintf(buf, sizeof(buf), "[%s@L%d]: ", file, line);
		va_list args2;
		va_start(args2, msg);
		vsnprintf(buf + pos, sizeof(buf) - pos, msg, args2);
		va_end(args2);
		s_log_callback(buf);
	}
}
void set_log_level(LOG_LEVEL level) {
	defaultLevel = level;
}
