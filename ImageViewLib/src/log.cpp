#include "log.h"
#include <stdlib.h>
#include <stdio.h>

class Log
{
public:
    Log()
    {
        char * level=getenv("LOG_LEVEL");
        if(level)
            logLevel=(LOG_LEVEL)atoi(level);
        else
            logLevel=LOG_LEVEL_INFO;
        char * flag=getenv("LOG_FLAG");
        if(level)
            logFlag=(unsigned int)atoi(flag);
        else
            logFlag=0;
    }
    void setLogLevel(LOG_LEVEL level)
    {
        logLevel=level;
    }
    LOG_LEVEL getLogLevel()
    {
        return logLevel;
    }
    void log(LOG_LEVEL level,const char* tag, const char* msg, ...)
    {
        if(logFlag==0&&level>=logLevel)
            slog(tag,msg);
    }
    static Log* getInstance()
    {
        static Log log;
        return &log;
    }
private:
    void slog(const char* tag, const char* msg, ...)
    {
        va_list args;
        va_start(args, msg);
        fprintf(stdout, "[%s] ", tag);
        vfprintf(stdout, msg, args);
        va_end(args);
    };
    LOG_LEVEL logLevel;
    unsigned int logFlag;
};

