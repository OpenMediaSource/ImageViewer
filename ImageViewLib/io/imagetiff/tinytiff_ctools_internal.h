/*
    Copyright (c) 2008-2024 Jan W. Krieger (<jan@jkrieger.de>), German Cancer Research Center (DKFZ) & IWR, University of Heidelberg

    This software is free software: you can redistribute it and/or modify
    it under the terms of the GNU Lesser General Public License (LGPL) as published by
    the Free Software Foundation, either version 3 of the License, or
    (at your option) any later version.

    This program is distributed in the hope that it will be useful,
    but WITHOUT ANY WARRANTY; without even the implied warranty of
    MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
    GNU General Public License for more details.

    You should have received a copy of the GNU General Public License
    along with this program.  If not, see <http://www.gnu.org/licenses/>.


*/


#ifndef TINYTIFF_CTOOLS_INTERNAL_H
#define TINYTIFF_CTOOLS_INTERNAL_H

#if defined(HAVE_FTELLI64) || defined(HAVE_FTELLO64)
#  define TINYTIFF_MAX_FILE_SIZE (0xFFFFFFFE)
#else
#  warning COMPILING TinyTIFFWriter without LARGE_FILE_SUPPORT ... File size is limited to 2GB!
#  define TINYTIFF_MAX_FILE_SIZE (2*1024*1024*1024-1)
#endif

#define TINYTIFF_SET_LAST_ERROR(tiff, message) strcpy(tiff->lastError, message);
#define TINYTIFF_STRCPY_S(dest, dsize, src) strcpy(dest, src);

#define TINYTIFF_STRCAT_S(dest, dsize, src) strcat(dest, src);

#define TINYTIFF_SPRINTF_S(str, ssize, message, ...) sprintf(str, message, __VA_ARGS__);
#define TINYTIFF_SPRINTF_LAST_ERROR(tiff, message, ...) sprintf(tiff->lastError, message, __VA_ARGS__);



/** \brief hardened memcpy(), that calls memcpy_s() or __builtin___memcpy_chk() if available
 *  \internal
 *  \ingroup tinytiffreader_internal
 */
void TinyTIFF_memcpy_s(void* dest, unsigned long destsz, const void* src, unsigned long count);

/** \brief hardened memset(), that calls memset_s() or __builtin___memset_chk() if available
 *  \internal
 *  \ingroup tinytiffreader_internal
 */
void TinyTIFF_memset_s(void* dest, unsigned long destsz, char ch, unsigned long count);

/** \brief hardened strlen(), that calls strlen_s() or __builtin___strlen_chk() if available
 *  \internal
 *  \ingroup tinytiffreader_internal
 */
unsigned long TinyTIFF_strlen_s(const char* str, unsigned long strsz);

#endif // TINYTIFF_CTOOLS_INTERNAL_H
