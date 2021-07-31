#include "log.h"

Log::Log(std::string classStr)
{

    logLevel=LOG_LEVEL_INFO;
    className=classStr;
}
Log::Log()
{
    Log("");
}
void Log::setLogLevel(LOG_LEVEL level)
{
    logLevel=level;
}
LOG_LEVEL Log::getLogLevel()
{
    return logLevel;
}
void Log::slog(LOG_LEVEL logLevel,const char* msg,...)
{
    struct timeval tv;
    gettimeofday(&tv,nullptr);
    uint64_t time= tv.tv_sec*1000000+tv.tv_usec;
    std::cout<<"["<<LogToString(logLevel)<<"]"<<"["<<time<<"]";
    print(std::cout,msg);
    std::cout<<std::endl;
}

bool Log::checkLogLevel(LOG_LEVEL logLevel,unsigned int flag)
{
    if(logLevel>=LOG_LEVEL_CRASH&&logLevel<=LOG_LEVEL_WARNING)
        return  true;
    //print log level less than global log level info
    if(flag==0&&logLevel>=globalLogLevel)
        return true;
    //print log level equal to global log level info
    if(flag==1&&logLevel==globalLogLevel)
        return true;
    //print log level equal to certain class log level info
    if(flag==2&&className.empty()==false)
    {
        for (std::string classStr : globalLogClass) {
            if(classStr==className)
                return true;
        }
    }
    return false;
}

string Log::LogToString(LOG_LEVEL level)
{
#define TOSTR(enumCase) case enumCase: return #enumCase
    switch (level)
    {
    TOSTR(LOG_LEVEL_NONE);
    TOSTR(LOG_LEVEL_CRASH);
    TOSTR(LOG_LEVEL_PANIC);
    TOSTR(LOG_LEVEL_FATAL);
    TOSTR(LOG_LEVEL_ERROR);
    TOSTR(LOG_LEVEL_WARNING);
    TOSTR(LOG_LEVEL_INFO);
    TOSTR(LOG_LEVEL_DEBUG);
    TOSTR(LOG_LEVEL_DEBUG_A);
    TOSTR(LOG_LEVEL_DEBUG_B);
    TOSTR(LOG_LEVEL_DEBUG_C);
    TOSTR(LOG_LEVEL_DEBUG_D);
    TOSTR(LOG_LEVEL_DEBUG_E);
    TOSTR(LOG_LEVEL_DEBUG_F);
    TOSTR(LOG_LEVEL_DEBUG_G);
    TOSTR(LOG_LEVEL_DEBUG_H);
    TOSTR(LOG_LEVEL_VERBOSE);
    TOSTR(LOG_LEVEL_TEST);
    TOSTR(LOG_LEVEL_MAX);
    default: break;
    }
    return "<unknown level>";
}
void Log::log(LOG_LEVEL logLevel,const char* msg,...)
{
    if(checkLogLevel(logLevel,globalLogFlag))
        slog(logLevel,msg);
}
void Log::info(const char* msg,...)
{
    log(LOG_LEVEL_INFO,msg);
}
void Log::warning(const char* msg,...)
{
    log(LOG_LEVEL_WARNING,msg);
}
void Log::debug(const char* msg,...)
{
    log(LOG_LEVEL_DEBUG,msg);
}
void Log::error(const char* msg,...)
{
    log(LOG_LEVEL_ERROR,msg);
}
void Log::panic(const char* msg,...)
{
    log(LOG_LEVEL_PANIC,msg);
}
void Log::crash(const char* msg,...)
{
    log(LOG_LEVEL_CRASH,msg);
}

