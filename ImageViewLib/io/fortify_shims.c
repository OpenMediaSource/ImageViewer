/*
    Fortify-source shims for MinGW MSVCRT (no libssp).

    tinytiff uses __builtin___memcpy_chk / __memset_chk when __has_builtin
    detects them at compile time. These builtins expect runtime implementations
    from libssp, which MSVCRT-based MinGW lacks. Provide thin wrappers that
    delegate to the unsafe versions.

    Note: __sprintf_chk / __strcpy_chk / __strcat_chk are handled via
    HAVE_SPRINTF_S / HAVE_STRCPY_S / HAVE_STRCAT_S compile definitions
    (MinGW MSVCRT provides sprintf_s/strcpy_s/strcat_s as inline functions).
*/

#include <string.h>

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
