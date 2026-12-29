#ifndef MSL_WCSTOUL_H
#define MSL_WCSTOUL_H

#include <types.h>
#include "PowerPC_EABI_Support/MSL_C/MSL_Common/ansi_parms.h"

unsigned long __wcstoul(int, int, wint_t (*wReadProc)(void*, wint_t, int), void*, int*, int*, int*) _MSL_CANT_THROW;
//__wcstoull
//wcstoul
//wcstoull
long wcstol(const wchar_t*, wchar_t**, int) _MSL_CANT_THROW;
//wcstoll
//watoi
//watol

#endif
