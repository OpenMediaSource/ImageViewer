#ifndef __IMAGE_DEFINE_H__
#define __IMAGE_DEFINE_H__
#include <stdint.h>
#include <malloc.h>

#ifdef _WIN32	
//windows
#define MALLOC_SIZE(X) _msize(X)
#elif __linux__
#define MALLOC_SIZE(X) malloc_usable_size(X)
#ifdef __x86_64__
//linux-64
#elif __i386__
//linux-32
#elif __arm__
//linux arm
#elif __mips__
//linux mips
#endif
#elif __APPLE__
#else
#endif


#ifndef MAX
#define MAX(a, b) ((a) > (b) ? (a) : (b))
#endif
#ifndef MIN
#define MIN(a, b) ((a) < (b) ? (a) : (b))
#endif

#endif