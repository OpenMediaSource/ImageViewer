#ifndef LOG_H
#define LOG_H
#include <cstdarg>
#include <iostream>
#include <string>
typedef enum
{
    LOG_LEVEL_NONE,
    LOG_LEVEL_ERROR,
    LOG_LEVEL_WARNING,
    //debug for different module
    LOG_LEVEL_DEBUG_A,
    LOG_LEVEL_DEBUG_B,
    LOG_LEVEL_DEBUG_C,
    LOG_LEVEL_DEBUG_D,
    LOG_LEVEL_DEBUG_E,
    LOG_LEVEL_DEBUG_F,
    LOG_LEVEL_DEBUG_G,
    LOG_LEVEL_DEBUG_H,
    LOG_LEVEL_INFO,
    LOG_LEVEL_TEST,
    LOG_LEVEL_MAX,
}Loglevel;

class Log;

#define LOG_DEBUG(Loglevel,initializer_list<string> list) \
    do{ \
    \
}while(0);

#endif // LOG_H
