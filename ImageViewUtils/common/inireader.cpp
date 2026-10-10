
#include "inireader.h"



#define KEYVALLEN 256
static int trim(char * buf)
{
    if(!buf)return 0;
    char *p1,*p2;
    p1=p2=buf;
    while(p2 && *p2!='\0'){
        if(!isspace(*p2) && p1<p2)
            *p1=*p2,p1++;
        else if(!isspace(*p2) && p1==p2)
            p1++;
        p2++;
    }
    *p1='\0';
    return (int)strlen(buf);
}

int GetToken( string profile, string sectionName, string keyName, char* keyValue)
{
    char appname[20],keyname[20];
    char buf[KEYVALLEN],*c;
    FILE *fp;
    int found=0; /* 1 AppName 2 keyName */

    if( (fp=fopen(profile.c_str(),"r" ))==NULL ){
        printf( "openfile [%s] error [%s]\n", profile.c_str(),strerror(errno) );
        return(-1);
    }
    fseek( fp, 0, SEEK_SET );

    sprintf( appname,"[%s]", sectionName.c_str() );
    memset( keyname, 0, sizeof(keyname) );

    while( !feof(fp) && fgets( buf, KEYVALLEN, fp )!=NULL ){
        if(trim( buf )==0)
            continue;

        if( found==0 ){
            if( buf[0]!='[' ) {
                continue;
            } else if ( strncmp(buf,appname,strlen(appname))==0 ){
                found=1;
                continue;
            }
        } else if( found==1 ){
            if( buf[0]=='#' ){
                continue;
            } else if ( buf[0]=='[' ) {
                break;
            } else {
                if( (c=(char*)strchr(buf,'='))==NULL )
                    continue;
                memset( keyname, 0, sizeof(keyname) );
                sscanf( buf, "%[^=]", keyname );
                if( strcmp(keyname, keyName.c_str())==0 ){
                    sscanf( ++c, "%[^\n]", keyValue );
                    found=2;
                    break;
                } else {
                    continue;
                }
            }
        }
    }

    fclose( fp );

    if( found==2 )
        return(0);
    else
        return(-1);
}

