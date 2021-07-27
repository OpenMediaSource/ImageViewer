#include "log.h"
using namespace std;

class Log
{
public:
    Log()
    {
        char* levelStr= getenv("LOG_LEVEL");
        if(levelStr)
            loglevel=(Loglevel)atoi(levelStr);
        else
            loglevel=LOG_LEVEL_WARNING;
        char* levelFlag= getenv("LOG_FLAG");
        if(levelStr)
            logFlag=(unsigned int)atoi(levelFlag);
        else
            logFlag=0;
    }
    //set log level to cout info for user
    //flag : 0 for cout info less than log level
    //       1 for cout info equalling to log level
    void debug(initializer_list<string> list,Loglevel level=LOG_LEVEL_DEBUG_A)
    {
        if(logFlag==0 && level<=loglevel)
            logout(list);
        else if(logFlag && level==loglevel)
            logout(list);
    }
    void error(initializer_list<string> list,Loglevel level=LOG_LEVEL_ERROR)
    {
        if(logFlag==0 && level<=loglevel)
            logout(list);
        else if(logFlag && level==loglevel)
            logout(list);
    }
    void warning(initializer_list<string> list,Loglevel level=LOG_LEVEL_WARNING)
    {
        if(logFlag==0 && level<=loglevel)
            logout(list);
        else if(logFlag && level==loglevel)
            logout(list);
    }
    void info(initializer_list<string> list,Loglevel level=LOG_LEVEL_INFO)
    {
        if(logFlag==0 && level<=loglevel)
            logout(list);
        else if(logFlag && level==loglevel)
            logout(list);
    }
    void test(initializer_list<string> list,Loglevel level=LOG_LEVEL_TEST)
    {
        if(logFlag==0 && level<=loglevel)
            logout(list);
        else if(logFlag && level==loglevel)
            logout(list);
    }
private:
    Loglevel loglevel;
    unsigned int logFlag;
    void logout(initializer_list<string> list)
    {
        for(auto & s :list)
            cout<<s<<" ";
        cout<<"\n";
    }
    //single instance
    Log* getInstance()
    {
        static Log log;
        return &log;
    }
};
