/*
    Runtime shims for Windows toolchains.

    - GNU fortify-source stubs for MinGW MSVCRT (no libssp):
      tinytiff uses __builtin___sprintf_chk / __memcpy_chk / __memset_chk /
      __strcpy_chk / __strcat_chk when __has_builtin detects them at compile
      time. These builtins expect runtime implementations from libssp, which
      MSVCRT-based MinGW lacks. Provide thin wrappers that delegate to the
      unsafe versions.

    - close() for MSVC:
      the bundled giflib includes <unistd.h> (gif_hash.h) but MSVC has no such
      header; the POSIX close() it needs is otherwise only exposed by the UCRT
      as a deprecated alias of _close(). Provide a stable definition here so
      giflib does not depend on that deprecated alias.
*/

#if defined(__MINGW32__) || defined(__MINGW64__)

#include <stdio.h>
#include <string.h>
#include <stdarg.h>

int __sprintf_chk(char *dest, int flag, size_t destlen, const char *format, ...)
{
    va_list args;
    va_start(args, format);
    int ret = vsprintf(dest, format, args);
    va_end(args);
    (void)flag;
    (void)destlen;
    return ret;
}

char *__strcpy_chk(char *dest, const char *src, size_t destlen)
{
    (void)destlen;
    return strcpy(dest, src);
}

char *__strcat_chk(char *dest, const char *src, size_t destlen)
{
    (void)destlen;
    return strcat(dest, src);
}

void *__memcpy_chk(void *dest, const void *src, size_t n, size_t destlen)
{
    (void)destlen;
    return memcpy(dest, src, n);
}

void *__memset_chk(void *dest, int ch, size_t n, size_t destlen)
{
    (void)destlen;
    return memset(dest, ch, n);
}

#endif /* MinGW fortify-source stubs */

#if defined(_MSC_VER)

/* UCRT exposes the underlying call as _close(). Declare it directly instead of
   including <io.h> so this translation unit does not also pull in the
   deprecated close() declaration (which would conflict with the definition
   below, C4273). */
__declspec(dllimport) int __cdecl _close(int fd);

int __cdecl close(int fd)
{
    return _close(fd);
}

#endif /* MSVC close() shim */
