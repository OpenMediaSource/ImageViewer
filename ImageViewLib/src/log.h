#ifndef LOG_H
#define LOG_H

#include <sys/time.h>
#include <stdio.h>
#include <string.h>
#include <stdarg.h>

#ifdef __cplusplus
extern "C" {
#endif

//default open log
#ifndef LOG_NODEBUG
#define LOG_NODEBUG 0
#endif

//default tag
#ifndef LOG_TAG
#define LOG_TAG "LOG"
#endif

typedef enum {
    LOG_LEVEL_NONE,
    LOG_LEVEL_CRASH,
    LOG_LEVEL_PANIC,
    LOG_LEVEL_FATAL,
    LOG_LEVEL_ERROR,
    LOG_LEVEL_WARNING,
    LOG_LEVEL_INFO,
    //debug for different module
    LOG_LEVEL_DEBUG,
    LOG_LEVEL_DEBUG_A,
    LOG_LEVEL_DEBUG_B,
    LOG_LEVEL_DEBUG_C,
    LOG_LEVEL_DEBUG_D,
    LOG_LEVEL_DEBUG_E,
    LOG_LEVEL_DEBUG_F,
    LOG_LEVEL_DEBUG_G,
    LOG_LEVEL_DEBUG_H,
    LOG_LEVEL_VERBOSE,
    LOG_LEVEL_TEST,
    LOG_LEVEL_MAX,
} LOG_LEVEL;

extern LOG_LEVEL defaultLevel;

extern void slog(const char* tag, const char* msg, ...);

extern void set_log_level(LOG_LEVEL level);


#define SLOG(tag, msg, ...)     slog(tag, msg" [%s:%s@L%d]\n", ##__VA_ARGS__, __FILE__,__FUNCTION__, __LINE__)

#define LOG(level, ...)         do{if(!LOG_NODEBUG && defaultLevel >= level)SLOG(LOG_TAG, __VA_ARGS__);}while(0)

#ifndef LOGV
#define LOGV(...)   LOG(LOG_LEVEL_VERBOSE, __VA_ARGS__)
#endif

#ifndef LOGI
#define LOGI(...)  LOG(LOG_LEVEL_INFO, __VA_ARGS__)
#endif

#ifndef LOGD
#define LOGD(...)   LOG(LOG_LEVEL_DEBUG, __VA_ARGS__)
#endif

#ifndef LOGW
#define LOGW(...)   LOG(LOG_LEVEL_WARNING, __VA_ARGS__)
#endif

#ifndef LOGE
#define LOGE(...)   LOG(LOG_LEVEL_ERROR, __VA_ARGS__)
#endif

#ifndef LOGC
#define LOGC(...)   LOG(LOG_LEVEL_CRASH, __VA_ARGS__)
#endif

#ifndef LOGP
#define LOGP(...)   LOG(LOG_LEVEL_PANIC, __VA_ARGS__)
#endif

#define LOG_CHECK_COND_RETURN(cond, err, ...)       if(cond) { LOGE(__VA_ARGS__); return err;}

#define LOG_CHECK_COND_BREAK(cond, ...)             if(cond) { LOGE(__VA_ARGS__); break;}

#define LOG_CHECK_COND_GOTO(cond, tag, ...)         if(cond) { LOGE(__VA_ARGS__); goto tag; }

#define LOG_CHECK_COND(cond, ...)                   if(cond) { LOGE(__VA_ARGS__);}


#ifdef __cplusplus
}
#endif

#endif // LOG_H
