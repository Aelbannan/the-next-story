#ifndef MSL_WMEM_H
#define MSL_WMEM_H

#include <types.h>
#include "PowerPC_EABI_Support/MSL_C/MSL_Common/ansi_parms.h"

wchar_t* wmemcpy(wchar_t* dest, const wchar_t* src, size_t n) _MSL_CANT_THROW;
wchar_t* wmemmove(wchar_t* dest, const wchar_t* src, size_t n) _MSL_CANT_THROW;
wchar_t* wmemchr(wchar_t* s, wchar_t c, int n) _MSL_CANT_THROW;
int wmemcmp(const wchar_t* s1, const wchar_t* s2, size_t n) _MSL_CANT_THROW;
void* memmove(void*, const void*, size_t) _MSL_CANT_THROW;

#endif
