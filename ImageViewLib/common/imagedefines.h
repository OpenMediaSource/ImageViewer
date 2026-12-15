#ifndef __IMAGE_DEFINE_H__
#define __IMAGE_DEFINE_H__
#include <stdint.h>
#if defined(_WIN32)
#include <malloc.h>
#elif defined(__APPLE__)
#include <malloc/malloc.h>
#else
#include <malloc.h>
#endif

// ===================================================================
// Unified error code system for all ImageView library operations
// ===================================================================
enum ImageError {
    IMAGE_ERROR_OK = 0,

    // File errors (negative: -1xx)
    IMAGE_ERROR_FILE_NOT_FOUND   = -101,
    IMAGE_ERROR_FILE_OPEN_FAILED = -102,
    IMAGE_ERROR_FILE_READ_FAILED = -103,
    IMAGE_ERROR_FILE_WRITE_FAILED = -104,
    IMAGE_ERROR_FILE_ACCESS_DENIED = -105,

    // Format errors (negative: -2xx)
    IMAGE_ERROR_FORMAT_UNKNOWN     = -201,
    IMAGE_ERROR_FORMAT_NOT_SUPPORTED = -202,

    // Memory errors (negative: -3xx)
    IMAGE_ERROR_OUT_OF_MEMORY  = -301,
    IMAGE_ERROR_NULL_POINTER   = -302,

    // Parameter errors (negative: -4xx)
    IMAGE_ERROR_INVALID_SIZE   = -401,
    IMAGE_ERROR_INVALID_FORMAT = -402,
    IMAGE_ERROR_EMPTY_IMAGE    = -403,

    // Conversion errors (negative: -5xx)
    IMAGE_ERROR_CONVERSION_FAILED = -501,
    IMAGE_ERROR_UNSUPPORTED_CONVERSION = -502,

    // Internal errors (negative: -9xx)
    IMAGE_ERROR_INTERNAL = -901,
};

// Convert error code to human-readable string
static inline const char* ImageErrorToString(int err)
{
    switch (err) {
    case IMAGE_ERROR_OK:                    return "OK";
    case IMAGE_ERROR_FILE_NOT_FOUND:        return "File not found";
    case IMAGE_ERROR_FILE_OPEN_FAILED:      return "File open failed";
    case IMAGE_ERROR_FILE_READ_FAILED:      return "File read failed";
    case IMAGE_ERROR_FILE_WRITE_FAILED:     return "File write failed";
    case IMAGE_ERROR_FILE_ACCESS_DENIED:    return "File access denied";
    case IMAGE_ERROR_FORMAT_UNKNOWN:        return "Unknown image format";
    case IMAGE_ERROR_FORMAT_NOT_SUPPORTED:  return "Image format not supported";
    case IMAGE_ERROR_OUT_OF_MEMORY:         return "Out of memory";
    case IMAGE_ERROR_NULL_POINTER:          return "Null pointer";
    case IMAGE_ERROR_INVALID_SIZE:          return "Invalid image size";
    case IMAGE_ERROR_INVALID_FORMAT:        return "Invalid image format";
    case IMAGE_ERROR_EMPTY_IMAGE:           return "Empty image";
    case IMAGE_ERROR_CONVERSION_FAILED:     return "Format conversion failed";
    case IMAGE_ERROR_UNSUPPORTED_CONVERSION:return "Unsupported format conversion";
    case IMAGE_ERROR_INTERNAL:              return "Internal error";
    default:                                return "Unknown error";
    }
}
#if defined(_WIN32)
// windows
#define MALLOC_SIZE(X) _msize(X)
#elif defined(__APPLE__)
// macOS: <malloc/malloc.h> exposes the usable block size.
#define MALLOC_SIZE(X) malloc_size(X)
#elif defined(__linux__)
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
#endif


#ifndef MAX
#define MAX(a, b) ((a) > (b) ? (a) : (b))
#endif
#ifndef MIN
#define MIN(a, b) ((a) < (b) ? (a) : (b))
#endif

#endif