#ifndef MSL_WSTRING_H
#define MSL_WSTRING_H

#include <types.h>
#include "PowerPC_EABI_Support/MSL_C/MSL_Common/ansi_parms.h"

size_t wcslen(const wchar_t*) _MSL_CANT_THROW;
wchar_t* wcscpy(wchar_t*, const wchar_t*) _MSL_CANT_THROW;
wchar_t* wcsncpy(wchar_t*, const wchar_t*, size_t) _MSL_CANT_THROW;
wchar_t* wcscat(wchar_t*, const wchar_t*) _MSL_CANT_THROW;
int wcscmp(const wchar_t*, const wchar_t*) _MSL_CANT_THROW;
int wcsncmp(const wchar_t*, const wchar_t*, size_t) _MSL_CANT_THROW;
wchar_t* wcschr(const wchar_t*, wchar_t) _MSL_CANT_THROW;
wchar_t* wcsstr(const wchar_t*, const wchar_t*) _MSL_CANT_THROW;
wchar_t* wcstok(wchar_t*, const wchar_t*, wchar_t**) _MSL_CANT_THROW;

#endif
