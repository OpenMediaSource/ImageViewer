#ifndef __IMAGE_DEFINE_H__
#define __IMAGE_DEFINE_H__
#include <stdint.h>
#include <malloc.h>

  #ifdef _WIN32	
  		//windows系统
        #define MALLOC_SIZE(X) _msize(X)
  #elif __linux__
        #define MALLOC_SIZE(X) malloc_usable_size(X)
  		#ifdef __x86_64__
  			//linux系统的x86架构64位
  		#elif __i386__
  			//linux系统的x86架构32位
  		#elif __arm__
  			//linux系统的arm架构	
  		#elif __mips__
  			//linux系统的mips架构
  		#endif
  #elif __APPLE__
  		//苹果系统
  #else
  		//其他系统
  #endif

#endif