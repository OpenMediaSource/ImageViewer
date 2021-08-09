#ifndef LOG_H
#define LOG_H

#include <iostream>
#include <string>
#include <vector>

#include <sys/time.h>

using namespace  std;

typedef enum
{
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
}LOG_LEVEL;
typedef enum
{
    LOG_FLAG_NONE,
    //print info while less than LOG_LEVEL_XXX
    LOG_FLAG_LESS,
    //print info while equal to LOG_LEVEL_XXX
    LOG_FLAG_EQUAL,
    //print info while equal to class XXX
    LOG_FLAG_CLASS,
    LOG_FLAG_MAX,
}LOG_FLAG;
LOG_LEVEL globalLogLevel=LOG_LEVEL_INFO;
unsigned int globalLogFlag=0;
vector<string> globalLogClass;

class Log
{
public:
    Log(string classStr);
    Log();
    void setLogLevel(LOG_LEVEL level);
    LOG_LEVEL getLogLevel();

    void log(LOG_LEVEL logLevel,const char* msg,...);

    template<typename T, typename... Args>
    ostream& print(ostream& os, const T& t)
    {
        return os << t ;
    }

    template<typename... Args>
    void print(ostream& os, const Args&... rest)
    {
        print(os, rest...);
    }
    void error(const char* msg,...);
    void debug(const char* msg,...);
    void info(const char* msg,...);
    void warning(const char* msg,...);
    void panic(const char* msg,...);
    void crash(const char* msg,...);

private:
    void slog(LOG_LEVEL logLevel,const char* msg,...);
    bool checkLogLevel(LOG_LEVEL logLevel,unsigned int flag);
    string LogToString(LOG_LEVEL level);
    LOG_LEVEL logLevel;
    string className;
};


#endif // LOG_H
