/*
    Fortify-source shims for MinGW MSVCRT (no libssp).

    tinytiff uses __builtin___sprintf_chk / __memcpy_chk / __memset_chk /
    __strcpy_chk / __strcat_chk when __has_builtin detects them at compile
    time. These builtins expect runtime implementations from libssp, which
    MSVCRT-based MinGW lacks. Provide thin wrappers that delegate to the
    unsafe versions.
*/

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
