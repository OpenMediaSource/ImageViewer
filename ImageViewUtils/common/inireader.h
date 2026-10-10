#ifndef INIREADER_H
#define INIREADER_H
#include<stdio.h>
#include<stdlib.h>
#include<string.h>
#include<string>
#include<errno.h>
#include<ctype.h>

#ifdef __cplusplus
extern "C" {
#endif
using namespace std;

int GetToken(string profile, string sectionName, string keyName, char *keyValue);

#ifdef __cplusplus
}
#endif
#endif // INIREADER_H
