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
#include "tinytiff_ctools_internal.h"
#include <string.h>
#include <assert.h>

void TinyTIFF_memcpy_s(void* dest, unsigned long destsz, const void* src, unsigned long count) {
    if (count <= 0) return;
    assert((dest != NULL) && "TinyTIFF_memcpy_s: dest==NULL");
    assert((src != NULL) && "TinyTIFF_memcpy_s: src==NULL");
    memcpy(dest, src, count);
}

void TinyTIFF_memset_s(void* dest, unsigned long destsz, char ch, unsigned long count)
{
    memset(dest, ch, count);
}

unsigned long TinyTIFF_strlen_s(const char* str, unsigned long strsz)
{
    return strlen(str);
}
